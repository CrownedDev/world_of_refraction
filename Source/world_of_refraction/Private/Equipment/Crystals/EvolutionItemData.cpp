
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Skills/Effects/EffectDefinition.h"
#include "Skills/Effects/EffectBundles.h"
#include "Inventory/ItemConstants.h"
#include "Skills/Definitions/SpellData.h"
#include "Equipment/Durability/DurabilityConstants.h"
#include "Combat/CombatConstants.h"
#include "Skills/Effects/SkillTriggerUtils.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/CrystalDescription.h"
#include "Skills/Effects/EffectIdentity.h"

FString UEvolutionItemData::GetFullItemName() const
{
    return FString::Printf(TEXT("%s (%s)"), *GetCrystalName(), *GetTierString());
}

FString UEvolutionItemData::GetTierName() const
{
    return TierHelpers::GetTierDisplayString(Tier);
}

FString UEvolutionItemData::GetTierString() const
{
    return TierHelpers::GetTierName(Tier);
}

FString UEvolutionItemData::GetCrystalName() const
{
    return ItemIdentity::GetTypeName(CrystalType);
}

int32 UEvolutionItemData::GetTierValue() const
{
    return static_cast<int32>(Tier);
}

void UEvolutionItemData::RollResistance()
{
    Modify();
    GeneratedResistance.RerollResistance(Tier);
}

ESpellElement UEvolutionItemData::GetAssociatedElement() const
{
    return CrystalTypeHelpers::GetElement(CrystalType);
}

ETargetType UEvolutionItemData::GetItemTargetType() const
{
    return ETargetType::Anyone;
}

bool UEvolutionItemData::HasStatModifiers() const
{
    return BaseStatBonus.BonusMindModifierPercent != 0.0f ||
           BaseStatBonus.BonusBodyModifierPercent != 0.0f ||
           BaseStatBonus.BonusSpiritModifierPercent != 0.0f ||
           BaseStatBonus.BonusRawDamage        != 0 ||
           BaseStatBonus.BonusSpellDamage      != 0 ||
           BaseStatBonus.BonusEfficiency       != 0 ||
           BaseStatBonus.BonusStatusMultiplier != 0 ||
           BaseStatBonus.BonusCritDamage       != 0.0f ||
           BaseStatBonus.BonusSpellSpeed       != 0 ||
           BaseStatBonus.BonusDefense          != 0 ||
           BaseStatBonus.BonusActionSpeed      != 0 ||
           BaseStatBonus.BonusReflex           != 0 ||
           BaseStatBonus.BonusMaxHP            != 0 ||
           BaseStatBonus.BonusMaxEnergy        != 0 ||
           BaseStatBonus.BonusResistance       != 0 ||
           BaseStatBonus.BonusTurnSpeed        != 0 ||
           BaseStatBonus.BonusLuck             != 0;
}

FString UEvolutionItemData::GetStatModifierSummary() const
{
    TArray<FString> Modifiers;

    if (BaseStatBonus.BonusMindModifierPercent != 0.0f)
    {
        const FString Sign = BaseStatBonus.BonusMindModifierPercent > 0 ? TEXT("+") : TEXT("");
        Modifiers.Add(FString::Printf(TEXT("Mind %s%.0f%%"), *Sign, BaseStatBonus.BonusMindModifierPercent));
    }
    if (BaseStatBonus.BonusBodyModifierPercent != 0.0f)
    {
        const FString Sign = BaseStatBonus.BonusBodyModifierPercent > 0 ? TEXT("+") : TEXT("");
        Modifiers.Add(FString::Printf(TEXT("Body %s%.0f%%"), *Sign, BaseStatBonus.BonusBodyModifierPercent));
    }
    if (BaseStatBonus.BonusSpiritModifierPercent != 0.0f)
    {
        const FString Sign = BaseStatBonus.BonusSpiritModifierPercent > 0 ? TEXT("+") : TEXT("");
        Modifiers.Add(FString::Printf(TEXT("Spirit %s%.0f%%"), *Sign, BaseStatBonus.BonusSpiritModifierPercent));
    }

    if (Modifiers.Num() == 0)
    {
        return TEXT("No stat changes");
    }

    return FString::Join(Modifiers, TEXT(", "));
}

float UEvolutionItemData::GetMindModifierPercent() const
{
    return BaseStatBonus.BonusMindModifierPercent;
}

float UEvolutionItemData::GetBodyModifierPercent() const
{
    return BaseStatBonus.BonusBodyModifierPercent;
}

float UEvolutionItemData::GetSpiritModifierPercent() const
{
    return BaseStatBonus.BonusSpiritModifierPercent;
}

FString UEvolutionItemData::GetEvolutionTypeName() const
{
    switch (EvolutionType)
    {
    case EEvolutionType::Positive:
        return TEXT("Positive");
    case EEvolutionType::Cursed:
        return TEXT("Cursed");
    case EEvolutionType::Balanced:
        return TEXT("Balanced");
    case EEvolutionType::Specialist:
        return TEXT("Specialist");
    default:
        return TEXT("Unknown");
    }
}

FString UEvolutionItemData::GetEvolutionStatSummary() const
{
    return GetStatModifierSummary();
}

FActionStatModifiers UEvolutionItemData::GetInfusionStatModifiers(float InfusionMultiplier) const
{
    return MapToInfusionModifiers(BaseStatBonus, InfusionMultiplier);
}

FActionStatModifiers UEvolutionItemData::MapToInfusionModifiers(const FEquipmentStatBonus &Bonus, float InfusionMultiplier)
{
    FActionStatModifiers Out;

    Out.Efficiency       = Bonus.BonusEfficiency        * InfusionMultiplier;
    Out.SpellDamage      = Bonus.BonusSpellDamage       * InfusionMultiplier;
    Out.StatusMultiplier = Bonus.BonusStatusMultiplier  * InfusionMultiplier;
    Out.CritDamage       = Bonus.BonusCritDamage        * InfusionMultiplier;
    Out.SpellSpeed       = Bonus.BonusSpellSpeed        * InfusionMultiplier;
    Out.Defense          = Bonus.BonusDefense           * InfusionMultiplier;
    Out.ActionSpeed      = Bonus.BonusActionSpeed       * InfusionMultiplier;
    Out.Reflex           = Bonus.BonusReflex            * InfusionMultiplier;
    Out.RawDamage        = Bonus.BonusRawDamage         * InfusionMultiplier;
    Out.Resistance       = Bonus.BonusResistance        * InfusionMultiplier;
    Out.Luck             = Bonus.BonusLuck              * InfusionMultiplier;

    return Out;
}

int32 UEvolutionItemData::GetEffectCount() const
{
    int32 Count = 0;
    for (const TObjectPtr<UEffectDefinition> &Def : ReferencedEffects)
    {
        if (Def)
        {
            Count += Def->Effects.Num();
        }
    }
    return Count;
}

TArray<FSkillEffect> UEvolutionItemData::GetStartingEffects() const
{
    return EffectBundles::Flatten(ReferencedEffects, /*bConditional=*/false);
}

TArray<FSkillEffect> UEvolutionItemData::GetConditionalEffects() const
{
    return EffectBundles::Flatten(ReferencedEffects, /*bConditional=*/true);
}

TArray<FGatheredEffect> UEvolutionItemData::GetStartingEffectsGathered() const
{
    // D-053
    return EffectBundles::GatherWithIds(ReferencedEffects, /*bConditional=*/false, EffectIdentity::MakeSourceKey(GetUniqueID(), GetName()));
}

TArray<FGatheredEffect> UEvolutionItemData::GetConditionalEffectsGathered() const
{
    // D-053
    return EffectBundles::GatherWithIds(ReferencedEffects, /*bConditional=*/true, EffectIdentity::MakeSourceKey(GetUniqueID(), GetName()));
}

void UEvolutionItemData::PostInitProperties()
{
    Super::PostInitProperties();

    if (HasAnyFlags(RF_ClassDefaultObject))
    {
        return;
    }

    if (MaxDurability == 0)
    {
        MaxDurability = DurabilityConstants::GetMaxDurabilityForTier(Tier);
    }
}

void UEvolutionItemData::PostLoad()
{
    Super::PostLoad();

    if (MaxDurability == 0)
    {
        const int32 TierMax = DurabilityConstants::GetMaxDurabilityForTier(Tier);
        if (TierMax > 0)
        {
            MaxDurability = TierMax;
        }
    }

    if (BaseStatBonus.BonusMindModifierPercent == 0.0f && MindModifierPercent != 0.0f)
    {
        BaseStatBonus.BonusMindModifierPercent = MindModifierPercent;
    }
    if (BaseStatBonus.BonusBodyModifierPercent == 0.0f && BodyModifierPercent != 0.0f)
    {
        BaseStatBonus.BonusBodyModifierPercent = BodyModifierPercent;
    }
    if (BaseStatBonus.BonusSpiritModifierPercent == 0.0f && SpiritModifierPercent != 0.0f)
    {
        BaseStatBonus.BonusSpiritModifierPercent = SpiritModifierPercent;
    }
}

#if WITH_EDITOR
FString UEvolutionItemData::GenerateDescription() const
{
    return CrystalDescription::GetCrystalText(FCrystalId{CrystalType, Tier}).ToString();
}

FString UEvolutionItemData::GetEvolutionEffectText() const
{
    TArray<FString> EffectNames;
    for (const TObjectPtr<UEffectDefinition> &Def : ReferencedEffects)
    {
        if (!Def)
        {
            continue;
        }
        for (const FSkillEffect &E : Def->Effects)
        {
            if (!E.EffectName.IsEmpty())
            {
                EffectNames.Add(E.EffectName);
            }
        }
    }

    TArray<FString> StatTokens;
    auto AddPillar = [&StatTokens](const TCHAR *Name, float Value)
    {
        if (Value != 0.0f)
        {
            const FString Sign = Value > 0.0f ? TEXT("+") : TEXT("");
            StatTokens.Add(FString::Printf(TEXT("%s %s%.0f%%"), Name, *Sign, Value));
        }
    };
    AddPillar(TEXT("Mind"),   BaseStatBonus.BonusMindModifierPercent);
    AddPillar(TEXT("Body"),   BaseStatBonus.BonusBodyModifierPercent);
    AddPillar(TEXT("Spirit"), BaseStatBonus.BonusSpiritModifierPercent);

    const bool bHasEffects = EffectNames.Num() > 0;
    const bool bHasStats   = StatTokens.Num()  > 0;

    if (!bHasEffects && !bHasStats)
    {
        return TEXT("Configure stats, spells, and effects.");
    }

    FString Body;
    if (bHasEffects)
    {
        Body = FString::Join(EffectNames, TEXT(", "));
    }
    if (bHasEffects && bHasStats)
    {
        Body += TEXT(" and ");
    }
    if (bHasStats)
    {
        Body += FString::Join(StatTokens, TEXT(", "));
    }

    return FString::Printf(TEXT("Grants %s."), *Body);
}

void UEvolutionItemData::PostEditChangeProperty(FPropertyChangedEvent &PropertyChangedEvent)
{
    UObject::PostEditChangeProperty(PropertyChangedEvent);

    const FName PropertyName = PropertyChangedEvent.GetPropertyName();
    static const FName CrystalTypeProperty = GET_MEMBER_NAME_CHECKED(UEvolutionItemData, CrystalType);
    static const FName TierProperty = GET_MEMBER_NAME_CHECKED(UEvolutionItemData, Tier);

    const bool bTypeOrTierChanged =
        PropertyName == CrystalTypeProperty ||
        PropertyName == TierProperty;

    if (Description.IsEmpty() || bTypeOrTierChanged)
    {
        Description = GenerateDescription();
    }

    DisplayElement = GetAssociatedElement();

    if (PropertyName == TierProperty)
    {
        const int32 TierMax = DurabilityConstants::GetMaxDurabilityForTier(Tier);
        if (TierMax > 0)
        {
            MaxDurability = TierMax;
        }
    }

}

EDataValidationResult UEvolutionItemData::IsDataValid(FDataValidationContext &Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    if (CrystalType == ECrystalType::Quartz)
    {
        Context.AddError(FText::FromString(TEXT("Quartz crystals cannot be evolution crystals — they are consumable only")));
        Result = EDataValidationResult::Invalid;
    }

    auto WarnIntOutOfRange = [&](const TCHAR *FieldName, int32 Value)
    {
        if (Value < CombatConstants::CRYSTAL_BONUS_MIN || Value > CombatConstants::CRYSTAL_BONUS_MAX)
        {
            Context.AddWarning(FText::FromString(FString::Printf(
                TEXT("BaseStatBonus.%s = %d is outside [%d, %d] — clamp not enforced for crystals; please correct manually."),
                FieldName, Value,
                CombatConstants::CRYSTAL_BONUS_MIN, CombatConstants::CRYSTAL_BONUS_MAX)));
        }
    };
    WarnIntOutOfRange(TEXT("BonusRawDamage"),        BaseStatBonus.BonusRawDamage);
    WarnIntOutOfRange(TEXT("BonusSpellDamage"),      BaseStatBonus.BonusSpellDamage);
    WarnIntOutOfRange(TEXT("BonusEfficiency"),       BaseStatBonus.BonusEfficiency);
    WarnIntOutOfRange(TEXT("BonusStatusMultiplier"), BaseStatBonus.BonusStatusMultiplier);
    WarnIntOutOfRange(TEXT("BonusSpellSpeed"),       BaseStatBonus.BonusSpellSpeed);
    WarnIntOutOfRange(TEXT("BonusDefense"),          BaseStatBonus.BonusDefense);
    WarnIntOutOfRange(TEXT("BonusActionSpeed"),      BaseStatBonus.BonusActionSpeed);
    WarnIntOutOfRange(TEXT("BonusReflex"),           BaseStatBonus.BonusReflex);
    WarnIntOutOfRange(TEXT("BonusMaxHP"),            BaseStatBonus.BonusMaxHP);
    WarnIntOutOfRange(TEXT("BonusMaxEnergy"),        BaseStatBonus.BonusMaxEnergy);
    WarnIntOutOfRange(TEXT("BonusResistance"),       BaseStatBonus.BonusResistance);
    WarnIntOutOfRange(TEXT("BonusTurnSpeed"),        BaseStatBonus.BonusTurnSpeed);
    WarnIntOutOfRange(TEXT("BonusLuck"),             BaseStatBonus.BonusLuck);

    if (BaseStatBonus.BonusCritDamage < CombatConstants::CRYSTAL_BONUS_MIN ||
        BaseStatBonus.BonusCritDamage > CombatConstants::CRYSTAL_BONUS_MAX)
    {
        Context.AddWarning(FText::FromString(FString::Printf(
            TEXT("BaseStatBonus.BonusCritDamage = %.2f is outside [%d, %d]."),
            BaseStatBonus.BonusCritDamage,
            CombatConstants::CRYSTAL_BONUS_MIN, CombatConstants::CRYSTAL_BONUS_MAX)));
    }

    auto WarnPillarOutOfRange = [&](const TCHAR *FieldName, float Value)
    {
        if (Value < CombatConstants::PILLAR_MODIFIER_MIN || Value > CombatConstants::PILLAR_MODIFIER_MAX)
        {
            Context.AddWarning(FText::FromString(FString::Printf(
                TEXT("BaseStatBonus.%s = %.2f is outside [%.1f, %.1f]."),
                FieldName, Value,
                CombatConstants::PILLAR_MODIFIER_MIN, CombatConstants::PILLAR_MODIFIER_MAX)));
        }
    };
    WarnPillarOutOfRange(TEXT("BonusMindModifierPercent"),   BaseStatBonus.BonusMindModifierPercent);
    WarnPillarOutOfRange(TEXT("BonusBodyModifierPercent"),   BaseStatBonus.BonusBodyModifierPercent);
    WarnPillarOutOfRange(TEXT("BonusSpiritModifierPercent"), BaseStatBonus.BonusSpiritModifierPercent);

    // Q-170h
    if (BaseStatBonus.BonusTurnSpeed != 0)
    {
        Context.AddWarning(FText::FromString(FString::Printf(
            TEXT("BaseStatBonus.BonusTurnSpeed = %d: Turn Speed is retired with action pips (B-170) and does nothing once they are on."),
            BaseStatBonus.BonusTurnSpeed)));
    }

    return Result;
}
#endif