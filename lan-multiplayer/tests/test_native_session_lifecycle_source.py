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

    def test_viewer_receives_transient_profiles_without_save_enchantments(self) -> None:
        start = SOURCE.index("static void hooked_pre_fight_viewer_init")
        end = SOURCE.index("static void hooked_pre_fight_create_vs", start)
        viewer_init = SOURCE[start:end]

        self.assertIn(
            'clone_shadow_profile(\n            player_profile, "ViewerInit-Shadow-esquerda")',
            viewer_init,
        )
        self.assertIn(
            'clone_shadow_profile(\n            opponent_profile, "ViewerInit-Shadow-direita")',
            viewer_init,
        )
        self.assertIn(
            "self, viewer_config, effective_player, effective_opponent",
            viewer_init,
        )
        self.assertNotIn(
            "clear_profile_enchantments(player_profile", viewer_init
        )

    def test_transient_profile_clone_clears_all_supported_perk_lists(self) -> None:
        start = SOURCE.index("static void *clone_shadow_profile")
        end = SOURCE.index("static void *hooked_random_fighter_profile_create", start)
        clone = SOURCE[start:end]
        self.assertIn("clear_profile_enchantments(clone", clone)

        start = SOURCE.index("static bool clear_profile_enchantments")
        end = SOURCE.index("static void *clone_shadow_profile", start)
        clear = SOURCE[start:end]
        self.assertIn("PROFILE_WEAPON_PERKS_OFFSET", clear)
        self.assertIn("PROFILE_ARMOR_PERKS_OFFSET", clear)
        self.assertIn("PROFILE_HELM_PERKS_OFFSET", clear)

    def test_authoritative_health_is_mirrored_only_to_transient_viewer_profiles(self) -> None:
        start = SOURCE.index("static void sync_authoritative_health_to_viewer")
        end = SOURCE.index("#ifdef SF2LAN_EXPERIMENT_MODEL_TRANSLATION", start)
        sync = SOURCE[start:end]

        self.assertIn("lan_viewer_profiles[side]", sync)
        self.assertIn("combat_health_get(fighters[side]", sync)
        self.assertIn("original_profile_health_set(viewer_profile, health", sync)
        self.assertNotIn("player_profile", sync)

        start = SOURCE.index("static void hooked_fight_scene_fixed_update")
        end = SOURCE.index("static void hooked_fight_fixed_update", start)
        fixed_update = SOURCE[start:end]
        self.assertEqual(
            fixed_update.count("sync_authoritative_health_to_viewer(fight)"), 2
        )
        self.assertLess(
            fixed_update.index("combat_sync_step(fight)"),
            fixed_update.index("sync_authoritative_health_to_viewer(fight)"),
        )

    def test_full_remote_model_reconciliation_runs_after_simulation(self) -> None:
        start = SOURCE.index("static void hooked_fight_scene_fixed_update")
        end = SOURCE.index("static void hooked_fight_fixed_update", start)
        fixed_update = SOURCE[start:end]
        original = fixed_update.index("original_fight_scene_fixed_update")
        reconcile = fixed_update.index("reconcile_remote_model")
        self.assertLess(original, reconcile)
        self.assertIn("SF2LAN_EXPERIMENT_MODEL_TRANSLATION", fixed_update)


if __name__ == "__main__":
    unittest.main()
