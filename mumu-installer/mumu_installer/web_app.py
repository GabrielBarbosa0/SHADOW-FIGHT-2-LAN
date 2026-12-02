from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import threading
import time
import webbrowser
from collections import deque
from dataclasses import dataclass
from datetime import datetime
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any, Callable
from urllib.parse import urlparse


APP_TITLE = "Shadow Fight 2 — Instalador MuMu"
MUMU_SERIALS = ("emulator-5554", "emulator-5556")
PACKAGE_NAME = "com.sf2.de"
CREATE_NO_WINDOW = 0x08000000 if os.name == "nt" else 0
DEFAULT_WEB_HOST = "127.0.0.1"
DEFAULT_WEB_PORT = 8767
MAX_REQUEST_SIZE = 65_536

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
DIST_DIRECTORY = REPOSITORY_ROOT / "dist"
WEB_ROOT = Path(__file__).resolve().parent / "web"
FONT_PATH = REPOSITORY_ROOT / "assets" / "fonts" / "sakkal-majalla-bold.ttf"
FAVICON_PATH = REPOSITORY_ROOT / "assets" / "icons" / "favicons" / "mumu-installer.svg"


@dataclass(frozen=True, slots=True)
class ApkBuild:
    path: Path
    modified_at: float
    size: int

    @property
    def build_name(self) -> str:
        match = re.search(r"prototype-(\d+)", self.path.name, re.IGNORECASE)
        return f"Protótipo {match.group(1)}" if match else self.path.stem

    @property
    def identifier(self) -> str:
        return self.path.name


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
    if not dist_directory.is_dir():
        return []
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


def connected_mumu_devices(
    adb: Path,
    command_runner: Callable[..., subprocess.CompletedProcess[str]] = run_command,
) -> dict[str, str]:
    result = command_runner([str(adb), "devices"], timeout=15)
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
            return f"{value:.1f} {unit}".replace(".", ",")
        value /= 1024
    return f"{size} B"


def build_to_json(build: ApkBuild, newest: bool) -> dict[str, Any]:
    return {
        "id": build.identifier,
        "name": build.build_name,
        "file": build.path.name,
        "size": human_size(build.size),
        "size_bytes": build.size,
        "modified": datetime.fromtimestamp(build.modified_at).strftime("%d/%m/%Y %H:%M"),
        "modified_timestamp": build.modified_at,
        "newest": newest,
    }


class MuMuInstallerWebService:
    """Thread-safe ADB installer state exposed to the local web interface."""

    def __init__(
        self,
        *,
        dist_directory: Path = DIST_DIRECTORY,
        adb: Path | None = None,
        command_runner: Callable[..., subprocess.CompletedProcess[str]] = run_command,
        auto_refresh: bool = True,
    ) -> None:
        self._lock = threading.RLock()
        self._operation_lock = threading.Lock()
        self._install_thread: threading.Thread | None = None
        self._command_runner = command_runner
        self.dist_directory = dist_directory
        self.adb = adb if adb is not None else find_adb()
        self._builds: dict[str, ApkBuild] = {}
        self._device_states: dict[str, str] = {}
        self._logs: deque[dict[str, str]] = deque(maxlen=250)
        self._status = "ready"
        self._status_message = "Instalador pronto."
        self._install_build_id = ""
        self._progress = 0
        self._steps = self._initial_steps()
        self._append_log("Instalador web iniciado.")
        if auto_refresh:
            self.refresh_all()

    @staticmethod
    def _initial_steps() -> list[dict[str, str]]:
        return [
            {"serial": serial, "state": "pending", "label": "Aguardando"}
            for serial in MUMU_SERIALS
        ]

    def snapshot(self) -> dict[str, Any]:
        with self._lock:
            builds = list(self._builds.values())
            devices = []
            for index, serial in enumerate(MUMU_SERIALS, start=1):
                state = self._device_states.get(serial, "desconectado")
                devices.append({
                    "index": index,
                    "serial": serial,
                    "name": f"MuMu {index}",
                    "state": state,
                    "connected": state == "device",
                })
            ready = bool(builds) and self.adb is not None and all(
                device["connected"] for device in devices
            )
            return {
                "status": self._status,
                "status_message": self._status_message,
                "adb_available": self.adb is not None,
                "ready": ready and self._status != "installing",
                "builds": [build_to_json(build, index == 0) for index, build in enumerate(builds)],
                "devices": devices,
                "install": {
                    "build_id": self._install_build_id,
                    "progress": self._progress,
                    "steps": [dict(step) for step in self._steps],
                },
                "logs": list(self._logs),
            }

    def refresh_all(self) -> dict[str, Any]:
        if self._operation_lock.locked():
            raise RuntimeError("A instalação ainda está em andamento.")
        builds = list_builds(self.dist_directory)
        states: dict[str, str] = {}
        error = ""
        if self.adb is None:
            error = "ADB não encontrado no Android SDK nem no PATH."
        else:
            try:
                states = connected_mumu_devices(self.adb, self._command_runner)
            except Exception as exc:
                error = str(exc)

        with self._lock:
            self._builds = {build.identifier: build for build in builds}
            self._device_states = states
            if self._status != "success":
                self._status = "error" if error else "ready"
            if error:
                self._status_message = error
                self._append_log_locked(f"ERRO: {error}")
            elif not builds:
                self._status_message = "Nenhum APK encontrado na pasta dist."
            else:
                connected = sum(states.get(serial) == "device" for serial in MUMU_SERIALS)
                self._status_message = (
                    f"{len(builds)} build(s) encontrada(s); {connected} de 2 instâncias conectadas."
                )
            self._append_log_locked("Builds e instâncias MuMu atualizadas.")
        return self.snapshot()

    def start_install(self, payload: dict[str, Any]) -> dict[str, Any]:
        if payload.get("confirmed") is not True:
            raise ValueError("A instalação exige confirmação explícita.")
        build_id = str(payload.get("build_id", "")).strip()
        with self._lock:
            build = self._builds.get(build_id)
        if build is None or not build.path.is_file():
            raise ValueError("Selecione um APK válido da pasta dist.")
        if self.adb is None:
            raise RuntimeError("ADB não encontrado no Android SDK nem no PATH.")
        states = connected_mumu_devices(self.adb, self._command_runner)
        unavailable = [serial for serial in MUMU_SERIALS if states.get(serial) != "device"]
        if unavailable:
            with self._lock:
                self._device_states = states
            raise RuntimeError(
                "Ligue as duas instâncias MuMu antes de instalar. Ausentes: "
                + ", ".join(unavailable)
            )
        if not self._operation_lock.acquire(blocking=False):
            raise RuntimeError("Outra instalação ainda está em andamento.")

        with self._lock:
            self._device_states = states
            self._status = "installing"
            self._status_message = "Instalando no MuMu 1..."
            self._install_build_id = build.identifier
            self._progress = 8
            self._steps = self._initial_steps()
            self._steps[0] = {
                "serial": MUMU_SERIALS[0], "state": "running", "label": "Instalando APK..."
            }
            self._logs.clear()
            self._append_log_locked(f"Build: {build.path.name}")

        self._install_thread = threading.Thread(
            target=self._install_worker,
            args=(build,),
            name="sf2-mumu-installer",
            daemon=True,
        )
        self._install_thread.start()
        return self.snapshot()

    def wait_for_install(self, timeout: float = 10.0) -> bool:
        thread = self._install_thread
        if thread is None:
            return True
        thread.join(timeout)
        return not thread.is_alive()

    def _install_worker(self, build: ApkBuild) -> None:
        assert self.adb is not None
        current_index = 0
        try:
            for current_index, serial in enumerate(MUMU_SERIALS):
                number = current_index + 1
                with self._lock:
                    self._status_message = f"Instalando no MuMu {number} ({serial})..."
                    self._steps[current_index] = {
                        "serial": serial, "state": "running", "label": "Instalando APK..."
                    }
                    self._progress = 12 if current_index == 0 else 55
                    self._append_log_locked(f"Enviando APK para {serial}...")
                result = self._command_runner(
                    [str(self.adb), "-s", serial, "install", "-r", "-d", str(build.path)],
                    timeout=600,
                )
                output = "\n".join(
                    part.strip() for part in (result.stdout, result.stderr) if part.strip()
                )
                if result.returncode != 0 or "Success" not in output:
                    raise RuntimeError(
                        f"Falha no MuMu {number} ({serial}). "
                        f"{output or 'ADB não retornou detalhes.'}"
                    )
                with self._lock:
                    self._steps[current_index] = {
                        "serial": serial, "state": "done", "label": "Instalação concluída"
                    }
                    self._progress = 48 if current_index == 0 else 88
                    self._append_log_locked(f"MuMu {number}: instalação concluída.")

            for index, serial in enumerate(MUMU_SERIALS, start=1):
                result = self._command_runner(
                    [str(self.adb), "-s", serial, "shell", "dumpsys", "package", PACKAGE_NAME],
                    timeout=30,
                )
                version_match = re.search(r"versionName=([^\s]+)", result.stdout)
                updated_match = re.search(r"lastUpdateTime=([^\r\n]+)", result.stdout)
                version = version_match.group(1) if version_match else "?"
                updated = (
                    updated_match.group(1).strip()
                    if updated_match
                    else "atualização não localizada"
                )
                with self._lock:
                    self._steps[index - 1] = {
                        "serial": serial,
                        "state": "done",
                        "label": f"Versão {version} validada",
                    }
                    self._append_log_locked(f"MuMu {index}: versão {version} — {updated}")

            with self._lock:
                self._status = "success"
                self._status_message = "Build instalada e validada nas duas instâncias."
                self._progress = 100
                self._append_log_locked("Instalação concluída nas duas instâncias MuMu.")
        except subprocess.TimeoutExpired:
            self._set_install_error(current_index, "A instalação excedeu 10 minutos.")
        except Exception as exc:
            self._set_install_error(current_index, str(exc))
        finally:
            self._operation_lock.release()

    def _set_install_error(self, index: int, message: str) -> None:
        safe_index = min(max(index, 0), len(self._steps) - 1)
        with self._lock:
            self._status = "error"
            self._status_message = message
            self._steps[safe_index] = {
                "serial": MUMU_SERIALS[safe_index], "state": "error", "label": "Falha no ADB"
            }
            self._append_log_locked(f"ERRO: {message}")

    def _append_log(self, message: str) -> None:
        with self._lock:
            self._append_log_locked(message)

    def _append_log_locked(self, message: str) -> None:
        self._logs.append({"time": time.strftime("%H:%M:%S"), "message": message})


class MuMuInstallerWebServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, address: tuple[str, int], service: MuMuInstallerWebService) -> None:
        self.service = service
        super().__init__(address, MuMuInstallerWebHandler)


class MuMuInstallerWebHandler(BaseHTTPRequestHandler):
    server: MuMuInstallerWebServer

    STATIC_FILES = {
        "/": (WEB_ROOT / "index.html", "text/html; charset=utf-8"),
        "/index.html": (WEB_ROOT / "index.html", "text/html; charset=utf-8"),
        "/styles.css": (WEB_ROOT / "styles.css", "text/css; charset=utf-8"),
        "/app.js": (WEB_ROOT / "app.js", "text/javascript; charset=utf-8"),
        "/vendor/lucide.min.js": (
            WEB_ROOT / "vendor" / "lucide.min.js",
            "text/javascript; charset=utf-8",
        ),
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
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(content)

    def do_POST(self) -> None:  # noqa: N802 - BaseHTTPRequestHandler API
        if not self._is_local_origin():
            self._send_json(HTTPStatus.FORBIDDEN, {"error": "Origem não autorizada."})
            return
        path = urlparse(self.path).path
        try:
            body = self._read_json()
            if path == "/api/refresh":
                payload = self.server.service.refresh_all()
                status = HTTPStatus.OK
            elif path == "/api/install":
                payload = self.server.service.start_install(body)
                status = HTTPStatus.ACCEPTED
            else:
                self._send_json(HTTPStatus.NOT_FOUND, {"error": "Rota inexistente."})
                return
            self._send_json(status, payload)
        except (ValueError, RuntimeError) as exc:
            self._send_json(
                HTTPStatus.BAD_REQUEST,
                {"error": str(exc), "state": self.server.service.snapshot()},
            )
        except json.JSONDecodeError:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": "JSON inválido."})
        except Exception as exc:
            self._send_json(
                HTTPStatus.INTERNAL_SERVER_ERROR,
                {"error": str(exc), "state": self.server.service.snapshot()},
            )

    def _read_json(self) -> dict[str, Any]:
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError as exc:
            raise ValueError("Content-Length inválido.") from exc
        if length < 0 or length > MAX_REQUEST_SIZE:
            raise ValueError("Corpo da requisição inválido.")
        if length == 0:
            return {}
        parsed = json.loads(self.rfile.read(length).decode("utf-8"))
        if not isinstance(parsed, dict):
            raise ValueError("O corpo JSON deve ser um objeto.")
        return parsed

    def _is_local_origin(self) -> bool:
        origin = self.headers.get("Origin")
        if not origin:
            return True
        parsed = urlparse(origin)
        return parsed.scheme == "http" and parsed.hostname in {"127.0.0.1", "localhost"}

    def _send_json(self, status: HTTPStatus, payload: dict[str, Any]) -> None:
        content = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        try:
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(content)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.end_headers()
            self.wfile.write(content)
        except (BrokenPipeError, ConnectionAbortedError, ConnectionResetError):
            return

    def log_message(self, _format: str, *_args: object) -> None:
        return


def main() -> int:
    parser = argparse.ArgumentParser(description=APP_TITLE)
    parser.add_argument("--web-host", default=DEFAULT_WEB_HOST)
    parser.add_argument("--web-port", type=int, default=DEFAULT_WEB_PORT)
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()
    if args.web_host not in {"127.0.0.1", "localhost"}:
        parser.error("O instalador MuMu web só pode escutar no computador local.")

    service = MuMuInstallerWebService()
    server = MuMuInstallerWebServer((args.web_host, args.web_port), service)
    url = f"http://{args.web_host}:{server.server_address[1]}/"
    if not args.no_browser:
        threading.Timer(0.3, lambda: webbrowser.open(url)).start()
    print(f"Instalador MuMu web disponível em {url}")
    try:
        server.serve_forever(poll_interval=0.25)
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
