from __future__ import annotations

import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from build_generator.web_app import BRIDGE_BASE_HASHES, EXPECTED_ORIGINAL_HASH, BuildGeneratorService


class BuildGeneratorTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.dist = self.root / "dist"
        self.original = self.root / "game" / "Shadow Fight 2 DE" / "Shadow Fight 2_ DE.apk"
        self.original.parent.mkdir(parents=True)
        self.original.write_bytes(b"original")
        self.dist.mkdir()
        (self.root / "lan-multiplayer" / "scripts").mkdir(parents=True)
        (self.root / "lan-multiplayer" / "scripts" / "build-lan-transport-apk.ps1").write_text("# test", encoding="utf-8")
        (self.root / "lan-multiplayer" / "scripts" / "repack-lan-native.ps1").write_text("# test", encoding="utf-8")
        self.local_app_data = self.root / "local"
        dependencies = [
            self.root / ".tools" / "shadow-fight-lan-debug.keystore",
            self.root / ".tools" / "android-ndk-r30" / "toolchains" / "llvm" / "prebuilt" / "windows-x86_64" / "bin" / "aarch64-linux-android24-clang.cmd",
            self.root / ".tools" / "apktool_3.0.3.jar",
            self.local_app_data / "Android" / "Sdk" / "build-tools" / "36.1.0" / "zipalign.exe",
            self.local_app_data / "Android" / "Sdk" / "build-tools" / "36.1.0" / "apksigner.bat",
            self.local_app_data / "Android" / "Sdk" / "build-tools" / "36.1.0" / "d8.bat",
            self.local_app_data / "Android" / "Sdk" / "platforms" / "android-36.1" / "android.jar",
        ]
        for path in dependencies:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"tool")
        self.addCleanup(self.temporary.cleanup)

    def hash_runner(self, path: Path) -> str:
        if path == self.original:
            return EXPECTED_ORIGINAL_HASH
        if path.name.startswith("bridge"):
            return next(iter(BRIDGE_BASE_HASHES))
        return "A" * 64

    def service(self, **kwargs: object) -> BuildGeneratorService:
        return BuildGeneratorService(
            repository_root=self.root,
            dist_directory=self.dist,
            build_directory=self.root / "build" / "build-generator",
            hash_runner=self.hash_runner,
            **kwargs,
        )

    @patch.dict(os.environ, {"LOCALAPPDATA": ""})
    def test_snapshot_lists_original_and_suggests_next_prototype(self) -> None:
        apk = self.dist / "Shadow-Fight-2-Definitive-Edition-LAN-prototype-220.apk"
        apk.write_bytes(b"base")
        state = self.service().snapshot()
        self.assertEqual(state["bases"][0]["id"], "original")
        self.assertEqual(state["suggested_prototype"], 221)

    @patch("build_generator.web_app.shutil.which", return_value="C:/tools/tool.exe")
    def test_complete_plan_preserves_checkpoint_flags(self, _which: object) -> None:
        with patch.dict(os.environ, {"LOCALAPPDATA": str(self.local_app_data)}):
            plan = self.service().validate({
                "base_id": "original", "mode": "complete", "prototype": 218,
                "health": True, "model": True, "trace_spatial": True,
            })
        self.assertIn("-ExperimentalHealthAuthority", plan.command)
        self.assertIn("-ExperimentalModelTranslation", plan.command)
        self.assertIn("-TraceSpatial", plan.command)
        self.assertEqual(plan.output_path.parent, self.dist)

    @patch("build_generator.web_app.shutil.which", return_value="C:/tools/tool.exe")
    def test_bridge_rejects_unapproved_base_hash(self, _which: object) -> None:
        apk = self.dist / "prototype-217.apk"
        apk.write_bytes(b"base")
        with patch.dict(os.environ, {"LOCALAPPDATA": str(self.local_app_data)}):
            with self.assertRaisesRegex(ValueError, "não é homologada"):
                self.service().validate({"base_id": apk.name, "mode": "bridge", "prototype": 218})

    def test_build_requires_explicit_confirmation(self) -> None:
        with self.assertRaisesRegex(ValueError, "confirmação explícita"):
            self.service().start_build({"confirmed": False})

    @patch("build_generator.web_app.shutil.which", return_value="C:/tools/tool.exe")
    def test_successful_worker_creates_new_output_without_installing(self, _which: object) -> None:
        calls: list[list[str]] = []
        def runner(command: list[str], _cwd: Path, on_line: object) -> int:
            calls.append(command)
            output = (_cwd / command[command.index("-OutputApk") + 1]).resolve()
            output.parent.mkdir(parents=True, exist_ok=True)
            output.write_bytes(b"generated")
            on_line("Assinatura verificada")  # type: ignore[operator]
            return 0
        with patch.dict(os.environ, {"LOCALAPPDATA": str(self.local_app_data)}):
            service = self.service(command_runner=runner)
            service.start_build({
                "confirmed": True, "base_id": "original", "mode": "complete",
                "prototype": 218, "health": True, "model": True,
            })
            self.assertTrue(service.wait_for_build(2))
        state = service.snapshot()
        self.assertEqual(state["status"], "success")
        self.assertTrue((self.dist / "Shadow-Fight-2-Definitive-Edition-LAN-prototype-218.apk").is_file())
        self.assertFalse(any("adb" in part.lower() for part in calls[0]))

    @patch("build_generator.web_app.shutil.which", return_value="C:/tools/tool.exe")
    def test_script_work_and_output_paths_are_relative_to_repository(self, _which: object) -> None:
        with patch.dict(os.environ, {"LOCALAPPDATA": str(self.local_app_data)}):
            plan = self.service().validate({
                "base_id": "original", "mode": "complete", "prototype": 218,
            })
        work_argument = plan.command[plan.command.index("-WorkingDirectory") + 1]
        output_argument = plan.command[plan.command.index("-OutputApk") + 1]
        self.assertFalse(Path(work_argument).is_absolute())
        self.assertFalse(Path(output_argument).is_absolute())

    def test_open_dist_uses_only_configured_directory(self) -> None:
        opened: list[Path] = []
        self.service(directory_opener=opened.append).open_dist()
        self.assertEqual(opened, [self.dist])


if __name__ == "__main__":
    unittest.main()
