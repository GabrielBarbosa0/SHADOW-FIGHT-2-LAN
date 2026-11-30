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


class NativeSessionLifecycleSourceTests(unittest.TestCase):
    def test_equipment_lock_outlives_transport_session(self) -> None:
        helper_start = SOURCE.index("static bool lan_equipment_lock_active(void)")
        helper_end = SOURCE.index("\n}\n", helper_start)
        helper = SOURCE[helper_start:helper_end]

        self.assertIn("constructing_lan_fight", helper)
        self.assertIn("session_ready", helper)
        self.assertIn("lan_fight_active", helper)

    def test_transport_reset_preserves_live_fight_until_scene_teardown(self) -> None:
        reset_start = SOURCE.index("Java_com_sf2_lan_LanNativeBridge_nativeSetSessionReady")
        reset_end = SOURCE.index(
            "Java_com_sf2_lan_LanNativeBridge_nativeRequestArenaStart", reset_start
        )
        reset = SOURCE[reset_start:reset_end]

        self.assertIn("bool keep_active_fight", reset)
        self.assertIn("if (!keep_active_fight)", reset)
        self.assertIn("perfis e Fighters preservados", reset)

    def test_lan_fighter_identity_does_not_depend_on_live_transport(self) -> None:
        for function_name in ("is_lan_remote_fighter", "is_lan_fighter"):
            start = SOURCE.index(f"static bool {function_name}")
            end = SOURCE.index("\n}\n", start)
            function = SOURCE[start:end]
            self.assertIn("lan_fight_active", function)
            self.assertNotIn("session_ready", function)

    def test_profile_clear_is_deferred_while_lan_fight_is_alive(self) -> None:
        for function_name in (
            "Java_com_sf2_lan_LanNativeBridge_nativeClearLocalProfile",
            "Java_com_sf2_lan_LanNativeBridge_nativeClearRemoteProfile",
        ):
            start = SOURCE.index(function_name)
            end = SOURCE.index("\n}\n", start)
            function = SOURCE[start:end]
            self.assertIn("lan_fight_active", function)
            self.assertIn("remocao adiada", function)

        teardown_start = SOURCE.index("static void disarm_lan_after_return_to_dojo")
        teardown_end = SOURCE.index("\n}\n", teardown_start)
        teardown = SOURCE[teardown_start:teardown_end]
        self.assertIn("memset(&local_profile", teardown)
        self.assertIn("memset(&remote_profile", teardown)


if __name__ == "__main__":
    unittest.main()
