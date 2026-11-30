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
DEFAULT_TOKEN = "SF2L"
DEFAULT_PORT = 24190
DEFAULT_START_DELAY_MS = 2000
CUSTOM_FONT_FAMILY = "Sakkal Majalla"
CUSTOM_FONT_PATH = Path(__file__).resolve().parents[2] / "assets" / "fonts" / "sakkal-majalla-bold.ttf"
ICON_RENDER_DIR = Path(__file__).resolve().parents[2] / "assets" / "icons" / "lan-ui" / "rendered"
FR_PRIVATE = 0x10

PARCHMENT = "#c9a36d"
PARCHMENT_LIGHT = "#d7b77d"
PARCHMENT_PANEL = "#b68c59"
PARCHMENT_DARK = "#6c4a35"
BORDER = "#2c2018"
INNER_BORDER = "#e7c98f"
INK = "#2f251b"
TITLE = "#673e24"
GOLD = "#f8f880"
GREEN = "#477346"
RED = "#8a4d2e"
FIELD = "#f3e4bd"
MUTED = "#715139"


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


class SvgAssetIcon(tk.Label):
    """Display a transparent cache rendered from a canonical Lucide SVG asset."""

    def __init__(self, master: tk.Misc, asset: str, *, background: str) -> None:
        self.asset = asset
        self.icon_image = tk.PhotoImage(file=str(ICON_RENDER_DIR / asset))
        super().__init__(master, image=self.icon_image, background=background, bd=0,
                         highlightthickness=0)

    def set_asset(self, asset: str) -> None:
        if self.asset == asset:
            return
        self.asset = asset
        self.icon_image = tk.PhotoImage(file=str(ICON_RENDER_DIR / asset))
        self.configure(image=self.icon_image)


class AssetImageButton(tk.Label):
    """Borderless image button backed by anti-aliased rendered assets."""

    def __init__(self, master: tk.Misc, *, normal_asset: str, hover_asset: str,
                 command: object, background: str) -> None:
        self.normal_image = tk.PhotoImage(file=str(ICON_RENDER_DIR / normal_asset))
        self.hover_image = tk.PhotoImage(file=str(ICON_RENDER_DIR / hover_asset))
        self.command = command
        super().__init__(master, image=self.normal_image, background=background,
                         bd=0, highlightthickness=0, cursor="hand2")
        self.bind("<Enter>", lambda _event: self.configure(image=self.hover_image))
        self.bind("<Leave>", lambda _event: self.configure(image=self.normal_image))
        self.bind("<Button-1>", lambda _event: self.command())


def rounded_points(left: float, top: float, right: float, bottom: float,
                   radius: float) -> tuple[float, ...]:
    return (
        left + radius, top, right - radius, top, right, top,
        right, top + radius, right, bottom - radius, right, bottom,
        right - radius, bottom, left + radius, bottom, left, bottom,
        left, bottom - radius, left, top + radius, left, top,
    )


class RoundedEntry(tk.Canvas):
    """Bordered entry with the same rounded field shape as the relay lab."""

    def __init__(self, master: tk.Misc, *, variable: tk.StringVar,
                 font: tuple[object, ...], readonly: bool = False,
                 right_padding: int = 12) -> None:
        super().__init__(master, height=44, background=PARCHMENT,
                         highlightthickness=0, bd=0)
        self.right_padding = right_padding
        self.entry = tk.Entry(
            self,
            textvariable=variable,
            background=FIELD,
            readonlybackground=FIELD,
            disabledbackground="#c9b58e",
            foreground=INK,
            disabledforeground="#695b4d",
            insertbackground=INK,
            font=font,
            relief="flat",
            bd=0,
            highlightthickness=0,
        )
        if readonly:
            self.entry.configure(state="readonly")
        self.entry_window = self.create_window(12, 22, anchor="w", window=self.entry)
        self.bind("<Configure>", self._redraw)

    def _redraw(self, _event: tk.Event[tk.Misc] | None = None) -> None:
        width = max(30, self.winfo_width())
        height = max(30, self.winfo_height())
        self.delete("field-shape")
        self.create_polygon(
            rounded_points(0, 0, width, height, 7), smooth=True,
            fill="#76553a", outline="#76553a", tags="field-shape",
        )
        self.create_polygon(
            rounded_points(2, 2, width - 2, height - 2, 6), smooth=True,
            fill=FIELD, outline=FIELD, tags="field-shape",
        )
        self.tag_lower("field-shape")
        self.coords(self.entry_window, 12, height / 2)
        self.itemconfigure(
            self.entry_window,
            width=max(20, width - 12 - self.right_padding),
            height=max(20, height - 8),
        )

    def configure(self, cnf: object | None = None, **kwargs: object) -> object:
        state = kwargs.pop("state", None)
        if state is not None and hasattr(self, "entry"):
            self.entry.configure(state=state)
            self._redraw()
        return super().configure(cnf, **kwargs)

    config = configure


class StatusPill(tk.Canvas):
    """Rounded relay state indicator matching the laboratory capsule."""

    def __init__(self, master: tk.Misc, *, font: tuple[object, ...]) -> None:
        super().__init__(master, width=124, height=40, background=TITLE,
                         highlightthickness=0, bd=0)
        self.pill_font = font
        self.text = "RELAY PARADO"
        self.dot_color = "#817363"
        self.background_image = tk.PhotoImage(
            file=str(ICON_RENDER_DIR / "status-pill-bg.png"),
        )
        self.bind("<Configure>", self._redraw)
        self._redraw()

    def set_status(self, text: str, dot_color: str) -> None:
        self.text = text
        self.dot_color = dot_color
        self._redraw()

    def _redraw(self, _event: tk.Event[tk.Misc] | None = None) -> None:
        self.delete("all")
        width = max(30, self.winfo_width())
        height = max(30, self.winfo_height())
        self.create_image(width / 2, height / 2, image=self.background_image)
        self.create_oval(12, height / 2 - 3.5, 19, height / 2 + 3.5,
                         fill=self.dot_color, outline=self.dot_color)
        self.create_text(25, height / 2, text=self.text, anchor="w",
                         fill="#f5dfa6", font=self.pill_font)


class HexButton(tk.Canvas):
    """Canvas button matching the elongated hexagons from the LAN lab."""

    def __init__(self, master: tk.Misc, *, text: str, command: object,
                 font: tuple[object, ...], red: bool = False,
                 width: int = 190, height: int = 48, state: str = "normal") -> None:
        super().__init__(master, width=width, height=height, highlightthickness=0,
                         bd=0, background=PARCHMENT)
        self.label = text
        self.command = command
        self.button_font = font
        self.red = red
        self.state = state
        self.bind("<Button-1>", self._click)
        self.bind("<Enter>", lambda _event: self._draw(True))
        self.bind("<Leave>", lambda _event: self._draw(False))
        self._draw(False)

    def _draw(self, hover: bool = False) -> None:
        self.delete("all")
        width = max(2, self.winfo_reqwidth())
        height = max(2, self.winfo_reqheight())
        cut = 16
        outer = (cut, 1, width - cut, 1, width - 1, height / 2,
                 width - cut, height - 1, cut, height - 1, 1, height / 2)
        disabled = self.state == "disabled"
        border = "#6f5840" if disabled else ("#3d1912" if self.red else "#402b1e")
        fill = "#b39b76" if disabled else ("#9f5b3a" if self.red else "#f5e8ba")
        if hover and not disabled:
            fill = "#b96e47" if self.red else "#fffbd0"
        self.create_polygon(outer, fill=border, outline=border)
        inset = 3
        inner = (cut + inset, inset, width - cut - inset, inset,
                 width - inset, height / 2, width - cut - inset, height - inset,
                 cut + inset, height - inset, inset, height / 2)
        self.create_polygon(inner, fill=fill, outline=fill)
        text_color = "#78664f" if disabled else ("#fff4c9" if self.red else INK)
        self.create_text(width / 2, height / 2, text=self.label, fill=text_color,
                         font=self.button_font)

    def _click(self, _event: tk.Event[tk.Misc]) -> None:
        if self.state != "disabled" and callable(self.command):
            self.command()

    def configure(self, cnf: object | None = None, **kwargs: object) -> object:
        state = kwargs.pop("state", None)
        if state is not None:
            self.state = str(state)
            self._draw(False)
        return super().configure(cnf, **kwargs)

    config = configure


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
        self.geometry("1180x720")
        self.minsize(980, 650)
        self.configure(background="#11100f")
        self.protocol("WM_DELETE_WINDOW", self._close)

        self.events: queue.Queue[tuple[str, object]] = queue.Queue()
        self.worker: RelayWorker | None = None
        self.players: dict[int, PlayerView] = {}
        self.address_to_role: dict[tuple[str, int], int] = {}

        self.token_var = tk.StringVar(value=token)
        self.port_var = tk.StringVar(value=str(port))
        self.ip_var = tk.StringVar(value=" • ".join(discover_ipv4_addresses()))
        self.status_var = tk.StringVar(value="RELAY PARADO")
        self.player_vars = {
            role: {
                "status": tk.StringVar(value="Aguardando jogador"),
                "name": tk.StringVar(value="—"),
                "ip": tk.StringVar(value="—"),
                "activity": tk.StringVar(value="—"),
            }
            for role in (1, 2)
        }
        self.token_var.trace_add("write", self._normalize_room_code)

        self._create_styles()
        self._create_widgets()
        self.after(100, self._drain_events)
        self.after(1000, self._refresh_times)
        if autostart:
            self.after(150, self.start_relay)

    def _create_styles(self) -> None:
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure("Relay.Vertical.TScrollbar", background=PARCHMENT_DARK,
                        troughcolor=FIELD, bordercolor="#76553a", arrowcolor=INK)

    def _create_widgets(self) -> None:
        shell = tk.Frame(self, background=BORDER, padx=3, pady=3)
        shell.pack(fill="both", expand=True, padx=28, pady=24)
        light_border = tk.Frame(shell, background=INNER_BORDER, padx=2, pady=2)
        light_border.pack(fill="both", expand=True)
        card = tk.Frame(light_border, background=PARCHMENT)
        card.pack(fill="both", expand=True)

        header = tk.Frame(card, background=TITLE, height=92)
        header.pack(fill="x")
        header.pack_propagate(False)
        SvgAssetIcon(header, "network-badge.png", background=TITLE).pack(
            side="left", padx=(20, 14), pady=16)
        title_block = tk.Frame(header, background=TITLE)
        title_block.pack(side="left", fill="y", pady=17)
        tk.Label(title_block, text="RELAY LOCAL", background=TITLE, foreground="#cfac75",
                 font=(self.ui_font, 10, "bold")).pack(anchor="w")
        tk.Label(title_block, text="SHADOW FIGHT 2 LAN", background=TITLE, foreground=GOLD,
                 font=(self.ui_font, 25, "bold")).pack(anchor="w")

        self.status_pill = StatusPill(
            header, font=(self.ui_font, 12, "bold"),
        )
        self.status_pill.pack(side="right", padx=20)

        divider = tk.Frame(card, background="#34281c", height=3)
        divider.pack(fill="x")
        body = tk.Frame(card, background=PARCHMENT, padx=22, pady=16)
        body.pack(fill="both", expand=True)

        settings = tk.Frame(body, background=PARCHMENT)
        settings.pack(fill="x")
        settings.columnconfigure(0, weight=3)
        settings.columnconfigure(1, weight=2)
        settings.columnconfigure(2, weight=1)
        ip_group = self._field_group(settings, 0, "router-field.png",
                                     "IP DESTE COMPUTADOR", self.ip_var,
                                     readonly=True, padx=(0, 8))
        copy_button = AssetImageButton(
            ip_group,
            normal_asset="copy-button.png",
            hover_asset="copy-button-hover.png",
            command=self._copy_ip,
            background=FIELD,
        )
        copy_button.place(relx=1, rely=.5, x=-7, anchor="e", width=34, height=30)
        self.token_entry = self._field_group(settings, 1, "key-field.png",
                                             "CÓDIGO DA SALA", self.token_var,
                                             padx=(4, 8))
        self.port_entry = self._field_group(settings, 2, "radio-field.png",
                                            "PORTA UDP", self.port_var, padx=(4, 0))

        actions = tk.Frame(body, background=PARCHMENT, height=58)
        actions.pack(fill="x", pady=(12, 12))
        actions.pack_propagate(False)
        button_font = (self.ui_font, 13, "bold")
        self.start_button = HexButton(actions, text="INICIAR RELAY", command=self.start_relay,
                                      font=button_font, width=205, height=52)
        self.start_button.pack(side="left")
        self.stop_button = HexButton(actions, text="PARAR RELAY", command=self.stop_relay,
                                     font=button_font, red=True, width=205, height=52,
                                     state="disabled")
        self.stop_button.pack(side="left", padx=8)
        self.summary_label = tk.Label(actions, text="Configure a sala e inicie o relay.",
                                      background=PARCHMENT, foreground=MUTED,
                                      font=(self.ui_font, 12, "bold"))
        self.summary_label.pack(side="right", padx=(12, 0))

        players_panel = tk.Frame(body, background=PARCHMENT_PANEL, padx=12, pady=10,
                                 highlightbackground="#8c663f", highlightthickness=1)
        players_panel.pack(fill="x", pady=(0, 12))
        players_heading = tk.Frame(players_panel, background=PARCHMENT_PANEL)
        players_heading.pack(fill="x", pady=(0, 8))
        SvgAssetIcon(players_heading, "network-section.png",
                     background=PARCHMENT_PANEL).pack(side="left", padx=(0, 7))
        tk.Label(players_heading, text="JOGADORES DA SALA", background=PARCHMENT_PANEL,
                 foreground="#4c3423", font=(self.ui_font, 14, "bold")).pack(side="left")
        self.players_count_label = tk.Label(players_heading, text="0 DE 2 CONECTADOS",
                                            background=PARCHMENT_PANEL, foreground=MUTED,
                                            font=(self.ui_font, 10, "bold"))
        self.players_count_label.pack(side="right")
        cards = tk.Frame(players_panel, background=PARCHMENT_PANEL)
        cards.pack(fill="x")
        cards.columnconfigure(0, weight=1)
        cards.columnconfigure(2, weight=1)
        self.player_cards: dict[int, tk.Frame] = {}
        self._create_player_card(cards, 1, 0)
        SvgAssetIcon(cards, "cable-link.png",
                     background=PARCHMENT_PANEL).grid(row=0, column=1, padx=10)
        self._create_player_card(cards, 2, 2)

        log_panel = tk.Frame(body, background=PARCHMENT_PANEL, padx=12, pady=10,
                             highlightbackground="#8c663f", highlightthickness=1)
        log_panel.pack(fill="both", expand=True)
        log_heading = tk.Frame(log_panel, background=PARCHMENT_PANEL)
        log_heading.pack(fill="x", pady=(0, 7))
        SvgAssetIcon(log_heading, "radio-section.png",
                     background=PARCHMENT_PANEL).pack(side="left", padx=(0, 7))
        tk.Label(log_heading, text="ATIVIDADE DA SALA", background=PARCHMENT_PANEL,
                 foreground="#4c3423", font=(self.ui_font, 14, "bold")).pack(side="left")
        tk.Button(log_heading, text="LIMPAR", command=self._clear_log, bd=0,
                  background=PARCHMENT_PANEL, activebackground=PARCHMENT_PANEL,
                  foreground=PARCHMENT_DARK, font=(self.ui_font, 10, "bold"),
                  cursor="hand2").pack(side="right")
        log_frame = tk.Frame(log_panel, background=FIELD, highlightbackground="#76553a",
                             highlightthickness=2)
        log_frame.pack(fill="both", expand=True)
        self.log = tk.Text(
            log_frame,
            height=7,
            wrap="word",
            state="disabled",
            background="#fffbd9",
            foreground=INK,
            relief="flat",
            font=("Consolas", 10),
            padx=10,
            pady=9,
        )
        scrollbar = ttk.Scrollbar(log_frame, orient="vertical", command=self.log.yview,
                                  style="Relay.Vertical.TScrollbar")
        self.log.configure(yscrollcommand=scrollbar.set)
        self.log.pack(side="left", fill="both", expand=True)
        scrollbar.pack(side="right", fill="y")
        footer = tk.Frame(body, background=PARCHMENT)
        footer.pack(fill="x", pady=(10, 0))
        SvgAssetIcon(footer, "check-footer.png",
                     background=PARCHMENT).pack(side="left", padx=(0, 7))
        tk.Label(footer,
                 text="Use o mesmo IP, código e porta nos dois celulares. Autorize o relay no Firewall do Windows em redes privadas.",
                 background=PARCHMENT, foreground=MUTED,
                 font=(self.ui_font, 10, "bold")).pack(side="left")

    def _field_group(self, parent: tk.Misc, column: int, icon_asset: str, label: str,
                     variable: tk.StringVar, *, readonly: bool = False,
                     padx: tuple[int, int] = (0, 0)) -> RoundedEntry:
        group = tk.Frame(parent, background=PARCHMENT)
        group.grid(row=0, column=column, sticky="nsew", padx=padx)
        heading = tk.Frame(group, background=PARCHMENT)
        heading.pack(anchor="w", pady=(0, 4))
        SvgAssetIcon(heading, icon_asset, background=PARCHMENT).pack(side="left", padx=(0, 9))
        tk.Label(heading, text=label, background=PARCHMENT, foreground="#5d3b25",
                 font=(self.ui_font, 10, "bold")).pack(side="left")
        entry = RoundedEntry(
            group,
            variable=variable,
            font=(self.ui_font, 14, "bold"),
            readonly=readonly,
            right_padding=48 if readonly else 12,
        )
        entry.pack(fill="x")
        return entry

    def _create_player_card(self, parent: tk.Misc, role: int, column: int) -> None:
        card = tk.Frame(parent, background=PARCHMENT_LIGHT, padx=10, pady=9,
                        highlightbackground="#8c6643", highlightthickness=1)
        card.grid(row=0, column=column, sticky="nsew")
        self.player_cards[role] = card
        SvgAssetIcon(card, "user-badge.png", background=PARCHMENT_LIGHT).pack(
            side="left", padx=(0, 10))
        main = tk.Frame(card, background=PARCHMENT_LIGHT)
        main.pack(side="left", fill="y", padx=(0, 15))
        tk.Label(main, text=f"JOGADOR {role}", background=PARCHMENT_LIGHT,
                 foreground="#826242", font=(self.ui_font, 9, "bold")).pack(anchor="w")
        tk.Label(main, text="P1 · HOST" if role == 1 else "P2 · CONVIDADO",
                 background=PARCHMENT_LIGHT, foreground="#493525",
                 font=(self.ui_font, 14, "bold")).pack(anchor="w")
        tk.Label(main, textvariable=self.player_vars[role]["status"],
                 background=PARCHMENT_LIGHT, foreground="#745d46",
                 font=(self.ui_font, 10, "bold")).pack(anchor="w")
        details = tk.Frame(card, background=PARCHMENT_LIGHT)
        details.pack(side="left", fill="both", expand=True)
        self._card_row(details, 0, "APARELHO", self.player_vars[role]["name"])
        self._card_row(details, 1, "ENDEREÇO", self.player_vars[role]["ip"])
        self._card_row(details, 2, "ATIVIDADE", self.player_vars[role]["activity"])
        state = SvgAssetIcon(card, "waiting-state.png", background=PARCHMENT_LIGHT)
        state.pack(side="right")
        setattr(card, "state_icon", state)

    def _card_row(self, card: tk.Frame, row: int, title: str,
                  value: tk.StringVar) -> None:
        tk.Label(card, text=title, background=PARCHMENT_LIGHT, foreground="#826242",
                 font=(self.ui_font, 8, "bold")).grid(row=row, column=0, sticky="w", padx=(0, 7))
        tk.Label(card, textvariable=value, background=PARCHMENT_LIGHT, foreground="#493525",
                 font=(self.ui_font, 10, "bold")).grid(row=row, column=1, sticky="w")

    def _clear_log(self) -> None:
        self.log.configure(state="normal")
        self.log.delete("1.0", "end")
        self.log.configure(state="disabled")

    def _normalize_room_code(self, *_args: object) -> None:
        raw = self.token_var.get()
        normalized = "".join(character for character in raw.upper()
                             if character.isascii() and character.isalnum())[:4]
        if raw != normalized:
            self.token_var.set(normalized)

    def _set_relay_status(self, text: str, color: str, summary: str) -> None:
        self.status_var.set(text)
        self.status_pill.set_status(text, color)
        self.summary_label.configure(text=summary)

    def start_relay(self) -> None:
        if self.worker is not None and self.worker.is_alive():
            return
        token = self.token_var.get().strip().upper()
        if len(token) != 4 or not token.isascii() or not token.isalnum():
            messagebox.showerror(
                APP_TITLE,
                "O código da sala deve ter exatamente quatro letras ou números.",
            )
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
        self._set_relay_status("INICIANDO…", "#b98b43", "Abrindo a porta UDP…")
        self.start_button.configure(state="disabled")
        self.stop_button.configure(state="normal")
        self.token_entry.configure(state="disabled")
        self.port_entry.configure(state="disabled")

    def stop_relay(self) -> None:
        if self.worker is not None:
            self.worker.stop()
        self._set_relay_status("ENCERRANDO…", "#b98b43", "Encerrando a sala com segurança…")
        self.stop_button.configure(state="disabled")

    def _drain_events(self) -> None:
        try:
            while True:
                kind, payload = self.events.get_nowait()
                if kind == "started":
                    self._set_relay_status(
                        "RELAY ATIVO", GREEN, "Sala pronta para receber os jogadores.",
                    )
                    self._append_log(f"Relay iniciado em UDP {self.port_var.get()} — aguardando P1 e P2.")
                elif kind == "event" and isinstance(payload, RelayEvent):
                    self._handle_relay_event(payload)
                elif kind == "error":
                    self._set_relay_status("ERRO NO RELAY", RED, "Confira a porta e o Firewall do Windows.")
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
        self._set_relay_status("RELAY PARADO", "#817363", "Configure a sala e inicie o relay.")
        self.start_button.configure(state="normal")
        self.stop_button.configure(state="disabled")
        self.token_entry.configure(state="normal")
        self.port_entry.configure(state="normal")
        self._refresh_player_cards()
        self._append_log("Relay encerrado.")

    def _refresh_player_cards(self) -> None:
        self.players_count_label.configure(text=f"{len(self.players)} DE 2 CONECTADOS")
        for role in (1, 2):
            values = self.player_vars[role]
            player = self.players.get(role)
            state_icon = getattr(self.player_cards[role], "state_icon")
            if player is None:
                values["status"].set("Aguardando jogador")
                values["name"].set("—")
                values["ip"].set("—")
                values["activity"].set("—")
                state_icon.set_asset("waiting-state.png")
                continue
            values["status"].set("CONECTADO")
            values["name"].set(player.name)
            values["ip"].set(f"{player.ip}:{player.port}")
            state_icon.set_asset("check-state.png")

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
