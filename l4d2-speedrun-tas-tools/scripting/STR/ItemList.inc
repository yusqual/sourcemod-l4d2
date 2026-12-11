#if defined ITEMLIST_INCLUDED
    #endinput
#endif
#define ITEMLIST_INCLUDED

/**
 * @file STR/ItemList.inc
 * @brief 武器与可搬运物品类名映射表（索引 0 为 "NULL"，共 37 项）。
 *
 * 用于录制时将武器实体类名映射为整数索引，回放时根据索引匹配实体并注入 ucmd->weaponselect。
 */

#define ITEMS_COUNT 37

char g_Items[ITEMS_COUNT][] =
{
    "NULL",
    "weapon_upgradepack_incendiary",
    "weapon_upgradepack_explosive",
    "weapon_pistol",
    "weapon_pistol_magnum",
    "weapon_adrenaline",
    "weapon_pain_pills",
    "weapon_vomitjar",
    "weapon_pipe_bomb",
    "weapon_molotov",
    "weapon_defibrillator",
    "weapon_first_aid_kit",
    "weapon_shotgun_chrome",
    "weapon_pumpshotgun",
    "weapon_shotgun_spas",
    "weapon_autoshotgun",
    "weapon_smg",
    "weapon_smg_silenced",
    "weapon_rifle",
    "weapon_rifle_ak47",
    "weapon_rifle_desert",
    "weapon_hunting_rifle",
    "weapon_sniper_military",
    "weapon_rifle_m60",
    "weapon_grenade_launcher",
    "weapon_chainsaw",
    "weapon_melee",
    // CSS 武器
    "weapon_smg_mp5",
    "weapon_rifle_sg552",
    "weapon_sniper_awp",
    "weapon_sniper_scout",
    // 可搬运物品
    "weapon_gascan",
    "weapon_propanetank",
    "weapon_oxygentank",
    "weapon_fireworkcrate",
    "weapon_gnome",
    "weapon_cola_bottles"
};
