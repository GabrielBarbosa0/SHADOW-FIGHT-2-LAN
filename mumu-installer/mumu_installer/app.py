from __future__ import annotations

import os
import queue
import re
import shutil
import subprocess
import threading
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
import tkinter as tk
from tkinter import messagebox, ttk


APP_TITLE = "Instalador de builds LAN — MuMu"
MUMU_SERIALS = ("emulator-5554", "emulator-5556")
PACKAGE_NAME = "com.sf2.de"
CREATE_NO_WINDOW = 0x08000000 if os.name == "nt" else 0


@dataclass(frozen=True)
class ApkBuild:
    path: Path
    modified_at: float
    size: int

    @property
    def build_name(self) -> str:
        match = re.search(r"prototype-(\d+)", self.path.name, re.IGNORECASE)
        return f"Protótipo {match.group(1)}" if match else self.path.stem


def repository_root() -> Path:
    return Path(__file__).resolve().parents[2]


def find_adb() -> Path | None:
    candidates: list[Path] = []
    local_app_data = os.environ.get("LOCALAPPDATA")
    if local_app_data:
        candidates.append(
            Path(local_app_data) / "Android" / "Sdk" / "platform-tools" / "adb.exe"
        )
    from_path = shutil.which("adb")
    if from_path:
        candidates.append(Path(from_path))
    return next((candidate for candidate in candidates if candidate.is_file()), None)


def list_builds(dist_directory: Path) -> list[ApkBuild]:
    builds = [
        ApkBuild(path, path.stat().st_mtime, path.stat().st_size)
        for path in dist_directory.glob("*.apk")
        if path.is_file()
    ]
    return sorted(builds, key=lambda build: (build.modified_at, build.path.name), reverse=True)


def run_command(arguments: list[str], timeout: int = 30) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        arguments,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=timeout,
        creationflags=CREATE_NO_WINDOW,
        check=False,
    )


def connected_mumu_devices(adb: Path) -> dict[str, str]:
    result = run_command([str(adb), "devices"], timeout=15)
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or result.stdout.strip() or "Falha no ADB.")
    states: dict[str, str] = {}
    for line in result.stdout.splitlines()[1:]:
        columns = line.strip().split()
        if len(columns) >= 2 and columns[0] in MUMU_SERIALS:
            states[columns[0]] = columns[1]
    return states


def human_size(size: int) -> str:
    value = float(size)
    for unit in ("B", "KB", "MB", "GB"):
        if value < 1024 or unit == "GB":
            return f"{value:.1f} {unit}"
        value /= 1024
    return f"{size} B"


class MuMuInstaller(tk.Tk):
    def __init__(self) -> None:
        super().__init__()
        self.title(APP_TITLE)
        self.geometry("980x650")
        self.minsize(820, 560)

        self.repo_root = repository_root()
        self.dist_directory = self.repo_root / "dist"
        self.adb = find_adb()
        self.builds: dict[str, ApkBuild] = {}
        self.events: queue.Queue[tuple[str, object]] = queue.Queue()
        self.installing = False

        self.status_text = tk.StringVar(value="Preparando...")
        self.device_texts = {
            serial: tk.StringVar(value=f"{serial}: verificando...") for serial in MUMU_SERIALS
        }
        self._build_ui()
        self.refresh_all()
        self.after(100, self._process_events)

    def _build_ui(self) -> None:
        style = ttk.Style(self)
        if "vista" in style.theme_names():
            style.theme_use("vista")

        outer = ttk.Frame(self, padding=18)
        outer.pack(fill="both", expand=True)

        title_row = ttk.Frame(outer)
        title_row.pack(fill="x")
        ttk.Label(title_row, text="Instalar build LAN no MuMu", font=("Segoe UI", 18, "bold")).pack(
            side="left"
        )
        ttk.Button(title_row, text="Atualizar", command=self.refresh_all).pack(side="right")

        ttk.Label(
            outer,
            text="Selecione um APK da pasta dist. O mais recente já vem selecionado.",
            foreground="#555555",
        ).pack(anchor="w", pady=(4, 14))

        device_frame = ttk.LabelFrame(outer, text="Instâncias MuMu", padding=10)
        device_frame.pack(fill="x", pady=(0, 12))
        for serial in MUMU_SERIALS:
            ttk.Label(device_frame, textvariable=self.device_texts[serial]).pack(
                side="left", expand=True, anchor="w"
            )

        columns = ("build", "file", "size", "modified")
        self.build_tree = ttk.Treeview(outer, columns=columns, show="headings", selectmode="browse")
        self.build_tree.heading("build", text="Build")
        self.build_tree.heading("file", text="Arquivo")
        self.build_tree.heading("size", text="Tamanho")
        self.build_tree.heading("modified", text="Modificado")
        self.build_tree.column("build", width=115, stretch=False)
        self.build_tree.column("file", width=500)
        self.build_tree.column("size", width=95, anchor="e", stretch=False)
        self.build_tree.column("modified", width=145, stretch=False)
        scrollbar = ttk.Scrollbar(outer, orient="vertical", command=self.build_tree.yview)
        self.build_tree.configure(yscrollcommand=scrollbar.set)
        self.build_tree.pack(side="left", fill="both", expand=True)
        scrollbar.pack(side="left", fill="y")

        action_panel = ttk.Frame(outer, padding=(14, 0, 0, 0))
        action_panel.pack(side="right", fill="y")
        self.install_button = ttk.Button(
            action_panel,
            text="INSTALAR NAS DUAS\nINSTÂNCIAS",
            command=self.install_selected,
            width=24,
        )
        self.install_button.pack(fill="x")
        ttk.Label(
            action_panel,
            text="Preserva os dados do jogo\ne nunca desinstala o pacote.",
            foreground="#666666",
            justify="center",
        ).pack(pady=(8, 14))
        ttk.Label(action_panel, textvariable=self.status_text, wraplength=210, justify="center").pack(
            fill="x"
        )
        self.progress = ttk.Progressbar(action_panel, mode="determinate", maximum=2)
        self.progress.pack(fill="x", pady=(10, 0))

        log_frame = ttk.LabelFrame(action_panel, text="Resultado", padding=6)
        log_frame.pack(fill="both", expand=True, pady=(16, 0))
        self.log = tk.Text(log_frame, width=30, height=16, state="disabled", wrap="word")
        self.log.pack(fill="both", expand=True)

    def refresh_all(self) -> None:
        if self.installing:
            return
        self._refresh_builds()
        self._refresh_devices()

    def _refresh_builds(self) -> None:
        self.build_tree.delete(*self.build_tree.get_children())
        self.builds.clear()
        if not self.dist_directory.is_dir():
            self.status_text.set(f"Pasta não encontrada: {self.dist_directory}")
            return
        for index, build in enumerate(list_builds(self.dist_directory)):
            item_id = f"apk-{index}"
            self.builds[item_id] = build
            modified = datetime.fromtimestamp(build.modified_at).strftime("%d/%m/%Y %H:%M")
            self.build_tree.insert(
                "",
                "end",
                iid=item_id,
                values=(build.build_name, build.path.name, human_size(build.size), modified),
            )
        children = self.build_tree.get_children()
        if children:
            self.build_tree.selection_set(children[0])
            self.build_tree.focus(children[0])
            self.build_tree.see(children[0])
            self.status_text.set(f"{len(children)} build(s) encontrada(s).")
        else:
            self.status_text.set("Nenhum APK encontrado na pasta dist.")

    def _refresh_devices(self) -> None:
        if self.adb is None:
            for serial in MUMU_SERIALS:
                self.device_texts[serial].set(f"✗ {serial}: ADB não encontrado")
            self.install_button.state(["disabled"])
            return
        try:
            states = connected_mumu_devices(self.adb)
        except Exception as error:
            self.status_text.set(str(error))
            states = {}
        ready = True
        for index, serial in enumerate(MUMU_SERIALS, start=1):
            state = states.get(serial, "desconectado")
            connected = state == "device"
            ready = ready and connected
            symbol = "✓" if connected else "✗"
            description = "conectada" if connected else state
            self.device_texts[serial].set(f"{symbol} MuMu {index} — {serial}: {description}")
        self.install_button.state(["!disabled"] if ready and self.builds else ["disabled"])

    def install_selected(self) -> None:
        selected = self.build_tree.selection()
        if not selected or selected[0] not in self.builds:
            messagebox.showwarning(APP_TITLE, "Selecione uma build para instalar.")
            return
        if self.adb is None:
            messagebox.showerror(APP_TITLE, "ADB não encontrado no Android SDK nem no PATH.")
            return
        try:
            states = connected_mumu_devices(self.adb)
        except Exception as error:
            messagebox.showerror(APP_TITLE, str(error))
            return
        unavailable = [serial for serial in MUMU_SERIALS if states.get(serial) != "device"]
        if unavailable:
            messagebox.showerror(
                APP_TITLE,
                "Ligue as duas instâncias MuMu antes de instalar.\n\nAusentes: "
                + ", ".join(unavailable),
            )
            self._refresh_devices()
            return

        build = self.builds[selected[0]]
        self.installing = True
        self.install_button.state(["disabled"])
        self.progress["value"] = 0
        self._clear_log()
        self._append_log(f"Build: {build.path.name}\n")
        self.status_text.set("Instalando no MuMu 1...")
        threading.Thread(target=self._install_worker, args=(build,), daemon=True).start()

    def _install_worker(self, build: ApkBuild) -> None:
        assert self.adb is not None
        try:
            for index, serial in enumerate(MUMU_SERIALS, start=1):
                self.events.put(("status", f"Instalando no MuMu {index} ({serial})..."))
                result = run_command(
                    [str(self.adb), "-s", serial, "install", "-r", "-d", str(build.path)],
                    timeout=600,
                )
                output = "\n".join(
                    part.strip() for part in (result.stdout, result.stderr) if part.strip()
                )
                if result.returncode != 0 or "Success" not in output:
                    raise RuntimeError(
                        f"Falha no MuMu {index} ({serial}).\n{output or 'ADB não retornou detalhes.'}"
                    )
                self.events.put(("log", f"✓ MuMu {index}: instalação concluída.\n"))
                self.events.put(("progress", index))

            verification: list[str] = []
            for index, serial in enumerate(MUMU_SERIALS, start=1):
                result = run_command(
                    [str(self.adb), "-s", serial, "shell", "dumpsys", "package", PACKAGE_NAME],
                    timeout=30,
                )
                version = re.search(r"versionName=([^\s]+)", result.stdout)
                updated = re.search(r"lastUpdateTime=([^\r\n]+)", result.stdout)
                verification.append(
                    f"MuMu {index}: versão {version.group(1) if version else '?'} — "
                    f"{updated.group(1).strip() if updated else 'atualização não localizada'}"
                )
            self.events.put(("done", verification))
        except subprocess.TimeoutExpired:
            self.events.put(("error", "A instalação excedeu 10 minutos e foi interrompida."))
        except Exception as error:
            self.events.put(("error", str(error)))

    def _process_events(self) -> None:
        try:
            while True:
                kind, value = self.events.get_nowait()
                if kind == "status":
                    self.status_text.set(str(value))
                elif kind == "log":
                    self._append_log(str(value))
                elif kind == "progress":
                    self.progress["value"] = int(value)
                elif kind == "done":
                    lines = list(value)  # type: ignore[arg-type]
                    self._append_log("\n" + "\n".join(f"✓ {line}" for line in lines) + "\n")
                    self.status_text.set("Build instalada nas duas instâncias.")
                    self.installing = False
                    self._refresh_devices()
                    messagebox.showinfo(APP_TITLE, "Instalação concluída nas duas instâncias MuMu.")
                elif kind == "error":
                    self._append_log(f"\n✗ {value}\n")
                    self.status_text.set("A instalação falhou.")
                    self.installing = False
                    self._refresh_devices()
                    messagebox.showerror(APP_TITLE, str(value))
        except queue.Empty:
            pass
        self.after(100, self._process_events)

    def _append_log(self, message: str) -> None:
        self.log.configure(state="normal")
        self.log.insert("end", message)
        self.log.see("end")
        self.log.configure(state="disabled")

    def _clear_log(self) -> None:
        self.log.configure(state="normal")
        self.log.delete("1.0", "end")
        self.log.configure(state="disabled")


if __name__ == "__main__":
    MuMuInstaller().mainloop()
