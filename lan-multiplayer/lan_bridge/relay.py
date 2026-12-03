from __future__ import annotations

import socket
import select
import secrets
import time
from collections import deque
from dataclasses import dataclass

from .equipment import (
    EQUIPMENT_MODE_STANDARD,
    EQUIPMENT_MODES,
    select_match_loadouts,
    validate_loadout,
)
from .combat import CombatHealth
from .protocol import (
    FighterProfile,
    FightConfig,
    FightStart,
    MatchConfig,
    Packet,
    PacketType,
    ProtocolError,
    decode_match_config_ack,
    decode_packet,
    encode_player_role,
    encode_match_config_ack,
    decode_round_id,
    encode_packet,
)


@dataclass(frozen=True, slots=True)
class RelayEvent:
    name: str
    address: tuple[str, int]
    packet: Packet | None = None
    detail: str = ""


def hello_device_name(payload: bytes) -> str:
    """Return the human-readable model from a HELLO identity payload."""

    model = payload.split(b"|", 1)[0]
    return model.decode("utf-8", "replace").strip() or "Android"


def hello_device_identity(payload: bytes) -> bytes:
    """Return the stable identity used to survive UDP/NAT source-port changes."""

    return payload.strip()


class LanRoomRelay:
    """Relay UDP autenticado para dois clientes separados por NAT.

    O relay termina HELLO e heartbeat. Por padrao, os demais pacotes sao
    encaminhados sem alteracao. Quando ``fight_start_delay_ms`` e informado, o
    relay tambem coordena START/START_ACK para duas instancias Android em modo
    client, que nao possuem entre si uma autoridade capaz de iniciar a rodada.
    """

    PEER_TIMEOUT = 15.0

    def __init__(
        self,
        token: str,
        *,
        bind_host: str = "0.0.0.0",
        port: int = 24190,
        second_port: int | None = None,
        name: str = "sf2-lan-relay",
        fight_start_delay_ms: int | None = None,
        action_delay_ms: int = 0,
        equipment_mode: str = EQUIPMENT_MODE_STANDARD,
        equipment_seed: int | None = None,
    ) -> None:
        if not 1 <= port <= 65535:
            raise ValueError("Porta UDP invalida.")
        if second_port is not None and (not 1 <= second_port <= 65535 or second_port == port):
            raise ValueError("A segunda porta UDP deve ser valida e diferente da primeira.")
        if fight_start_delay_ms is not None and not 500 <= fight_start_delay_ms <= 10_000:
            raise ValueError("fight_start_delay_ms deve ficar entre 500 e 10000.")
        if not 0 <= action_delay_ms <= 2000:
            raise ValueError("action_delay_ms deve ficar entre 0 e 2000")
        if equipment_mode not in EQUIPMENT_MODES:
            raise ValueError("Modo de equipamento LAN invalido.")
        if equipment_seed is not None and not 1 <= equipment_seed <= 0xFFFFFFFFFFFFFFFF:
            raise ValueError("Seed de equipamento LAN invalida.")
        self.action_delay_ms = action_delay_ms
        self._delayed_actions = deque()
        encoded_name = name.encode("utf-8")
        if not encoded_name or len(encoded_name) > 64:
            raise ValueError("name deve ter entre 1 e 64 bytes.")

        self.token = token
        self.name = encoded_name
        self.sockets: list[socket.socket] = []
        try:
            for listen_port in (port,) if second_port is None else (port, second_port):
                listener = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                try:
                    # Windows otherwise allows two UDP relays to bind the same port and
                    # distributes datagrams unpredictably between different room tokens.
                    # Fail loudly instead so the GUI can report that the port is in use.
                    if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
                        listener.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
                    else:
                        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                    listener.bind((bind_host, listen_port))
                except Exception:
                    listener.close()
                    raise
                self.sockets.append(listener)
        except Exception:
            for listener in self.sockets:
                listener.close()
            raise
        self.socket = self.sockets[0]
        self._participants: dict[tuple[int, tuple[str, int]], float] = {}
        self._participant_identities: dict[tuple[int, tuple[str, int]], bytes] = {}
        self._sequence = 0
        self.fight_start_delay_ms = fight_start_delay_ms
        self._fight_ready: set[tuple[int, tuple[str, int]]] = set()
        self._start_acked: set[tuple[int, tuple[str, int]]] = set()
        self._active_start: FightStart | None = None
        self._fight_configs: dict[tuple[int, tuple[str, int]], FightConfig] = {}
        self._start_sent_at = 0.0
        self._last_start_send = 0.0
        self._profiles: dict[tuple[int, tuple[str, int]], FighterProfile] = {}
        self._match_config: MatchConfig | None = None
        self._match_config_acked: set[tuple[int, tuple[str, int]]] = set()
        self._last_match_config_send = 0.0
        self._arena_request = 0
        self.equipment_mode = equipment_mode
        self.equipment_seed = equipment_seed or secrets.randbits(64) or 1

    @property
    def local_address(self) -> tuple[str, int]:
        host, port = self.socket.getsockname()
        return str(host), int(port)

    @property
    def local_addresses(self) -> tuple[tuple[str, int], ...]:
        return tuple((str(sock.getsockname()[0]), int(sock.getsockname()[1])) for sock in self.sockets)

    @property
    def participants(self) -> tuple[tuple[str, int], ...]:
        return tuple(endpoint[1] for endpoint in self._participants)

    @property
    def match_config(self) -> MatchConfig | None:
        return self._match_config

    def set_equipment_rule(self, mode: str, seed: int) -> MatchConfig | None:
        """Atualiza a regra antes da luta e redistribui a configuração da sala."""

        if mode not in EQUIPMENT_MODES:
            raise ValueError("Modo de equipamento LAN invalido.")
        if not 1 <= seed <= 0xFFFFFFFFFFFFFFFF:
            raise ValueError("Seed de equipamento LAN invalida.")
        if self._active_start is not None:
            raise RuntimeError("Nao e possivel trocar equipamentos durante a luta.")
        self.equipment_mode = mode
        self.equipment_seed = seed
        self._match_config = None
        self._match_config_acked.clear()
        self._last_match_config_send = 0.0
        if len(self._participants) == len(self._profiles) == 2:
            self._match_config = self._create_match_config()
            self._send_match_config_to_unacked()
        return self._match_config

    def close(self) -> None:
        for endpoint in tuple(self._participants):
            try:
                self._send(PacketType.DISCONNECT, endpoint)
            except OSError:
                pass
        self._participants.clear()
        self._participant_identities.clear()
        self._delayed_actions.clear()
        self._reset_fight()
        self._reset_match()
        for listener in self.sockets:
            listener.close()

    def poll(self, timeout: float = 0.0) -> list[RelayEvent]:
        readable, _, _ = select.select(self.sockets, [], [], timeout)
        if not readable:
            return []
        listener = readable[0]
        socket_index = self.sockets.index(listener)
        try:
            data, raw_address = listener.recvfrom(2048)
        except (BlockingIOError, socket.timeout, ConnectionResetError):
            # No Windows, um cliente UDP encerrado pode produzir WSAECONNRESET
            # no listener. Isso nao deve derrubar a sala do outro jogador.
            return []

        address = (str(raw_address[0]), int(raw_address[1]))
        endpoint = (socket_index, address)
        try:
            packet = decode_packet(data, self.token)
        except ProtocolError as exc:
            return [RelayEvent("rejected", address, detail=str(exc))]

        now = time.monotonic()
        if packet.kind is PacketType.HELLO:
            identity = hello_device_identity(packet.payload)
            matches = [
                current for current, known in self._participant_identities.items()
                if known == identity and current != endpoint
            ]
            # MuMu exposes its UDP traffic through a host-side NAT. That NAT can
            # replace the source port while the Android process is still the same.
            # A structured identity is unambiguous; legacy model-only identities
            # are rebound only when the room is already full, avoiding accidental
            # merging while two equal phone models initially join.
            if len(matches) == 1 and (b"|" in identity or len(self._participants) >= 2):
                self._migrate_endpoint(matches[0], endpoint, now)
            if endpoint not in self._participants and len(self._participants) >= 2:
                return [RelayEvent("room-full", address, packet, "A sala ja possui dois jogadores.")]
            joined = endpoint not in self._participants
            self._participants[endpoint] = now
            self._participant_identities[endpoint] = identity
            self._send(PacketType.WELCOME, endpoint, self.name)
            player = self._player_number(endpoint)
            self._send(PacketType.PLAYER_ROLE, endpoint, encode_player_role(player))
            return [RelayEvent(
                "joined" if joined else "hello", address, packet,
                f"player={player} listener={self.local_addresses[socket_index][1]}",
            )]

        if endpoint not in self._participants:
            return [RelayEvent("rejected", address, packet, "Jogador ainda nao enviou HELLO.")]
        self._participants[endpoint] = now

        if packet.kind is PacketType.PING:
            self._send(PacketType.PONG, endpoint)
            return [RelayEvent("heartbeat", address, packet)]
        if packet.kind is PacketType.DISCONNECT:
            self._forward(data, endpoint)
            del self._participants[endpoint]
            self._participant_identities.pop(endpoint, None)
            self._reset_fight()
            self._reset_match()
            return [RelayEvent("left", address, packet)]
        if packet.kind in (PacketType.WELCOME, PacketType.PONG):
            return [RelayEvent("ignored", address, packet)]

        if packet.kind is PacketType.PROFILE:
            return [self._handle_profile(data, endpoint, packet)]
        if packet.kind is PacketType.MATCH_CONFIG:
            return [RelayEvent(
                "rejected", address, packet,
                "MATCH_CONFIG e definido pelo relay nesta sala.",
            )]
        if packet.kind is PacketType.MATCH_CONFIG_ACK:
            return [self._handle_match_config_ack(endpoint, packet)]

        if packet.kind is PacketType.ARENA_OPEN:
            if self._player_number(endpoint) != 1 or len(packet.payload) != 4:
                return [RelayEvent("rejected", address, packet, "Invalid arena owner/request.")]
            request = int.from_bytes(packet.payload, "big", signed=True)
            if request <= 0:
                return [RelayEvent("rejected", address, packet, "Invalid arena request ID.")]
            if request != self._arena_request:
                # Reset BEFORE new configs arrive, not at the first READY:
                # Android stops resending config once both peers agree on it.
                self._reset_fight()
                self._arena_request = request

        if self.fight_start_delay_ms is not None and packet.kind is PacketType.FIGHT_READY:
            return [self._handle_fight_ready(data, endpoint, packet, now)]
        if self.fight_start_delay_ms is not None and packet.kind is PacketType.FIGHT_CONFIG:
            return [self._handle_fight_config(data, endpoint, packet)]
        if self.fight_start_delay_ms is not None and packet.kind is PacketType.START_ACK:
            return [self._handle_start_ack(endpoint, packet)]

        if packet.kind is PacketType.COMBAT_HP:
            try:
                combat = CombatHealth.decode(packet.payload)
                if combat.owner != self._player_number(endpoint):
                    raise ProtocolError("Combat snapshot does not belong to sender")
                if self._active_start is not None and combat.session != self._active_start.round_id:
                    raise ProtocolError("Combat snapshot belongs to an old session")
            except ProtocolError as exc:
                return [RelayEvent("rejected", address, packet, str(exc))]
        forwarded = self._forward(data, endpoint)
        return [RelayEvent("forwarded" if forwarded else "waiting", address, packet, packet.kind.name)]

    def tick(self, now: float | None = None) -> list[RelayEvent]:
        now = time.monotonic() if now is None else now
        events: list[RelayEvent] = []
        for endpoint, last_seen in tuple(self._participants.items()):
            if now - last_seen <= self.PEER_TIMEOUT:
                continue
            del self._participants[endpoint]
            self._participant_identities.pop(endpoint, None)
            self._reset_fight()
            self._reset_match()
            events.append(RelayEvent("timeout", endpoint[1]))
        while self._delayed_actions and self._delayed_actions[0][0] <= now:
            _, data, sender, recipient = self._delayed_actions.popleft()
            if sender in self._participants and recipient in self._participants:
                socket_index, address = recipient
                self.sockets[socket_index].sendto(data, address)
        if (
            self._match_config is not None
            and len(self._match_config_acked) < len(self._participants)
            and now - self._last_match_config_send >= 1.0
        ):
            self._send_match_config_to_unacked()
        if (
            self._active_start is not None
            and len(self._start_acked) < len(self._participants)
            and now - self._last_start_send >= 0.25
        ):
            for endpoint in self._participants:
                if endpoint not in self._start_acked:
                    self._send(PacketType.START, endpoint, self._active_start.encode())
            self._last_start_send = now
        return events

    def _handle_profile(
        self,
        data: bytes,
        endpoint: tuple[int, tuple[str, int]],
        packet: Packet,
    ) -> RelayEvent:
        try:
            profile = FighterProfile.decode(packet.payload)
        except ProtocolError as exc:
            return RelayEvent("rejected", endpoint[1], packet, str(exc))
        self._profiles[endpoint] = profile
        forwarded = self._forward(data, endpoint)
        if self._match_config is None and len(self._participants) == len(self._profiles) == 2:
            self._match_config = self._create_match_config()
            match_level = self._match_config.match_level
            self._send_match_config_to_unacked()
            return RelayEvent(
                "match-config-created", endpoint[1], packet,
                f"level={match_level} p1={self._match_config.player_one.weapon} "
                f"p2={self._match_config.player_two.weapon} "
                f"fingerprint={self._match_config.fingerprint:016x}",
            )
        if self._match_config is not None and endpoint not in self._match_config_acked:
            self._send(PacketType.MATCH_CONFIG, endpoint, self._match_config.encode())
            self._last_match_config_send = time.monotonic()
        return RelayEvent(
            "forwarded" if forwarded else "waiting",
            endpoint[1], packet, packet.kind.name,
        )

    def _handle_match_config_ack(
        self,
        endpoint: tuple[int, tuple[str, int]],
        packet: Packet,
    ) -> RelayEvent:
        try:
            fingerprint = decode_match_config_ack(packet.payload)
        except ProtocolError as exc:
            return RelayEvent("rejected", endpoint[1], packet, str(exc))
        if self._match_config is None or fingerprint != self._match_config.fingerprint:
            return RelayEvent("rejected", endpoint[1], packet, "Confirmacao de partida desconhecida.")
        self._match_config_acked.add(endpoint)
        confirmed = len(self._match_config_acked) == len(self._participants) == 2
        if confirmed:
            payload = encode_match_config_ack(fingerprint)
            for participant in self._participants:
                self._send(PacketType.MATCH_CONFIG_ACK, participant, payload)
        return RelayEvent(
            "match-config-confirmed" if confirmed else "match-config-ack",
            endpoint[1], packet,
            f"fingerprint={fingerprint:016x} acknowledgements={len(self._match_config_acked)}/2",
        )

    def _send_match_config_to_unacked(self) -> None:
        if self._match_config is None:
            return
        payload = self._match_config.encode()
        for endpoint in self._participants:
            if endpoint not in self._match_config_acked:
                self._send(PacketType.MATCH_CONFIG, endpoint, payload)
        self._last_match_config_send = time.monotonic()

    def _create_match_config(self, match_level: int | None = None) -> MatchConfig:
        by_player = sorted(self._profiles.items(), key=lambda item: self._player_number(item[0]))
        if match_level is None:
            match_level = max(1, min(52, *(profile.level for _, profile in by_player)))
        player_one, player_two = select_match_loadouts(
            self.equipment_seed,
            self.equipment_mode,
        )
        validate_loadout(player_one)
        validate_loadout(player_two)
        return MatchConfig(match_level, self.equipment_seed, player_one, player_two)

    def _handle_fight_ready(
        self,
        data: bytes,
        endpoint: tuple[int, tuple[str, int]],
        packet: Packet,
        now: float,
    ) -> RelayEvent:
        # Depois de uma rodada confirmada, um novo FIGHT_READY muito proximo
        # ainda pode ser uma retransmissao UDP em voo. A janela impede que ela
        # crie uma segunda rodada acidental; apos isso, inicia um novo ciclo.
        if (
            self._active_start is not None
            and len(self._start_acked) == len(self._participants)
            and now - self._start_sent_at > 5.0
        ):
            self._reset_fight()

        forwarded = self._forward(data, endpoint)
        self._fight_ready.add(endpoint)

        if len(self._fight_configs) < 2:
            return RelayEvent("fight-config-wait", endpoint[1], packet, "Aguardando configuracao das duas arenas.")
        if len(set(self._fight_configs.values())) != 1:
            return RelayEvent("fight-config-mismatch", endpoint[1], packet, self._fight_config_detail())

        if self._active_start is not None:
            if endpoint not in self._start_acked:
                self._send(PacketType.START, endpoint, self._active_start.encode())
                self._last_start_send = now
                return RelayEvent(
                    "start-retry", endpoint[1], packet,
                    f"round={self._active_start.round_id}",
                )
            return RelayEvent("fight-ready-duplicate", endpoint[1], packet)

        participants = set(self._participants)
        if len(participants) == 2 and participants.issubset(self._fight_ready):
            round_id = int(time.time_ns() & 0x7FFFFFFF) or 1
            self._active_start = FightStart(round_id, self.fight_start_delay_ms or 2000)
            payload = self._active_start.encode()
            for participant in self._participants:
                self._send(PacketType.START, participant, payload)
            self._start_sent_at = now
            self._last_start_send = now
            return RelayEvent(
                "started", endpoint[1], packet,
                f"round={round_id} delay={self._active_start.delay_ms}ms",
            )

        return RelayEvent(
            "forwarded" if forwarded else "waiting",
            endpoint[1], packet, packet.kind.name,
        )

    def _handle_fight_config(
        self,
        data: bytes,
        endpoint: tuple[int, tuple[str, int]],
        packet: Packet,
    ) -> RelayEvent:
        try:
            config = FightConfig.decode(packet.payload)
        except ProtocolError as exc:
            return RelayEvent("rejected", endpoint[1], packet, str(exc))
        self._fight_configs[endpoint] = config
        forwarded = self._forward(data, endpoint)
        if len(self._fight_configs) < 2:
            return RelayEvent("fight-config", endpoint[1], packet, f"aguardando peer: {config.identity}")
        if len(set(self._fight_configs.values())) != 1:
            self._fight_ready.clear()
            return RelayEvent("fight-config-mismatch", endpoint[1], packet, self._fight_config_detail())
        return RelayEvent(
            "fight-config-matched", endpoint[1], packet,
            f"fingerprint={config.fingerprint:016x} identity={config.identity}",
        )

    def _fight_config_detail(self) -> str:
        values = []
        for endpoint, config in self._fight_configs.items():
            player = self._player_number(endpoint)
            values.append(
                f"P{player}=mode:{config.mode},fingerprint:{config.fingerprint:016x},identity:{config.identity}"
            )
        return " | ".join(values)

    def _player_number(self, endpoint: tuple[int, tuple[str, int]]) -> int:
        # No modo de duas portas, cada porta pertence permanentemente a uma VM.
        # Assim P1/P2 nao invertem se os Androids reconectarem em outra ordem.
        if len(self.sockets) == 2:
            return endpoint[0] + 1
        return tuple(self._participants).index(endpoint) + 1

    def _migrate_endpoint(
        self,
        previous: tuple[int, tuple[str, int]],
        replacement: tuple[int, tuple[str, int]],
        now: float,
    ) -> None:
        """Move all per-player state to a new NAT endpoint without changing role."""

        if previous == replacement or previous not in self._participants:
            return
        self._participants = {
            (replacement if endpoint == previous else endpoint): (now if endpoint == previous else seen)
            for endpoint, seen in self._participants.items()
        }
        identity = self._participant_identities.pop(previous, b"")
        self._participant_identities[replacement] = identity

        def migrated_set(values: set[tuple[int, tuple[str, int]]]) -> set[tuple[int, tuple[str, int]]]:
            return {replacement if endpoint == previous else endpoint for endpoint in values}

        def migrated_dict(values: dict) -> dict:
            return {
                (replacement if endpoint == previous else endpoint): value
                for endpoint, value in values.items()
            }

        self._fight_ready = migrated_set(self._fight_ready)
        self._start_acked = migrated_set(self._start_acked)
        self._match_config_acked = migrated_set(self._match_config_acked)
        self._fight_configs = migrated_dict(self._fight_configs)
        self._profiles = migrated_dict(self._profiles)
        self._delayed_actions = deque(
            (
                due,
                data,
                replacement if sender == previous else sender,
                replacement if recipient == previous else recipient,
            )
            for due, data, sender, recipient in self._delayed_actions
        )

    def _handle_start_ack(
        self,
        endpoint: tuple[int, tuple[str, int]],
        packet: Packet,
    ) -> RelayEvent:
        try:
            round_id = decode_round_id(packet.payload)
        except ProtocolError as exc:
            return RelayEvent("rejected", endpoint[1], packet, str(exc))
        if self._active_start is None or round_id != self._active_start.round_id:
            return RelayEvent("rejected", endpoint[1], packet, "START_ACK de rodada desconhecida.")
        self._start_acked.add(endpoint)
        confirmed = len(self._start_acked) == len(self._participants) == 2
        return RelayEvent(
            "start-confirmed" if confirmed else "start-ack",
            endpoint[1], packet,
            f"round={round_id} acknowledgements={len(self._start_acked)}/2",
        )

    def _reset_fight(self) -> None:
        self._delayed_actions.clear()
        self._fight_ready.clear()
        self._fight_configs.clear()
        self._start_acked.clear()
        self._active_start = None
        self._start_sent_at = 0.0
        self._last_start_send = 0.0

    def _reset_match(self) -> None:
        self._arena_request = 0
        self._profiles.clear()
        self._match_config = None
        self._match_config_acked.clear()
        self._last_match_config_send = 0.0

    def _forward(self, data: bytes, sender: tuple[int, tuple[str, int]]) -> bool:
        forwarded = False
        delayed = self.action_delay_ms and decode_packet(data, self.token).kind is PacketType.ACTION
        for socket_index, address in self._participants:
            if (socket_index, address) != sender:
                if delayed:
                    if len(self._delayed_actions) >= 4096:
                        continue # bounded diagnostic queue; sender will retry
                    self._delayed_actions.append((time.monotonic() + self.action_delay_ms / 1000,
                                                  data, sender, (socket_index, address)))
                else:
                    self.sockets[socket_index].sendto(data, address)
                forwarded = True
        return forwarded

    def _send(
        self,
        kind: PacketType,
        endpoint: tuple[int, tuple[str, int]],
        payload: bytes = b"",
    ) -> None:
        packet = encode_packet(kind, self._sequence, self.token, payload)
        socket_index, address = endpoint
        self.sockets[socket_index].sendto(packet, address)
        self._sequence = (self._sequence + 1) & 0xFFFFFFFF
