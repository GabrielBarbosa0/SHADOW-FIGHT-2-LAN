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
    / "LanRoomOverlay.java"
).read_text(encoding="utf-8")
TRANSPORT_SOURCE = (
    Path(__file__).parents[1]
    / "lan_bridge"
    / "android"
    / "src"
    / "com"
    / "sf2"
    / "lan"
    / "LanTransport.java"
).read_text(encoding="utf-8")


class AndroidLobbySourceTests(unittest.TestCase):
    def test_relay_only_lobby_has_no_create_room_action(self) -> None:
        self.assertNotIn("CRIAR SALA", SOURCE)
        self.assertNotIn('properties.setProperty("mode", "host")', SOURCE)
        self.assertIn('properties.setProperty("mode", "client")', SOURCE)

    def test_approved_lab_actions_are_present(self) -> None:
        self.assertIn("ENTRAR NA SALA", SOURCE)
        self.assertIn("INICIAR LUTA", SOURCE)
        self.assertIn("SAIR DA SALA", SOURCE)

    def test_room_code_is_four_uppercase_alphanumerics(self) -> None:
        self.assertIn('roomCode.matches("[A-Z0-9]{4}")', SOURCE)
        self.assertIn("TYPE_TEXT_FLAG_CAP_CHARACTERS", SOURCE)
        self.assertIn("normalizedCode", SOURCE)

    def test_android_lobby_uses_approved_eighty_percent_scale(self) -> None:
        self.assertIn("private static final float UI_SCALE = .80f", SOURCE)

    def test_disabled_buttons_keep_their_vector_contour(self) -> None:
        self.assertIn("setEnabledVisual", SOURCE)
        self.assertNotIn("button.setAlpha(enabled ? 1f : .48f)", SOURCE)

    def test_modal_hides_and_restores_floating_trigger(self) -> None:
        self.assertIn("trigger.setVisibility(View.INVISIBLE)", SOURCE)
        self.assertIn("trigger.setVisibility(View.VISIBLE)", SOURCE)

    def test_transport_hello_has_stable_instance_identity(self) -> None:
        self.assertIn("Settings.Secure.ANDROID_ID", TRANSPORT_SOURCE)
        self.assertIn('model + "|"', TRANSPORT_SOURCE)


if __name__ == "__main__":
    unittest.main()
