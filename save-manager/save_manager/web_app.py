from __future__ import annotations

import argparse
import json
import threading
import time
import webbrowser
from collections import deque
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any, Callable
from urllib.parse import urlparse

from save_manager.adb_client import AdbClient, Device
from save_manager.save_model import SaveConfig, SaveSummary, generate_save


ROOT = Path(__file__).resolve().parents[1]
REPOSITORY_ROOT = ROOT.parent
WEB_ROOT = Path(__file__).resolve().parent / "web"
FONT_PATH = REPOSITORY_ROOT / "assets" / "fonts" / "sakkal-majalla-bold.ttf"
FAVICON_PATH = REPOSITORY_ROOT / "assets" / "icons" / "favicons" / "save-manager.svg"
FRESH_TEMPLATE = ROOT / "saves" / "templates" / "fresh-default.xml"
TITAN_TEMPLATE = ROOT / "saves" / "titan-complete" / "users.xml"
PROGRESS_TEMPLATE = ROOT / "saves" / "templates" / "character-progress.xml"
GENERATED_SAVE = ROOT / "generated" / "users.xml"
BACKUP_ROOT = ROOT / "backups"

DEFAULT_WEB_HOST = "127.0.0.1"
DEFAULT_WEB_PORT = 8766
MAX_REQUEST_SIZE = 65_536


def _parse_nonnegative_int(label: str, value: object) -> int:
    if isinstance(value, bool):
        raise ValueError(f"{label} deve ser um número inteiro.")
    raw = str(value).replace(".", "").replace(" ", "").strip()
    try:
        parsed = int(raw)
    except ValueError as exc:
        raise ValueError(f"{label} deve ser um número inteiro.") from exc
    if parsed < 0:
        raise ValueError(f"{label} não pode ser negativo.")
    return parsed


def _parse_bool(label: str, value: object) -> bool:
    if not isinstance(value, bool):
        raise ValueError(f"{label} deve ser verdadeiro ou falso.")
    return value


def config_from_json(payload: dict[str, Any]) -> SaveConfig:
    return SaveConfig(
        base_profile=str(payload.get("base_profile", "fresh")),
        level=_parse_nonnegative_int("Nível", payload.get("level", 1)),
        rich_money=_parse_bool("Moedas elevadas", payload.get("rich_money", False)),
        money=_parse_nonnegative_int("Moedas", payload.get("money", 0)),
        rich_gems=_parse_bool("Gemas elevadas", payload.get("rich_gems", False)),
        gems=_parse_nonnegative_int("Gemas", payload.get("gems", 50)),
        unlimited_energy=_parse_bool("Energia infinita", payload.get("unlimited_energy", False)),
        rich_orbs=_parse_bool("Orbes elevados", payload.get("rich_orbs", False)),
        orbs=_parse_nonnegative_int("Orbes", payload.get("orbs", 0)),
        equipment=str(payload.get("equipment", "initial")),
    )


def summary_to_json(summary: SaveSummary) -> dict[str, Any]:
    return {
        "path": str(summary.path),
        "sha256": summary.sha256,
        "level": summary.level,
        "experience": summary.experience,
        "money": summary.money,
        "gems": summary.gems,
        "unlimited_energy": summary.unlimited_energy,
        "orbs": list(summary.orbs),
        "avatar": summary.avatar,
        "armor": summary.armor,
        "helm": summary.helm,
        "weapon": summary.weapon,
        "ranged": summary.ranged,
        "magic": summary.magic,
        "tutorial": summary.tutorial,
        "zone": summary.zone,
        "item_count": summary.item_count,
        "battle_count": summary.battle_count,
    }


class SaveManagerWebService:
    def __init__(self, adb: AdbClient | None = None) -> None:
        self._lock = threading.RLock()
        self._operation_lock = threading.Lock()
        self._logs: deque[dict[str, str]] = deque(maxlen=250)
        self._devices: dict[str, Device] = {}
        self._last_summary: SaveSummary | None = None
        self._status = "ready"
        self._status_message = "Save Manager pronto."
        self.adb = adb or AdbClient(log=self._append_log)
        if adb is not None:
            self.adb.log = self._append_log
        self._append_log("Save Manager web iniciado.")

    def snapshot(self) -> dict[str, Any]:
        with self._lock:
            return {
                "status": self._status,
                "status_message": self._status_message,
                "devices": [
                    {
                        "serial": device.serial,
                        "description": device.description,
                        "label": f"{device.serial} — {device.description}",
                    }
                    for device in self._devices.values()
                ],
                "summary": summary_to_json(self._last_summary) if self._last_summary else None,
                "logs": list(self._logs),
            }

    def refresh_devices(self) -> dict[str, Any]:
        def work() -> None:
            devices = self.adb.devices()
            with self._lock:
                self._devices = {device.serial: device for device in devices}
                count = len(devices)
                self._status_message = (
                    f"{count} aparelho(s) ADB autorizado(s)."
                    if count else "Nenhum aparelho ADB autorizado."
                )
            self._append_log(f"Busca ADB concluída: {len(devices)} aparelho(s) autorizado(s).")

        self._run_operation("refreshing", "Procurando aparelhos ADB...", work)
        return self.snapshot()

    def generate(self, payload: dict[str, Any]) -> dict[str, Any]:
        config = config_from_json(payload)

        def work() -> None:
            summary = generate_save(
                config,
                FRESH_TEMPLATE,
                TITAN_TEMPLATE,
                PROGRESS_TEMPLATE,
                GENERATED_SAVE,
            )
            with self._lock:
                self._last_summary = summary
                self._status_message = "Save gerado, relido e validado."
            self._append_log(f"Save validado em {summary.path}.")
            self._append_log(f"SHA-256: {summary.sha256}")

        self._run_operation("generating", "Gerando e validando o save...", work)
        return self.snapshot()

    def backup(self, payload: dict[str, Any]) -> dict[str, Any]:
        serial = self._validated_serial(payload)
        result: dict[str, str] = {}

        def work() -> None:
            backup_path = self.adb.backup(serial, BACKUP_ROOT)
            result["backup_path"] = str(backup_path)
            with self._lock:
                self._status_message = "Save atual copiado e validado."
            self._append_log(f"Backup manual concluído em {backup_path}.")

        self._run_operation("backing_up", "Copiando e validando o save atual...", work)
        response = self.snapshot()
        response.update(result)
        return response

    def apply(self, payload: dict[str, Any]) -> dict[str, Any]:
        if payload.get("confirmed") is not True:
            raise ValueError("A aplicação exige confirmação explícita.")
        serial = self._validated_serial(payload)
        config_payload = payload.get("config")
        if not isinstance(config_payload, dict):
            raise ValueError("A configuração do save é obrigatória.")
        config = config_from_json(config_payload)
        result: dict[str, str] = {}

        def work() -> None:
            summary = generate_save(
                config,
                FRESH_TEMPLATE,
                TITAN_TEMPLATE,
                PROGRESS_TEMPLATE,
                GENERATED_SAVE,
            )
            self._append_log("Save relido e validado antes da aplicação.")
            backup_path = self.adb.apply_save(serial, summary.path, BACKUP_ROOT)
            result["backup_path"] = str(backup_path)
            with self._lock:
                self._last_summary = summary
                self._status_message = "Save aplicado e jogo iniciado."
            self._append_log(f"Save aplicado. Backup anterior: {backup_path}")

        self._run_operation("applying", "Fazendo backup e aplicando o save...", work)
        response = self.snapshot()
        response.update(result)
        return response

    def clear_logs(self) -> dict[str, Any]:
        with self._lock:
            self._logs.clear()
        return self.snapshot()

    def _validated_serial(self, payload: dict[str, Any]) -> str:
        serial = str(payload.get("serial", "")).strip()
        with self._lock:
            if serial not in self._devices:
                raise ValueError("Selecione um aparelho ADB autorizado.")
        return serial

    def _run_operation(self, status: str, message: str, work: Callable[[], None]) -> None:
        if not self._operation_lock.acquire(blocking=False):
            raise RuntimeError("Outra operação ainda está em andamento.")
        with self._lock:
            self._status = status
            self._status_message = message
        try:
            work()
        except Exception as exc:
            with self._lock:
                self._status = "error"
                self._status_message = str(exc)
            self._append_log(f"ERRO: {exc}")
            raise
        else:
            with self._lock:
                self._status = "ready"
        finally:
            self._operation_lock.release()

    def _append_log(self, message: str) -> None:
        with self._lock:
            self._logs.append({"time": time.strftime("%H:%M:%S"), "message": message})


class SaveManagerWebServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, address: tuple[str, int], service: SaveManagerWebService) -> None:
        self.service = service
        super().__init__(address, SaveManagerWebHandler)


class SaveManagerWebHandler(BaseHTTPRequestHandler):
    server: SaveManagerWebServer

    STATIC_FILES = {
        "/": (WEB_ROOT / "index.html", "text/html; charset=utf-8"),
        "/index.html": (WEB_ROOT / "index.html", "text/html; charset=utf-8"),
        "/styles.css": (WEB_ROOT / "styles.css", "text/css; charset=utf-8"),
        "/app.js": (WEB_ROOT / "app.js", "text/javascript; charset=utf-8"),
        "/vendor/lucide.min.js": (WEB_ROOT / "vendor" / "lucide.min.js", "text/javascript; charset=utf-8"),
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
            if path == "/api/devices/refresh":
                payload = self.server.service.refresh_devices()
            elif path == "/api/generate":
                payload = self.server.service.generate(body)
            elif path == "/api/backup":
                payload = self.server.service.backup(body)
            elif path == "/api/apply":
                payload = self.server.service.apply(body)
            elif path == "/api/logs/clear":
                payload = self.server.service.clear_logs()
            else:
                self._send_json(HTTPStatus.NOT_FOUND, {"error": "Rota inexistente."})
                return
            self._send_json(HTTPStatus.OK, payload)
        except (ValueError, RuntimeError) as exc:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": str(exc), "state": self.server.service.snapshot()})
        except json.JSONDecodeError:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": "JSON inválido."})
        except Exception as exc:  # Preserve a useful error for ADB and filesystem failures.
            self._send_json(HTTPStatus.INTERNAL_SERVER_ERROR, {"error": str(exc), "state": self.server.service.snapshot()})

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
            # Closing or reloading the browser can cancel an in-flight ADB refresh.
            return

    def log_message(self, _format: str, *_args: object) -> None:
        return


def main() -> int:
    parser = argparse.ArgumentParser(description="Shadow Fight 2 — Save Manager Web")
    parser.add_argument("--web-host", default=DEFAULT_WEB_HOST)
    parser.add_argument("--web-port", type=int, default=DEFAULT_WEB_PORT)
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()
    if args.web_host not in {"127.0.0.1", "localhost"}:
        parser.error("O Save Manager web só pode escutar no computador local.")

    service = SaveManagerWebService()
    server = SaveManagerWebServer((args.web_host, args.web_port), service)
    url = f"http://{args.web_host}:{server.server_address[1]}/"
    if not args.no_browser:
        threading.Timer(0.3, lambda: webbrowser.open(url)).start()
    print(f"Save Manager web disponível em {url}")
    try:
        server.serve_forever(poll_interval=0.25)
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
