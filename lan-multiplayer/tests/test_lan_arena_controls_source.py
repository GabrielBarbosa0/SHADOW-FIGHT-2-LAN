from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "lan_bridge/android/native/sf2_lan_arena.h").read_text(
    encoding="utf-8"
)


class LanArenaControlsSourceTests(unittest.TestCase):
    def test_raid_charge_button_is_hidden_only_for_independent_arena(self) -> None:
        start = SOURCE.index("static void hooked_arena_action_buttons_init")
        end = SOURCE.index("static void hooked_arena_stick_start", start)
        hook = SOURCE[start:end]

        self.assertIn("original_action_buttons_init(self, method);", hook)
        self.assertIn("if (arena_initializing_controls && self != NULL)", hook)
        self.assertIn("il2cpp_image_base + 0x31928B4u", hook)
        self.assertIn("(self, false, NULL)", hook)


if __name__ == "__main__":
    unittest.main()
