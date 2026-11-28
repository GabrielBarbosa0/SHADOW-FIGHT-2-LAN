import dataclasses
import struct
import unittest

from lan_bridge.combat import CombatHealth
from lan_bridge.protocol import ProtocolError
from lan_bridge.combat_audit import audit


class CombatHealthTests(unittest.TestCase):
    def setUp(self):
        self.state = CombatHealth(123, 1, 450, 0, 0.75, 2, 0, 0)

    def test_java_native_layout(self):
        # Java emits session, version, then int[6], with raw HP bits at index 2.
        raw = struct.pack("!8I", 123, 1, 450, 0, 0x3F400000, 2, 0, 0)
        self.assertEqual(self.state.encode(), raw)
        self.assertEqual(CombatHealth.decode(raw), self.state)

    def test_reject_invalid_fields(self):
        for name, value in [("version", 2), ("session", 0), ("sequence", 0),
                            ("sequence", -1), ("epoch", 1001), ("hp", float("nan")),
                            ("hp", float("inf")), ("hp", -0.1), ("hp", 1.1),
                            ("owner", 0), ("owner", 3), ("dead", 2), ("result", -1)]:
            with self.subTest(name=name, value=value), self.assertRaises(ProtocolError):
                dataclasses.replace(self.state, **{name: value}).encode()

    def test_reject_old_or_truncated_payload(self):
        for data in [b"", self.state.encode()[:-1], self.state.encode() + b"x", bytes(48)]:
            with self.assertRaises(ProtocolError):
                CombatHealth.decode(data)

    def test_ko_representable_without_applying_result(self):
        state = dataclasses.replace(self.state, hp=0.0, dead=1, result=1)
        self.assertEqual(CombatHealth.decode(state.encode()), state)

    def test_later_round_epoch_is_representable(self):
        state = dataclasses.replace(self.state, epoch=2)
        self.assertEqual(CombatHealth.decode(state.encode()), state)


class CombatAuditTests(unittest.TestCase):
    def setUp(self):
        self.logs = [
            "COMBAT_HP_WRITE role=1 player=1 before=1 after=0.75\n"
            "COMBAT_HP_APPLY role=1 player=2 seq=12 hp=0.5 readback=0.5",
            "COMBAT_HP_WRITE role=2 player=2 before=1 after=0.5\n"
            "COMBAT_HP_SUPPRESS role=2 player=1 before=1 requested=0.7\n"
            "COMBAT_HP_APPLY role=2 player=1 seq=13 hp=0.75 readback=0.75",
        ]

    def test_both_directions_but_not_round_certification(self):
        report = audit(self.logs)
        self.assertTrue(report["hp_evidence_pass"])
        self.assertFalse(report["ko_round_victory_validated"])

    def test_empty_is_not_proof(self):
        self.assertFalse(audit(["", ""])["hp_evidence_pass"])

    def test_duplicate_rejected(self):
        self.logs[1] += "\nCOMBAT_HP_APPLY role=2 player=1 seq=13 hp=0.75 readback=0.75"
        self.assertFalse(audit(self.logs)["hp_evidence_pass"])

    def test_wrong_readback_rejected(self):
        self.logs[1] = self.logs[1].replace("readback=0.75", "readback=0.6")
        self.assertFalse(audit(self.logs)["hp_evidence_pass"])

    def test_non_owner_write_rejected(self):
        self.logs[1] += "\nCOMBAT_HP_WRITE role=2 player=1 before=0.75 after=0.5"
        self.assertFalse(audit(self.logs)["hp_evidence_pass"])
