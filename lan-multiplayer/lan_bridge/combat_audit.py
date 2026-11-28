"""Audit HP evidence only. Passing does NOT certify KO, rounds, or victory."""
from __future__ import annotations

import argparse
import json
import math
from pathlib import Path
import re

EVENT = re.compile(r"COMBAT_HP_(WRITE|APPLY|SUPPRESS) (.*)")
FIELD = re.compile(r"(\w+)=([^\s]+)")


def audit(texts: list[str]) -> dict:
    owners: dict[int, list[float]] = {1: [], 2: []}
    replicas: dict[int, list[float]] = {1: [], 2: []}
    seen = set()
    errors = []
    suppressed = 0
    for text in texts:
        for line in text.splitlines():
            event = EVENT.search(line)
            if not event:
                continue
            kind, detail = event.groups()
            values = dict(FIELD.findall(detail))
            role, player = int(values["role"]), int(values["player"])
            if role not in (1, 2) or player not in (1, 2):
                errors.append("Invalid player identity")
                continue
            if kind == "SUPPRESS":
                suppressed += 1
                if role == player:
                    errors.append("Suppressed owner HP")
            elif kind == "WRITE":
                before, after = float(values["before"]), float(values["after"])
                if after >= before:
                    continue  # Initialisation/healing is not a damage assertion.
                if role != player:
                    errors.append(f"Non-owner damage write: role={role} player={player}")
                owners[player].append(after)
            else:
                hp, readback = float(values["hp"]), float(values["readback"])
                key = (role, player, int(values["seq"]))
                if key in seen:
                    errors.append(f"Duplicate application: {key}")
                seen.add(key)
                if role == player:
                    errors.append("Applied peer HP to owner")
                if not math.isfinite(hp) or hp != readback:
                    errors.append("HP application/readback mismatch")
                replicas[player].append(hp)
    for player in (1, 2):
        if not owners[player] or not replicas[player]:
            errors.append(f"Missing bidirectional hit evidence for P{player}")
        for hp in replicas[player]:
            if hp not in owners[player]:
                errors.append(f"Replica P{player} HP {hp} not published by owner")
        if owners[player] and replicas[player] and owners[player][-1] != replicas[player][-1]:
            errors.append(f"Final HP differs for P{player}")
    return {"hp_evidence_pass": not errors,
            "owner_damage_writes": {str(k): len(v) for k, v in owners.items()},
            "replica_applications": {str(k): len(v) for k, v in replicas.items()},
            "suppressed_non_owner_writes": suppressed,
            "errors": errors, "ko_round_victory_validated": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs=2, type=Path)
    args = parser.parse_args()
    report = audit([p.read_text(encoding="utf-8-sig") for p in args.logs])
    print(json.dumps(report, indent=2))
    return 0 if report["hp_evidence_pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
