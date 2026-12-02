from __future__ import annotations

import json
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DATA_ROOT = ROOT / "lan_bridge" / "data"


class EnchantmentCatalogTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.catalog = json.loads(
            (DATA_ROOT / "enchantment-catalog.json").read_text(encoding="utf-8")
        )
        cls.entries = cls.catalog["entries"]

    def test_enchantment_ids_are_unique(self) -> None:
        ids = [item["id"] for item in self.entries]
        self.assertEqual(len(ids), len(set(ids)))

    def test_frenzy_is_cataloged_and_blocked_for_lan(self) -> None:
        frenzy = next(item for item in self.entries if item["name"] == "Frenzy")
        self.assertEqual(frenzy["recipeType"], "medium")
        self.assertEqual(
            set(frenzy["applicableTo"]),
            {"weapon", "armor", "helm", "ranged", "magic"},
        )
        self.assertEqual(frenzy["lan"]["status"], "blocked")

    def test_equipment_references_only_cataloged_enchantments(self) -> None:
        known = {item["name"] for item in self.entries}
        equipment = json.loads(
            (DATA_ROOT / "equipment-wiki-catalog.json").read_text(encoding="utf-8")
        )
        referenced = {
            name
            for item in equipment["entries"]
            for name in item["enchantments"]
        }
        self.assertTrue(referenced)
        self.assertLessEqual(referenced, known)

    def test_all_enchantments_remain_disabled_in_lan(self) -> None:
        self.assertFalse(self.catalog["policy"]["lanEnchantmentsEnabled"])
        self.assertTrue(
            all(item["lan"]["status"] == "blocked" for item in self.entries)
        )


if __name__ == "__main__":
    unittest.main()
