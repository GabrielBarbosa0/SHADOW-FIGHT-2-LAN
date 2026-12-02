"""Captura o catálogo de encantamentos publicado pela Shadow Fight Wiki."""

from __future__ import annotations

import json
import re
import urllib.parse
import urllib.request
from collections import Counter
from datetime import date
from pathlib import Path
from xml.etree import ElementTree


REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
OUTPUT_PATH = (
    REPOSITORY_ROOT
    / "lan-multiplayer"
    / "lan_bridge"
    / "data"
    / "enchantment-catalog.json"
)
SAVE_PATH = REPOSITORY_ROOT / "save-manager" / "saves" / "titan-complete" / "users.xml"
API_URL = "https://shadowfight.fandom.com/api.php"
PAGE = "Enchantments"
SOURCE_URL = "https://shadowfight.fandom.com/wiki/Enchantments"
SECTION_TYPES = {
    "Simple Recipes": "simple",
    "Medium Recipes": "medium",
    "Mythical Recipes": "mythical",
    "Special Challenge Enchantments": "special-challenge",
    "Unobtainable or Unused Enchantments": "unobtainable-or-unused",
}
ALL_EQUIPMENT = ["weapon", "armor", "helm", "ranged", "magic"]


def fetch_wikitext() -> str:
    query = urllib.parse.urlencode(
        {
            "action": "parse",
            "page": PAGE,
            "prop": "wikitext",
            "format": "json",
            "formatversion": "2",
        }
    )
    request = urllib.request.Request(
        f"{API_URL}?{query}",
        headers={"User-Agent": "SF2-DE-LAN-enchantment-inventory/1.0"},
    )
    with urllib.request.urlopen(request, timeout=30) as response:
        return json.load(response)["parse"]["wikitext"]


def clean_cell(raw: str) -> str:
    value = re.sub(r"\[\[File:[^\]]+\]\]", "", raw, flags=re.IGNORECASE)
    value = re.sub(r"\[\[([^\]|]+)\|([^\]]+)\]\]", r"\2", value)
    value = re.sub(r"\[\[([^\]]+)\]\]", r"\1", value)
    value = re.sub(r"\{\{.*?\}\}", "", value, flags=re.DOTALL)
    value = re.sub(r"<br\s*/?>", " ", value, flags=re.IGNORECASE)
    value = re.sub(r"<[^>]+>|''", "", value)
    return " ".join(value.split()).strip()


def slug(name: str) -> str:
    return re.sub(r"[^a-z0-9]+", "-", name.casefold()).strip("-")


def applicable_equipment(description: str, recipe_type: str) -> list[str]:
    if recipe_type == "mythical":
        return ALL_EQUIPMENT.copy()
    match = re.search(r"Available on ([^.]+)", description, re.IGNORECASE)
    if not match:
        return []
    value = match.group(1).casefold()
    if "all types" in value:
        return ALL_EQUIPMENT.copy()
    mapping = {
        "weapon": "weapon",
        "armor": "armor",
        "helm": "helm",
        "ranged": "ranged",
        "magic": "magic",
    }
    return [category for word, category in mapping.items() if word in value]


def availability(recipe_type: str) -> str:
    return {
        "simple": "forge",
        "medium": "forge",
        "mythical": "equipment-set",
        "special-challenge": "challenge-only",
        "unobtainable-or-unused": "unavailable-or-restricted",
    }[recipe_type]


def extract_catalog(wikitext: str) -> list[dict[str, object]]:
    headings = [
        (match.start(), match.group(2).strip())
        for match in re.finditer(r"(?m)^(={2,4})\s*(.+?)\s*\1$", wikitext)
    ]
    entries: dict[str, dict[str, object]] = {}
    for match in re.finditer(r"\{\|.*?\n\|\}", wikitext, re.DOTALL):
        section = next(
            (title for position, title in reversed(headings) if position < match.start()),
            "",
        )
        recipe_type = SECTION_TYPES.get(section)
        if not recipe_type:
            continue
        table = match.group(0)
        for row in re.split(r"\n\|-\s*\n", table)[1:]:
            cells = [
                line[1:]
                for line in row.splitlines()
                if line.startswith("|") and not line.startswith("|}")
            ]
            if len(cells) < 3:
                continue
            name = clean_cell(cells[0])
            if not name or name.casefold() == "name":
                continue
            icon_match = re.search(r"\[\[File:([^\]|]+)", cells[1], re.IGNORECASE)
            description = clean_cell(cells[2])
            item_id = slug(name)
            entries[item_id] = {
                "id": item_id,
                "name": name,
                "recipeType": recipe_type,
                "availability": availability(recipe_type),
                "applicableTo": applicable_equipment(description, recipe_type),
                "icon": icon_match.group(1) if icon_match else None,
                "sourceUrl": SOURCE_URL,
                "lan": {
                    "status": "blocked",
                    "reason": "enchantments-disabled-in-initial-lan-equipment-scope",
                },
            }
    return sorted(entries.values(), key=lambda item: (str(item["recipeType"]), str(item["name"])))


def observed_internal_perk_ids() -> list[str]:
    root = ElementTree.parse(SAVE_PATH).getroot()
    return sorted(
        {
            name
            for perk in root.findall("./Warriors/Warrior/Items/Item/Enchantments/Perk")
            if (name := perk.get("Name"))
        }
    )


def main() -> None:
    entries = extract_catalog(fetch_wikitext())
    by_type = Counter(str(item["recipeType"]) for item in entries)
    payload = {
        "schemaVersion": 1,
        "fetchedOn": date.today().isoformat(),
        "source": {
            "name": "Shadow Fight Wiki",
            "type": "community-maintained-reference",
            "page": PAGE,
            "url": SOURCE_URL,
            "api": API_URL,
        },
        "policy": {
            "lanEnchantmentsEnabled": False,
            "reason": (
                "All enchantments remain blocked until deterministic activation, "
                "state synchronization and save isolation are implemented."
            ),
        },
        "statistics": {
            "total": len(entries),
            "byRecipeType": dict(sorted(by_type.items())),
            "observedInternalPerkIds": len(observed_internal_perk_ids()),
        },
        "entries": entries,
        "unmappedInternalPerkIds": observed_internal_perk_ids(),
    }
    OUTPUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT_PATH.write_text(
        json.dumps(payload, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"{OUTPUT_PATH}: {len(entries)} encantamentos")


if __name__ == "__main__":
    main()
