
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

    // Q-170b, D-282
    inline int32 GetActionCost(const FCrystalId &Id)
    {
        return ActionPipsRules::ItemCostForTier(Id.Tier == EItemTier::S_Tier);
    }

    // D-282

    struct FActionStoneGain
    {
        int32 Actions = 0;
        int32 EveryTurns = 0;
    };

    // D-282, Q-645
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

    // D-282, Q-645
    constexpr int32 SECOND_WIND_ACTIONS = 1;
    constexpr int32 SECOND_WIND_TURNS_AT_F = 2;
    inline int32 GetSecondWindTurns(EItemTier Tier)
    {
        return SECOND_WIND_TURNS_AT_F + static_cast<int32>(Tier) - static_cast<int32>(EItemTier::F_Tier);
    }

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

    // D-252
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

    inline float GetEPRestorePercent(const FCrystalId &Id)
    {
        if (Id.Type == ECrystalType::EnergyPotion)
        {
            return ItemConstants::ENERGY_POTION_EP_PERCENT;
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

    // D-133
    // OBSOLETE (B-341): the old F..S table EMERALD_BONUS_TURN_DELAY is no longer read.
    inline int32 GetEmeraldBonusTurnDelay(const FCrystalId & /*Id*/)
    {
        return 0;
    }

    // Q-341b
    inline int32 GetEmeraldBonusTurnCount(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Emerald)
        {
            return 0;
        }
        return Id.Tier == EItemTier::S_Tier ? AugmentStoneConstants::EMERALD_S_BONUS_TURNS
                                            : AugmentStoneConstants::EMERALD_BONUS_TURNS;
    }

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

    // D-252
    inline int32 GetHealingBoostDuration(const FCrystalId &Id)
    {
        return Id.Type == ECrystalType::HealingStone ? GetStandardConsumableDurationForTier(Id.Tier) : 0;
    }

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

    inline int32 GetGambleDuration(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Amethyst)
        {
            return 0;
        }
        return GetStandardConsumableDurationForTier(Id.Tier);
    }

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

    inline int32 GetResistanceDuration(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::Quartz)
        {
            return 0;
        }
        return GetStandardConsumableDurationForTier(Id.Tier);
    }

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

    WORLD_OF_REFRACTION_API float GetAmberDefensePercent(const FCrystalId &Id);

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

    inline bool GetRevealsHP(const FCrystalId &Id)
    {
        return Id.Type == ECrystalType::Opal && Id.Tier == EItemTier::S_Tier;
    }

    inline bool GetRevealsStats(const FCrystalId &Id)
    {
        return Id.Type == ECrystalType::Opal && Id.Tier == EItemTier::S_Tier;
    }

    inline float GetBrokenDarknessEnergyPercent(const FCrystalId &Id)
    {
        if (Id.Type == ECrystalType::None || CrystalTypeHelpers::IsAugmentStoneType(Id.Type) || CrystalTypeHelpers::IsPotionType(Id.Type))
        {
            return 0.0f;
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

    inline ESubStat StoneTargetStat(ECrystalType Type)
    {
        const FStoneRow *Row = StoneRowTable::Find(Type);
        return Row ? Row->Stat : ESubStat::None;
    }

    inline float GetAttachedStonePercent(const FRuntimeAttachedItem &Att, ESubStat Stat)
    {
        if (Att.IsFusion())
        {
            if (Att.Fusion.IsBroken())
            {
                return 0.0f;
            }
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
        if (StoneTargetStat(StatStone::RowType(Att.Crystal.Id)) != Stat)
        {
            return 0.0f;
        }
        return GetStoneBasePercent(StatStone::RowType(Att.Crystal.Id), Att.Crystal.Id.Tier);
    }

    inline float GetAttachedStonePercentForType(const FRuntimeAttachedItem &Att, ECrystalType StoneType)
    {
        if (Att.IsFusion())
        {
            if (Att.Fusion.IsBroken())
            {
                return 0.0f;
            }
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

    inline float GetDamageStoneBasePercent(const FCrystalId &Id)
    {
        if (Id.Type != ECrystalType::DamageStone)
        {
            return 0.0f;
        }
        return GetStoneBasePercent(ECrystalType::DamageStone, Id.Tier);
    }

    // D-175, Q-147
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
        return 0;
    }

    inline int32 SlotsForContainerTier(EItemTier Tier)
    {
        const int32 i = TierHelpers::GetTierValue(Tier);
        if (i < 0 || i >= 7)
        {
            return 0;
        }
        return AugmentStoneConstants::ATTACHMENT_SLOTS[i];
    }

    // D-039, Q-147
    inline int32 ResolveSpellSlotCap(const FRuntimeAttachedItem &Attachment, int32 FlatCeiling)
    {
        if (Attachment.IsCrystal() && CrystalTypeHelpers::IsGemType(Attachment.Crystal.Id.Type))
        {
            return GetAttachmentSlotsForTier(Attachment.Crystal.Id);
        }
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

    // D-224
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

    // D-224, D-211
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
