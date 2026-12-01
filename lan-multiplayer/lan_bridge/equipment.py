"""Catálogo seguro e sorteio autoritativo de equipamentos do Duelo LAN."""

from __future__ import annotations

import random

from .protocol import EquipmentLoadout


EQUIPMENT_MODE_STANDARD = "standard"
EQUIPMENT_MODE_RANDOM = "random"
EQUIPMENT_MODES = (EQUIPMENT_MODE_STANDARD, EQUIPMENT_MODE_RANDOM)

# Somente itens humanos comuns. Corpos, esqueletos, magia, armas de longo
# alcance, equipamentos de chefes e encantamentos não entram neste catálogo.
WEAPONS = (
    ("WEAPON_NINJA_SWORD", "Espada Ninja"),
    ("WEAPON_KNIVES", "Facas"),
    ("WEAPON_KNUCKLES", "Soco-inglês"),
    ("WEAPON_NUNCHAKU", "Nunchaku"),
    ("WEAPON_KATANA", "Katana"),
    ("WEAPON_STAFF", "Bastão"),
    ("WEAPON_KUSARIGAMA", "Kusarigama"),
    ("WEAPON_DAGGERS", "Adagas"),
)

ARMORS = (
    ("ARMOR_OLD_LEATHER", "Couro Simples"),
    ("ARMOR_LEATHER", "Armadura de Couro"),
    ("ARMOR_CHAIN", "Cota de Malha"),
    ("ARMOR_BRONZE", "Armadura de Bronze"),
    ("ARMOR_KENDO", "Armadura de Kendo"),
    ("ARMOR_RONIN", "Armadura de Ronin"),
)

HELMS = (
    ("Head", "Sem Elmo"),
    ("HELM_BRONZE", "Elmo de Bronze"),
    ("HELM_IRON", "Elmo de Ferro"),
    ("HELM_HARDENED", "Elmo Reforçado"),
    ("HELM_CONICAL_HAT", "Chapéu Cônico"),
    ("HELM_KENDO_MASK", "Máscara de Kendo"),
)

ITEM_LABELS = dict((*WEAPONS, *ARMORS, *HELMS))
ALLOWED_WEAPON_IDS = frozenset(item_id for item_id, _ in WEAPONS)
ALLOWED_ARMOR_IDS = frozenset(item_id for item_id, _ in ARMORS)
ALLOWED_HELM_IDS = frozenset(item_id for item_id, _ in HELMS)

STANDARD_LOADOUT = EquipmentLoadout(
    weapon="WEAPON_NINJA_SWORD",
    armor="ARMOR_OLD_LEATHER",
    helm="Head",
)

# Preservado para os diagnósticos de linha de comando mais antigos.
EQUIPMENT_PRESETS = {
    "initial": {
        "Avatar": "avatar_hero",
        "Skeleton": "Skeleton",
        "Armor": STANDARD_LOADOUT.armor,
        "Helm": STANDARD_LOADOUT.helm,
        "Weapon": STANDARD_LOADOUT.weapon,
        "Ranged": "NoRanged",
        "Magic": "NoMagic",
    },
    "lynx": {"Avatar": "boss_lynx", "Skeleton": "Skeleton", "Armor": "BODY_LYNX", "Helm": "HEAD_LYNX", "Weapon": "WEAPON_LYNX_CLAWS", "Ranged": "NoRanged", "Magic": "NoMagic"},
    "hermit": {"Avatar": "boss_hermit", "Skeleton": "Skeleton", "Armor": "ARMOR_ROBE", "Helm": "HEAD_HERMIT", "Weapon": "WEAPON_HERMIT_SWORDS", "Ranged": "NoRanged", "Magic": "NoMagic"},
    "butcher": {"Avatar": "boss_butcher", "Skeleton": "SkeletonHeavy", "Armor": "BODY_BUTCHER", "Helm": "HEAD_BUTCHER", "Weapon": "WEAPON_BUTCHER_KNIVES", "Ranged": "NoRanged", "Magic": "NoMagic"},
    "wasp": {"Avatar": "boss_wasp", "Skeleton": "Skeleton", "Armor": "ARMOR_WASP", "Helm": "HEAD_WASP", "Weapon": "WEAPON_WASP_NAGINATA", "Ranged": "NoRanged", "Magic": "NoMagic"},
    "widow": {"Avatar": "boss_huntress", "Skeleton": "Skeleton", "Armor": "ARMOR_HUNTRESS", "Helm": "HEAD_HUNTRESS", "Weapon": "WEAPON_WIDOW_FANS", "Ranged": "NoRanged", "Magic": "NoMagic"},
    "shogun": {"Avatar": "boss_shogun", "Skeleton": "Skeleton", "Armor": "ARMOR_SHOGUN", "Helm": "HELM_CRESCENT", "Weapon": "WEAPON_SHOGUN_KATANA", "Ranged": "RANGED_CHAKRAM_OF_MASTER", "Magic": "MAGIC_ASTEROID"},
    "titan": {"Avatar": "avatar_human", "Skeleton": "Skeleton", "Armor": "BODY_TITAN", "Helm": "HEAD_TITAN", "Weapon": "WEAPON_TITAN_GIANT_SWORD", "Ranged": "RANGED_TITANS_HARPOON", "Magic": "MAGIC_MIND_THROW"},
}
EQUIPMENT_PRESET_NAMES = tuple(EQUIPMENT_PRESETS)


def validate_loadout(loadout: EquipmentLoadout) -> EquipmentLoadout:
    if loadout.weapon not in ALLOWED_WEAPON_IDS:
        raise ValueError(f"Arma LAN não permitida: {loadout.weapon}")
    if loadout.armor not in ALLOWED_ARMOR_IDS:
        raise ValueError(f"Armadura LAN não permitida: {loadout.armor}")
    if loadout.helm not in ALLOWED_HELM_IDS:
        raise ValueError(f"Elmo LAN não permitido: {loadout.helm}")
    return loadout


def select_match_loadouts(
    seed: int,
    mode: str = EQUIPMENT_MODE_RANDOM,
) -> tuple[EquipmentLoadout, EquipmentLoadout]:
    """Cria dois loadouts reproduzíveis e distintos para a partida inteira."""

    if not 1 <= seed <= 0xFFFFFFFFFFFFFFFF:
        raise ValueError("seed deve ficar no intervalo uint64 sem zero")
    if mode not in EQUIPMENT_MODES:
        raise ValueError(f"Modo de equipamento desconhecido: {mode}")
    if mode == EQUIPMENT_MODE_STANDARD:
        return STANDARD_LOADOUT, STANDARD_LOADOUT

    generator = random.Random(seed)
    weapon_ids = generator.sample([item_id for item_id, _ in WEAPONS], 2)
    armor_ids = generator.sample([item_id for item_id, _ in ARMORS], 2)
    helm_ids = generator.sample([item_id for item_id, _ in HELMS], 2)
    return (
        EquipmentLoadout(weapon_ids[0], armor_ids[0], helm_ids[0]),
        EquipmentLoadout(weapon_ids[1], armor_ids[1], helm_ids[1]),
    )


def loadout_summary(loadout: EquipmentLoadout) -> dict[str, str]:
    validate_loadout(loadout)
    return {
        "weapon": loadout.weapon,
        "weaponLabel": ITEM_LABELS[loadout.weapon],
        "armor": loadout.armor,
        "armorLabel": ITEM_LABELS[loadout.armor],
        "helm": loadout.helm,
        "helmLabel": ITEM_LABELS[loadout.helm],
    }


def select_match_presets(seed: int) -> tuple[str, str]:
    """Compatibilidade com ferramentas antigas; o protocolo novo usa loadouts."""

    if not 1 <= seed <= 0xFFFFFFFFFFFFFFFF:
        raise ValueError("seed deve ficar no intervalo uint64 sem zero")
    return "initial", "initial"
