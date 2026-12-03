from __future__ import annotations

import importlib.util
import json
import unittest
from pathlib import Path

from lan_bridge.equipment import (
    ACTS_1_TO_3_ARMOR_IDS,
    ACTS_1_TO_3_HELM_IDS,
    ACTS_1_TO_3_WEAPON_IDS,
    CATALOG_ONLY_ACTS_1_TO_3_IDS,
    EXPANDED_ARMOR_IDS,
    EXPANDED_HELM_IDS,
    EXPANDED_WEAPON_IDS,
    EXPERIMENTAL_ARMOR_IDS,
    EXPERIMENTAL_HELM_IDS,
    EXPERIMENTAL_MAGIC_IDS,
    EXPERIMENTAL_WEAPON_IDS,
    VALIDATED_ARMOR_IDS,
    VALIDATED_HELM_IDS,
    VALIDATED_WEAPON_IDS,
)


ROOT = Path(__file__).resolve().parents[1]
REPOSITORY_ROOT = ROOT.parent
INVENTORY_PATH = ROOT / "lan_bridge" / "data" / "equipment-inventory.json"
JAVA_CATALOG_PATH = (
    ROOT
    / "lan_bridge"
    / "android"
    / "src"
    / "com"
    / "sf2"
    / "lan"
    / "LanEquipmentPreset.java"
)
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
        expected = VALIDATED_WEAPON_IDS | VALIDATED_ARMOR_IDS | VALIDATED_HELM_IDS
        self.assertEqual(approved_ids, expected)
        self.assertEqual(
            {item["id"] for item in self.items if item["lan"]["randomPool"]},
            expected,
        )

    def test_expanded_pool_is_explicitly_experimental(self) -> None:
        experimental = (
            EXPERIMENTAL_WEAPON_IDS
            | EXPERIMENTAL_ARMOR_IDS
            | EXPERIMENTAL_HELM_IDS
            | EXPERIMENTAL_MAGIC_IDS
        )
        expanded = (
            EXPANDED_WEAPON_IDS
            | EXPANDED_ARMOR_IDS
            | EXPANDED_HELM_IDS
            | EXPERIMENTAL_MAGIC_IDS
        )
        self.assertEqual(
            {
                item["id"]
                for item in self.items
                if item["lan"]["status"] == "experimental"
            },
            experimental,
        )
        self.assertEqual(
            {item["id"] for item in self.items if item["lan"]["expandedPool"]},
            expanded,
        )
        self.assertTrue(all(
            not item["lan"]["randomPool"]
            for item in self.items
            if item["id"] in experimental
        ))
        by_id = {item["id"]: item for item in self.items}
        for item_id in experimental:
            self.assertIsNotNone(by_id[item_id]["wiki"])
            self.assertNotIn("wiki-derived-id-unverified", by_id[item_id]["flags"])
            if item_id in CATALOG_ONLY_ACTS_1_TO_3_IDS:
                self.assertEqual(by_id[item_id]["sourceOccurrences"], 0)
                self.assertIn("runtime-presence-unconfirmed", by_id[item_id]["flags"])
            else:
                self.assertGreater(by_id[item_id]["sourceOccurrences"], 0)

    def test_expanded_pool_contains_every_shop_item_from_acts_one_to_three(self) -> None:
        self.assertEqual(len(ACTS_1_TO_3_WEAPON_IDS), 30)
        self.assertEqual(len(ACTS_1_TO_3_ARMOR_IDS), 27)
        self.assertEqual(len(ACTS_1_TO_3_HELM_IDS), 26)
        expanded_ids = {
            item["id"] for item in self.items if item["lan"]["expandedPool"]
        }
        self.assertTrue(ACTS_1_TO_3_WEAPON_IDS <= expanded_ids)
        self.assertTrue(ACTS_1_TO_3_ARMOR_IDS <= expanded_ids)
        self.assertTrue(ACTS_1_TO_3_HELM_IDS <= expanded_ids)

    def test_switch_only_shop_items_are_not_in_acts_one_to_three_pool(self) -> None:
        switch_only_ids = {
            "WEAPON_HW17_DAGGERS",
            "WEAPON_NY18_MACE",
            "WEAPON_VAL18_PANDA",
            "ARMOR_NY18_MANTLE",
            "ARMOR_VAL18_HOODIE",
            "ARMOR_HW17_CLOAK",
            "ARMOR_CHNY18_TRADITIONAL",
            "HELM_CHNY18_TRADITIONAL",
            "HELM_NY18_HAT",
            "HELM_VAL18_PANDA",
        }
        acts_pool = (
            ACTS_1_TO_3_WEAPON_IDS
            | ACTS_1_TO_3_ARMOR_IDS
            | ACTS_1_TO_3_HELM_IDS
        )
        self.assertTrue(switch_only_ids.isdisjoint(acts_pool))

    def test_python_and_android_accept_the_same_expanded_ids(self) -> None:
        source = JAVA_CATALOG_PATH.read_text(encoding="utf-8")
        expected = (
            EXPERIMENTAL_WEAPON_IDS
            | EXPERIMENTAL_ARMOR_IDS
            | EXPERIMENTAL_HELM_IDS
            | EXPERIMENTAL_MAGIC_IDS
        )
        for item_id in expected:
            self.assertIn(f'"{item_id}"', source)

    def test_unselected_magic_and_all_ranged_remain_blocked(self) -> None:
        for item in self.items:
            if item["category"] == "ranged" or (
                item["category"] == "magic" and item["id"] not in EXPERIMENTAL_MAGIC_IDS
            ):
                self.assertEqual(item["lan"]["status"], "blocked")
                self.assertFalse(item["lan"]["randomPool"])

    def test_wiki_only_candidates_are_never_enabled_implicitly(self) -> None:
        candidates = [
            item
            for item in self.items
            if "wiki-derived-id-unverified" in item["flags"]
        ]
        self.assertGreater(len(candidates), 0)
        for item in candidates:
            self.assertNotEqual(item["lan"]["status"], "approved")
            self.assertFalse(item["lan"]["randomPool"])
            self.assertEqual(item["sourceOccurrences"], 0)

    def test_unmapped_wiki_entries_remain_visible_in_inventory(self) -> None:
        unmapped = self.inventory["unmappedWikiEntries"]
        self.assertEqual(
            len(unmapped),
            self.inventory["statistics"]["wikiEntriesWithoutCandidateId"],
        )
        for entry in unmapped:
            self.assertIsNone(entry["candidateId"])
            self.assertTrue(entry["name"])
            self.assertTrue(entry["sourceUrl"])

    def test_special_edition_items_are_in_definitive_edition_scope(self) -> None:
        wiki = json.loads(
            (ROOT / "lan_bridge" / "data" / "equipment-wiki-catalog.json").read_text(
                encoding="utf-8"
            )
        )
        self.assertTrue(wiki["editionPolicy"]["specialEditionItemsAreInScope"])
        special_edition = [
            item for item in wiki["entries"] if "special-edition" in item["editionFlags"]
        ]
        self.assertGreater(len(special_edition), 0)
        self.assertTrue(
            all(item["definitiveEditionScope"] == "included" for item in special_edition)
        )

    def test_switch_only_items_are_out_of_scope_without_runtime_evidence(self) -> None:
        wiki = json.loads(
            (ROOT / "lan_bridge" / "data" / "equipment-wiki-catalog.json").read_text(
                encoding="utf-8"
            )
        )
        switch_only = [
            item
            for item in wiki["entries"]
            if item["editionFlags"] == ["nintendo-switch"]
        ]
        self.assertGreater(len(switch_only), 0)
        self.assertTrue(
            all(
                item["definitiveEditionScope"]
                == "out-of-scope-unless-runtime-confirmed"
                for item in switch_only
            )
        )


if __name__ == "__main__":
    unittest.main()
