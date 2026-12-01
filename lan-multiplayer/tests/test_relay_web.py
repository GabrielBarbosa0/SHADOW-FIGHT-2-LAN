from __future__ import annotations

import json
import threading
import time
import unittest
from urllib.error import HTTPError
from urllib.request import Request, urlopen

from lan_bridge.relay_web import RelayWebServer, RelayWebService


class FakeRelay:
    def __init__(self, *_args: object, port: int, **_kwargs: object) -> None:
        self.local_addresses = (("127.0.0.1", port),)
        self.closed = False
        self.equipment_rule: tuple[str, int] | None = None

    def poll(self, timeout: float = 0.0) -> list[object]:
        time.sleep(min(timeout, 0.01))
        return []

    def tick(self) -> list[object]:
        return []

    def close(self) -> None:
        self.closed = True

    def set_equipment_rule(self, mode: str, seed: int) -> None:
        self.equipment_rule = (mode, seed)


class RelayWebTests(unittest.TestCase):
    def setUp(self) -> None:
        self.service = RelayWebService(relay_factory=FakeRelay)
        self.server = RelayWebServer(("127.0.0.1", 0), self.service)
        self.server_thread = threading.Thread(
            target=self.server.serve_forever, daemon=True
        )
        self.server_thread.start()
        self.base_url = f"http://127.0.0.1:{self.server.server_address[1]}"

    def tearDown(self) -> None:
        self.service.close()
        self.server.shutdown()
        self.server.server_close()
        self.server_thread.join(1)

    def request_json(
        self, path: str, *, method: str = "GET", body: dict[str, object] | None = None
    ) -> tuple[int, dict[str, object]]:
        payload = None if body is None else json.dumps(body).encode("utf-8")
        request = Request(
            self.base_url + path,
            data=payload,
            method=method,
            headers={"Content-Type": "application/json"},
        )
        try:
            response = urlopen(request, timeout=2)
        except HTTPError as error:
            response = error
        with response:
            return response.status, json.loads(response.read().decode("utf-8"))

    def wait_for_phase(self, phase: str) -> dict[str, object]:
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            state = self.service.snapshot()
            if state["phase"] == phase:
                return state
            time.sleep(0.01)
        self.fail(f"Relay não alcançou a fase {phase!r}")

    def test_serves_the_approved_lab_design(self) -> None:
        with urlopen(self.base_url + "/", timeout=2) as response:
            html = response.read().decode("utf-8")
        self.assertIn("SHADOW FIGHT 2 LAN", html)
        self.assertIn('class="relay-window"', html)
        self.assertNotIn("CONTROLES DO LAB", html)

    def test_api_starts_and_stops_udp_worker(self) -> None:
        status, state = self.request_json(
            "/api/start", method="POST", body={"token": "A1B2", "port": 24191}
        )
        self.assertEqual(status, 202)
        running = self.wait_for_phase("running")
        self.assertEqual(running["roomCode"], "A1B2")
        self.assertEqual(running["port"], 24191)

        status, _state = self.request_json("/api/stop", method="POST", body={})
        self.assertEqual(status, 202)
        self.wait_for_phase("stopped")

    def test_api_rejects_invalid_room_code(self) -> None:
        status, body = self.request_json(
            "/api/start", method="POST", body={"token": "abc", "port": 24190}
        )
        self.assertEqual(status, 400)
        self.assertIn("quatro", str(body["error"]))

    def test_equipment_mode_and_reroll_update_both_player_cards(self) -> None:
        status, state = self.request_json(
            "/api/equipment/mode", method="POST", body={"mode": "random"}
        )
        self.assertEqual(status, 200)
        self.assertTrue(state["equipmentRandom"])
        first_seed = state["equipmentSeed"]
        player_one = state["players"][0]["loadout"]
        player_two = state["players"][1]["loadout"]
        self.assertNotEqual(player_one["weapon"], player_two["weapon"])
        self.assertNotEqual(player_one["armor"], player_two["armor"])
        self.assertNotEqual(player_one["helm"], player_two["helm"])

        status, rerolled = self.request_json(
            "/api/equipment/reroll", method="POST", body={}
        )
        self.assertEqual(status, 200)
        self.assertNotEqual(rerolled["equipmentSeed"], first_seed)

    def test_reroll_requires_random_mode(self) -> None:
        status, body = self.request_json(
            "/api/equipment/reroll", method="POST", body={}
        )
        self.assertEqual(status, 400)
        self.assertIn("aleatório", str(body["error"]))


if __name__ == "__main__":
    unittest.main()
