"""Read-only checks against the local DE IL2CPP dump before arena experiments.

This verifies type/layout assumptions, NOT runtime behavior or save isolation.
The proprietary dump is supplied locally and is never bundled in this repo.
"""
from __future__ import annotations

import argparse
import re
from pathlib import Path


def audit(source: str) -> list[str]:
    checks = {
        "arena type": r"public class GKNKCLFAOGJ\s*//",
        "fight identity at +0x10": r"public ABEJDADOLIF CICHNAGDNCL; // 0x10",
        "map node, NOT fight config, at +0x40": r"public DKEEDGOIEEO FDCLNFIGDPL; // 0x40",
        "launcher accepts the fight definition directly":
            r"RVA: 0x33BC8A4[^\n]*\n\s*public static void HCHGCPBGNDD\(GKNKCLFAOGJ ",
        "GetCurrentFight returns the same definition":
            r"RVA: 0x34FF8B4[^\n]*\n\s*public GKNKCLFAOGJ GetCurrentFight\(\)",
        "campaign setter reachable from launcher":
            r"RVA: 0x307646C[^\n]*\n\s*public void MINELLGJEEE\(ABEJDADOLIF ",
        "control configuration has ShowController at +0x21":
            r"private bool <ShowController>k__BackingField; // 0x21",
        "control configuration requires its namespace":
            r"// Namespace: Core\.Configs\.Models\n[^\n]*\npublic class BuildSettingsConfig",
    }
    return [name for name, pattern in checks.items() if not re.search(pattern, source)]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path)
    args = parser.parse_args()
    failures = audit(args.dump.read_text(encoding="utf-8-sig"))
    if failures:
        for name in failures:
            print(f"FAIL: {name}")
        raise SystemExit(1)
    print("PASS: 8 DE type/layout assumptions. Runtime and save isolation NOT verified.")


if __name__ == "__main__":
    main()
