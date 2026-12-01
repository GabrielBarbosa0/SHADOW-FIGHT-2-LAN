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
            'player_profile, player_one_equipment, "ViewerInit-P1-esquerda")',
            viewer_init,
        )
        self.assertIn(
            'opponent_profile, player_two_equipment, "ViewerInit-P2-direita")',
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

    def test_transient_profile_detaches_visual_resources_and_perks(self) -> None:
        start = SOURCE.index("static void *clone_player_profile")
        end = SOURCE.index("static void set_managed_field", start)
        clone = SOURCE[start:end]

        self.assertIn("PROFILE_MODEL_RESOURCES_OFFSET", clone)
        self.assertIn("PROFILE_WEAPON_PERKS_OFFSET", clone)
        self.assertIn("PROFILE_ARMOR_PERKS_OFFSET", clone)
        self.assertIn("PROFILE_HELM_PERKS_OFFSET", clone)
        self.assertEqual(clone.count("detach_profile_reference_list("), 4)

    def test_spatial_reconciliation_preserves_local_vertical_coordinates(self) -> None:
        start = SOURCE.index("static bool prepare_remote_fight_authority")
        end = SOURCE.index("static void *fighter_root_position_node", start)
        authority = SOURCE[start:end]

        target_start = authority.index("targets[remote_index] = (Vector3Value)")
        target_end = authority.index("};", target_start)
        target = authority[target_start:target_end]
        self.assertIn("remote_position.x - spatial_anchor_remote[base]", target)
        self.assertIn("local_position.y", target)
        self.assertIn("local_position.z", target)
        self.assertNotIn("remote_position.y", target)
        self.assertNotIn("remote_position.z", target)

    def test_random_loadouts_are_not_replaced_by_the_old_canonical_set(self) -> None:
        clone_start = SOURCE.index("static void *clone_shadow_profile")
        clone_end = SOURCE.index(
            "static void *hooked_random_fighter_profile_create", clone_start
        )
        clone = SOURCE[clone_start:clone_end]
        self.assertIn("apply_profile_equipment(clone, equipment", clone)
        self.assertNotIn("canonical_shadow_profile", clone)

        ctor_start = SOURCE.index("static void hooked_fighter_ctor")
        ctor_end = SOURCE.index("static void hooked_pre_fight_viewer_init", ctor_start)
        ctor = SOURCE[ctor_start:ctor_end]
        self.assertIn("profile_address == player_one_profile", ctor)
        self.assertIn("profile_address == player_two_profile", ctor)
        self.assertIn("snapshot_player_one_profile()", ctor)
        self.assertIn("snapshot_player_two_profile()", ctor)
        self.assertEqual(ctor.count("apply_profile_equipment("), 2)
        self.assertIn("loadoutReaplicado=%d", ctor)

    def test_fighter_ctor_only_repairs_registered_transient_profiles(self) -> None:
        start = SOURCE.index("static void hooked_fighter_ctor")
        end = SOURCE.index("static void hooked_pre_fight_viewer_init", start)
        ctor = SOURCE[start:end]

        self.assertIn("&lan_local_profile", ctor)
        self.assertIn("&lan_remote_profile", ctor)
        self.assertIn("if (lan_equipment_lock_active())", ctor)
        self.assertNotIn("if (constructing_lan_fight", ctor)
        self.assertNotIn("snapshot_local_profile()", ctor)
        self.assertNotIn("snapshot_remote_profile()", ctor)

    def test_each_visual_side_uses_its_own_authoritative_loadout(self) -> None:
        prepare_start = SOURCE.index("static void *prepare_pvp_fight_config")
        prepare_end = SOURCE.index(
            "static void *hooked_fight_config_equipment_rule_get", prepare_start
        )
        prepare = SOURCE[prepare_start:prepare_end]
        self.assertIn("snapshot_player_one_profile()", prepare)
        self.assertIn("snapshot_player_two_profile()", prepare)
        self.assertIn("player_profile, player_one_equipment", prepare)
        self.assertIn("original_opponent, player_two_equipment", prepare)
        self.assertIn("&lan_local_profile", prepare)
        self.assertIn("&lan_remote_profile", prepare)

    def test_player_identity_is_fixed_to_the_same_world_side_on_both_devices(self) -> None:
        p1_start = SOURCE.index("static struct remote_fighter_profile snapshot_player_one_profile")
        p2_end = SOURCE.index("static void *first_list_item", p1_start)
        mapping = SOURCE[p1_start:p2_end]
        self.assertIn(
            "role == 2 ? snapshot_remote_profile() : snapshot_local_profile()",
            mapping,
        )
        self.assertIn(
            "role == 2 ? snapshot_local_profile() : snapshot_remote_profile()",
            mapping,
        )

    def test_authoritative_health_is_mirrored_only_to_transient_viewer_profiles(self) -> None:
        start = SOURCE.index("static void sync_authoritative_health_to_viewer")
        end = SOURCE.index("#ifdef SF2LAN_EXPERIMENT_MODEL_TRANSLATION", start)
        sync = SOURCE[start:end]

        self.assertIn("lan_viewer_profiles[side]", sync)
        self.assertIn("combat_health_get(fighters[side]", sync)
        self.assertIn("original_profile_health_set(viewer_profile, health", sync)
        self.assertNotIn("player_profile", sync)
        self.assertIn("lan_viewer_health_epoch", sync)
        self.assertIn("if (new_round) reset_viewer_life_bars_for_new_round()", sync)

        reset_start = SOURCE.index("static void reset_viewer_life_bars_for_new_round")
        reset_end = SOURCE.index("static void sync_authoritative_health_to_viewer", reset_start)
        reset = SOURCE[reset_start:reset_end]
        self.assertIn("LIFE_BAR_VALUE_OFFSET) = 1.0f", reset)
        self.assertIn("LIFE_BAR_HIT_VALUE_OFFSET) = 1.0f", reset)
        self.assertIn("COMBAT_HUD_ROUND_RESET", reset)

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
