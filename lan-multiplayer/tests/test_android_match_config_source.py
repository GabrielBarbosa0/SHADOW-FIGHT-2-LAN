from __future__ import annotations

import unittest
from pathlib import Path


SOURCE = (
    Path(__file__).parents[1]
    / "lan_bridge"
    / "android"
    / "src"
    / "com"
    / "sf2"
    / "lan"
    / "LanMatchConfig.java"
).read_text(encoding="utf-8")


class AndroidMatchConfigSourceTests(unittest.TestCase):
    def test_version_three_decodes_all_eight_equipment_fields(self) -> None:
        self.assertIn("private static final int ITEM_FIELD_COUNT = 8;", SOURCE)
        self.assertIn("int[] sizes = new int[ITEM_FIELD_COUNT];", SOURCE)
        self.assertIn("String[] fields = new String[ITEM_FIELD_COUNT];", SOURCE)
        self.assertIn(
            "new LanEquipmentPreset(fields[4], fields[5], fields[6], fields[7])",
            SOURCE,
        )


if __name__ == "__main__":
    unittest.main()
