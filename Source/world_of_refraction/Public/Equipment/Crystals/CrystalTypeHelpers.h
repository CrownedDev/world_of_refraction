
#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Combat/Elements/ElementTable.h"
#include "Skills/Definitions/ESpellElement.h"

namespace CrystalTypeHelpers
{
    inline ESpellElement GetElement(ECrystalType Type)
    {
        if (Type == ECrystalType::None)
        {
            return ESpellElement::None;
        }
        for (const FElementRow &Row : ElementTable::Rows())
        {
            if (Row.Gem == Type)
            {
                return Row.Element;
            }
        }
        return ESpellElement::None;
    }

    inline bool IsAugmentStoneType(ECrystalType Type)
    {
        return Type == ECrystalType::DamageStone ||
               Type == ECrystalType::DefenseStone || Type == ECrystalType::CritStone ||
               Type == ECrystalType::TurnSpeedStone || Type == ECrystalType::StatusStone ||
               Type == ECrystalType::EfficiencyStone || Type == ECrystalType::MaxHPStone ||
               Type == ECrystalType::MaxEPStone || Type == ECrystalType::SpellDamageStone ||
               Type == ECrystalType::ResistanceStone || Type == ECrystalType::SpellSpeedStone ||
               Type == ECrystalType::ActionSpeedStone || Type == ECrystalType::DurabilityStone ||
               Type == ECrystalType::LuckStone || Type == ECrystalType::ReflexStone ||
               Type == ECrystalType::HealingStone || Type == ECrystalType::StatStone ||  // D-142
               Type == ECrystalType::ActionStone;  // D-282
    }

    // D-253
    inline bool IsPotionType(ECrystalType Type)
    {
        return Type == ECrystalType::HealthPotion || Type == ECrystalType::EnergyPotion;
    }

    inline bool IsGemType(ECrystalType Type)
    {
        return Type != ECrystalType::None && !IsAugmentStoneType(Type) && !IsPotionType(Type);
    }

    // D-175
    inline bool IsStatStone(ECrystalType Type)
    {
        return IsAugmentStoneType(Type);
    }

    // OBSOLETE (B-352, D-141; delete in the D-124 sweep): the fusion-pair predicates below — keyed on the two half TYPES, kept struct-free so this header stays a pure ECrystalType helper (callers pass F.HalfA.Type / F.HalfB.Type).

    inline bool IsElementalFusion(ECrystalType HalfAType, ECrystalType HalfBType)
    {
        return IsGemType(HalfAType) != IsGemType(HalfBType);
    }

    inline bool IsAugmentedFusion(ECrystalType HalfAType, ECrystalType HalfBType)
    {
        return !IsGemType(HalfAType) && !IsGemType(HalfBType);
    }

    // OBSOLETE (B-352, D-141; delete in the D-124 sweep): fusions retire, nothing calls this in play.
    inline bool IsValidFusionPair(ECrystalType HalfAType, ECrystalType HalfBType)
    {
        auto IsAllowedHalf = [](ECrystalType T)
        { return IsStatStone(T) || IsGemType(T); };
        return IsAllowedHalf(HalfAType) && IsAllowedHalf(HalfBType) &&
               (IsStatStone(HalfAType) || IsStatStone(HalfBType));
    }
}
