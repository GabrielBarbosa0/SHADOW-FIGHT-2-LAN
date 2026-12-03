"""Catálogo seguro e sorteio autoritativo de equipamentos do Duelo LAN."""

from __future__ import annotations

import random

from .protocol import EquipmentLoadout


EQUIPMENT_MODE_STANDARD = "standard"
EQUIPMENT_MODE_RANDOM = "random"
EQUIPMENT_MODE_EXPANDED = "expanded"
EQUIPMENT_MODES = (
    EQUIPMENT_MODE_STANDARD,
    EQUIPMENT_MODE_RANDOM,
    EQUIPMENT_MODE_EXPANDED,
)

# Pool validado: somente itens humanos comuns. Corpos, esqueletos, magia,
# armas de longo alcance, equipamentos de chefes e encantamentos não entram
# neste conjunto estável. O primeiro lote com magia fica separado abaixo.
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

# Catálogo completo de loja dos Atos I-III (níveis 1-18). Inclui os itens da
# Special Edition incorporados pela Definitive Edition e exclui os exclusivos
# do Nintendo Switch. A presença aqui autoriza somente o modo experimental.
ACTS_1_TO_3_WEAPONS = (
    ("WEAPON_KNIVES", "Facas"),
    ("WEAPON_KNUCKLES", "Soco-inglês"),
    ("WEAPON_SAI", "Sai"),
    ("WEAPON_STEEL_BATONS", "Bastões de Aço"),
    ("WEAPON_NINJA_SWORD", "Espada Ninja"),
    ("WEAPON_MACHETE", "Machetes"),
    ("WEAPON_DAGGERS", "Adagas"),
    ("WEAPON_SUPER_KUSARIGAMA", "Ceifador Sangrento"),
    ("WEAPON_CRESCENT_KNIVES", "Facas Crescentes"),
    ("WEAPON_TONFA", "Tonfas"),
    ("WEAPON_SUPER_HAMMERS", "Martelos de Imhotep"),
    ("WEAPON_STAFF", "Bastão"),
    ("WEAPON_KERIS", "Krises"),
    ("WEAPON_SUPER_AXES", "Ganchos do Harrier"),
    ("WEAPON_SWORDS", "Espadas"),
    ("WEAPON_SHUANG_GOU", "Shuang Gou"),
    ("WEAPON_STEEL_NUNCHAKU", "Nunchaku de Aço"),
    ("WEAPON_SUPER_SPEAR", "O Ferrão"),
    ("WEAPON_HW14_SCYTHE", "Foice Sinistra"),
    ("WEAPON_HW16_SCYTHE", "Dissecador de Esperanças"),
    ("WEAPON_STILETTOS", "Estiletes"),
    ("WEAPON_HEAVY_STAFF", "Bastão Pesado"),
    ("WEAPON_AXES", "Machados"),
    ("WEAPON_BIG_SWORDS", "Espadas Grandes"),
    ("WEAPON_STEEL_CLAWS", "Garras de Aço"),
    ("WEAPON_SUPER_DADAO", "Devastador"),
    ("WEAPON_CHINESE_SABERS", "Sabres Orientais"),
    ("WEAPON_HW16_SICKLES", "Dor e Pânico"),
    ("WEAPON_YARI", "Yari"),
    ("WEAPON_SUPER_GLAIVE", "Presa de Safira"),
)

ACTS_1_TO_3_ARMORS = (
    ("ARMOR_ROBE", "Túnica"),
    ("ARMOR_OLD_LEATHER", "Couro Simples"),
    ("ARMOR_KENDO", "Peitoral de Kendo"),
    ("ARMOR_SUPER_SPIKED", "Carapaça da Fúria"),
    ("ARMOR_FOREIGN", "Gibão Vermelho"),
    ("ARMOR_QUILTED", "Jaqueta Rebitada"),
    ("ARMOR_LEATHER", "Armadura de Couro"),
    ("ARMOR_GREEN", "Armadura da Serpente"),
    ("ARMOR_BARBARIAN", "Armadura Bárbara"),
    ("ARMOR_BRONZE", "Armadura de Bronze"),
    ("ARMOR_CHAIN_ROBE", "Cota do Aprendiz"),
    ("ARMOR_RONIN", "Gibão de Ronin"),
    ("ARMOR_SUPER_CROW", "Ruína do Corvo"),
    ("ARMOR_SENSEI_KENDO", "Armadura de Kendo"),
    ("ARMOR_BLOOD_MASTER", "Couro Escarlate"),
    ("ARMOR_GUARD", "Armadura da Guarda"),
    ("ARMOR_CHAIN", "Cota de Malha"),
    ("ARMOR_CENTURION", "Cota de Centurião"),
    ("ARMOR_IMHOTEP", "Couraça de Imhotep"),
    ("ARMOR_STRONG_BARBARIAN", "Armadura Bárbara Reforçada"),
    ("ARMOR_VAL17_MANTLE", "Manto Poético"),
    ("ARMOR_MANTIS", "Armadura do Louva-a-deus"),
    ("ARMOR_GRAND_CHAIN", "Cota de Malha Pesada"),
    ("ARMOR_SPIKE", "Peitoral com Espinhos"),
    ("ARMOR_GILDED_CENTURION", "Cota Dourada de Centurião"),
    ("ARMOR_LEGIONER", "Armadura de Legionário"),
    ("ARMOR_SUPER_FEATHERED", "Coração de Corvo"),
)

ACTS_1_TO_3_HELMS = (
    ("HELM_LIGHT", "Elmo Leve"),
    ("HELM_KENDO_MASK", "Máscara de Kendo"),
    ("HELM_CONICAL_HAT", "Chapéu Cônico"),
    ("HELM_SOLDIER_KABUTO", "Kabuto de Soldado"),
    ("HELM_GABLED", "Elmo Pontudo"),
    ("HELM_GREEN_MASK", "Máscara da Serpente"),
    ("HELM_CLOSED", "Elmo Fechado"),
    ("HELM_SUPER_MASK", "Máscara Sacral"),
    ("HELM_LOBSTER", "Elmo de Lagosta"),
    ("HELM_VIKING", "Chifre Longo"),
    ("HELM_BLOOD", "Elmo de Sangue"),
    ("HELM_SMART_GABLED", "Elmo de Parada"),
    ("HELM_TAIL", "Elmo com Pluma"),
    ("HELM_KABUTO", "Kabuto"),
    ("HELM_HARDENED", "Elmo Reforçado"),
    ("HELM_BRONZE", "Elmo de Bronze"),
    ("HELM_SUPER_STRIPS", "Chifre Dourado"),
    ("HELM_STEEL", "Elmo de Aço"),
    ("HELM_MANTIS", "Elmo do Louva-a-deus"),
    ("HELM_SPIKE", "Elmo com Espinhos"),
    ("HELM_GENERAL", "Kabuto de General"),
    ("HELM_SUPER_JOKER", "Bênção do Bobo"),
    ("HELM_CRESCENT", "Elmo Crescente"),
    ("HELM_MOON", "Coroa Lunar"),
    ("HELM_HORNED", "Elmo com Chifres"),
    ("HELM_LEGIONER", "Elmo de Legionário"),
)

# Candidatos já selecionados antes do fechamento dos Atos I-III. Eles são
# preservados para não alterar silenciosamente seeds/ensaios em andamento.
ADDITIONAL_EXPERIMENTAL_WEAPONS = (
    ("WEAPON_CYBER_DRAGON_KUSARIGAMA", "Kusarigama Cibernética"),
    ("WEAPON_HW14_BROOM", "Vassoura"),
    ("WEAPON_NAGINATA", "Naginata"),
)

ADDITIONAL_EXPERIMENTAL_ARMORS = (
    ("ARMOR_ALLOY", "Armadura de Liga"),
    ("ARMOR_DRAGON_JAWS", "Peitoral de Escamas"),
    ("ARMOR_EMERALD_BREASTPLATE", "Cota de Esmeralda"),
    ("ARMOR_RED_STEEL", "Armadura de Aço Vermelho"),
    ("ARMOR_TWILIGHT", "Manto do Crepúsculo"),
)

ADDITIONAL_EXPERIMENTAL_HELMS = (
    ("HELM_ADVANCED_CONICAL", "Elmo Cônico Avançado"),
    ("HELM_SAMURAIS", "Elmo Samurai"),
    ("HELM_SILVER", "Kabuto de Prata"),
)


def _merge_catalogs(*catalogs: tuple[tuple[str, str], ...]) -> tuple[tuple[str, str], ...]:
    merged: dict[str, str] = {}
    for catalog in catalogs:
        merged.update(catalog)
    return tuple(merged.items())


EXPANDED_WEAPONS = _merge_catalogs(ACTS_1_TO_3_WEAPONS, ADDITIONAL_EXPERIMENTAL_WEAPONS)
EXPANDED_ARMORS = _merge_catalogs(ACTS_1_TO_3_ARMORS, ADDITIONAL_EXPERIMENTAL_ARMORS)
EXPANDED_HELMS = _merge_catalogs(ACTS_1_TO_3_HELMS, ADDITIONAL_EXPERIMENTAL_HELMS)

VALIDATED_WEAPON_IDS = frozenset(item_id for item_id, _ in WEAPONS)
VALIDATED_ARMOR_IDS = frozenset(item_id for item_id, _ in ARMORS)
VALIDATED_HELM_IDS = frozenset(item_id for item_id, _ in HELMS)
EXPERIMENTAL_WEAPONS = tuple(
    item for item in EXPANDED_WEAPONS if item[0] not in VALIDATED_WEAPON_IDS
)
EXPERIMENTAL_ARMORS = tuple(
    item for item in EXPANDED_ARMORS if item[0] not in VALIDATED_ARMOR_IDS
)
EXPERIMENTAL_HELMS = tuple(
    item for item in EXPANDED_HELMS if item[0] not in VALIDATED_HELM_IDS
)

EXPERIMENTAL_MAGICS = (
    ("MAGIC_BOMB", "Explosão Sombria"),
    ("MAGIC_CYBER_DRAGON_RAY", "Reator de Isótopos"),
    ("MAGIC_DEATH_RAY", "Raio de Força"),
    ("MAGIC_ENERGY_BALL", "Bola de Energia"),
    ("MAGIC_LIGHTNING_ARROW", "Flecha de Relâmpago"),
    ("MAGIC_WATER_BALL", "Bola de Água"),
    ("MAGIC_WAVE", "Onda de Força"),
)

ITEM_LABELS = dict((
    *WEAPONS,
    *ARMORS,
    *HELMS,
    *EXPANDED_WEAPONS,
    *EXPANDED_ARMORS,
    *EXPANDED_HELMS,
    *EXPERIMENTAL_MAGICS,
    ("NoMagic", "Sem Magia"),
))
EXPERIMENTAL_WEAPON_IDS = frozenset(item_id for item_id, _ in EXPERIMENTAL_WEAPONS)
EXPERIMENTAL_ARMOR_IDS = frozenset(item_id for item_id, _ in EXPERIMENTAL_ARMORS)
EXPERIMENTAL_HELM_IDS = frozenset(item_id for item_id, _ in EXPERIMENTAL_HELMS)
EXPERIMENTAL_MAGIC_IDS = frozenset(item_id for item_id, _ in EXPERIMENTAL_MAGICS)
EXPANDED_WEAPON_IDS = frozenset(item_id for item_id, _ in EXPANDED_WEAPONS)
EXPANDED_ARMOR_IDS = frozenset(item_id for item_id, _ in EXPANDED_ARMORS)
EXPANDED_HELM_IDS = frozenset(item_id for item_id, _ in EXPANDED_HELMS)
ACTS_1_TO_3_WEAPON_IDS = frozenset(item_id for item_id, _ in ACTS_1_TO_3_WEAPONS)
ACTS_1_TO_3_ARMOR_IDS = frozenset(item_id for item_id, _ in ACTS_1_TO_3_ARMORS)
ACTS_1_TO_3_HELM_IDS = frozenset(item_id for item_id, _ in ACTS_1_TO_3_HELMS)
CATALOG_ONLY_ACTS_1_TO_3_IDS = frozenset({
    "ARMOR_VAL17_MANTLE",
    "WEAPON_HW16_SCYTHE",
    "WEAPON_HW16_SICKLES",
    "WEAPON_SUPER_DADAO",
})
ALLOWED_WEAPON_IDS = VALIDATED_WEAPON_IDS | EXPERIMENTAL_WEAPON_IDS
ALLOWED_ARMOR_IDS = VALIDATED_ARMOR_IDS | EXPERIMENTAL_ARMOR_IDS
ALLOWED_HELM_IDS = VALIDATED_HELM_IDS | EXPERIMENTAL_HELM_IDS
ALLOWED_MAGIC_IDS = frozenset({"NoMagic"}) | EXPERIMENTAL_MAGIC_IDS

STANDARD_LOADOUT = EquipmentLoadout(
    weapon="WEAPON_NINJA_SWORD",
    armor="ARMOR_OLD_LEATHER",
    helm="Head",
    magic="NoMagic",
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
    if loadout.magic not in ALLOWED_MAGIC_IDS:
        raise ValueError(f"Magia LAN não permitida: {loadout.magic}")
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
    if mode == EQUIPMENT_MODE_EXPANDED:
        weapon_pool = EXPANDED_WEAPONS
        armor_pool = EXPANDED_ARMORS
        helm_pool = EXPANDED_HELMS
        magic_pool = EXPERIMENTAL_MAGICS
    else:
        weapon_pool = WEAPONS
        armor_pool = ARMORS
        helm_pool = HELMS
        magic_pool = (("NoMagic", "Sem Magia"),) * 2

    weapon_ids = generator.sample([item_id for item_id, _ in weapon_pool], 2)
    armor_ids = generator.sample([item_id for item_id, _ in armor_pool], 2)
    helm_ids = generator.sample([item_id for item_id, _ in helm_pool], 2)
    magic_ids = generator.sample([item_id for item_id, _ in magic_pool], 2)
    return (
        EquipmentLoadout(weapon_ids[0], armor_ids[0], helm_ids[0], magic_ids[0]),
        EquipmentLoadout(weapon_ids[1], armor_ids[1], helm_ids[1], magic_ids[1]),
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
        "magic": loadout.magic,
        "magicLabel": ITEM_LABELS[loadout.magic],
    }


def select_match_presets(seed: int) -> tuple[str, str]:
    """Compatibilidade com ferramentas antigas; o protocolo novo usa loadouts."""

    if not 1 <= seed <= 0xFFFFFFFFFFFFFFFF:
        raise ValueError("seed deve ficar no intervalo uint64 sem zero")
    return "initial", "initial"
