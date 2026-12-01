from __future__ import annotations

import unittest
from pathlib import Path


SOURCE = (
    Path(__file__).parents[1]
    / "lan_bridge"
    / "android"
    / "native"
    / "sf2_lan_hook.c"
).read_text(encoding="utf-8")


class NativeSaveIsolationSourceTests(unittest.TestCase):
    def test_campaign_counter_writer_is_hooked(self) -> None:
        self.assertIn(
            "#define RVA_XML_ATTRIBUTE_SET_VALUE 0x38B715Cu", SOURCE
        )
        self.assertIn(
            "{RVA_XML_ATTRIBUTE_SET_VALUE,\n"
            "            hooked_xml_attribute_set_value,",
            SOURCE,
        )

    def test_campaign_counters_are_suppressed_only_in_active_lan_fight(self) -> None:
        hook_start = SOURCE.index("static void hooked_xml_attribute_set_value")
        hook_end = SOURCE.index("\n}\n", hook_start)
        hook = SOURCE[hook_start:hook_end]

        self.assertIn("independent_arena", hook)
        self.assertIn("lan_fight_active", hook)
        self.assertIn('strcmp(name, "CurrentValue") == 0', hook)
        self.assertIn(
            "original_xml_attribute_set_value(",
            hook,
        )

    def test_only_counter_value_attribute_is_filtered(self) -> None:
        hook_start = SOURCE.index("static void hooked_xml_attribute_set_value")
        hook_end = SOURCE.index("\n}\n", hook_start)
        hook = SOURCE[hook_start:hook_end]
        self.assertIn('strcmp(name, "CurrentValue") == 0', hook)
        self.assertIn("XmlAttribute.name (XmlName) is +0x18", hook)
        self.assertIn("original_xml_attribute_set_value(", hook)

    def test_rewards_and_quests_bypass_is_always_registered(self) -> None:
        hooks_start = SOURCE.index("struct hook_spec")
        hooks_end = SOURCE.index("const size_t count", hooks_start)
        hooks = SOURCE[hooks_start:hooks_end]

        self.assertIn("{0x34E80B8u, hooked_combat_match_finish", hooks)
        self.assertIn("{0x33BAAD4u, hooked_arena_settlement", hooks)
        self.assertIn("{0x34F4B5Cu, hooked_combat_result_ready", hooks)

        match_start = SOURCE.index("static void hooked_combat_match_finish")
        match_end = SOURCE.index("\n}\n", match_start)
        match = SOURCE[match_start:match_end]
        self.assertIn("independent ? false : run_quests", match)
        self.assertIn("arena_settling_fight = fight", match)


if __name__ == "__main__":
    unittest.main()
