// CrystalEffectTable.h
// Static effect-data lookups keyed by FCrystalId — the consumable item-crystal
// effects (DOT, heal, EP, buffs, status, etc.) and the per-tier BD energy
// bonus. Switch bodies transferred verbatim from UEvolutionItemData in commit 0.5 of
// the crystal/evolution refactor sequence.
//
// All values hardcoded. Code change required to rebalance. Future option to
// migrate to a UCurveTable without changing call sites.

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemConstants.h"
#include "Equipment/Crystals/AugmentStoneConstants.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Equipment/Crystals/StoneRowTable.h"
#include "Equipment/Crystals/StatStone.h"
#include "Combat/Actions/ActionPipsRules.h"

namespace CrystalEffectTable
{
    // ==================== ACTION COST (B-170c) ====================

    /** Q-170b: the actions an item use costs. Item crystals have no asset (this table is their data).
     *  B-645 (D-282, Crown): 1, an S-tier item 2 (the Action Stone's Second Wind too). */
    inline int32 GetActionCost(const FCrystalId &Id)
    {
        return ActionPipsRules::ItemCostForTier(Id.Tier == EItemTier::S_Tier);
    }

    // ==================== ACTION STONE (B-645, D-282) ====================

    /** The Action Stone in the stone socket of the weapon in hand: Actions at the holder's turn start, every
     *  EveryTurns of its own turns. */
    struct FActionStoneGain
    {
        int32 Actions = 0;
        int32 EveryTurns = 0;
    };

    /** Crown's table (D-282, Q-645): F 1 every 4, E 1 every 3, D 1 every 2, C 2 every 3, B 1 every turn, A 2 every 2,
     *  S 2 every turn. */
    inline FActionStoneGain GetActionStoneGain(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier: return {1, 4};
        case EItemTier::E_Tier: return {1, 3};
        case EItemTier::D_Tier: return {1, 2};
        case EItemTier::C_Tier: return {2, 3};
        case EItemTier::B_Tier: return {1, 1};
        case EItemTier::A_Tier: return {2, 2};
        case EItemTier::S_Tier: return {2, 1};
        default: return {};
        }
    }

    /** The Action Stone's combat use, Second Wind (D-282, Q-645): +SECOND_WIND_ACTIONS at the start of each of the
     *  user's next turns, for F 2, E 3, D 4, C 5, B 6, A 7, S 8 turns. */
    constexpr int32 SECOND_WIND_ACTIONS = 1;
    constexpr int32 SECOND_WIND_TURNS_AT_F = 2;
    inline int32 GetSecondWindTurns(EItemTier Tier)
    {
        return SECOND_WIND_TURNS_AT_F + static_cast<int32>(Tier) - static_cast<int32>(EItemTier::F_Tier);
    }

    // ==================== GARNET DOT ====================

    /** Garnet: percent of target MaxHP per turn. 0 for non-Garnet. */
    inline float GetDOTDamagePercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Garnet)
        {
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 5.0f;
        case EItemTier::E_Tier:
            return 7.0f;
        case EItemTier::D_Tier:
            return 9.0f;
        case EItemTier::C_Tier:
            return 11.0f;
        case EItemTier::B_Tier:
            return 13.0f;
        case EItemTier::A_Tier:
            return 15.0f;
        case EItemTier::S_Tier:
            return 16.0f;
        default:
            return 0.0f;
        }
    }

    /** Garnet: DOT duration in turns. 0 for non-Garnet. */
    inline int32 GetDOTDuration(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Garnet)
        {
            return 0;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 3;
        case EItemTier::E_Tier:
            return 3;
        case EItemTier::D_Tier:
            return 3;
        case EItemTier::C_Tier:
            return 3;
        case EItemTier::B_Tier:
            return 3;
        case EItemTier::A_Tier:
            return 3;
        case EItemTier::S_Tier:
            return 3;
        default:
            return 0;
        }
    }

    // ==================== SAPPHIRE HEAL ====================

    /** Healing Stone (D-252): percent more healing its target receives while the Healing Boost lasts
     *  (GetHealingBoostDuration). The same tier numbers as the heal it used to give. 0 for every other
     *  type. */
    inline float GetHealingBoostPercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::HealingStone)
        {
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 15.0f;
        case EItemTier::E_Tier:
            return 20.0f;
        case EItemTier::D_Tier:
            return 25.0f;
        case EItemTier::C_Tier:
            return 30.0f;
        case EItemTier::B_Tier:
            return 35.0f;
        case EItemTier::A_Tier:
            return 45.0f;
        case EItemTier::S_Tier:
            return 60.0f;
        default:
            return 0.0f;
        }
    }

    // ==================== SAPPHIRE LAST STAND WINDOW ====================

    /** Sapphire (reworked): Last Stand protection window in TURNS for a LIVING target. 0 for
     *  non-Sapphire. S = LONGEST window (best tier protects longest). Explicit per-tier curve —
     *  deliberately NOT reused from EMERALD_BONUS_TURN_DELAY (that curve is INVERTED: S=0, F=6, a
     *  bonus-turn DELAY) nor the shared buff-duration (S=2,F=4, also inverted). Every value is > 0
     *  so the granted LastStand effect is always stored — a duration-0 effect would be IsInstant()
     *  and take the no-store instant lane, so its single charge could never arm. */
    inline int32 GetLastStandWindow(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Sapphire)
        {
            return 0;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 2;
        case EItemTier::E_Tier:
            return 2;
        case EItemTier::D_Tier:
            return 3;
        case EItemTier::C_Tier:
            return 3;
        case EItemTier::B_Tier:
            return 4;
        case EItemTier::A_Tier:
            return 4;
        case EItemTier::S_Tier:
            return 5;
        default:
            return 0;
        }
    }

    // ==================== CITRINE EP RESTORE ====================

    /** Citrine: percent of target MaxEP restored. 0 for non-Citrine. */
    inline float GetEPRestorePercent(const FCrystalId &Id)
    {
        if (Id.Type == ECrystalType::EnergyPotion)
        {
            return ItemConstants::ENERGY_POTION_EP_PERCENT; // B-579: one strength, whatever its tier
        }
        if (Id.Type != ECrystalType::Citrine)
        {
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 30.0f;
        case EItemTier::E_Tier:
            return 40.0f;
        case EItemTier::D_Tier:
            return 50.0f;
        case EItemTier::C_Tier:
            return 60.0f;
        case EItemTier::B_Tier:
            return 70.0f;
        case EItemTier::A_Tier:
            return 85.0f;
        case EItemTier::S_Tier:
            return 100.0f;
        default:
            return 0.0f;
        }
    }

    // ==================== EMERALD SPEED ====================

    /** Emerald: turn-speed buff percent. 0 for non-Emerald. Stone×2 uniform curve
     *  (Balance framework); applied multiplicatively as ×(1 + pct/100) by
     *  TurnManager's effective-speed calc. */
    inline float GetSpeedBuffPercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Emerald)
        {
            return 0.0f;
        }
        const int32 i = TierHelpers::GetTierValue(Id.Tier);
        if (i < 0 || i >= 7)
        {
            return 0.0f;
        }
        return AugmentStoneConstants::STAT_CRYSTAL_BUFF_PERCENT[i];
    }

    /** Emerald: turns before the target's bonus turn. B-341 (D-133, the one bonus-turn rule): a
     *  bonus turn lands immediately after the current turn, so 0 for every tier (the description,
     *  the AI's valuation and the debug readers follow). OBSOLETE (B-341): the old F..S table
     *  EMERALD_BONUS_TURN_DELAY is no longer read. */
    inline int32 GetEmeraldBonusTurnDelay(const FCrystalId & /*Id*/)
    {
        return 0;
    }

    /** B-341 (Q-341b): bonus turns an Emerald grants: two at S, one below; 0 for a non-Emerald. */
    inline int32 GetEmeraldBonusTurnCount(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Emerald)
        {
            return 0;
        }
        return Id.Tier == EItemTier::S_Tier ? AugmentStoneConstants::EMERALD_S_BONUS_TURNS
                                            : AugmentStoneConstants::EMERALD_BONUS_TURNS;
    }

    // ==================== SHARED BUFF DURATION ====================

    /** Shared consumable buff/debuff duration curve (turns) by tier: F/E=4,
     *  D/C/B=3, A/S=2. 0 for any unmapped tier. The per-crystal-type gate lives
     *  in each caller (GetCrystal/Gamble/ResistanceDuration). */
    inline int32 GetStandardConsumableDurationForTier(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier:
            return 4;
        case EItemTier::E_Tier:
            return 4;
        case EItemTier::D_Tier:
            return 3;
        case EItemTier::C_Tier:
            return 3;
        case EItemTier::B_Tier:
            return 3;
        case EItemTier::A_Tier:
            return 2;
        case EItemTier::S_Tier:
            return 2;
        default:
            return 0;
        }
    }

    /** Healing Stone (D-252): how many turns its Healing Boost lasts, on the shared curve. 0 for every other type. */
    inline int32 GetHealingBoostDuration(const FCrystalId &Id)
    {
        return Id.Type == ECrystalType::HealingStone ? GetStandardConsumableDurationForTier(Id.Tier) : 0;
    }

    /** Shared duration table for Emerald/Amber/Opal buffs. 0 otherwise. */
    inline int32 GetCrystalDuration(const FCrystalId &Id)
    {
        switch (Id.Type)
        {
        case ECrystalType::Emerald:
        case ECrystalType::Amber:
        case ECrystalType::Opal:
            break;
        default:
            return 0;
        }
        return GetStandardConsumableDurationForTier(Id.Tier);
    }

    // ==================== OPAL CRIT ====================

    /** Opal: crit-chance buff/debuff percent. 0 for non-Opal. Stone×2 uniform
     *  curve (Balance framework): applied multiplicatively as ×(1 + pct/100) by
     *  GetCriticalChance after the crit additive→multiplicative conversion. */
    inline float GetCritBuffPercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Opal)
        {
            return 0.0f;
        }
        const int32 i = TierHelpers::GetTierValue(Id.Tier);
        if (i < 0 || i >= 7)
        {
            return 0.0f;
        }
        return AugmentStoneConstants::STAT_CRYSTAL_BUFF_PERCENT[i];
    }

    // Opal guaranteed-crit WINDOW duration (turns), ASCENDING by tier — higher
    // tier = longer window. Distinct from the shared descending consumable-buff
    // duration. 0 for non-Opal.
    inline int32 GetOpalCritWindowDuration(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Opal)
        {
            return 0;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 1;
        case EItemTier::E_Tier:
            return 1;
        case EItemTier::D_Tier:
            return 2;
        case EItemTier::C_Tier:
            return 2;
        case EItemTier::B_Tier:
            return 2;
        case EItemTier::A_Tier:
            return 3;
        case EItemTier::S_Tier:
            return 3;
        default:
            return 0;
        }
    }

    // Opal crit-damage rider % — small bonus alongside the guaranteed-crit window.
    // Deliberately well under CritStone's curve (Opal = WHEN you crit + a little
    // harder; CritStone = the heavy crit-damage investment). 0 for non-Opal.
    inline float GetOpalCritDamageRider(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Opal)
        {
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 5.0f;
        case EItemTier::E_Tier:
            return 8.0f;
        case EItemTier::D_Tier:
            return 10.0f;
        case EItemTier::C_Tier:
            return 12.0f;
        case EItemTier::B_Tier:
            return 15.0f;
        case EItemTier::A_Tier:
            return 18.0f;
        case EItemTier::S_Tier:
            return 20.0f;
        default:
            return 0.0f;
        }
    }

    // ==================== AMETHYST GAMBLE ====================

    /** Amethyst: chance to roll a buff (vs debuff). 0 for non-Amethyst. */
    inline float GetBuffChancePercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Amethyst)
        {
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 10.0f;
        case EItemTier::E_Tier:
            return 20.0f;
        case EItemTier::D_Tier:
            return 30.0f;
        case EItemTier::C_Tier:
            return 40.0f;
        case EItemTier::B_Tier:
            return 50.0f;
        case EItemTier::A_Tier:
            return 60.0f;
        case EItemTier::S_Tier:
            return 70.0f;
        default:
            return 0.0f;
        }
    }

    /** Amethyst: gamble effect magnitude. 0 for non-Amethyst. */
    inline float GetGambleMagnitudePercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Amethyst)
        {
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 10.0f;
        case EItemTier::E_Tier:
            return 15.0f;
        case EItemTier::D_Tier:
            return 20.0f;
        case EItemTier::C_Tier:
            return 25.0f;
        case EItemTier::B_Tier:
            return 30.0f;
        case EItemTier::A_Tier:
            return 35.0f;
        case EItemTier::S_Tier:
            return 40.0f;
        default:
            return 0.0f;
        }
    }

    /** Amethyst: gamble effect duration in turns. 0 for non-Amethyst. */
    inline int32 GetGambleDuration(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Amethyst)
        {
            return 0;
        }
        return GetStandardConsumableDurationForTier(Id.Tier);
    }

    // ==================== IOLITE CLEANSE ====================

    /** Iolite: number of effects to remove (ItemConstants::IOLITE_REMOVE_ALL = all).
     *  0 for non-Iolite. */
    inline int32 GetEffectsToRemoveCount(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Iolite)
        {
            return 0;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 1;
        case EItemTier::E_Tier:
            return 1;
        case EItemTier::D_Tier:
            return 2;
        case EItemTier::C_Tier:
            return 2;
        case EItemTier::B_Tier:
            return 3;
        case EItemTier::A_Tier:
            return 3;
        case EItemTier::S_Tier:
            return ItemConstants::IOLITE_REMOVE_ALL;
        default:
            return 0;
        }
    }

    // ==================== QUARTZ STATUS CLEAR ====================

    /** Quartz: fraction of status bar cleared. 0 for non-Quartz. */
    inline float GetStatusClearPercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Quartz)
        {
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 25.0f;
        case EItemTier::E_Tier:
            return 35.0f;
        case EItemTier::D_Tier:
            return 45.0f;
        case EItemTier::C_Tier:
            return 55.0f;
        case EItemTier::B_Tier:
            return 65.0f;
        case EItemTier::A_Tier:
            return 80.0f;
        case EItemTier::S_Tier:
            return 100.0f;
        default:
            return 0.0f;
        }
    }

    /** Quartz: elemental resistance duration in turns. 0 for non-Quartz. */
    inline int32 GetResistanceDuration(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Quartz)
        {
            return 0;
        }
        return GetStandardConsumableDurationForTier(Id.Tier);
    }

    // ==================== ELEMENTAL BUILDUP ====================

    /** Shared status-bar buildup table for Garnet/Citrine/Onyx/Amethyst. 0 otherwise. */
    inline float GetElementalBuildupPercent(const FCrystalId &Id)
    {
        switch (Id.Type)
        {
        case ECrystalType::Garnet:
        case ECrystalType::Citrine:
        case ECrystalType::Onyx:
        case ECrystalType::Amethyst:
            break;
        default:
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 10.0f;
        case EItemTier::E_Tier:
            return 15.0f;
        case EItemTier::D_Tier:
            return 20.0f;
        case EItemTier::C_Tier:
            return 30.0f;
        case EItemTier::B_Tier:
            return 40.0f;
        case EItemTier::A_Tier:
            return 50.0f;
        case EItemTier::S_Tier:
            return 60.0f;
        default:
            return 0.0f;
        }
    }

    // ==================== BUFF PERCENTAGE (nested type+tier table) ====================

    /** Amber (defense): buff magnitude. 0 for any other type. Opal crit and
     *  Emerald speed each have a single live source (GetCritBuffPercent /
     *  GetSpeedBuffPercent); their duplicate arms were removed from this table.
     *  Out-of-line — tier switch body in CrystalEffectTable.cpp. */
    WORLD_OF_REFRACTION_API float GetAmberDefensePercent(const FCrystalId &Id);

    // ==================== ONYX SILENCE ====================

    /** Onyx: silence magnitude. 0 for non-Onyx. */
    inline float GetSilencePercentage(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Onyx)
        {
            return 0.0f;
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return 15.0f;
        case EItemTier::E_Tier:
            return 25.0f;
        case EItemTier::D_Tier:
            return 35.0f;
        case EItemTier::C_Tier:
            return 50.0f;
        case EItemTier::B_Tier:
            return 65.0f;
        case EItemTier::A_Tier:
            return 80.0f;
        case EItemTier::S_Tier:
            return 100.0f;
        default:
            return 0.0f;
        }
    }

    // ==================== OPAL REVEALS (S-tier only) ====================

    /** Opal+S only: reveals target HP. */
    inline bool GetRevealsHP(const FCrystalId &Id)
    {
        return Id.Type == ECrystalType::Opal && Id.Tier == EItemTier::S_Tier;
    }

    /** Opal+S only: reveals target stats. */
    inline bool GetRevealsStats(const FCrystalId &Id)
    {
        return Id.Type == ECrystalType::Opal && Id.Tier == EItemTier::S_Tier;
    }

    // ==================== BROKEN DARKNESS ENERGY BONUS (Tier-only) ====================

    /** Fraction of the target BD's MaxEP granted as absorption energy when a GEM is used on them.
     *  Tier-scaled (F=0.10 .. S=0.70). A stone of any kind grants none (B-353b: the old list missed
     *  Luck, Reflex and Healing; one predicate now). */
    inline float GetBrokenDarknessEnergyPercent(const FCrystalId &Id)
    {
        if (Id.Type == ECrystalType::None || CrystalTypeHelpers::IsAugmentStoneType(Id.Type) || CrystalTypeHelpers::IsPotionType(Id.Type))
        {
            return 0.0f; // B-579: a potion is not a gem either
        }
        switch (Id.Tier)
        {
        case EItemTier::F_Tier:
            return ItemConstants::BD_ENERGY_PERCENT_F;
        case EItemTier::E_Tier:
            return ItemConstants::BD_ENERGY_PERCENT_E;
        case EItemTier::D_Tier:
            return ItemConstants::BD_ENERGY_PERCENT_D;
        case EItemTier::C_Tier:
            return ItemConstants::BD_ENERGY_PERCENT_C;
        case EItemTier::B_Tier:
            return ItemConstants::BD_ENERGY_PERCENT_B;
        case EItemTier::A_Tier:
            return ItemConstants::BD_ENERGY_PERCENT_A;
        case EItemTier::S_Tier:
            return ItemConstants::BD_ENERGY_PERCENT_S;
        default:
            return 0.0f;
        }
    }

    /** General stone base-percent curve, keyed by stone type + tier. The whole
     *  stat-stone family shares ONE curve (Balance framework — uniform numbers):
     *    DamageStone  -> 3/5/7/9/11/13/15 (F..S)
     *    DefenseStone -> 3/5/7/9/11/13/15 (F..S)  (same shared curve)
     *  0 for any non-stat-stone type (no StoneRowTable row). */
    inline float GetStoneBasePercent(ECrystalType Type, EItemTier Tier)
    {
        if (!StoneRowTable::Find(Type))
        {
            return 0.0f;
        }
        const int32 i = TierHelpers::GetTierValue(Tier);
        if (i < 0 || i >= 7)
        {
            return 0.0f;
        }
        return AugmentStoneConstants::STONE_BASE_PERCENT[i];
    }

    /** The sub-stat a stone amplifies. ESubStat::None for a stone with no sub-stat
     *  and for any non-stone. Consumed by GetAttachedStonePercent and
     *  the per-read-site stat-stone hooks. */
    inline ESubStat StoneTargetStat(ECrystalType Type)
    {
        const FStoneRow *Row = StoneRowTable::Find(Type);
        return Row ? Row->Stat : ESubStat::None;
    }

    /** Percent a stone ATTACHMENT grants for a specific sub-stat — the hook each
     *  read-site calls (e.g. Defense in GetDefenderFlatDefense, RawDamage in the
     *  Step 1.25 damage path). 0 unless the attachment is a augment stone whose
     *  target stat matches Stat. */
    inline float GetAttachedStonePercent(const FRuntimeAttachedItem &Att, ESubStat Stat)
    {
        if (Att.IsFusion())
        {
            // Broken = dead stat: an elemental fusion at 0 durability stops contributing
            // ALL its stat percents. Augmented (stone+stone) fusions never wear, so
            // their IsBroken is always false — exempt automatically (HasGemHalf gate).
            if (Att.Fusion.IsBroken())
            {
                return 0.0f;
            }
            // Both halves contribute: each stat-stone half whose target == Stat adds
            // its tiered %; a gem half (StoneTargetStat -> None) contributes nothing.
            // Plus the fusion STAT bonus (TV(A)+TV(B))/2 when it targets Stat. (This
            // /2 STAT bonus is distinct from the Stage-A durability bonus formula.)
            float Total = 0.0f;
            const FCrystalId &A = Att.Fusion.Id.HalfA;
            const FCrystalId &B = Att.Fusion.Id.HalfB;
            if (StoneTargetStat(A.Type) == Stat)
            {
                Total += GetStoneBasePercent(A.Type, A.Tier);
            }
            if (StoneTargetStat(B.Type) == Stat)
            {
                Total += GetStoneBasePercent(B.Type, B.Tier);
            }
            if (Att.Fusion.Id.BonusStat == Stat) // OBSOLETE (B-352, D-141; D-124 sweep): the fusion bonus formula
            {
                Total += (TierHelpers::GetTierValue(A.Tier) + TierHelpers::GetTierValue(B.Tier)) / 2.0f;
            }
            return Total;
        }
        if (!Att.IsAugmentStone())
        {
            return 0.0f;
        }
        if (StoneTargetStat(StatStone::RowType(Att.Crystal.Id)) != Stat) // B-353: a StatStone reads its row
        {
            return 0.0f;
        }
        return GetStoneBasePercent(StatStone::RowType(Att.Crystal.Id), Att.Crystal.Id.Tier);
    }

    /** Percent a stone ATTACHMENT grants, keyed by the stone's TYPE rather than an
     *  ESubStat — for pool stones (MaxHP/MaxEP) which deliberately have no ESubStat
     *  representation (Option B). RecomputeMaxPools calls this with MaxHPStone / MaxEPStone.
     *  Mirrors GetAttachedStonePercent's field path; 0 unless Att is exactly StoneType. */
    inline float GetAttachedStonePercentForType(const FRuntimeAttachedItem &Att, ECrystalType StoneType)
    {
        if (Att.IsFusion())
        {
            // Broken = dead stat: an elemental fusion at 0 durability stops contributing
            // ALL its stat percents — pool stones included (mirrors the
            // GetAttachedStonePercent guard). Augmented (stone+stone) fusions never wear,
            // so their IsBroken is always false — exempt automatically (HasGemHalf gate).
            if (Att.Fusion.IsBroken())
            {
                return 0.0f;
            }
            // Sum any half matching StoneType. No bonus term: the fusion bonus is an
            // ESubStat and pools have no ESubStat (Option B), so only a literal
            // MaxHP/MaxEP stone half ever feeds a pool, never the bonus.
            float Total = 0.0f;
            const FCrystalId &A = Att.Fusion.Id.HalfA;
            const FCrystalId &B = Att.Fusion.Id.HalfB;
            if (A.Type == StoneType)
            {
                Total += GetStoneBasePercent(StoneType, A.Tier);
            }
            if (B.Type == StoneType)
            {
                Total += GetStoneBasePercent(StoneType, B.Tier);
            }
            return Total;
        }
        return (Att.IsAugmentStone() && Att.Crystal.Id.Type == StoneType)
                   ? GetStoneBasePercent(StatStone::RowType(Att.Crystal.Id), Att.Crystal.Id.Tier)
                   : 0.0f;
    }

    /** Raw-attack-damage increase (%) a Damage Stone grants. Thin wrapper over the
     *  shared GetStoneBasePercent curve, preserving the DamageStone-only guard so
     *  callers see byte-identical values (a DefenseStone Id still returns 0 here —
     *  the general curve is reached via GetStoneBasePercent / GetAttachedStonePercent).
     *  This is the consumable value AND the attached base. */
    inline float GetDamageStoneBasePercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::DamageStone)
        {
            return 0.0f;
        }
        return GetStoneBasePercent(ECrystalType::DamageStone, Id.Tier);
    }

    /** Skill-slots a gem crystal (IsGemType) grants at its tier:
     *    F=1, E=2, D=3, C=4, B=5, A=6, S=6  (ATTACHMENT_SLOTS)
     *  Any stone -> 0 (D-175: a stone grants no slots). Evolution / none -> 0 here; an
     *  evolution attachment holds spells by its instance tier (SlotsForContainerTier,
     *  resolved in ResolveSpellSlotCap, Q-147), not this type-keyed table. */
    inline int32 GetAttachmentSlotsForTier(const FCrystalId &Id)
    {
        if (CrystalTypeHelpers::IsGemType(Id.Type))
        {
            const int32 i = TierHelpers::GetTierValue(Id.Tier);
            if (i < 0 || i >= 7)
            {
                return 0;
            }
            return AugmentStoneConstants::ATTACHMENT_SLOTS[i];
        }
        // Stones and every other type grant no slots.
        return 0;
    }

    /** Container-tier slot count (weapon/ring/evolution native slots). Unlike the
     *  FCrystalId overload, this keys purely on a container's own tier — no crystal
     *  type gate — so it serves weapon abilities + ring/evolution spells. Shares the
     *  one ATTACHMENT_SLOTS curve. */
    inline int32 SlotsForContainerTier(EItemTier Tier)
    {
        const int32 i = TierHelpers::GetTierValue(Tier);
        if (i < 0 || i >= 7)
        {
            return 0;
        }
        return AugmentStoneConstants::ATTACHMENT_SLOTS[i];
    }

    /** Spell-slot cap for a spell-capable attachment, all on the one shared tier curve
     *  (D-039): a gem crystal or a fusion's gem half by that gem's tier; an evolution by
     *  its own instance tier (Q-147, as in the primary slot). Anything else keeps the
     *  caller's ceiling: the holder's own tier count, or the flat constant with no holder
     *  (MAX_SPELL_SLOTS for weapons, MAX_RING_SPELLS for rings). */
    inline int32 ResolveSpellSlotCap(const FRuntimeAttachedItem &Attachment, int32 FlatCeiling)
    {
        if (Attachment.IsCrystal() && CrystalTypeHelpers::IsGemType(Attachment.Crystal.Id.Type))
        {
            return GetAttachmentSlotsForTier(Attachment.Crystal.Id);
        }
        // An elemental fusion's gem half supplies spell slots exactly like a gem
        // crystal of that half's tier — keyed on the gem half, not the (empty)
        // Crystal slot. An augmented fusion (no gem half) falls through to the flat
        // ceiling, same as any non-gem attachment.
        if (Attachment.IsFusion() && Attachment.Fusion.HasGemHalf())
        {
            return GetAttachmentSlotsForTier(Attachment.Fusion.GemHalf());
        }
        if (Attachment.IsEvolution() && Attachment.Evolution.Item)
        {
            return SlotsForContainerTier(Attachment.Evolution.Tier);
        }
        return FlatCeiling;
    }

    /** D-224 (AssetOverhaulPlan §4): the tier a socket brings to its piece's built tier: a gem by its tier, a
     *  fusion by its gem half (none without one), an evolution by its instance tier. Unset for an empty socket or one
     *  with no spell source. A broken crystal still counts: it breaks at turn end, as the channel reads it. */
    inline TOptional<EItemTier> GetSocketSkillTier(const FRuntimeAttachedItem &Attachment)
    {
        if (Attachment.IsCrystal() && CrystalTypeHelpers::IsGemType(Attachment.Crystal.Id.Type))
        {
            return Attachment.Crystal.Id.Tier;
        }
        if (Attachment.IsFusion() && Attachment.Fusion.HasGemHalf())
        {
            return Attachment.Fusion.GemHalf().Tier;
        }
        if (Attachment.IsEvolution() && Attachment.Evolution.Item)
        {
            return Attachment.Evolution.Tier;
        }
        return TOptional<EItemTier>();
    }

    /** D-224: a piece's built tier, the average of its own tier and its socket's (GetSocketSkillTier), a half
     *  rounded down as D-211 rounds a pair; with no socket tier, the piece's own. The ring's (GetAdapterTier) and
     *  the weapon's elemental side (GetWeaponTier) both read this. */
    /** The two parts a built tier averages: the piece and its socket. */
    constexpr int32 BUILT_TIER_PARTS = 2;

    inline EItemTier GetBuiltTier(EItemTier PieceTier, const FRuntimeAttachedItem &Attachment)
    {
        const TOptional<EItemTier> SocketTier = GetSocketSkillTier(Attachment);
        if (!SocketTier.IsSet())
        {
            return PieceTier;
        }
        return TierHelpers::GetTierFromValue(
            (TierHelpers::GetTierValue(PieceTier) + TierHelpers::GetTierValue(SocketTier.GetValue())) / BUILT_TIER_PARTS);
    }
}
