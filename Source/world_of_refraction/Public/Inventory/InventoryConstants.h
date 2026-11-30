
#pragma once

#include "CoreMinimal.h"
#include "Loadout/LoadoutConstants.h"

namespace InventoryConstants
{

    constexpr int32 MAX_LEARNED_SPELLS = 50;

    constexpr int32 MAX_LEARNED_ABILITIES = 50;

    // D-250
    // OBSOLETE: delete after Crown's checkpoint 6.
    constexpr bool CARRY_IS_CAPPED = false;

    constexpr int32 UNLIMITED_CARRY_ROOM = MAX_int32;

    // OBSOLETE (D-250) as a cap; the test kit still gives this many.
    constexpr int32 MAX_WEAPON_INVENTORY_SLOTS = 20;

    // OBSOLETE (D-250) as a cap; the test kit still gives this many.
    constexpr int32 MAX_RING_INVENTORY_SLOTS = 20;

    constexpr int32 MAX_EVOLUTION_CRYSTALS = 10;

    constexpr int32 MAX_EVOLUTION_ITEMS = 5;

    constexpr int32 CRYSTAL_PER_TIER_CAP = 20;

    // D-097, Q-203, D-250
    constexpr int32 ITEM_SLOTS_START = 10;

    // Q-239
    // TODO: tune.
    constexpr int32 ITEM_SLOTS_MAX = 20;

    // Q-203, Q-250
    // TODO: tune, per item once items say.
    constexpr int32 ITEM_STACK_MAX = 10;

    constexpr int32 WEAPON_BASE_SLOT_COST = LoadoutConstants::WEAPON_FRAME_COST;  // Q-357

    constexpr int32 WEAPON_CRYSTAL_SLOT_COST = LoadoutConstants::WEAPON_FRAME_COST + LoadoutConstants::CRYSTAL_ATTACHMENT_COST;

    // Q-357
    constexpr int32 WEAPON_EVOLUTION_SLOT_COST = LoadoutConstants::WEAPON_FRAME_COST + LoadoutConstants::EVOLUTION_SLOT_COST;

    constexpr int32 RING_BASE_SLOT_COST = LoadoutConstants::ADAPTER_FRAME_COST + LoadoutConstants::CRYSTAL_ATTACHMENT_COST;

    // Q-357
    constexpr int32 RING_EVOLUTION_SLOT_COST = LoadoutConstants::ADAPTER_FRAME_COST + LoadoutConstants::EVOLUTION_SLOT_COST;

    constexpr int32 ITEM_CAPACITY_S = 3;

    constexpr int32 ITEM_CAPACITY_A = 5;

    constexpr int32 ITEM_CAPACITY_B = 8;

    constexpr int32 ITEM_CAPACITY_C = 12;

    constexpr int32 ITEM_CAPACITY_D = 15;

    constexpr int32 ITEM_CAPACITY_E = 20;

    constexpr int32 ITEM_CAPACITY_F = 25;

    constexpr int32 ITEM_CAPACITY_TOTAL = ITEM_CAPACITY_S + ITEM_CAPACITY_A + ITEM_CAPACITY_B +
                                          ITEM_CAPACITY_C + ITEM_CAPACITY_D + ITEM_CAPACITY_E +
                                          ITEM_CAPACITY_F;

    constexpr int32 MAX_ITEM_LOADOUT_SLOTS = 6;

    constexpr int32 MAX_QUANTITY_PER_ITEM_SLOT = 3;

    constexpr int32 ITEM_USES_PER_SLOT = 3;

    constexpr int32 MAX_ITEM_USES_PER_BATTLE = MAX_ITEM_LOADOUT_SLOTS * ITEM_USES_PER_SLOT;

    inline int32 GetItemCapacityForTier(int32 TierIndex)
    {
        switch (TierIndex)
        {
        case 0:
            return ITEM_CAPACITY_F;
        case 1:
            return ITEM_CAPACITY_E;
        case 2:
            return ITEM_CAPACITY_D;
        case 3:
            return ITEM_CAPACITY_C;
        case 4:
            return ITEM_CAPACITY_B;
        case 5:
            return ITEM_CAPACITY_A;
        case 6:
            return ITEM_CAPACITY_S;
        default:
            return 0;
        }
    }

    inline int32 GetWeaponSlotCost(bool bHasCrystal, bool bIsEvolved)
    {
        if (bIsEvolved)
            return WEAPON_EVOLUTION_SLOT_COST;
        if (bHasCrystal)
            return WEAPON_CRYSTAL_SLOT_COST;
        return WEAPON_BASE_SLOT_COST;
    }

    inline int32 GetRingSlotCost(bool bIsEvolved)
    {
        return bIsEvolved ? RING_EVOLUTION_SLOT_COST : RING_BASE_SLOT_COST;
    }
}
