from __future__ import annotations

import subprocess
import tempfile
import unittest
from pathlib import Path

from mumu_installer.web_app import MUMU_SERIALS, MuMuInstallerWebService, list_builds


class FakeCommandRunner:
    def __init__(self, *, second_connected: bool = True) -> None:
        self.second_connected = second_connected
        self.calls: list[list[str]] = []

    def __call__(self, arguments: list[str], timeout: int = 30) -> subprocess.CompletedProcess[str]:
        self.calls.append(arguments)
        if arguments[-1] == "devices":
            rows = ["List of devices attached", f"{MUMU_SERIALS[0]}\tdevice"]
            if self.second_connected:
                rows.append(f"{MUMU_SERIALS[1]}\tdevice")
            return subprocess.CompletedProcess(arguments, 0, "\n".join(rows) + "\n", "")
        if "install" in arguments:
            return subprocess.CompletedProcess(arguments, 0, "Success\n", "")
        if "dumpsys" in arguments:
            return subprocess.CompletedProcess(
                arguments,
                0,
                "versionName=1.0.5\nlastUpdateTime=2026-12-02 10:00:00\n",
                "",
            )
        raise AssertionError(f"Comando inesperado: {arguments}")


class MuMuInstallerWebTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.dist = self.root / "dist"
        self.dist.mkdir()
        self.adb = self.root / "adb.exe"
        self.adb.write_bytes(b"")

    def _apk(self, name: str, size: int, timestamp: float) -> Path:
        path = self.dist / name
        path.write_bytes(b"x" * size)
        path.touch()
        path.chmod(0o644)
        import os

        os.utime(path, (timestamp, timestamp))
        return path

    def test_builds_are_sorted_newest_first(self) -> None:
        older = self._apk("shadow-fight-2-lan-prototype-210.apk", 10, 1000)
        newer = self._apk("shadow-fight-2-lan-prototype-211.apk", 20, 2000)

        builds = list_builds(self.dist)

        self.assertEqual([build.path for build in builds], [newer, older])
        self.assertEqual(builds[0].build_name, "Protótipo 211")

    def test_install_uses_only_two_allowed_serials_and_preserving_flags(self) -> None:
        apk = self._apk("shadow-fight-2-lan-prototype-217.apk", 128, 2000)
        runner = FakeCommandRunner()
        service = MuMuInstallerWebService(
            dist_directory=self.dist,
            adb=self.adb,
            command_runner=runner,
        )

        service.start_install({"confirmed": True, "build_id": apk.name})
        self.assertTrue(service.wait_for_install(2.0))
        state = service.snapshot()

        self.assertEqual(state["status"], "success")
        self.assertEqual(state["install"]["progress"], 100)
        install_calls = [call for call in runner.calls if "install" in call]
        self.assertEqual(len(install_calls), 2)
        self.assertEqual([call[2] for call in install_calls], list(MUMU_SERIALS))
        for call in install_calls:
            self.assertIn("-r", call)
            self.assertIn("-d", call)
            self.assertEqual(Path(call[-1]), apk)

    def test_install_requires_explicit_confirmation(self) -> None:
        apk = self._apk("shadow-fight-2-lan-prototype-217.apk", 128, 2000)
        service = MuMuInstallerWebService(
            dist_directory=self.dist,
            adb=self.adb,
            command_runner=FakeCommandRunner(),
        )

        with self.assertRaisesRegex(ValueError, "confirmação explícita"):
            service.start_install({"confirmed": False, "build_id": apk.name})

    def test_install_rejects_when_second_mumu_is_offline(self) -> None:
        apk = self._apk("shadow-fight-2-lan-prototype-217.apk", 128, 2000)
        service = MuMuInstallerWebService(
            dist_directory=self.dist,
            adb=self.adb,
            command_runner=FakeCommandRunner(second_connected=False),
        )

        with self.assertRaisesRegex(RuntimeError, MUMU_SERIALS[1]):
            service.start_install({"confirmed": True, "build_id": apk.name})


if __name__ == "__main__":
    unittest.main()
