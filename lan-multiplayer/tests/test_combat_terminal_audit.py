import unittest

from lan_bridge.combat_terminal_audit import audit


class CombatTerminalAuditTests(unittest.TestCase):
    def setUp(self):
        self.logs = [
            "COMBAT_TERMINAL_COMMIT role=1 source=local epoch=2 result=6 loserPlayer=2",
            "\n".join((
                "COMBAT_TERMINAL_APPLY role=2 epoch=2 owner=1 result=6 winnerPlayer=1 loserPlayer=2",
                "COMBAT_TERMINAL_COMMIT role=2 source=remote epoch=2 result=6 loserPlayer=2",
            )),
        ]

    def test_accepts_single_matching_terminal(self):
        self.assertTrue(audit(self.logs)["terminal_evidence_pass"])

    def test_rejects_duplicate_application(self):
        logs = [self.logs[0], self.logs[1] + "\n" + self.logs[1].splitlines()[0]]
        self.assertFalse(audit(logs)["terminal_evidence_pass"])

    def test_rejects_mismatched_result(self):
        logs = [self.logs[0], self.logs[1].replace("result=6", "result=5")]
        self.assertFalse(audit(logs)["terminal_evidence_pass"])

    def test_rejects_same_role_replay(self):
        logs = [self.logs[0], self.logs[1].replace("role=2", "role=1")]
        self.assertFalse(audit(logs)["terminal_evidence_pass"])

    def test_accepts_canonical_zero_health_with_native_result_zero(self):
        logs = [
            "COMBAT_TERMINAL_COMMIT role=2 source=local epoch=1 "
            "result=5 nativeResult=0 loserPlayer=2",
            "\n".join((
                "COMBAT_TERMINAL_APPLY role=1 epoch=1 owner=2 result=5 "
                "winnerPlayer=1 loserPlayer=2",
                "COMBAT_TERMINAL_COMMIT role=1 source=remote epoch=1 "
                "result=5 nativeResult=0 loserPlayer=2",
            )),
        ]
        self.assertTrue(audit(logs)["terminal_evidence_pass"])


if __name__ == "__main__":
    unittest.main()
