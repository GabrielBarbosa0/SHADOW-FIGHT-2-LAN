package com.sf2.lan;

import java.util.Arrays;

/** Loadout humano explícito, sem magia, arma de longo alcance ou encantamento. */
final class LanEquipmentPreset {
    static final String[] WEAPONS = {
        "WEAPON_NINJA_SWORD", "WEAPON_KNIVES", "WEAPON_KNUCKLES", "WEAPON_NUNCHAKU",
        "WEAPON_KATANA", "WEAPON_STAFF", "WEAPON_KUSARIGAMA", "WEAPON_DAGGERS"
    };
    static final String[] ARMORS = {
        "ARMOR_OLD_LEATHER", "ARMOR_LEATHER", "ARMOR_CHAIN", "ARMOR_BRONZE",
        "ARMOR_KENDO", "ARMOR_RONIN"
    };
    static final String[] HELMS = {
        "Head", "HELM_BRONZE", "HELM_IRON", "HELM_HARDENED",
        "HELM_CONICAL_HAT", "HELM_KENDO_MASK"
    };

    final String avatar = "avatar_hero";
    final String skeleton = "Skeleton";
    final String ranged = "NoRanged";
    final String magic = "NoMagic";
    final String armor;
    final String helm;
    final String weapon;

    LanEquipmentPreset(String weapon, String armor, String helm) {
        if (!contains(WEAPONS, weapon) || !contains(ARMORS, armor) || !contains(HELMS, helm)) {
            throw new IllegalArgumentException("equipamento LAN fora do catalogo seguro");
        }
        this.weapon = weapon;
        this.armor = armor;
        this.helm = helm;
    }

    static LanEquipmentPreset standard() {
        return new LanEquipmentPreset("WEAPON_NINJA_SWORD", "ARMOR_OLD_LEATHER", "Head");
    }

    private static boolean contains(String[] values, String candidate) {
        return Arrays.asList(values).contains(candidate);
    }
}
