from __future__ import annotations

import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from save_manager.adb_client import Device
from save_manager.web_app import SaveManagerWebService, config_from_json


def complete_config() -> dict[str, object]:
    return {
        "base_profile": "fresh",
        "level": 52,
        "rich_money": True,
        "money": 6_144_458_734_554,
        "rich_gems": True,
        "gems": 10_000_000_000_035,
        "unlimited_energy": True,
        "rich_orbs": True,
        "orbs": 2_147_000_000,
        "equipment": "shogun",
    }


class FakeAdbClient:
    def __init__(self, root: Path) -> None:
        self.root = root
        self.log = lambda _message: None
        self.applied: tuple[str, Path] | None = None

    def devices(self) -> list[Device]:
        return [Device("127.0.0.1:5555", "MuMu Player")]

    def backup(self, serial: str, _backup_root: Path) -> Path:
        destination = self.root / "manual-backup"
        destination.mkdir(exist_ok=True)
        self.log(f"Backup de {serial}")
        return destination

    def apply_save(self, serial: str, save_path: Path, _backup_root: Path) -> Path:
        self.applied = (serial, save_path)
        destination = self.root / "automatic-backup"
        destination.mkdir(exist_ok=True)
        self.log(f"Aplicacao em {serial}")
        return destination


class WebConfigurationTests(unittest.TestCase):
    def test_json_configuration_maps_to_existing_save_model(self) -> None:
        config = config_from_json(complete_config())
        self.assertEqual(config.level, 52)
        self.assertEqual(config.equipment, "shogun")
        self.assertTrue(config.unlimited_energy)

    def test_json_configuration_rejects_non_boolean_switches(self) -> None:
        payload = complete_config()
        payload["rich_money"] = "true"
        with self.assertRaisesRegex(ValueError, "verdadeiro ou falso"):
            config_from_json(payload)


class WebServiceTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.adb = FakeAdbClient(self.root)
        self.service = SaveManagerWebService(self.adb)  # type: ignore[arg-type]
        self.service.refresh_devices()

    def test_generate_uses_real_generator_and_returns_validated_summary(self) -> None:
        output = self.root / "generated" / "users.xml"
        with patch("save_manager.web_app.GENERATED_SAVE", output):
            state = self.service.generate(complete_config())

        self.assertTrue(output.is_file())
        self.assertEqual(state["summary"]["level"], 52)
        self.assertEqual(state["summary"]["weapon"], "WEAPON_SHOGUN_KATANA")
        self.assertEqual(len(state["summary"]["sha256"]), 64)

    def test_apply_requires_explicit_confirmation(self) -> None:
        with self.assertRaisesRegex(ValueError, "confirmacao|confirmação"):
            self.service.apply({
                "confirmed": False,
                "serial": "127.0.0.1:5555",
                "config": complete_config(),
            })

    def test_apply_regenerates_validates_and_delegates_to_safe_adb_flow(self) -> None:
        output = self.root / "generated" / "users.xml"
        payload = {
            "confirmed": True,
            "serial": "127.0.0.1:5555",
            "config": complete_config(),
        }
        with patch("save_manager.web_app.GENERATED_SAVE", output):
            state = self.service.apply(payload)

        self.assertEqual(self.adb.applied, ("127.0.0.1:5555", output))
        self.assertIn("automatic-backup", state["backup_path"])
        self.assertEqual(state["summary"]["level"], 52)


if __name__ == "__main__":
    unittest.main()
