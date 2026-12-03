from __future__ import annotations

import argparse
import json
import queue
import secrets
import socket
import threading
import time
import webbrowser
from collections import deque
from dataclasses import dataclass
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any, Callable
from urllib.parse import urlparse

from .equipment import (
    EQUIPMENT_MODE_EXPANDED,
    EQUIPMENT_MODE_RANDOM,
    EQUIPMENT_MODE_STANDARD,
    EQUIPMENT_MODES,
    loadout_summary,
    select_match_loadouts,
)
from .protocol import PacketType
from .relay import LanRoomRelay, RelayEvent


DEFAULT_TOKEN = "SF2L"
DEFAULT_PORT = 24190
DEFAULT_START_DELAY_MS = 2000
DEFAULT_WEB_HOST = "127.0.0.1"
DEFAULT_WEB_PORT = 8765
DEFAULT_EQUIPMENT_MODE = EQUIPMENT_MODE_EXPANDED
WEB_ROOT = Path(__file__).with_name("web")
FONT_PATH = Path(__file__).resolve().parents[2] / "assets" / "fonts" / "sakkal-majalla-bold.ttf"
FAVICON_PATH = Path(__file__).resolve().parents[2] / "assets" / "icons" / "favicons" / "lan-relay.svg"


@dataclass(slots=True)
class WebPlayer:
    role: int
    device: str
    ip: str
    port: int
    connected_at: float
    last_seen: float


def discover_ipv4_addresses() -> tuple[str, ...]:
    """Return useful local IPv4 addresses without depending on Tkinter."""

    addresses: set[str] = set()
    probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        probe.connect(("8.8.8.8", 80))
        candidate = str(probe.getsockname()[0])
        if candidate and not candidate.startswith("127."):
            addresses.add(candidate)
    except OSError:
        pass
    finally:
        probe.close()
    try:
        for item in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            candidate = str(item[4][0])
            if candidate and not candidate.startswith(("127.", "169.254.")):
                addresses.add(candidate)
    except OSError:
        pass
    return tuple(sorted(addresses)) or ("IP não encontrado",)


def event_player_number(event: RelayEvent) -> int | None:
    marker = "player="
    if marker not in event.detail:
        return None
    try:
        value = int(event.detail.split(marker, 1)[1].split()[0])
    except ValueError:
        return None
    return value if value in (1, 2) else None


def event_device_name(event: RelayEvent) -> str:
    if event.packet is None or event.packet.kind is not PacketType.HELLO:
        return ""
    return event.packet.payload.decode("utf-8", "replace").strip() or "Android"


class RelayWebService:
    """Thread-safe state and lifecycle shared by the UDP relay and web API."""

    IMPORTANT_EVENTS = {
        "joined",
        "left",
        "timeout",
        "room-full",
        "rejected",
        "match-config-created",
        "match-config-confirmed",
        "fight-config-matched",
        "fight-config-mismatch",
        "started",
        "start-confirmed",
    }

    EVENT_LABELS = {
        "joined": "conectado",
        "left": "saiu da sala",
        "timeout": "conexão expirada",
        "room-full": "sala cheia",
        "rejected": "pacote recusado",
        "match-config-created": "partida configurada",
        "match-config-confirmed": "configuração confirmada",
        "fight-config-matched": "arenas compatíveis",
        "fight-config-mismatch": "arenas incompatíveis",
        "started": "luta iniciada",
        "start-confirmed": "início confirmado",
    }

    def __init__(
        self,
        *,
        token: str = DEFAULT_TOKEN,
        port: int = DEFAULT_PORT,
        relay_factory: Callable[..., LanRoomRelay] = LanRoomRelay,
    ) -> None:
        self._lock = threading.RLock()
        self._stop_requested = threading.Event()
        self._thread: threading.Thread | None = None
        self._relay: LanRoomRelay | None = None
        self._relay_factory = relay_factory
        self._phase = "stopped"
        self._session_state = "waiting"
        self._error = ""
        self._token = self.normalize_token(token)
        self._port = self.validate_port(port)
        self._addresses = discover_ipv4_addresses()
        self._players: dict[int, WebPlayer] = {}
        self._address_to_role: dict[tuple[str, int], int] = {}
        self._logs: deque[dict[str, str]] = deque(maxlen=250)
        self._equipment_mode = DEFAULT_EQUIPMENT_MODE
        self._equipment_seed = secrets.randbits(64) or 1
        self._relay_commands: queue.SimpleQueue[tuple[str, int]] = queue.SimpleQueue()
        self._append_log_locked(
            "Relay pronto com equipamentos expandidos dos Atos I–III."
        )

    @staticmethod
    def normalize_token(value: str) -> str:
        token = "".join(character for character in value.upper()
                        if character.isascii() and character.isalnum())
        if len(token) != 4:
            raise ValueError("O código da sala deve ter quatro letras ou números.")
        return token

    @staticmethod
    def validate_port(value: int | str) -> int:
        try:
            port = int(value)
        except (TypeError, ValueError) as exc:
            raise ValueError("A porta UDP deve ser numérica.") from exc
        if not 1 <= port <= 65535:
            raise ValueError("A porta UDP deve ficar entre 1 e 65535.")
        return port

    def start(self, token: str, port: int | str) -> None:
        normalized = self.normalize_token(token)
        validated_port = self.validate_port(port)
        with self._lock:
            if self._thread is not None and self._thread.is_alive():
                raise RuntimeError("O relay já está em execução.")
            self._token = normalized
            self._port = validated_port
            self._players.clear()
            self._address_to_role.clear()
            self._session_state = "waiting"
            self._error = ""
            self._phase = "starting"
            self._stop_requested.clear()
            self._thread = threading.Thread(
                target=self._run,
                name="sf2-lan-web-relay",
                daemon=True,
            )
            self._thread.start()

    def stop(self) -> None:
        with self._lock:
            if self._thread is None or not self._thread.is_alive():
                return
            self._phase = "stopping"
            self._stop_requested.set()

    def close(self, timeout: float = 3.0) -> None:
        self.stop()
        thread = self._thread
        if thread is not None:
            thread.join(timeout)

    def clear_logs(self) -> None:
        with self._lock:
            self._logs.clear()

    def set_equipment_mode(self, mode: str) -> None:
        if mode not in EQUIPMENT_MODES:
            raise ValueError("Modo de equipamento desconhecido.")
        with self._lock:
            self._ensure_equipment_editable_locked()
            self._equipment_mode = mode
            self._equipment_seed = secrets.randbits(64) or 1
            self._session_state = "waiting"
            self._queue_equipment_update_locked()
            labels = {
                EQUIPMENT_MODE_STANDARD: "PADRÃO",
                EQUIPMENT_MODE_RANDOM: "ALEATÓRIO VALIDADO",
                EQUIPMENT_MODE_EXPANDED: "EXPANDIDO EXPERIMENTAL",
            }
            label = labels[mode]
            self._append_log_locked(f"Modo de equipamento alterado para {label}.")

    def reroll_equipment(self) -> None:
        with self._lock:
            self._ensure_equipment_editable_locked()
            if self._equipment_mode == EQUIPMENT_MODE_STANDARD:
                raise RuntimeError("Ative um modo aleatório antes de sortear.")
            self._equipment_seed = secrets.randbits(64) or 1
            self._session_state = "waiting"
            self._queue_equipment_update_locked()
            self._append_log_locked("Novos equipamentos sorteados para P1 e P2.")

    def _ensure_equipment_editable_locked(self) -> None:
        if self._session_state == "fighting" or self._phase in {"starting", "stopping"}:
            raise RuntimeError("Os equipamentos estão bloqueados durante a luta.")

    def _queue_equipment_update_locked(self) -> None:
        if self._phase == "running":
            self._relay_commands.put((self._equipment_mode, self._equipment_seed))

    def snapshot(self) -> dict[str, Any]:
        with self._lock:
            now = time.monotonic()
            phase = self._phase
            selected_loadouts = select_match_loadouts(
                self._equipment_seed,
                self._equipment_mode,
            )
            players = []
            for role in (1, 2):
                player = self._players.get(role)
                if player is None:
                    players.append({
                        "role": role,
                        "connected": False,
                        "device": "—",
                        "address": "—",
                        "activity": "—",
                        "loadout": loadout_summary(selected_loadouts[role - 1]),
                    })
                    continue
                connected = max(0, int(now - player.connected_at))
                idle = max(0, int(now - player.last_seen))
                players.append({
                    "role": role,
                    "connected": True,
                    "device": player.device,
                    "address": f"{player.ip}:{player.port}",
                    "activity": f"conectado há {connected}s • sinal há {idle}s",
                    "loadout": loadout_summary(selected_loadouts[role - 1]),
                })

            badge, badge_class, summary = self._presentation_locked()
            active = phase in {"starting", "running", "stopping"}
            return {
                "phase": phase,
                "running": active,
                "locked": active,
                "badge": badge,
                "badgeClass": badge_class,
                "summary": summary,
                "error": self._error,
                "addresses": list(self._addresses),
                "roomCode": self._token,
                "port": self._port,
                "playerCount": len(self._players),
                "players": players,
                "logs": list(self._logs),
                "equipmentMode": self._equipment_mode,
                "equipmentRandom": self._equipment_mode != EQUIPMENT_MODE_STANDARD,
                "equipmentExpanded": self._equipment_mode == EQUIPMENT_MODE_EXPANDED,
                "equipmentLocked": self._session_state == "fighting" or phase in {"starting", "stopping"},
                "equipmentSeed": str(self._equipment_seed),
            }

    def _presentation_locked(self) -> tuple[str, str, str]:
        if self._phase == "error":
            return "ERRO NO RELAY", "is-error", self._error or "Confira a porta UDP."
        if self._phase == "starting":
            return "INICIANDO…", "is-offline", "Abrindo a porta UDP…"
        if self._phase == "stopping":
            return "ENCERRANDO…", "is-offline", "Encerrando a sala com segurança…"
        if self._phase != "running":
            return "RELAY PARADO", "is-offline", "Configure a sala e inicie o relay."
        if self._session_state == "fighting":
            return "LUTA ATIVA", "is-online", "Tráfego da luta sendo retransmitido entre P1 e P2."
        if len(self._players) == 2:
            return "SALA PRONTA", "is-online", "Os dois aparelhos estão conectados e prontos."
        if len(self._players) == 1:
            return "RELAY ATIVO", "is-online", "P1 é o host. Aguardando o segundo jogador."
        return "RELAY ATIVO", "is-online", f"Aguardando P1 e P2 na porta UDP {self._port}."

    def _run(self) -> None:
        failed = False
        relay: LanRoomRelay | None = None
        try:
            relay = self._relay_factory(
                self._token,
                port=self._port,
                name="SF2 LAN Relay",
                fight_start_delay_ms=DEFAULT_START_DELAY_MS,
                equipment_mode=self._equipment_mode,
                equipment_seed=self._equipment_seed,
            )
            with self._lock:
                self._relay = relay
                self._phase = "running"
                self._append_log_locked(
                    f"Relay iniciado em UDP {self._port} — aguardando P1 e P2."
                )
            while not self._stop_requested.is_set():
                while True:
                    try:
                        mode, seed = self._relay_commands.get_nowait()
                    except queue.Empty:
                        break
                    relay.set_equipment_rule(mode, seed)
                for event in relay.poll(0.10):
                    self._handle_event(event)
                for event in relay.tick():
                    self._handle_event(event)
        except Exception as exc:
            failed = True
            with self._lock:
                self._error = str(exc)
                self._phase = "error"
                self._append_log_locked(f"ERRO: {exc}")
        finally:
            if relay is not None:
                relay.close()
            with self._lock:
                self._relay = None
                self._players.clear()
                self._address_to_role.clear()
                self._session_state = "waiting"
                if not failed:
                    self._phase = "stopped"
                    self._append_log_locked("Relay encerrado.")

    def _handle_event(self, event: RelayEvent) -> None:
        with self._lock:
            now = time.monotonic()
            role = event_player_number(event) or self._address_to_role.get(event.address)
            if event.name in ("joined", "hello") and role is not None:
                previous_role = self._address_to_role.get(event.address)
                if previous_role is not None and previous_role != role:
                    self._players.pop(previous_role, None)
                previous_player = self._players.get(role)
                if previous_player is not None:
                    self._address_to_role.pop(
                        (previous_player.ip, previous_player.port), None,
                    )
                current = self._players.get(role)
                if current is None or (current.ip, current.port) != event.address:
                    current = WebPlayer(
                        role,
                        event_device_name(event) or "Android",
                        event.address[0],
                        event.address[1],
                        now,
                        now,
                    )
                    self._players[role] = current
                else:
                    current.device = event_device_name(event) or current.device
                    current.last_seen = now
                self._address_to_role[event.address] = role
            elif role is not None and role in self._players:
                self._players[role].last_seen = now

            if event.name in ("left", "timeout") and role is not None:
                self._players.pop(role, None)
                self._address_to_role.pop(event.address, None)
                self._session_state = "waiting"
            elif event.name in ("match-config-confirmed", "start-confirmed"):
                self._session_state = "ready"
            elif event.name == "started":
                self._session_state = "fighting"

            if event.name in self.IMPORTANT_EVENTS:
                who = f"P{role}" if role is not None else event.address[0]
                label = self.EVENT_LABELS.get(event.name, event.name)
                suffix = f" — {event.detail}" if event.detail else ""
                self._append_log_locked(f"{who}: {label}{suffix}")

    def _append_log_locked(self, message: str) -> None:
        self._logs.append({"time": time.strftime("%H:%M:%S"), "message": message})


class RelayWebServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, address: tuple[str, int], service: RelayWebService) -> None:
        self.service = service
        super().__init__(address, RelayWebHandler)


class RelayWebHandler(BaseHTTPRequestHandler):
    server: RelayWebServer

    STATIC_FILES = {
        "/": (WEB_ROOT / "index.html", "text/html; charset=utf-8"),
        "/index.html": (WEB_ROOT / "index.html", "text/html; charset=utf-8"),
        "/styles.css": (WEB_ROOT / "styles.css", "text/css; charset=utf-8"),
        "/app.js": (WEB_ROOT / "app.js", "text/javascript; charset=utf-8"),
        "/favicon.svg": (FAVICON_PATH, "image/svg+xml"),
        "/assets/fonts/sakkal-majalla-bold.ttf": (FONT_PATH, "font/ttf"),
    }

    def do_GET(self) -> None:  # noqa: N802 - BaseHTTPRequestHandler API
        path = urlparse(self.path).path
        if path == "/api/state":
            self._send_json(HTTPStatus.OK, self.server.service.snapshot())
            return
        static = self.STATIC_FILES.get(path)
        if static is None or not static[0].is_file():
            self.send_error(HTTPStatus.NOT_FOUND)
            return
        content = static[0].read_bytes()
        self.send_response(HTTPStatus.OK)
        self.send_header("Content-Type", static[1])
        self.send_header("Content-Length", str(len(content)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(content)

    def do_POST(self) -> None:  # noqa: N802 - BaseHTTPRequestHandler API
        path = urlparse(self.path).path
        try:
            body = self._read_json()
            if path == "/api/start":
                self.server.service.start(body.get("token", ""), body.get("port", ""))
                status = HTTPStatus.ACCEPTED
            elif path == "/api/stop":
                self.server.service.stop()
                status = HTTPStatus.ACCEPTED
            elif path == "/api/logs/clear":
                self.server.service.clear_logs()
                status = HTTPStatus.OK
            elif path == "/api/equipment/mode":
                self.server.service.set_equipment_mode(str(body.get("mode", "")))
                status = HTTPStatus.OK
            elif path == "/api/equipment/reroll":
                self.server.service.reroll_equipment()
                status = HTTPStatus.OK
            else:
                self._send_json(HTTPStatus.NOT_FOUND, {"error": "Rota inexistente."})
                return
            self._send_json(status, self.server.service.snapshot())
        except (ValueError, RuntimeError) as exc:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": str(exc)})
        except json.JSONDecodeError:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": "JSON inválido."})

    def _read_json(self) -> dict[str, Any]:
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError as exc:
            raise ValueError("Content-Length inválido.") from exc
        if length < 0 or length > 65_536:
            raise ValueError("Corpo da requisição inválido.")
        if length == 0:
            return {}
        parsed = json.loads(self.rfile.read(length).decode("utf-8"))
        if not isinstance(parsed, dict):
            raise ValueError("O corpo JSON deve ser um objeto.")
        return parsed

    def _send_json(self, status: HTTPStatus, payload: dict[str, Any]) -> None:
        content = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(content)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(content)

    def log_message(self, _format: str, *_args: object) -> None:
        return


def main() -> int:
    parser = argparse.ArgumentParser(description="Shadow Fight 2 LAN — Relay Web")
    parser.add_argument("--token", default=DEFAULT_TOKEN)
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    parser.add_argument("--web-host", default=DEFAULT_WEB_HOST)
    parser.add_argument("--web-port", type=int, default=DEFAULT_WEB_PORT)
    parser.add_argument("--no-autostart", action="store_true")
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()

    service = RelayWebService(token=args.token, port=args.port)
    server = RelayWebServer((args.web_host, args.web_port), service)
    if not args.no_autostart:
        service.start(args.token, args.port)
    url = f"http://{args.web_host}:{server.server_address[1]}/"
    if not args.no_browser:
        threading.Timer(0.25, lambda: webbrowser.open(url)).start()
    print(f"Relay web disponível em {url}")
    try:
        server.serve_forever(poll_interval=0.25)
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        service.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
