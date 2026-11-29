from __future__ import annotations

import unittest

from lan_bridge.protocol import PacketType, decode_packet, encode_packet
from lan_bridge.relay import RelayEvent
from lan_bridge.relay_gui import device_name, player_number


class RelayGuiTests(unittest.TestCase):
    def test_extracts_player_number_from_relay_event(self) -> None:
        event = RelayEvent("joined", ("192.168.1.25", 45000), detail="player=2 listener=24190")
        self.assertEqual(player_number(event), 2)
        self.assertIsNone(player_number(RelayEvent("joined", event.address, detail="sem papel")))

    def test_extracts_android_name_from_hello(self) -> None:
        packet = decode_packet(
            encode_packet(PacketType.HELLO, 1, "sala", b"Poco X7 Pro"),
            "sala",
        )
        event = RelayEvent("joined", ("192.168.1.25", 45000), packet)
        self.assertEqual(device_name(event), "Poco X7 Pro")


if __name__ == "__main__":
    unittest.main()
