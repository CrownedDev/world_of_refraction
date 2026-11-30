
#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemEffectType.h"
#include "Equipment/Durability/DurabilityConstants.h"
#include "Equipment/Crystals/AugmentStoneConstants.h"
#include "Equipment/Crystals/StoneRowTable.h"
#include "Equipment/Crystals/StatStone.h"

namespace ItemIdentity
{
    inline ESpellElement GetElement(const FCrystalId &Id)
    {
        if (Id.Type == ECrystalType::None)
        {
            return ESpellElement::None;
        }
        return CrystalTypeHelpers::GetElement(Id.Type);
    }

    inline EItemEffectType GetItemEffectType(const FCrystalId &Id)
    {
        if (Id.Type == ECrystalType::None)
        {
            return EItemEffectType::Damage;
        }
        if (const FStoneRow *StoneRow = StoneRowTable::Find(StatStone::RowType(Id)))
        {
            return StoneRow->ItemEffect;
        }
        switch (Id.Type)
        {
        case ECrystalType::Garnet:
            return EItemEffectType::Damage;
        case ECrystalType::Sapphire:
            return EItemEffectType::DefyDeath;
        case ECrystalType::Citrine:
            return EItemEffectType::EnergyRestore;
        case ECrystalType::Emerald:
            return EItemEffectType::GrantBonusTurn;
        case ECrystalType::Amber:
            return EItemEffectType::BuffDefense;
        case ECrystalType::Opal:
            return EItemEffectType::BuffCrit;
        case ECrystalType::Onyx:
            return EItemEffectType::Silence;
        case ECrystalType::Amethyst:
            return EItemEffectType::Gamble;
        case ECrystalType::Iolite:
            return EItemEffectType::Cleanse;
        case ECrystalType::Quartz:
            return EItemEffectType::StatusClear;
        case ECrystalType::DurabilityStone:
            return EItemEffectType::None;
        case ECrystalType::HealingStone:
            // D-252, D-253
            return EItemEffectType::HealingBoost;
        case ECrystalType::HealthPotion:
            // D-253
            return EItemEffectType::RestoreHealth;
        case ECrystalType::EnergyPotion:
            // D-253
            return EItemEffectType::EnergyRestore;
        case ECrystalType::ActionStone:
            // D-282
            return EItemEffectType::SecondWind;
        default:
            return EItemEffectType::Damage;
        }
    }

    inline int32 GetMaxDurability(const FCrystalId &Id)
    {
        if (Id.Type == ECrystalType::None)
        {
            return 0;
        }
        return DurabilityConstants::GetMaxDurabilityForTier(Id.Tier);
    }

    inline int32 GetFusionBonusDurability(EItemTier TierA, EItemTier TierB)
    {
        const int32 TVA = TierHelpers::GetTierValue(TierA);
        const int32 TVB = TierHelpers::GetTierValue(TierB);
        return ((TVA + TVB) * 2) + 1;
    }

    inline int32 GetDurabilityStoneBonus(EItemTier Tier)
    {
        const int32 i = TierHelpers::GetTierValue(Tier);
        return (i >= 0 && i < 7) ? AugmentStoneConstants::DURABILITY_STONE_BONUS[i] : 0;
    }

    inline FString GetTypeName(ECrystalType Type)
    {
        if (CrystalTypeHelpers::IsAugmentStoneType(Type))
        {
            return FName::NameToDisplayString(
                StaticEnum<ECrystalType>()->GetAuthoredNameStringByValue(static_cast<int64>(Type)), false);
        }
        switch (Type)
        {
        case ECrystalType::Garnet:
            return TEXT("Garnet");
        case ECrystalType::Sapphire:
            return TEXT("Sapphire");
        case ECrystalType::Citrine:
            return TEXT("Citrine");
        case ECrystalType::Emerald:
            return TEXT("Emerald");
        case ECrystalType::Amber:
            return TEXT("Amber");
        case ECrystalType::Opal:
            return TEXT("Opal");
        case ECrystalType::Onyx:
            return TEXT("Onyx");
        case ECrystalType::Amethyst:
            return TEXT("Amethyst");
        case ECrystalType::Iolite:
            return TEXT("Iolite");
        case ECrystalType::Quartz:
            return TEXT("Quartz");
        case ECrystalType::DamageStone:
            return TEXT("DamageStone");
        case ECrystalType::DefenseStone:
            return TEXT("DefenseStone");
        case ECrystalType::CritStone:
            return TEXT("CritStone");
        case ECrystalType::TurnSpeedStone:
            return TEXT("TurnSpeedStone");
        case ECrystalType::StatusStone:
            return TEXT("StatusStone");
        case ECrystalType::EfficiencyStone:
            return TEXT("EfficiencyStone");
        case ECrystalType::MaxHPStone:
            return TEXT("MaxHPStone");
        case ECrystalType::MaxEPStone:
            return TEXT("MaxEPStone");
        case ECrystalType::SpellDamageStone:
            return TEXT("SpellDamageStone");
        case ECrystalType::ResistanceStone:
            return TEXT("ResistanceStone");
        case ECrystalType::SpellSpeedStone:
            return TEXT("SpellSpeedStone");
        case ECrystalType::ActionSpeedStone:
            return TEXT("ActionSpeedStone");
        case ECrystalType::DurabilityStone:
            return TEXT("DurabilityStone");
        case ECrystalType::HealingStone:
            return TEXT("HealingStone");
        case ECrystalType::ActionStone:
            return TEXT("ActionStone");
        case ECrystalType::HealthPotion:
            return TEXT("Health Potion");
        case ECrystalType::EnergyPotion:
            return TEXT("Energy Potion");
        default:
            return TEXT("Unknown");
        }
    }

    inline FString GetTierLetter(EItemTier Tier)
    {
        return TierHelpers::GetTierName(Tier);
    }

    inline FString GetDisplayName(const FCrystalId &InId)
    {
        const FCrystalId Id = StatStone::AsRowId(InId);
        if (Id.Type == ECrystalType::None)
        {
            return TEXT("(empty)");
        }
        if (CrystalTypeHelpers::IsPotionType(Id.Type))
        {
            return GetTypeName(Id.Type);
        }
        return FString::Printf(TEXT("%s (%s)"),
                               *GetTypeName(Id.Type),
                               *GetTierLetter(Id.Tier));
    }

    inline int32 GetEffectSourceID(const FCrystalId &Id)
    {
        if (Id.Type == ECrystalType::None)
        {
            return 0;
        }
        return static_cast<int32>(GetTypeHash(Id));
    }
}
