from __future__ import annotations

import importlib.util
import json
import unittest
from pathlib import Path

from lan_bridge.equipment import (
    ALLOWED_ARMOR_IDS,
    ALLOWED_HELM_IDS,
    ALLOWED_WEAPON_IDS,
)


ROOT = Path(__file__).resolve().parents[1]
REPOSITORY_ROOT = ROOT.parent
INVENTORY_PATH = ROOT / "lan_bridge" / "data" / "equipment-inventory.json"
SOURCE_PATH = REPOSITORY_ROOT / "save-manager" / "saves" / "titan-complete" / "users.xml"
GENERATOR_PATH = ROOT / "scripts" / "build-equipment-inventory.py"


def load_generator():
    spec = importlib.util.spec_from_file_location("build_equipment_inventory", GENERATOR_PATH)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class EquipmentInventoryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.inventory = json.loads(INVENTORY_PATH.read_text(encoding="utf-8"))
        cls.items = cls.inventory["items"]

    def test_inventory_matches_canonical_source(self) -> None:
        generated = load_generator().build_inventory(SOURCE_PATH)
        self.assertEqual(self.inventory["statistics"], generated["statistics"])
        self.assertEqual(self.items, generated["items"])

    def test_ids_are_unique_and_sorted(self) -> None:
        item_ids = [item["id"] for item in self.items]
        self.assertEqual(len(item_ids), len(set(item_ids)))
        self.assertEqual(item_ids, sorted(item_ids))

    def test_only_current_allowlist_is_approved_for_random_pool(self) -> None:
        approved_ids = {
            item["id"]
            for item in self.items
            if item["lan"]["status"] == "approved"
        }
        expected = ALLOWED_WEAPON_IDS | ALLOWED_ARMOR_IDS | ALLOWED_HELM_IDS
        self.assertEqual(approved_ids, expected)
        self.assertEqual(
            {item["id"] for item in self.items if item["lan"]["randomPool"]},
            expected,
        )

    def test_magic_and_ranged_remain_blocked(self) -> None:
        for item in self.items:
            if item["category"] in {"magic", "ranged"}:
                self.assertEqual(item["lan"]["status"], "blocked")
                self.assertFalse(item["lan"]["randomPool"])


if __name__ == "__main__":
    unittest.main()
