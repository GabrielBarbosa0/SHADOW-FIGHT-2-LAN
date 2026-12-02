"""Captura o catálogo público de equipamentos da Shadow Fight Wiki."""

from __future__ import annotations

import json
import re
import urllib.parse
import urllib.request
from datetime import date
from pathlib import Path


REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
OUTPUT_PATH = (
    REPOSITORY_ROOT
    / "lan-multiplayer"
    / "lan_bridge"
    / "data"
    / "equipment-wiki-catalog.json"
)
ENCHANTMENT_CATALOG_PATH = OUTPUT_PATH.with_name("enchantment-catalog.json")
API_URL = "https://shadowfight.fandom.com/api.php"
PAGES = {
    "weapon": "Weapon (SF2)",
    "armor": "Armor (SF2)",
    "helm": "Helm (SF2)",
    "magic": "Magic (SF2)",
    "ranged": "Ranged Weapon (SF2)",
}


def fetch_wikitext(page: str) -> str:
    query = urllib.parse.urlencode(
        {
            "action": "parse",
            "page": page,
            "prop": "wikitext",
            "format": "json",
            "formatversion": "2",
        }
    )
    request = urllib.request.Request(
        f"{API_URL}?{query}",
        headers={"User-Agent": "SF2-DE-LAN-equipment-inventory/1.0"},
    )
    with urllib.request.urlopen(request, timeout=30) as response:
        return json.load(response)["parse"]["wikitext"]


def clean_name(raw_cell: str) -> str:
    raw_cell = re.split(r"<br\s*/?>", raw_cell, maxsplit=1, flags=re.IGNORECASE)[0]
    links = re.findall(r"\[\[([^\]]+)\]\]", raw_cell)
    if links:
        return links[0].split("|")[-1].strip()
    value = re.sub(r"\{\{.*?\}\}", "", raw_cell)
    value = re.sub(r"<[^>]+>|''", "", value)
    if "|" in value and re.match(r"^[^|=]+=", value):
        value = value.rsplit("|", 1)[-1]
    return value.strip()


def candidate_id(image_name: str) -> str:
    stem = Path(image_name).stem
    return re.sub(r"[^A-Za-z0-9]+", "_", stem).strip("_").upper()


def extract_entries(
    category: str,
    page: str,
    wikitext: str,
    enchantment_names: list[str],
) -> list[dict[str, object]]:
    entries: dict[str, dict[str, object]] = {}
    for table in re.findall(r"\{\|.*?\n\|\}", wikitext, re.DOTALL):
        if not re.search(r"^!.*\bName\b", table, re.IGNORECASE | re.MULTILINE):
            continue
        for row in re.split(r"\n\|-\s*\n", table)[1:]:
            cells = [
                line[1:]
                for line in row.splitlines()
                if line.startswith("|") and not line.startswith("|}")
            ]
            if not cells:
                continue
            images = re.findall(r"\[\[File:([^\]|]+)", row, re.IGNORECASE)
            equipment_image = next(
                (value for value in images if value.lower().startswith(f"{category}_")),
                None,
            )
            name = clean_name(cells[0])
            if not name or name.lower() == "name":
                continue
            item_id = candidate_id(equipment_image) if equipment_image else None
            key = item_id or re.sub(r"\W+", "-", name.casefold()).strip("-")
            edition_flags: list[str] = []
            if re.search(r"\bSE\b|Special Edition", row, re.IGNORECASE):
                edition_flags.append("special-edition")
            if re.search(r"\bNS\b|Nintendo Switch", row, re.IGNORECASE):
                edition_flags.append("nintendo-switch")
            entries[key] = {
                "candidateId": item_id,
                "name": name,
                "category": category,
                "image": equipment_image,
                "sourcePage": page,
                "sourceUrl": "https://shadowfight.fandom.com/wiki/"
                + urllib.parse.quote(page.replace(" ", "_"), safe="_()"),
                "editionFlags": edition_flags,
                "definitiveEditionScope": (
                    "out-of-scope-unless-runtime-confirmed"
                    if edition_flags == ["nintendo-switch"]
                    else "included"
                ),
                "enchantments": sorted(
                    name
                    for name in enchantment_names
                    if re.search(
                        rf"(?<!\w){re.escape(name)}(?!\w)",
                        row,
                        re.IGNORECASE,
                    )
                ),
            }
    return list(entries.values())


def main() -> None:
    if not ENCHANTMENT_CATALOG_PATH.is_file():
        raise SystemExit(
            "Catálogo de encantamentos ausente; execute sync-enchantments-wiki.py primeiro."
        )
    enchantment_catalog = json.loads(
        ENCHANTMENT_CATALOG_PATH.read_text(encoding="utf-8")
    )
    enchantment_names = [item["name"] for item in enchantment_catalog["entries"]]
    entries: list[dict[str, object]] = []
    for category, page in PAGES.items():
        entries.extend(
            extract_entries(category, page, fetch_wikitext(page), enchantment_names)
        )
    entries.sort(
        key=lambda item: (
            str(item["category"]),
            str(item["candidateId"] or ""),
            str(item["name"]),
        )
    )

    payload = {
        "schemaVersion": 1,
        "fetchedOn": date.today().isoformat(),
        "source": {
            "name": "Shadow Fight Wiki",
            "type": "community-maintained-reference",
            "api": API_URL,
            "warning": (
                "A wiki listing proves that an item is documented, but an ID derived "
                "from its image filename still requires runtime-resource validation."
            ),
        },
        "editionPolicy": {
            "definitiveEditionIncludesSpecialEdition": True,
            "specialEditionItemsAreInScope": True,
            "nintendoSwitchOnlyItemsAreOutOfScopeByDefault": True,
            "nintendoSwitchOnlyPromotionRequiresRuntimeEvidence": True,
        },
        "statistics": {
            "total": len(entries),
            "withCandidateId": sum(bool(item["candidateId"]) for item in entries),
            "withoutCandidateId": sum(not item["candidateId"] for item in entries),
            "byCategory": {
                category: sum(item["category"] == category for item in entries)
                for category in PAGES
            },
        },
        "entries": entries,
    }
    OUTPUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT_PATH.write_text(
        json.dumps(payload, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"{OUTPUT_PATH}: {len(entries)} referências da wiki")


if __name__ == "__main__":
    main()
