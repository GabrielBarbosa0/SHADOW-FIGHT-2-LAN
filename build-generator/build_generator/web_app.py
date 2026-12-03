from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import threading
import time
import uuid
import webbrowser
from collections import deque
from dataclasses import dataclass
from datetime import datetime
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any, Callable
from urllib.parse import urlparse


APP_TITLE = "Shadow Fight 2 — Gerador de Build LAN"
DEFAULT_WEB_HOST = "127.0.0.1"
DEFAULT_WEB_PORT = 8768
MAX_REQUEST_SIZE = 65_536
EXPECTED_ORIGINAL_HASH = "09A5F4906FDE71BA734AB2282D5498C4D03DF9059D6355CA1E4B94CA8C570CCA"
BRIDGE_BASE_HASHES = {
    "F1848F599F188984CBA9F0760CF91908DE54DAF631341EE9A76A145DCD140727",
    "C9C9C7AF1235BB5BF2B42A16B376946D75655016EE32DB53F7EBEE74594CEE5C",
    "A5255F6033FD5FF8B954A60B9D1684607F5F75E5CC4E2B9CD18230D1A86DEB75",
}
CREATE_NO_WINDOW = 0x08000000 if os.name == "nt" else 0

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
DIST_DIRECTORY = REPOSITORY_ROOT / "dist"
BUILD_DIRECTORY = REPOSITORY_ROOT / "build" / "build-generator"
ORIGINAL_APK = REPOSITORY_ROOT / "game" / "Shadow Fight 2 DE" / "Shadow Fight 2_ DE.apk"
COMPLETE_SCRIPT = REPOSITORY_ROOT / "lan-multiplayer" / "scripts" / "build-lan-transport-apk.ps1"
REPACK_SCRIPT = REPOSITORY_ROOT / "lan-multiplayer" / "scripts" / "repack-lan-native.ps1"
WEB_ROOT = Path(__file__).resolve().parent / "web"
FONT_PATH = REPOSITORY_ROOT / "assets" / "fonts" / "sakkal-majalla-bold.ttf"
FAVICON_PATH = REPOSITORY_ROOT / "assets" / "icons" / "favicons" / "build-generator.svg"


@dataclass(frozen=True, slots=True)
class BuildPlan:
    prototype: int
    mode: str
    base_id: str
    base_path: Path
    output_path: Path
    work_path: Path
    command: tuple[str, ...]
    flags: tuple[str, ...]
    base_hash: str


def sha256_file(path: Path, chunk_size: int = 8 * 1024 * 1024) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while chunk := stream.read(chunk_size):
            digest.update(chunk)
    return digest.hexdigest().upper()


def prototype_from_name(name: str) -> int | None:
    match = re.search(r"prototype-(\d+)", name, re.IGNORECASE)
    return int(match.group(1)) if match else None


def output_name(prototype: int) -> str:
    return f"Shadow-Fight-2-Definitive-Edition-LAN-prototype-{prototype}.apk"


def list_dist_apks(directory: Path) -> list[Path]:
    if not directory.is_dir():
        return []
    return sorted(
        (path for path in directory.glob("*.apk") if path.is_file()),
        key=lambda path: (path.stat().st_mtime, path.name),
        reverse=True,
    )


def run_streaming_command(
    command: list[str], cwd: Path, on_line: Callable[[str], None]
) -> int:
    process = subprocess.Popen(
        command,
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
        creationflags=CREATE_NO_WINDOW,
    )
    assert process.stdout is not None
    for line in process.stdout:
        clean = line.strip()
        if clean:
            on_line(clean)
    return process.wait()


class BuildGeneratorService:
    """Validates and runs the repository build scripts without installing APKs."""

    def __init__(
        self,
        *,
        repository_root: Path = REPOSITORY_ROOT,
        dist_directory: Path | None = None,
        build_directory: Path | None = None,
        command_runner: Callable[[list[str], Path, Callable[[str], None]], int] = run_streaming_command,
        directory_opener: Callable[[Path], None] | None = None,
        hash_runner: Callable[[Path], str] = sha256_file,
    ) -> None:
        self.repository_root = repository_root.resolve()
        self.dist_directory = (dist_directory or self.repository_root / "dist").resolve()
        self.build_directory = (build_directory or self.repository_root / "build" / "build-generator").resolve()
        self.original_apk = self.repository_root / "game" / "Shadow Fight 2 DE" / "Shadow Fight 2_ DE.apk"
        self.complete_script = self.repository_root / "lan-multiplayer" / "scripts" / "build-lan-transport-apk.ps1"
        self.repack_script = self.repository_root / "lan-multiplayer" / "scripts" / "repack-lan-native.ps1"
        self.command_runner = command_runner
        self.directory_opener = directory_opener or self._default_open_directory
        self.hash_runner = hash_runner
        self._lock = threading.RLock()
        self._operation_lock = threading.Lock()
        self._thread: threading.Thread | None = None
        self._logs: deque[dict[str, str]] = deque(maxlen=300)
        self._status = "ready"
        self._status_message = "Gerador pronto para validar."
        self._progress = 0
        self._result: dict[str, Any] | None = None
        self._validation: dict[str, Any] | None = None
        self._append_log("Gerador web iniciado. Nenhum APK foi alterado.")

    @staticmethod
    def _default_open_directory(path: Path) -> None:
        path.mkdir(parents=True, exist_ok=True)
        if os.name == "nt":
            os.startfile(path)  # type: ignore[attr-defined]
        else:
            subprocess.Popen(["xdg-open", str(path)])

    def _append_log(self, message: str) -> None:
        with self._lock:
            self._logs.append({"time": time.strftime("%H:%M:%S"), "message": message})

    def _bases(self) -> list[dict[str, Any]]:
        bases: list[dict[str, Any]] = [{
            "id": "original",
            "name": "APK original — hash verificado",
            "file": self.original_apk.name,
            "kind": "original",
            "exists": self.original_apk.is_file(),
            "modes": ["complete"],
        }]
        for path in list_dist_apks(self.dist_directory):
            stat = path.stat()
            prototype = prototype_from_name(path.name)
            modes = ["native"]
            if prototype in {141, 146, 151}:
                modes.append("bridge")
            bases.append({
                "id": path.name,
                "name": f"Protótipo {prototype}" if prototype is not None else path.stem,
                "file": path.name,
                "kind": "dist",
                "exists": True,
                "modes": modes,
                "size_bytes": stat.st_size,
                "modified": datetime.fromtimestamp(stat.st_mtime).strftime("%d/%m/%Y %H:%M"),
            })
        return bases

    def snapshot(self) -> dict[str, Any]:
        with self._lock:
            bases = self._bases()
            prototypes = [prototype_from_name(base["file"]) for base in bases]
            suggested = max((value for value in prototypes if value is not None), default=217) + 1
            return {
                "status": self._status,
                "status_message": self._status_message,
                "progress": self._progress,
                "busy": self._operation_lock.locked(),
                "bases": bases,
                "suggested_prototype": suggested,
                "validation": dict(self._validation) if self._validation else None,
                "result": dict(self._result) if self._result else None,
                "logs": list(self._logs),
            }

    def _resolve_base(self, base_id: str) -> Path:
        if base_id == "original":
            return self.original_apk
        candidate = (self.dist_directory / base_id).resolve()
        if candidate.parent != self.dist_directory or candidate.suffix.lower() != ".apk":
            raise ValueError("A base deve ser um APK da pasta dist.")
        return candidate

    @staticmethod
    def _flag(payload: dict[str, Any], key: str, default: bool = False) -> bool:
        value = payload.get(key, default)
        if not isinstance(value, bool):
            raise ValueError(f"A opção {key} deve ser booleana.")
        return value

    def _dependencies(self, mode: str) -> list[Path | str]:
        local_app_data = os.environ.get("LOCALAPPDATA", "")
        sdk = Path(local_app_data) / "Android" / "Sdk"
        common: list[Path | str] = [
            self.repository_root / ".tools" / "shadow-fight-lan-debug.keystore",
            self.repository_root / ".tools" / "android-ndk-r30" / "toolchains" / "llvm" / "prebuilt" / "windows-x86_64" / "bin" / "aarch64-linux-android24-clang.cmd",
            sdk / "build-tools" / "36.1.0" / "zipalign.exe",
            sdk / "build-tools" / "36.1.0" / "apksigner.bat",
        ]
        if mode in {"complete", "bridge"}:
            common.extend([sdk / "platforms" / "android-36.1" / "android.jar", sdk / "build-tools" / "36.1.0" / "d8.bat"])
        if mode == "complete":
            common.append(self.repository_root / ".tools" / "apktool_3.0.3.jar")
        return common

    def validate(self, payload: dict[str, Any]) -> BuildPlan:
        try:
            prototype = int(payload.get("prototype"))
        except (TypeError, ValueError) as exc:
            raise ValueError("Informe um número de protótipo válido.") from exc
        if not 1 <= prototype <= 9999:
            raise ValueError("O protótipo deve ficar entre 1 e 9999.")
        mode = str(payload.get("mode", "")).strip()
        if mode not in {"complete", "native", "bridge"}:
            raise ValueError("Tipo de build inválido.")
        base_id = str(payload.get("base_id", "")).strip()
        base_path = self._resolve_base(base_id)
        if not base_path.is_file():
            raise ValueError("APK-base não encontrado.")
        if mode == "complete" and base_id != "original":
            raise ValueError("A build completa deve partir do APK original verificado.")
        if mode != "complete" and base_id == "original":
            raise ValueError("Escolha uma build de dist para o repack incremental.")
        output_path = (self.dist_directory / output_name(prototype)).resolve()
        if output_path.parent != self.dist_directory:
            raise ValueError("Caminho de saída inválido.")
        if output_path.exists():
            raise ValueError(f"A saída já existe e não será substituída: {output_path.name}")
        base_hash = self.hash_runner(base_path)
        if mode == "complete" and base_hash != EXPECTED_ORIGINAL_HASH:
            raise ValueError("O APK original não corresponde ao SHA-256 homologado.")
        if mode == "bridge" and base_hash not in BRIDGE_BASE_HASHES:
            raise ValueError("Esta base não é homologada para reconstrução da bridge.")
        missing = [str(item) for item in self._dependencies(mode) if isinstance(item, Path) and not item.is_file()]
        powershell = shutil.which("powershell.exe") or shutil.which("powershell")
        for executable in ("java", "javac", "jar"):
            if shutil.which(executable) is None:
                missing.append(executable)
        if not powershell:
            missing.append("powershell.exe")
        script = self.complete_script if mode == "complete" else self.repack_script
        if not script.is_file():
            missing.append(str(script))
        if missing:
            raise RuntimeError("Dependências ausentes: " + ", ".join(missing))

        work_path = self.build_directory / f"prototype-{prototype}-{uuid.uuid4().hex[:8]}"
        command = [str(powershell), "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(script)]
        if mode == "complete":
            command += ["-SourceApk", str(base_path)]
        else:
            command += ["-BaseApk", str(base_path)]
            if mode == "bridge":
                command.append("-RebuildBridge")
        # Both repository scripts resolve these two arguments relative to their
        # current directory. Passing an absolute Windows path through Join-Path
        # produces an invalid path such as ``D:\repo\D:\repo\...``.
        relative_work = os.path.relpath(work_path, self.repository_root)
        relative_output = os.path.relpath(output_path, self.repository_root)
        command += ["-WorkingDirectory", relative_work, "-OutputApk", relative_output]

        flags: list[str] = []
        flag_map = {
            "health": "-ExperimentalHealthAuthority",
            "model": "-ExperimentalModelTranslation",
            "trace_combat": "-TraceCombat",
            "trace_spatial": "-TraceSpatial",
            "trace_action": "-TraceActionPhase",
            "remote_ai": "-AllowRemoteAiForDiagnostics",
            "trace_floats": "-TraceAllFighterFloats",
        }
        for key, switch in flag_map.items():
            if self._flag(payload, key, key in {"health", "model"}):
                command.append(switch)
                flags.append(switch)
        return BuildPlan(prototype, mode, base_id, base_path, output_path, work_path, tuple(command), tuple(flags), base_hash)

    def validate_and_snapshot(self, payload: dict[str, Any]) -> dict[str, Any]:
        if self._operation_lock.locked():
            raise RuntimeError("Uma build ainda está em andamento.")
        plan = self.validate(payload)
        with self._lock:
            self._status = "validated"
            self._status_message = "Ambiente e configuração validados."
            self._progress = 0
            self._validation = {
                "prototype": plan.prototype,
                "mode": plan.mode,
                "base": plan.base_path.name,
                "base_hash": plan.base_hash,
                "output": plan.output_path.name,
                "flags": list(plan.flags),
            }
            self._append_log("Pré-validação concluída: base, dependências, perfil e saída aprovados.")
        return self.snapshot()

    def start_build(self, payload: dict[str, Any]) -> dict[str, Any]:
        if payload.get("confirmed") is not True:
            raise ValueError("A geração exige confirmação explícita.")
        plan = self.validate(payload)
        if not self._operation_lock.acquire(blocking=False):
            raise RuntimeError("Outra build ainda está em andamento.")
        with self._lock:
            self._status = "building"
            self._status_message = "Gerando nova build..."
            self._progress = 4
            self._result = None
            self._logs.clear()
            self._append_log(f"Base: {plan.base_path.name}")
            self._append_log(f"Saída: {plan.output_path.name}")
            self._append_log("Flags: " + (", ".join(plan.flags) if plan.flags else "nenhuma"))
        self._thread = threading.Thread(target=self._worker, args=(plan,), name="sf2-build-generator", daemon=True)
        self._thread.start()
        return self.snapshot()

    def _worker(self, plan: BuildPlan) -> None:
        try:
            self.dist_directory.mkdir(parents=True, exist_ok=True)
            self.build_directory.mkdir(parents=True, exist_ok=True)
            code = self.command_runner(list(plan.command), self.repository_root, self._on_process_line)
            if code != 0:
                raise RuntimeError(f"O script de build terminou com código {code}.")
            if not plan.output_path.is_file():
                raise RuntimeError("O script terminou sem criar o APK esperado.")
            result_hash = self.hash_runner(plan.output_path)
            with self._lock:
                self._status = "success"
                self._status_message = "Build criada e assinatura verificada."
                self._progress = 100
                self._result = {"file": plan.output_path.name, "sha256": result_hash, "prototype": plan.prototype}
                self._append_log(f"SHA-256: {result_hash}")
                self._append_log("Build concluída. Nenhuma instalação foi executada.")
        except Exception as exc:
            with self._lock:
                self._status = "error"
                self._status_message = str(exc)
                self._append_log(f"ERRO: {exc}")
        finally:
            self._operation_lock.release()

    def _on_process_line(self, line: str) -> None:
        with self._lock:
            self._progress = min(92, self._progress + 3)
            self._status_message = line
            self._append_log(line)

    def wait_for_build(self, timeout: float = 10.0) -> bool:
        thread = self._thread
        if thread is None:
            return True
        thread.join(timeout)
        return not thread.is_alive()

    def open_dist(self) -> dict[str, Any]:
        self.directory_opener(self.dist_directory)
        self._append_log("Pasta dist aberta pelo usuário.")
        return self.snapshot()


class BuildGeneratorWebServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, address: tuple[str, int], service: BuildGeneratorService) -> None:
        self.service = service
        super().__init__(address, BuildGeneratorWebHandler)


class BuildGeneratorWebHandler(BaseHTTPRequestHandler):
    server: BuildGeneratorWebServer
    STATIC_FILES = {
        "/": (WEB_ROOT / "index.html", "text/html; charset=utf-8"),
        "/index.html": (WEB_ROOT / "index.html", "text/html; charset=utf-8"),
        "/styles.css": (WEB_ROOT / "styles.css", "text/css; charset=utf-8"),
        "/app.js": (WEB_ROOT / "app.js", "text/javascript; charset=utf-8"),
        "/vendor/lucide.min.js": (WEB_ROOT / "vendor" / "lucide.min.js", "text/javascript; charset=utf-8"),
        "/favicon.svg": (FAVICON_PATH, "image/svg+xml"),
        "/assets/fonts/sakkal-majalla-bold.ttf": (FONT_PATH, "font/ttf"),
    }

    def do_GET(self) -> None:  # noqa: N802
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

    def do_POST(self) -> None:  # noqa: N802
        if not self._is_local_origin():
            self._send_json(HTTPStatus.FORBIDDEN, {"error": "Origem não autorizada."})
            return
        path = urlparse(self.path).path
        try:
            body = self._read_json()
            if path == "/api/validate":
                payload, status = self.server.service.validate_and_snapshot(body), HTTPStatus.OK
            elif path == "/api/build":
                payload, status = self.server.service.start_build(body), HTTPStatus.ACCEPTED
            elif path == "/api/open-dist":
                payload, status = self.server.service.open_dist(), HTTPStatus.OK
            else:
                self._send_json(HTTPStatus.NOT_FOUND, {"error": "Rota inexistente."})
                return
            self._send_json(status, payload)
        except (ValueError, RuntimeError) as exc:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": str(exc), "state": self.server.service.snapshot()})
        except json.JSONDecodeError:
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": "JSON inválido."})
        except Exception as exc:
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
        parser.error("O gerador web só pode escutar no computador local.")
    service = BuildGeneratorService()
    server = BuildGeneratorWebServer((args.web_host, args.web_port), service)
    url = f"http://{args.web_host}:{server.server_address[1]}/"
    if not args.no_browser:
        threading.Timer(0.3, lambda: webbrowser.open(url)).start()
    print(f"Gerador de build LAN disponível em {url}")
    try:
        server.serve_forever(poll_interval=0.25)
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
