package com.sf2.lan;

import java.util.Arrays;

/** Loadout humano explícito, sem arma de longo alcance ou encantamento. */
final class LanEquipmentPreset {
    static final String[] WEAPONS = {
        "WEAPON_NINJA_SWORD", "WEAPON_KNIVES", "WEAPON_KNUCKLES", "WEAPON_NUNCHAKU",
        "WEAPON_KATANA", "WEAPON_STAFF", "WEAPON_KUSARIGAMA", "WEAPON_DAGGERS",
        "WEAPON_SAI", "WEAPON_STEEL_BATONS", "WEAPON_MACHETE",
        "WEAPON_SUPER_KUSARIGAMA", "WEAPON_CRESCENT_KNIVES", "WEAPON_TONFA",
        "WEAPON_SUPER_HAMMERS", "WEAPON_KERIS", "WEAPON_SUPER_AXES", "WEAPON_SWORDS",
        "WEAPON_SHUANG_GOU", "WEAPON_STEEL_NUNCHAKU", "WEAPON_SUPER_SPEAR",
        "WEAPON_HW14_SCYTHE", "WEAPON_HW16_SCYTHE", "WEAPON_STILETTOS",
        "WEAPON_HEAVY_STAFF", "WEAPON_AXES", "WEAPON_BIG_SWORDS", "WEAPON_STEEL_CLAWS",
        "WEAPON_SUPER_DADAO", "WEAPON_CHINESE_SABERS", "WEAPON_HW16_SICKLES",
        "WEAPON_YARI", "WEAPON_SUPER_GLAIVE", "WEAPON_CYBER_DRAGON_KUSARIGAMA",
        "WEAPON_HW14_BROOM", "WEAPON_NAGINATA"
    };
    static final String[] ARMORS = {
        "ARMOR_OLD_LEATHER", "ARMOR_LEATHER", "ARMOR_CHAIN", "ARMOR_BRONZE",
        "ARMOR_KENDO", "ARMOR_RONIN", "ARMOR_ROBE", "ARMOR_SUPER_SPIKED",
        "ARMOR_FOREIGN", "ARMOR_QUILTED", "ARMOR_GREEN", "ARMOR_BARBARIAN",
        "ARMOR_CHAIN_ROBE", "ARMOR_SUPER_CROW", "ARMOR_SENSEI_KENDO",
        "ARMOR_BLOOD_MASTER", "ARMOR_GUARD", "ARMOR_CENTURION", "ARMOR_IMHOTEP",
        "ARMOR_STRONG_BARBARIAN", "ARMOR_VAL17_MANTLE", "ARMOR_MANTIS",
        "ARMOR_GRAND_CHAIN", "ARMOR_SPIKE", "ARMOR_GILDED_CENTURION",
        "ARMOR_LEGIONER", "ARMOR_SUPER_FEATHERED", "ARMOR_ALLOY", "ARMOR_DRAGON_JAWS",
        "ARMOR_EMERALD_BREASTPLATE", "ARMOR_RED_STEEL", "ARMOR_TWILIGHT"
    };
    static final String[] HELMS = {
        "Head", "HELM_BRONZE", "HELM_IRON", "HELM_HARDENED",
        "HELM_CONICAL_HAT", "HELM_KENDO_MASK", "HELM_LIGHT", "HELM_SOLDIER_KABUTO",
        "HELM_GABLED", "HELM_GREEN_MASK", "HELM_CLOSED", "HELM_SUPER_MASK",
        "HELM_LOBSTER", "HELM_VIKING", "HELM_BLOOD", "HELM_SMART_GABLED", "HELM_TAIL",
        "HELM_KABUTO", "HELM_SUPER_STRIPS", "HELM_STEEL", "HELM_MANTIS", "HELM_SPIKE",
        "HELM_GENERAL", "HELM_SUPER_JOKER", "HELM_CRESCENT", "HELM_MOON", "HELM_HORNED",
        "HELM_LEGIONER", "HELM_ADVANCED_CONICAL", "HELM_SAMURAIS", "HELM_SILVER"
    };
    static final String[] MAGICS = {
        "NoMagic", "MAGIC_BOMB", "MAGIC_CYBER_DRAGON_RAY", "MAGIC_DEATH_RAY",
        "MAGIC_ENERGY_BALL", "MAGIC_LIGHTNING_ARROW", "MAGIC_WATER_BALL", "MAGIC_WAVE"
    };

    final String avatar = "avatar_hero";
    final String skeleton = "Skeleton";
    final String ranged = "NoRanged";
    final String magic;
    final String armor;
    final String helm;
    final String weapon;

    LanEquipmentPreset(String weapon, String armor, String helm) {
        this(weapon, armor, helm, "NoMagic");
    }

    LanEquipmentPreset(String weapon, String armor, String helm, String magic) {
        if (!contains(WEAPONS, weapon) || !contains(ARMORS, armor)
            || !contains(HELMS, helm) || !contains(MAGICS, magic)) {
            throw new IllegalArgumentException("equipamento LAN fora do catalogo seguro");
        }
        this.weapon = weapon;
        this.armor = armor;
        this.helm = helm;
        this.magic = magic;
    }

    static LanEquipmentPreset standard() {
        return new LanEquipmentPreset("WEAPON_NINJA_SWORD", "ARMOR_OLD_LEATHER", "Head");
    }

    private static boolean contains(String[] values, String candidate) {
        return Arrays.asList(values).contains(candidate);
    }
}
