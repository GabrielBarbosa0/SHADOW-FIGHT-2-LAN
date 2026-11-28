"""Audit canonical round-terminal evidence from two SF2 LAN native logs."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import re

COMMIT = re.compile(
    r"COMBAT_TERMINAL_COMMIT role=(\d+) source=(local|remote) "
    r"epoch=(\d+) result=(\d+)(?: nativeResult=\d+)? loserPlayer=(-?\d+)"
)
APPLY = re.compile(
    r"COMBAT_TERMINAL_APPLY role=(\d+) epoch=(\d+) owner=(\d+) "
    r"result=(\d+) winnerPlayer=(-?\d+) loserPlayer=(-?\d+)"
)


def audit(texts: list[str]) -> dict:
    commits: list[tuple[int, str, int, int, int]] = []
    applies: list[tuple[int, int, int, int, int, int]] = []
    errors: list[str] = []
    for text in texts:
        commits.extend(
            (int(role), source, int(epoch), int(result), int(loser))
            for role, source, epoch, result, loser in COMMIT.findall(text)
        )
        applies.extend(
            tuple(map(int, values))  # type: ignore[arg-type]
            for values in APPLY.findall(text)
        )

    local = [event for event in commits if event[1] == "local"]
    remote = [event for event in commits if event[1] == "remote"]
    if len(local) != 1:
        errors.append(f"Expected one local terminal commit, got {len(local)}")
    if len(remote) != 1:
        errors.append(f"Expected one remote terminal commit, got {len(remote)}")
    if len(applies) != 1:
        errors.append(f"Expected one remote terminal application, got {len(applies)}")

    if len(local) == len(remote) == 1:
        local_role, _, epoch, result, loser = local[0]
        remote_role, _, remote_epoch, remote_result, remote_loser = remote[0]
        if local_role == remote_role:
            errors.append("Local and remote commits came from the same role")
        if (epoch, result, loser) != (remote_epoch, remote_result, remote_loser):
            errors.append("Remote terminal commit differs from local authority")
        if result not in (4, 5, 6):
            errors.append(f"Unexpected terminal result {result}")
        if len(applies) == 1:
            apply_role, apply_epoch, owner, apply_result, _winner, apply_loser = applies[0]
            if apply_role != remote_role or owner != local_role:
                errors.append("Terminal application role/owner mismatch")
            if (apply_epoch, apply_result, apply_loser) != (epoch, result, loser):
                errors.append("Terminal application differs from canonical commit")

    return {
        "terminal_evidence_pass": not errors,
        "local_commits": len(local),
        "remote_commits": len(remote),
        "remote_applications": len(applies),
        "errors": errors,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs=2, type=Path)
    args = parser.parse_args()
    report = audit([path.read_text(encoding="utf-8-sig") for path in args.logs])
    print(json.dumps(report, indent=2))
    return 0 if report["terminal_evidence_pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
