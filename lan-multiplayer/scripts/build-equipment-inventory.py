"""Gera o inventário versionado de equipamentos da Definitive Edition."""

from __future__ import annotations

import argparse
import json
import sys
from collections import Counter, defaultdict
from datetime import date
from pathlib import Path
from xml.etree import ElementTree


REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
LAN_ROOT = REPOSITORY_ROOT / "lan-multiplayer"
SOURCE_PATH = REPOSITORY_ROOT / "save-manager" / "saves" / "titan-complete" / "users.xml"
DEFAULT_OUTPUT_PATH = LAN_ROOT / "lan_bridge" / "data" / "equipment-inventory.json"
WIKI_CATALOG_PATH = LAN_ROOT / "lan_bridge" / "data" / "equipment-wiki-catalog.json"

sys.path.insert(0, str(LAN_ROOT))

from lan_bridge.equipment import (  # noqa: E402
    ALLOWED_ARMOR_IDS,
    ALLOWED_HELM_IDS,
    ALLOWED_MAGIC_IDS,
    ALLOWED_WEAPON_IDS,
    CATALOG_ONLY_ACTS_1_TO_3_IDS,
    EXPANDED_ARMOR_IDS,
    EXPANDED_HELM_IDS,
    EXPANDED_WEAPON_IDS,
    EXPERIMENTAL_ARMOR_IDS,
    EXPERIMENTAL_HELM_IDS,
    EXPERIMENTAL_MAGIC_IDS,
    EXPERIMENTAL_WEAPON_IDS,
    ITEM_LABELS,
    VALIDATED_ARMOR_IDS,
    VALIDATED_HELM_IDS,
    VALIDATED_WEAPON_IDS,
)


DEFAULT_IDS = {"Fists", "Body", "Head", "NoRanged", "NoMagic"}
LEGACY_MAGIC_IDS = {"Sphere1", "Sphere2", "Sphere3", "ComboSphere3"}
APPROVED_IDS = VALIDATED_WEAPON_IDS | VALIDATED_ARMOR_IDS | VALIDATED_HELM_IDS
EXPERIMENTAL_IDS = (
    EXPERIMENTAL_WEAPON_IDS
    | EXPERIMENTAL_ARMOR_IDS
    | EXPERIMENTAL_HELM_IDS
    | EXPERIMENTAL_MAGIC_IDS
)
EXPANDED_POOL_IDS = (
    EXPANDED_WEAPON_IDS
    | EXPANDED_ARMOR_IDS
    | EXPANDED_HELM_IDS
    | EXPERIMENTAL_MAGIC_IDS
)
KNOWN_RUNTIME_IDS = (
    ALLOWED_WEAPON_IDS | ALLOWED_ARMOR_IDS | ALLOWED_HELM_IDS | ALLOWED_MAGIC_IDS
)


def equipment_category(item_id: str) -> str | None:
    if item_id == "Fists" or item_id.startswith("WEAPON_") or "_WEAPON_" in item_id:
        return "weapon"
    if item_id == "Body" or item_id.startswith(("ARMOR_", "BODY_")) or "_ARMOR_" in item_id:
        return "armor"
    if item_id == "Head" or item_id.startswith(("HELM_", "HEAD_")) or "_HELM_" in item_id:
        return "helm"
    if item_id == "NoRanged" or item_id.startswith("RANGED_") or "_RANGED_" in item_id:
        return "ranged"
    if (
        item_id == "NoMagic"
        or item_id in LEGACY_MAGIC_IDS
        or item_id.startswith("MAGIC_")
        or "_MAGIC_" in item_id
    ):
        return "magic"
    return None


def lan_classification(item_id: str, category: str) -> tuple[str, list[str], list[str]]:
    flags: list[str] = []
    reasons: list[str] = []

    if item_id in DEFAULT_IDS:
        flags.append("default-placeholder")
    if item_id.startswith(("BODY_", "HEAD_")):
        flags.append("special-model")

    if item_id in APPROVED_IDS:
        return "approved", flags, ["validated-in-current-lan-random-pool"]
    if item_id in EXPERIMENTAL_IDS:
        return "experimental", flags, ["enabled-only-in-expanded-manual-validation-pool"]
    if category in {"ranged", "magic"}:
        reasons.append("category-disabled-in-initial-lan-equipment-scope")
        return "blocked", flags, reasons
    if "special-model" in flags:
        reasons.append("special-body-or-head-requires-dedicated-model-validation")
        return "blocked", flags, reasons

    reasons.append("requires-two-perspective-manual-validation")
    return "unvalidated", flags, reasons


def build_inventory(source_path: Path = SOURCE_PATH) -> dict[str, object]:
    root = ElementTree.parse(source_path).getroot()
    occurrences: dict[str, list[ElementTree.Element]] = defaultdict(list)
    for element in root.findall("./Warriors/Warrior/Items/Item"):
        item_id = element.get("Name")
        if item_id and equipment_category(item_id):
            occurrences[item_id].append(element)
    # A allowlist atual também é fonte canônica. WEAPON_KATANA, por exemplo,
    # é usada e validada no LAN, mas não aparece no template titan-complete.
    for item_id in KNOWN_RUNTIME_IDS:
        occurrences.setdefault(item_id, [])

    wiki_by_id: dict[str, dict[str, object]] = {}
    unmapped_wiki_entries: list[dict[str, object]] = []
    if WIKI_CATALOG_PATH.is_file():
        wiki_catalog = json.loads(WIKI_CATALOG_PATH.read_text(encoding="utf-8"))
        for entry in wiki_catalog["entries"]:
            item_id = entry["candidateId"]
            if not item_id:
                unmapped_wiki_entries.append(entry)
                continue
            wiki_by_id[item_id] = entry
            occurrences.setdefault(item_id, [])

    items: list[dict[str, object]] = []
    for item_id in sorted(occurrences):
        elements = occurrences[item_id]
        category = equipment_category(item_id)
        assert category is not None
        status, flags, reasons = lan_classification(item_id, category)
        if not elements and item_id in KNOWN_RUNTIME_IDS:
            flags.append("declared-in-current-lan-catalog")
        if item_id in CATALOG_ONLY_ACTS_1_TO_3_IDS:
            flags.append("runtime-presence-unconfirmed")
            reasons.append("acts-1-to-3-wiki-id-not-observed-in-reference-save")
        if item_id in wiki_by_id:
            flags.append("wiki-listed")
        if not elements and item_id not in KNOWN_RUNTIME_IDS:
            flags.append("wiki-derived-id-unverified")
            reasons.append("candidate-id-derived-from-wiki-image-requires-runtime-verification")
        upgrade_levels = sorted(
            {
                int(value)
                for element in elements
                if (value := element.get("UpgradeLevel")) is not None
            }
        )
        acquire_types = sorted(
            {
                value
                for element in elements
                if (value := element.get("AcquireType"))
            }
        )
        items.append(
            {
                "id": item_id,
                "category": category,
                "label": ITEM_LABELS.get(item_id) or wiki_by_id.get(item_id, {}).get("name"),
                "sourceOccurrences": len(elements),
                "observedUpgradeLevels": upgrade_levels,
                "observedAcquireTypes": acquire_types,
                "flags": flags,
                "lan": {
                    "status": status,
                    "randomPool": status == "approved",
                    "expandedPool": item_id in EXPANDED_POOL_IDS,
                    "reasons": reasons,
                },
                "wiki": wiki_by_id.get(item_id),
            }
        )

    by_category = Counter(item["category"] for item in items)
    by_status = Counter(item["lan"]["status"] for item in items)
    return {
        "schemaVersion": 1,
        "game": "Shadow Fight 2 Definitive Edition",
        "generatedOn": date.today().isoformat(),
        "source": {
            "kind": "merged-repository-sources",
            "paths": [
                source_path.relative_to(REPOSITORY_ROOT).as_posix(),
                "lan-multiplayer/lan_bridge/equipment.py",
                "lan-multiplayer/lan_bridge/data/equipment-wiki-catalog.json",
                "lan-multiplayer/lan_bridge/data/enchantment-catalog.json",
            ],
            "notes": [
                "The template is the repository's most complete known item-ID source.",
                "The current LAN allowlist supplements IDs absent from the template.",
                "The wiki catalog supplies names and candidate IDs derived from image filenames.",
                "Wiki-declared enchantments are linked by name and remain disabled in LAN.",
                "Observed upgrade levels and acquire types describe this save, not intrinsic item balance.",
                "Enchantments in the modified save are intentionally not treated as intrinsic item metadata.",
            ],
        },
        "policy": {
            "inventoryIsRandomAllowlist": False,
            "randomPoolRequiredStatus": "approved",
            "expandedPoolRequiredStatus": ["approved", "experimental"],
            "blockedByDefault": [
                "magic",
                "ranged",
                "special bodies and heads",
                "boss equipment until dedicated validation",
                "equipment with enchantment-dependent behavior",
            ],
        },
        "statistics": {
            "total": len(items),
            "byCategory": dict(sorted(by_category.items())),
            "byLanStatus": dict(sorted(by_status.items())),
            "wikiListed": sum("wiki-listed" in item["flags"] for item in items),
            "wikiOnlyCandidates": sum(
                "wiki-derived-id-unverified" in item["flags"] for item in items
            ),
            "wikiEntriesWithoutCandidateId": len(unmapped_wiki_entries),
        },
        "items": items,
        "unmappedWikiEntries": unmapped_wiki_entries,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=SOURCE_PATH)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT_PATH)
    args = parser.parse_args()

    inventory = build_inventory(args.source.resolve())
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(
        json.dumps(inventory, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    print(
        f"{args.output}: {inventory['statistics']['total']} itens; "
        f"status LAN {inventory['statistics']['byLanStatus']}"
    )


if __name__ == "__main__":
    main()
