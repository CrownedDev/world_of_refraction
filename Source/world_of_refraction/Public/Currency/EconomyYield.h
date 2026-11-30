// EconomyYield.h
// Stateless yield + type-mapping helpers for the dismantle economy (Resources_Design.md
// §3 / §4.2). TierHelpers / CrystalTypeHelpers style — a namespace of pure inline functions,
// no state and no reflection. The CALLER decides what to do with the result: the leveling
// curve is shared by Gear (weapons/rings) and Skill (abilities/spells) essence, and the
// caller picks which scalar to grant + performs the actual currency Add and item removal.

#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemQuality.h"
#include "Currency/CurrencyTypes.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Combat/Elements/ElementTable.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Definitions/EScalingTier.h"

namespace EconomyYield
{
    namespace Constants
    {
        constexpr int32 TYPED_ESSENCE_YIELD_F = 5;
        constexpr int32 TYPED_ESSENCE_YIELD_E = 7;
        constexpr int32 TYPED_ESSENCE_YIELD_D = 9;
        constexpr int32 TYPED_ESSENCE_YIELD_C = 11;
        constexpr int32 TYPED_ESSENCE_YIELD_B = 15;
        constexpr int32 TYPED_ESSENCE_YIELD_A = 19;
        constexpr int32 TYPED_ESSENCE_YIELD_S = 24;

        constexpr int32 LEVELING_ESSENCE_YIELD_F = 5;
        constexpr int32 LEVELING_ESSENCE_YIELD_E = 15;
        constexpr int32 LEVELING_ESSENCE_YIELD_D = 30;
        constexpr int32 LEVELING_ESSENCE_YIELD_C = 50;
        constexpr int32 LEVELING_ESSENCE_YIELD_B = 75;
        constexpr int32 LEVELING_ESSENCE_YIELD_A = 110;
        constexpr int32 LEVELING_ESSENCE_YIELD_S = 145;

        constexpr int32 WORLDSTAT_BUY_BASE_COST = 50;
        constexpr int32 WORLDSTAT_BUY_COST_STEP = 25;

        constexpr int32 PRISMS_BASE_F = 25;
        constexpr int32 PRISMS_BASE_E = 50;
        constexpr int32 PRISMS_BASE_D = 100;
        constexpr int32 PRISMS_BASE_C = 200;
        constexpr int32 PRISMS_BASE_B = 400;
        constexpr int32 PRISMS_BASE_A = 800;
        constexpr int32 PRISMS_BASE_S = 1600;

        constexpr int32 TYPED_ESSENCE_BUY_F = 10;
        constexpr int32 TYPED_ESSENCE_BUY_E = 13;
        constexpr int32 TYPED_ESSENCE_BUY_D = 17;
        constexpr int32 TYPED_ESSENCE_BUY_C = 22;
        constexpr int32 TYPED_ESSENCE_BUY_B = 29;
        constexpr int32 TYPED_ESSENCE_BUY_A = 37;
        constexpr int32 TYPED_ESSENCE_BUY_S = 48;

        constexpr int32 PRISMS_SCALING_SURCHARGE_PER_GRADE = 50;

        constexpr int32 TIER_UP_COST_F_TO_E = 10;
        constexpr int32 TIER_UP_COST_E_TO_D = 20;
        constexpr int32 TIER_UP_COST_D_TO_C = 30;
        constexpr int32 TIER_UP_COST_C_TO_B = 40;
        constexpr int32 TIER_UP_COST_B_TO_A = 50;
        constexpr int32 TIER_UP_COST_A_TO_S = 70;

        constexpr float QUALITY_WEIGHT_F = 26.0f;
        constexpr float QUALITY_WEIGHT_E = 22.0f;
        constexpr float QUALITY_WEIGHT_D = 18.0f;
        constexpr float QUALITY_WEIGHT_C = 14.0f;
        constexpr float QUALITY_WEIGHT_B = 10.0f;
        constexpr float QUALITY_WEIGHT_A = 6.0f;
        constexpr float QUALITY_WEIGHT_S = 4.0f;

        constexpr float QUALITY_LUCK_MAX_TILT = 0.5f;

        constexpr float FUSION_BREAK_ESSENCE_FRACTION = 0.5f;

        constexpr int32 CRYSTAL_VALUE_F = 1;
        constexpr int32 CRYSTAL_VALUE_E = 2;
        constexpr int32 CRYSTAL_VALUE_D = 4;
        constexpr int32 CRYSTAL_VALUE_C = 8;
        constexpr int32 CRYSTAL_VALUE_B = 16;
        constexpr int32 CRYSTAL_VALUE_A = 32;
        constexpr int32 CRYSTAL_VALUE_S = 96;

        // Q-333
        constexpr int32 ELEMENTAL_CO_COST_DIVISOR = 2;
    }

    inline int32 GetTypedEssenceYieldForTier(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier: return Constants::TYPED_ESSENCE_YIELD_F;
        case EItemTier::E_Tier: return Constants::TYPED_ESSENCE_YIELD_E;
        case EItemTier::D_Tier: return Constants::TYPED_ESSENCE_YIELD_D;
        case EItemTier::C_Tier: return Constants::TYPED_ESSENCE_YIELD_C;
        case EItemTier::B_Tier: return Constants::TYPED_ESSENCE_YIELD_B;
        case EItemTier::A_Tier: return Constants::TYPED_ESSENCE_YIELD_A;
        case EItemTier::S_Tier: return Constants::TYPED_ESSENCE_YIELD_S;
        default:                return 0;
        }
    }

    inline int32 GetLevelingEssenceYieldForTier(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier: return Constants::LEVELING_ESSENCE_YIELD_F;
        case EItemTier::E_Tier: return Constants::LEVELING_ESSENCE_YIELD_E;
        case EItemTier::D_Tier: return Constants::LEVELING_ESSENCE_YIELD_D;
        case EItemTier::C_Tier: return Constants::LEVELING_ESSENCE_YIELD_C;
        case EItemTier::B_Tier: return Constants::LEVELING_ESSENCE_YIELD_B;
        case EItemTier::A_Tier: return Constants::LEVELING_ESSENCE_YIELD_A;
        case EItemTier::S_Tier: return Constants::LEVELING_ESSENCE_YIELD_S;
        default:                return 0;
        }
    }

    inline int32 GetTierUpCostForTier(EItemTier CurrentTier)
    {
        switch (CurrentTier)
        {
        case EItemTier::F_Tier: return Constants::TIER_UP_COST_F_TO_E;
        case EItemTier::E_Tier: return Constants::TIER_UP_COST_E_TO_D;
        case EItemTier::D_Tier: return Constants::TIER_UP_COST_D_TO_C;
        case EItemTier::C_Tier: return Constants::TIER_UP_COST_C_TO_B;
        case EItemTier::B_Tier: return Constants::TIER_UP_COST_B_TO_A;
        case EItemTier::A_Tier: return Constants::TIER_UP_COST_A_TO_S;
        case EItemTier::S_Tier:
        default:                return 0;
        }
    }

    inline EItemQuality RollQuality(float NormalizedLuck = 0.0f)
    {
        constexpr int32 NumGrades = 7;
        const float BaseWeights[NumGrades] = {
            Constants::QUALITY_WEIGHT_F, Constants::QUALITY_WEIGHT_E, Constants::QUALITY_WEIGHT_D,
            Constants::QUALITY_WEIGHT_C, Constants::QUALITY_WEIGHT_B, Constants::QUALITY_WEIGHT_A,
            Constants::QUALITY_WEIGHT_S};

        constexpr float CenterIndex = 3.0f;
        float Weights[NumGrades];
        float Total = 0.0f;
        for (int32 i = 0; i < NumGrades; ++i)
        {
            const float Tilt = 1.0f + Constants::QUALITY_LUCK_MAX_TILT * NormalizedLuck * ((i - CenterIndex) / CenterIndex);
            Weights[i] = FMath::Max(0.0f, BaseWeights[i] * Tilt);
            Total += Weights[i];
        }
        if (Total <= 0.0f)
        {
            return EItemQuality::C_Quality;
        }

        float Roll = FMath::FRandRange(0.0f, Total);
        for (int32 i = 0; i < NumGrades; ++i)
        {
            Roll -= Weights[i];
            if (Roll <= 0.0f)
            {
                return static_cast<EItemQuality>(i);
            }
        }
        return EItemQuality::S_Quality;
    }

    inline int32 GetPrismsBaseForTier(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier: return Constants::PRISMS_BASE_F;
        case EItemTier::E_Tier: return Constants::PRISMS_BASE_E;
        case EItemTier::D_Tier: return Constants::PRISMS_BASE_D;
        case EItemTier::C_Tier: return Constants::PRISMS_BASE_C;
        case EItemTier::B_Tier: return Constants::PRISMS_BASE_B;
        case EItemTier::A_Tier: return Constants::PRISMS_BASE_A;
        case EItemTier::S_Tier: return Constants::PRISMS_BASE_S;
        default:                return 0;
        }
    }

    inline int32 GetMergeCostForTier(EItemTier ProducedTier)
    {
        return GetPrismsBaseForTier(ProducedTier) / 2;
    }

    // D-253, Q-579
    inline int32 GetPotionPrisms()
    {
        return FMath::Max(1, GetPrismsBaseForTier(EItemTier::F_Tier) / ItemConstants::POTION_PRICE_DIVISOR);
    }

    inline int32 GetCrystalValue(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier: return Constants::CRYSTAL_VALUE_F;
        case EItemTier::E_Tier: return Constants::CRYSTAL_VALUE_E;
        case EItemTier::D_Tier: return Constants::CRYSTAL_VALUE_D;
        case EItemTier::C_Tier: return Constants::CRYSTAL_VALUE_C;
        case EItemTier::B_Tier: return Constants::CRYSTAL_VALUE_B;
        case EItemTier::A_Tier: return Constants::CRYSTAL_VALUE_A;
        case EItemTier::S_Tier: return Constants::CRYSTAL_VALUE_S;
        default:                return 0;
        }
    }

    // ER-28
    inline TArray<EItemTier> GetMergeChange(int32 Overshoot, EItemTier TargetTier)
    {
        TArray<EItemTier> Change;
        for (int32 TierIndex = TierHelpers::GetTierValue(TargetTier) - 1; TierIndex >= 0 && Overshoot > 0; --TierIndex)
        {
            const EItemTier Tier = TierHelpers::GetTierFromValue(TierIndex);
            const int32 Value = GetCrystalValue(Tier);
            for (; Value > 0 && Overshoot >= Value; Overshoot -= Value)
            {
                Change.Add(Tier);
            }
        }
        return Change;
    }

    inline int32 GetTypedEssencePurchaseCostForTier(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier: return Constants::TYPED_ESSENCE_BUY_F;
        case EItemTier::E_Tier: return Constants::TYPED_ESSENCE_BUY_E;
        case EItemTier::D_Tier: return Constants::TYPED_ESSENCE_BUY_D;
        case EItemTier::C_Tier: return Constants::TYPED_ESSENCE_BUY_C;
        case EItemTier::B_Tier: return Constants::TYPED_ESSENCE_BUY_B;
        case EItemTier::A_Tier: return Constants::TYPED_ESSENCE_BUY_A;
        case EItemTier::S_Tier: return Constants::TYPED_ESSENCE_BUY_S;
        default:                return 0;
        }
    }

    inline int32 GetScalingGradeNumber(EScalingTier Grade)
    {
        switch (Grade)
        {
        case EScalingTier::F: return 1;
        case EScalingTier::E: return 2;
        case EScalingTier::D: return 3;
        case EScalingTier::C: return 4;
        case EScalingTier::B: return 5;
        case EScalingTier::A: return 6;
        case EScalingTier::S: return 7;
        default:              return 0;
        }
    }

    inline EItemTier ScalingGradeToItemTier(EScalingTier Grade)
    {
        switch (Grade)
        {
        case EScalingTier::F: return EItemTier::F_Tier;
        case EScalingTier::E: return EItemTier::E_Tier;
        case EScalingTier::D: return EItemTier::D_Tier;
        case EScalingTier::C: return EItemTier::C_Tier;
        case EScalingTier::B: return EItemTier::B_Tier;
        case EScalingTier::A: return EItemTier::A_Tier;
        case EScalingTier::S: return EItemTier::S_Tier;
        default:              return EItemTier::F_Tier;
        }
    }

    // D-124
    // OBSOLETE (B-333): typed essences retire (D-125); use GetCrystalEssence.
    inline EEssenceType SubStatToPillarEssence(ESubStat SubStat)
    {
        switch (SubStat)
        {
        case ESubStat::Efficiency:
        case ESubStat::SpellDamage:
        case ESubStat::CritDamage:
        case ESubStat::SpellSpeed:
            return EEssenceType::Mind;
        case ESubStat::Defense:
        case ESubStat::ActionSpeed:
        case ESubStat::RawDamage:
        case ESubStat::Reflex:
            return EEssenceType::Body;
        case ESubStat::Resistance:
        case ESubStat::TurnSpeed:
        case ESubStat::Luck:
        case ESubStat::StatusMultiplier:
            return EEssenceType::Spirit;
        case ESubStat::None:
        default:
            UE_LOG(LogTemp, Warning,
                   TEXT("[EconomyYield] SubStatToPillarEssence: unmapped sub-stat (None) — defaulting to Generic essence"));
            return EEssenceType::Generic;
        }
    }

    // D-124
    // OBSOLETE (B-333): typed essences retire (D-125).
    inline EEssenceType ElementToEssenceType(ESpellElement Element)
    {
        return ElementTable::ForElement(Element).Essence;
    }

    // D-124
    // OBSOLETE (B-333): typed essences retire (D-125); use GetCrystalEssence.
    inline EEssenceType ResolveEssenceType(const FCrystalId &Id)
    {
        if (CrystalTypeHelpers::IsGemType(Id.Type))
        {
            return ElementToEssenceType(ItemIdentity::GetElement(Id));
        }
        if (CrystalTypeHelpers::IsStatStone(Id.Type))
        {
            return SubStatToPillarEssence(CrystalEffectTable::StoneTargetStat(StatStone::RowType(Id)));
        }

        UE_LOG(LogTemp, Warning,
               TEXT("[EconomyYield] ResolveEssenceType: unclassified crystal type — defaulting to Generic essence"));
        return EEssenceType::Generic;
    }

    // D-125

    inline ECurrencyType GetCrystalEssence(ECrystalType Type)
    {
        if (CrystalTypeHelpers::IsStatStone(Type))
        {
            return ECurrencyType::PillarEssence;
        }
        if (!CrystalTypeHelpers::IsGemType(Type))
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[EconomyYield] GetCrystalEssence: unclassified crystal type %d — defaulting to Elemental essence"),
                   static_cast<int32>(Type));
        }
        return ECurrencyType::ElementalEssence;
    }

    inline bool HasElement(ESpellElement Element)
    {
        return Element != ESpellElement::None;
    }

    inline bool SpellHasElement(ESpellElement Element)
    {
        return HasElement(Element);
    }

    inline int32 GetElementalCoCost(int32 LevelingCost)
    {
        return LevelingCost / Constants::ELEMENTAL_CO_COST_DIVISOR;
    }
}
