from __future__ import annotations

import unittest
from pathlib import Path


NATIVE = Path(__file__).parents[1] / "lan_bridge" / "android" / "native"
HOOK = (NATIVE / "sf2_lan_hook.c").read_text(encoding="utf-8")
PACING = (NATIVE / "sf2_round_pacing.h").read_text(encoding="utf-8")
COMBAT = (NATIVE / "sf2_lan_combat_probe.h").read_text(encoding="utf-8")


class NativeRoundPacingSourceTests(unittest.TestCase):
    def test_round_reset_advances_independent_generations(self) -> None:
        self.assertIn("lan_round_clock_regressed", PACING)
        self.assertIn("pacing_local_generation", HOOK)
        self.assertIn("pacing_remote_generation", HOOK)
        self.assertIn("observe_round_clock", HOOK)

    def test_pacing_never_holds_different_round_generations(self) -> None:
        self.assertIn("local_generation == remote_generation", PACING)
        self.assertIn("local_generation, remote_generation", HOOK)

    def test_disabled_combat_experiment_still_exports_neutral_jni(self) -> None:
        fallback = COMBAT.rsplit("#else", 1)[1]
        self.assertIn("nativeReadCombat", fallback)
        self.assertIn("nativeReceiveCombat", fallback)
        self.assertIn("NewIntArray(env, 6)", fallback)


if __name__ == "__main__":
    unittest.main()
