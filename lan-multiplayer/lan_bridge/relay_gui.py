from __future__ import annotations

import argparse
import atexit
import ctypes
import os
import queue
import socket
import threading
import time
import tkinter as tk
from dataclasses import dataclass
from pathlib import Path
from tkinter import messagebox, ttk
from tkinter import font as tkfont

from .protocol import PacketType
from .relay import LanRoomRelay, RelayEvent


APP_TITLE = "Shadow Fight 2 LAN — Relay"
DEFAULT_TOKEN = "sf2-lan"
DEFAULT_PORT = 24190
DEFAULT_START_DELAY_MS = 2000
CUSTOM_FONT_FAMILY = "Sakkal Majalla"
CUSTOM_FONT_PATH = Path(__file__).resolve().parents[2] / "assets" / "fonts" / "sakkal-majalla-bold.ttf"
FR_PRIVATE = 0x10

PARCHMENT = "#bb9564"
PARCHMENT_LIGHT = "#e8cf9d"
PARCHMENT_DARK = "#6c4a35"
BORDER = "#34281c"
INK = "#2f251b"
TITLE = "#673e24"
GOLD = "#f8f880"
GREEN = "#477346"
RED = "#8a4d2e"


def load_private_font(path: Path = CUSTOM_FONT_PATH) -> bool:
    """Load the repository font only for this process on Windows."""

    if os.name != "nt" or not path.is_file():
        return False
    added = bool(ctypes.windll.gdi32.AddFontResourceExW(str(path), FR_PRIVATE, 0))
    if added:
        atexit.register(ctypes.windll.gdi32.RemoveFontResourceExW, str(path), FR_PRIVATE, 0)
    return added


@dataclass(slots=True)
class PlayerView:
    role: int
    name: str = ""
    ip: str = ""
    port: int = 0
    connected_at: float = 0.0
    last_seen: float = 0.0


def discover_ipv4_addresses() -> tuple[str, ...]:
    """Return useful private/LAN IPv4 addresses without sending network data."""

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


def player_number(event: RelayEvent) -> int | None:
    marker = "player="
    if marker not in event.detail:
        return None
    value = event.detail.split(marker, 1)[1].split()[0]
    try:
        parsed = int(value)
    except ValueError:
        return None
    return parsed if parsed in (1, 2) else None


def device_name(event: RelayEvent) -> str:
    if event.packet is None or event.packet.kind is not PacketType.HELLO:
        return ""
    return event.packet.payload.decode("utf-8", "replace").strip() or "Android"


class RelayWorker(threading.Thread):
    def __init__(
        self,
        events: queue.Queue[tuple[str, object]],
        *,
        token: str,
        port: int,
        name: str,
    ) -> None:
        super().__init__(name="sf2-lan-relay", daemon=True)
        self.events = events
        self.token = token
        self.port = port
        self.name = name
        self.stop_requested = threading.Event()
        self.relay: LanRoomRelay | None = None

    def run(self) -> None:
        try:
            self.relay = LanRoomRelay(
                self.token,
                port=self.port,
                name=self.name,
                fight_start_delay_ms=DEFAULT_START_DELAY_MS,
            )
            self.events.put(("started", self.relay.local_addresses))
            while not self.stop_requested.is_set():
                for event in self.relay.poll(0.10):
                    self.events.put(("event", event))
                for event in self.relay.tick():
                    self.events.put(("event", event))
        except Exception as exc:  # Surface bind/network errors in the GUI.
            self.events.put(("error", str(exc)))
        finally:
            if self.relay is not None:
                self.relay.close()
            self.events.put(("stopped", None))

    def stop(self) -> None:
        self.stop_requested.set()


class RelayApp(tk.Tk):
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

    def __init__(self, *, token: str, port: int, autostart: bool = True) -> None:
        custom_font_loaded = load_private_font()
        super().__init__()
        available_fonts = {family.casefold(): family for family in tkfont.families(self)}
        self.ui_font = (
            available_fonts[CUSTOM_FONT_FAMILY.casefold()]
            if custom_font_loaded and CUSTOM_FONT_FAMILY.casefold() in available_fonts
            else "Segoe UI"
        )
        self.title(APP_TITLE)
        self.geometry("820x610")
        self.minsize(720, 560)
        self.configure(background=BORDER)
        self.protocol("WM_DELETE_WINDOW", self._close)

        self.events: queue.Queue[tuple[str, object]] = queue.Queue()
        self.worker: RelayWorker | None = None
        self.players: dict[int, PlayerView] = {}
        self.address_to_role: dict[tuple[str, int], int] = {}

        self.token_var = tk.StringVar(value=token)
        self.port_var = tk.StringVar(value=str(port))
        self.ip_var = tk.StringVar(value=" • ".join(discover_ipv4_addresses()))
        self.status_var = tk.StringVar(value="Relay parado")
        self.player_vars = {
            role: {
                "status": tk.StringVar(value="Aguardando jogador"),
                "name": tk.StringVar(value="—"),
                "ip": tk.StringVar(value="—"),
                "activity": tk.StringVar(value="—"),
            }
            for role in (1, 2)
        }

        self._create_styles()
        self._create_widgets()
        self.after(100, self._drain_events)
        self.after(1000, self._refresh_times)
        if autostart:
            self.after(150, self.start_relay)

    def _create_styles(self) -> None:
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure("TFrame", background=PARCHMENT_LIGHT)
        style.configure("Card.TFrame", background=PARCHMENT)
        style.configure("TLabel", background=PARCHMENT_LIGHT, foreground=INK, font=(self.ui_font, 12, "bold"))
        style.configure("Title.TLabel", background=PARCHMENT_LIGHT, foreground=TITLE, font=(self.ui_font, 24, "bold"))
        style.configure("Subtitle.TLabel", background=PARCHMENT_LIGHT, foreground=PARCHMENT_DARK, font=(self.ui_font, 12, "bold"))
        style.configure("CardTitle.TLabel", background=PARCHMENT, foreground=TITLE, font=(self.ui_font, 17, "bold"))
        style.configure("Card.TLabel", background=PARCHMENT, foreground=INK, font=(self.ui_font, 12, "bold"))
        style.configure("CardStatus.TLabel", background=PARCHMENT, foreground=GREEN, font=(self.ui_font, 12, "bold"))
        style.configure("Accent.TButton", background=PARCHMENT_DARK, foreground=GOLD, font=(self.ui_font, 12, "bold"), padding=8)
        style.map("Accent.TButton", background=[("active", TITLE), ("disabled", "#8c7c68")])
        style.configure("Stop.TButton", background=RED, foreground="#ffffd9", font=(self.ui_font, 12, "bold"), padding=8)
        style.map("Stop.TButton", background=[("active", "#bc804a"), ("disabled", "#8c7c68")])
        style.configure("TEntry", fieldbackground="#ffffd9", foreground=INK, font=(self.ui_font, 12, "bold"), padding=6)

    def _create_widgets(self) -> None:
        outer = tk.Frame(self, background=BORDER, padx=2, pady=2)
        outer.pack(fill="both", expand=True, padx=12, pady=12)
        content = ttk.Frame(outer, padding=18)
        content.pack(fill="both", expand=True)

        ttk.Label(content, text="Shadow Fight 2 LAN", style="Title.TLabel").pack(anchor="w")
        ttk.Label(
            content,
            text="Relay local para conectar dois jogadores na mesma rede Wi-Fi",
            style="Subtitle.TLabel",
        ).pack(anchor="w", pady=(0, 14))

        settings = ttk.Frame(content)
        settings.pack(fill="x")
        ttk.Label(settings, text="IP deste computador").grid(row=0, column=0, sticky="w")
        ip_entry = ttk.Entry(settings, textvariable=self.ip_var, state="readonly", width=32)
        ip_entry.grid(row=1, column=0, sticky="ew", padx=(0, 8))
        ttk.Button(settings, text="COPIAR IP", command=self._copy_ip).grid(row=1, column=1, padx=(0, 18))
        ttk.Label(settings, text="Código da sala").grid(row=0, column=2, sticky="w")
        self.token_entry = ttk.Entry(settings, textvariable=self.token_var, width=20)
        self.token_entry.grid(row=1, column=2, sticky="ew", padx=(0, 8))
        ttk.Label(settings, text="Porta UDP").grid(row=0, column=3, sticky="w")
        self.port_entry = ttk.Entry(settings, textvariable=self.port_var, width=9)
        self.port_entry.grid(row=1, column=3, sticky="ew")
        settings.columnconfigure(0, weight=2)
        settings.columnconfigure(2, weight=1)

        actions = ttk.Frame(content)
        actions.pack(fill="x", pady=12)
        self.start_button = ttk.Button(actions, text="INICIAR RELAY", style="Accent.TButton", command=self.start_relay)
        self.start_button.pack(side="left")
        self.stop_button = ttk.Button(actions, text="PARAR RELAY", style="Stop.TButton", command=self.stop_relay, state="disabled")
        self.stop_button.pack(side="left", padx=8)
        self.status_label = tk.Label(
            actions,
            textvariable=self.status_var,
            background=PARCHMENT_LIGHT,
            foreground=RED,
            font=(self.ui_font, 13, "bold"),
        )
        self.status_label.pack(side="right")

        cards = ttk.Frame(content)
        cards.pack(fill="x", pady=(0, 12))
        for column, role in enumerate((1, 2)):
            card = ttk.Frame(cards, style="Card.TFrame", padding=13)
            card.grid(row=0, column=column, sticky="nsew", padx=(0, 6) if role == 1 else (6, 0))
            ttk.Label(card, text=f"JOGADOR {role} (P{role})", style="CardTitle.TLabel").grid(row=0, column=0, columnspan=2, sticky="w")
            ttk.Label(card, textvariable=self.player_vars[role]["status"], style="CardStatus.TLabel").grid(row=1, column=0, columnspan=2, sticky="w", pady=(3, 9))
            self._card_row(card, 2, "Aparelho", self.player_vars[role]["name"])
            self._card_row(card, 3, "Endereço", self.player_vars[role]["ip"])
            self._card_row(card, 4, "Atividade", self.player_vars[role]["activity"])
            card.columnconfigure(1, weight=1)
            cards.columnconfigure(column, weight=1)

        ttk.Label(content, text="Atividade da sala").pack(anchor="w")
        log_frame = ttk.Frame(content)
        log_frame.pack(fill="both", expand=True, pady=(5, 0))
        self.log = tk.Text(
            log_frame,
            height=9,
            wrap="word",
            state="disabled",
            background="#ffffd9",
            foreground=INK,
            relief="flat",
            font=(self.ui_font, 11, "bold"),
            padx=8,
            pady=8,
        )
        scrollbar = ttk.Scrollbar(log_frame, orient="vertical", command=self.log.yview)
        self.log.configure(yscrollcommand=scrollbar.set)
        self.log.pack(side="left", fill="both", expand=True)
        scrollbar.pack(side="right", fill="y")
        ttk.Label(
            content,
            text="Use este IP, código e porta nos dois celulares. Autorize o Python no Firewall do Windows em redes privadas.",
            style="Subtitle.TLabel",
        ).pack(anchor="w", pady=(10, 0))

    @staticmethod
    def _card_row(card: ttk.Frame, row: int, title: str, value: tk.StringVar) -> None:
        ttk.Label(card, text=f"{title}:", style="Card.TLabel").grid(row=row, column=0, sticky="nw", padx=(0, 8), pady=2)
        ttk.Label(card, textvariable=value, style="Card.TLabel").grid(row=row, column=1, sticky="nw", pady=2)

    def start_relay(self) -> None:
        if self.worker is not None and self.worker.is_alive():
            return
        token = self.token_var.get().strip()
        if not token:
            messagebox.showerror(APP_TITLE, "Informe um código para a sala.")
            return
        try:
            port = int(self.port_var.get())
            if not 1 <= port <= 65535:
                raise ValueError
        except ValueError:
            messagebox.showerror(APP_TITLE, "A porta UDP deve ficar entre 1 e 65535.")
            return

        self.players.clear()
        self.address_to_role.clear()
        self._refresh_player_cards()
        self.worker = RelayWorker(self.events, token=token, port=port, name="SF2 LAN Relay")
        self.worker.start()
        self.status_var.set("Iniciando…")
        self.start_button.configure(state="disabled")
        self.stop_button.configure(state="normal")
        self.token_entry.configure(state="disabled")
        self.port_entry.configure(state="disabled")

    def stop_relay(self) -> None:
        if self.worker is not None:
            self.worker.stop()
        self.status_var.set("Encerrando…")
        self.stop_button.configure(state="disabled")

    def _drain_events(self) -> None:
        try:
            while True:
                kind, payload = self.events.get_nowait()
                if kind == "started":
                    self.status_var.set("RELAY ATIVO")
                    self.status_label.configure(foreground=GREEN)
                    self._append_log(f"Relay iniciado em UDP {self.port_var.get()} — aguardando P1 e P2.")
                elif kind == "event" and isinstance(payload, RelayEvent):
                    self._handle_relay_event(payload)
                elif kind == "error":
                    self._append_log(f"ERRO: {payload}")
                    messagebox.showerror(APP_TITLE, f"Não foi possível iniciar o relay:\n\n{payload}")
                elif kind == "stopped":
                    self._relay_stopped()
        except queue.Empty:
            pass
        self.after(100, self._drain_events)

    def _handle_relay_event(self, event: RelayEvent) -> None:
        now = time.monotonic()
        role = player_number(event) or self.address_to_role.get(event.address)
        if event.name in ("joined", "hello") and role is not None:
            previous_role = self.address_to_role.get(event.address)
            if previous_role is not None and previous_role != role:
                self.players.pop(previous_role, None)
            previous_player = self.players.get(role)
            if previous_player is not None:
                self.address_to_role.pop((previous_player.ip, previous_player.port), None)
            current = self.players.get(role)
            if current is None or current.ip != event.address[0] or current.port != event.address[1]:
                current = PlayerView(role, connected_at=now)
                self.players[role] = current
            current.name = device_name(event) or current.name or "Android"
            current.ip, current.port = event.address
            current.last_seen = now
            self.address_to_role[event.address] = role
        elif role is not None and role in self.players:
            self.players[role].last_seen = now

        if event.name in ("left", "timeout") and role is not None:
            self.players.pop(role, None)
            self.address_to_role.pop(event.address, None)

        if event.name in self.IMPORTANT_EVENTS:
            label = {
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
            }.get(event.name, event.name)
            who = f"P{role}" if role is not None else event.address[0]
            suffix = f" — {event.detail}" if event.detail else ""
            self._append_log(f"{who}: {label}{suffix}")
        self._refresh_player_cards()

    def _relay_stopped(self) -> None:
        self.worker = None
        self.players.clear()
        self.address_to_role.clear()
        self.status_var.set("Relay parado")
        self.status_label.configure(foreground=RED)
        self.start_button.configure(state="normal")
        self.stop_button.configure(state="disabled")
        self.token_entry.configure(state="normal")
        self.port_entry.configure(state="normal")
        self._refresh_player_cards()
        self._append_log("Relay encerrado.")

    def _refresh_player_cards(self) -> None:
        for role in (1, 2):
            values = self.player_vars[role]
            player = self.players.get(role)
            if player is None:
                values["status"].set("Aguardando jogador")
                values["name"].set("—")
                values["ip"].set("—")
                values["activity"].set("—")
                continue
            values["status"].set("CONECTADO")
            values["name"].set(player.name)
            values["ip"].set(f"{player.ip}:{player.port}")

    def _refresh_times(self) -> None:
        now = time.monotonic()
        for role, player in self.players.items():
            connected = max(0, int(now - player.connected_at))
            idle = max(0, int(now - player.last_seen))
            self.player_vars[role]["activity"].set(f"conectado há {connected}s • sinal há {idle}s")
        self.after(1000, self._refresh_times)

    def _append_log(self, text: str) -> None:
        timestamp = time.strftime("%H:%M:%S")
        self.log.configure(state="normal")
        self.log.insert("end", f"[{timestamp}] {text}\n")
        self.log.see("end")
        self.log.configure(state="disabled")

    def _copy_ip(self) -> None:
        address = self.ip_var.get().split(" • ", 1)[0]
        self.clipboard_clear()
        self.clipboard_append(address)
        self._append_log(f"IP {address} copiado.")

    def _close(self) -> None:
        if self.worker is not None:
            self.worker.stop()
        self.destroy()


def main() -> int:
    parser = argparse.ArgumentParser(description=APP_TITLE)
    parser.add_argument("--token", default=DEFAULT_TOKEN)
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    parser.add_argument("--no-autostart", action="store_true")
    args = parser.parse_args()
    app = RelayApp(token=args.token, port=args.port, autostart=not args.no_autostart)
    app.mainloop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
