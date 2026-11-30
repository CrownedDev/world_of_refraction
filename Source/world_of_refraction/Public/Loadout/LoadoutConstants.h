
#pragma once

namespace LoadoutConstants
{
    constexpr int32 MAX_WEAPON_ABILITIES = 6;
    constexpr int32 MAX_GRANTED_ABILITIES = 5;

    constexpr int32 MAX_SPELL_SLOTS = 6;
    constexpr int32 MAX_RING_SPELLS = 6;

    constexpr int32 MAX_BD_ELEMENT_POOLS = 7;

    constexpr int32 MAX_PAYLOADS = 9;

    constexpr int32 MAX_WEAPONS_GENERIC = 2;
    constexpr int32 MAX_WEAPONS_ELEMENTAL = 1;

    constexpr int32 LOADOUT_TOTAL_BUDGET = 5;

    // D-147, Q-357, D-206
    constexpr int32 WEAPON_FRAME_COST = 1;
    constexpr int32 ADAPTER_FRAME_COST = 0;
    constexpr int32 CRYSTAL_ATTACHMENT_COST = 1;
    constexpr int32 EVOLUTION_SLOT_COST = 2;

    // D-287, D-206
    constexpr int32 GENERIC_WEAPON_COST = 1;
    constexpr int32 GENERIC_ADAPTER_COST = 2;
    constexpr int32 RESONATOR_WEAPON_COST = 2;
    constexpr int32 RESONATOR_ADAPTER_COST = 1;
    constexpr int32 REFRACTOR_GEAR_COST = 2;
    constexpr int32 LOADOUT_CRYSTAL_COST = 0;
    constexpr int32 LOADOUT_STONE_COST = 0;
    constexpr int32 LOADOUT_EVOLUTION_COST = 2;
    constexpr int32 LOADOUT_EVOLUTION_ALONE_COST = 2;

    // D-206
    constexpr int32 EVOLUTION_ALONE_SLOT_COST = LOADOUT_EVOLUTION_ALONE_COST;

    constexpr int32 EVOLUTION_PRIMARY_SLOT_COST = EVOLUTION_ALONE_SLOT_COST;

    // D-206, D-287
    constexpr int32 MAX_GENERIC_LOADOUT_ITEMS = 3;
    // CL-11
    constexpr int32 MAX_RESONATOR_ADAPTERS = 5;

    constexpr int32 MAX_EVOLUTION_SPELLS = 6;

    // D-143, Q-354, D-280
    constexpr int32 MAX_EQUIPPED_S_TIER_CRYSTALS = 1;

    // OBSOLETE (B-354, D-143 retires D-072's bands): utility crystal tier caps per character, crystals carried in item slots, counted per crystal, bands combined.
    constexpr int32 MAX_UTILITY_CRYSTALS_S_TIER = 1;
    constexpr int32 MAX_UTILITY_CRYSTALS_A_B_TIER = 2;
    constexpr int32 MAX_UTILITY_CRYSTALS_C_D_TIER = 3;
    constexpr int32 MAX_UTILITY_CRYSTALS_E_F_TIER = 4;
}