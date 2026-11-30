
#include "Equipment/EquipmentDataBase.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Skills/Effects/EffectDefinition.h"
#include "Skills/Effects/EffectBundles.h"
#include "Equipment/EquipmentBonusGenerator.h"
#include "Character/FPillarWeights.h"
#include "Skills/Effects/SkillTriggerUtils.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/GearSockets.h"
#include "Equipment/Crystals/FFusionId.h"
#include "Skills/Effects/EffectIdentity.h"
#include "Character/CharacterData.h"
#include "Debug/Skills/SkillEffectDebug.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "EquipmentDataBase"

DEFINE_LOG_CATEGORY_STATIC(LogEquipmentBonusEditor, Log, All);

bool UEquipmentDataBase::IsEvolved() const
{
    return AttachedItem.Kind == EAttachedItemKind::Evolution;
}

ESpellElement UEquipmentDataBase::GetCrystalElement() const
{
    switch (AttachedItem.Kind)
    {
    case EAttachedItemKind::Crystal:
        return CrystalTypeHelpers::GetElement(AttachedItem.CrystalType);
    case EAttachedItemKind::Evolution:
        return AttachedItem.Evolution ? AttachedItem.Evolution->GetAssociatedElement()
                                      : ESpellElement::None;
    case EAttachedItemKind::Fusion:
        if (FusionRules::RETIRED)
        {
            return ESpellElement::None;  // D-141
        }
        // OBSOLETE (B-352; delete in the D-124 sweep).
        if (CrystalTypeHelpers::IsGemType(AttachedItem.FusionHalfAType))
        {
            return CrystalTypeHelpers::GetElement(AttachedItem.FusionHalfAType);
        }
        if (CrystalTypeHelpers::IsGemType(AttachedItem.FusionHalfBType))
        {
            return CrystalTypeHelpers::GetElement(AttachedItem.FusionHalfBType);
        }
        return ESpellElement::None;
    case EAttachedItemKind::None:
    default:
        return ESpellElement::None;
    }
}

TArray<FString> UEquipmentDataBase::GetRestrictedCrystalTypes() const
{
    TArray<FString> Restricted;

    const bool bRestrictStones = (AttachedItem.Kind == EAttachedItemKind::Crystal);
    const bool bRestrictGems   = (AttachedItem.Kind == EAttachedItemKind::AugmentStone);
    if (!bRestrictStones && !bRestrictGems)
    {
        return Restricted;
    }

    const UEnum *Enum = StaticEnum<ECrystalType>();
    if (!Enum)
    {
        return Restricted;
    }

    for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
    {
        const ECrystalType Type = static_cast<ECrystalType>(Enum->GetValueByIndex(Index));
        const bool bRestrictThis =
            (bRestrictStones && CrystalTypeHelpers::IsAugmentStoneType(Type)) ||
            (bRestrictGems && CrystalTypeHelpers::IsGemType(Type));
        if (bRestrictThis)
        {
            Restricted.Add(Enum->GetNameStringByIndex(Index));
        }
    }
    return Restricted;
}

TArray<FString> UEquipmentDataBase::GetRestrictedFusionHalfATypes() const
{
    TArray<FString> Restricted;

    const UEnum *Enum = StaticEnum<ECrystalType>();
    if (!Enum)
    {
        return Restricted;
    }

    for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
    {
        const ECrystalType Type = static_cast<ECrystalType>(Enum->GetValueByIndex(Index));
        if (CrystalTypeHelpers::IsGemType(Type))
        {
            Restricted.Add(Enum->GetNameStringByIndex(Index));
        }
    }
    return Restricted;
}

TArray<FString> UEquipmentDataBase::GetRestrictedFusionHalfBTypes() const
{
    TArray<FString> Restricted;

    const UEnum *Enum = StaticEnum<ECrystalType>();
    if (!Enum)
    {
        return Restricted;
    }

    const bool bRestrictStones = AttachedItem.bFusionHalfBIsCrystal;
    const bool bRestrictGems   = !AttachedItem.bFusionHalfBIsCrystal;
    for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
    {
        const ECrystalType Type = static_cast<ECrystalType>(Enum->GetValueByIndex(Index));
        const bool bRestrictThis =
            (bRestrictStones && CrystalTypeHelpers::IsAugmentStoneType(Type)) ||
            (bRestrictGems && CrystalTypeHelpers::IsGemType(Type));
        if (bRestrictThis)
        {
            Restricted.Add(Enum->GetNameStringByIndex(Index));
        }
    }
    return Restricted;
}

TArray<FString> UEquipmentDataBase::GetRestrictedFusionBonusStats() const
{
    TArray<FString> Restricted;

    const UEnum *Enum = StaticEnum<ESubStat>();
    if (!Enum)
    {
        return Restricted;
    }

    auto IsWired = [](ESubStat S)
    {
        return S == ESubStat::RawDamage || S == ESubStat::Defense ||
               S == ESubStat::CritDamage || S == ESubStat::TurnSpeed ||
               S == ESubStat::StatusMultiplier || S == ESubStat::Efficiency ||
               S == ESubStat::SpellDamage || S == ESubStat::Resistance ||
               S == ESubStat::SpellSpeed || S == ESubStat::ActionSpeed ||
               S == ESubStat::Luck || S == ESubStat::Reflex;
    };
    for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
    {
        const ESubStat Stat = static_cast<ESubStat>(Enum->GetValueByIndex(Index));
        if (!IsWired(Stat))
        {
            Restricted.Add(Enum->GetNameStringByIndex(Index));
        }
    }
    return Restricted;
}

// OBSOLETE (B-335, D-127; delete in the D-124 sweep): the preview roll buttons (RollSubstatPoints, RollPillarPoints, ClearAllBonuses, RollResistance).
void UEquipmentDataBase::RollSubstatPoints()
{
    const int32 Budget = EquipmentBonusGen::GetSubstatBudget(Tier);
    if (SubstatPoints < Budget)
    {
        UE_LOG(LogEquipmentBonusEditor, Warning,
               TEXT("[%s] RollSubstatPoints blocked — insufficient points: SubstatPoints (%d) < tier budget (%d)."),
               *Name, SubstatPoints, Budget);
        return;
    }
    Modify();
    const FPillarWeights EqualWeights;
    GeneratedStatBonus.RerollSubstats(Tier, EqualWeights);
    SubstatPoints = 0;
}

void UEquipmentDataBase::RollPillarPoints()
{
    const float Budget = EquipmentBonusGen::GetPillarBudget(Tier);
    if (PillarPoints < Budget)
    {
        UE_LOG(LogEquipmentBonusEditor, Warning,
               TEXT("[%s] RollPillarPoints blocked — insufficient points: PillarPoints (%.2f) < tier budget (%.2f)."),
               *Name, PillarPoints, Budget);
        return;
    }
    Modify();
    GeneratedStatBonus.RerollPillars(Tier);
    PillarPoints = 0.0f;
}

void UEquipmentDataBase::ClearAllBonuses()
{
    Modify();
    GeneratedStatBonus = FEquipmentStatBonus();
    GeneratedResistance = FResistanceBonus();
    SubstatPoints = 0;
    PillarPoints = 0.0f;
}

void UEquipmentDataBase::RollResistance()
{
    Modify();
    GeneratedResistance.RerollResistance(GetGeneratorTier());
}

int32 UEquipmentDataBase::GetEffectCount() const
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

TArray<FSkillEffect> UEquipmentDataBase::GetStartingEffects() const
{
    return EffectBundles::Flatten(ReferencedEffects, /*bConditional=*/false);
}

TArray<FSkillEffect> UEquipmentDataBase::GetConditionalEffects() const
{
    return EffectBundles::Flatten(ReferencedEffects, /*bConditional=*/true);
}

TArray<FGatheredEffect> UEquipmentDataBase::GetStartingEffectsGathered(const UCharacterData *Wearer, const UCharacterData *WornSkin) const
{
    // D-053
    const int32 ItemSourceKey = EffectIdentity::MakeSourceKey(GetUniqueID(), GetName());
    // D-033
    TArray<TObjectPtr<UEffectDefinition>> Defs = ReferencedEffects;
    if (IsBoundBonusActive(Wearer, WornSkin))
    {
        Defs.Append(BoundEffects);
    }
    return EffectBundles::GatherWithIds(Defs, /*bConditional=*/false, ItemSourceKey);
}

TArray<FGatheredEffect> UEquipmentDataBase::GetConditionalEffectsGathered(const UCharacterData *Wearer, const UCharacterData *WornSkin) const
{
    // D-053
    const int32 ItemSourceKey = EffectIdentity::MakeSourceKey(GetUniqueID(), GetName());
    // D-033
    TArray<TObjectPtr<UEffectDefinition>> Defs = ReferencedEffects;
    if (IsBoundBonusActive(Wearer, WornSkin))
    {
        Defs.Append(BoundEffects);
    }
    return EffectBundles::GatherWithIds(Defs, /*bConditional=*/true, ItemSourceKey);
}

bool UEquipmentDataBase::IsBoundBonusActive(const UCharacterData *Wearer, const UCharacterData *WornSkin) const
{
    return BoundOwner && (Wearer == BoundOwner || WornSkin == BoundOwner);
}

FText UEquipmentDataBase::GetBoundBonusText(const UCharacterData *Wearer) const
{
    if (!IsBoundBonusActive(Wearer) || BoundEffects.IsEmpty())
    {
        return FText::GetEmpty();
    }
    TArray<FString> Lines;
    for (const UEffectDefinition *Def : BoundEffects)
    {
        if (!Def)
        {
            continue;
        }
        for (const FSkillEffect &Effect : Def->Effects)
        {
            // TODO(D-031, D-061): the localised nested description once it exists; the debug line for now.
            Lines.Add(SkillEffectDebug::DescribeEffect(Effect));
        }
    }
    return FText::Format(LOCTEXT("BoundBonus", "Bound bonus ({0}): {1}"), FText::FromString(BoundOwner->Name),
                         FText::FromString(FString::Join(Lines, TEXT("; "))));
}

FString UEquipmentDataBase::GetBoundGearString() const
{
    TArray<FString> Lines;
    for (const UEffectDefinition *Def : BoundEffects)
    {
        Lines.Add(Def ? FString::Printf(TEXT("%s (%d effect(s))"), *Def->GetName(), Def->Effects.Num()) : TEXT("<null>"));
    }
    return FString::Printf(TEXT("%s: bound to %s | bound effects [%s]"), *Name,
                           BoundOwner ? *BoundOwner->Name : TEXT("nobody"), *FString::Join(Lines, TEXT(", ")));
}

void UEquipmentDataBase::PrintBoundGear() const
{
    UE_LOG(LogWoR, Log, TEXT("%s"), *GetBoundGearString());
}

FEquipmentStatBonus UEquipmentDataBase::GetCombinedStatBonus() const
{
    FEquipmentStatBonus Combined;
    Combined.BonusRawDamage             = BaseStatBonus.BonusRawDamage             + GeneratedStatBonus.BonusRawDamage;
    Combined.BonusSpellDamage           = BaseStatBonus.BonusSpellDamage           + GeneratedStatBonus.BonusSpellDamage;
    Combined.BonusEfficiency            = BaseStatBonus.BonusEfficiency            + GeneratedStatBonus.BonusEfficiency;
    Combined.BonusStatusMultiplier      = BaseStatBonus.BonusStatusMultiplier      + GeneratedStatBonus.BonusStatusMultiplier;
    Combined.BonusCritDamage            = BaseStatBonus.BonusCritDamage            + GeneratedStatBonus.BonusCritDamage;
    Combined.BonusSpellSpeed            = BaseStatBonus.BonusSpellSpeed            + GeneratedStatBonus.BonusSpellSpeed;
    Combined.BonusDefense               = BaseStatBonus.BonusDefense               + GeneratedStatBonus.BonusDefense;
    Combined.BonusActionSpeed           = BaseStatBonus.BonusActionSpeed           + GeneratedStatBonus.BonusActionSpeed;
    Combined.BonusReflex                = BaseStatBonus.BonusReflex                + GeneratedStatBonus.BonusReflex;
    Combined.BonusMaxHP                 = BaseStatBonus.BonusMaxHP                 + GeneratedStatBonus.BonusMaxHP;
    Combined.BonusMaxEnergy             = BaseStatBonus.BonusMaxEnergy             + GeneratedStatBonus.BonusMaxEnergy;
    Combined.BonusResistance            = BaseStatBonus.BonusResistance            + GeneratedStatBonus.BonusResistance;
    Combined.BonusTurnSpeed             = BaseStatBonus.BonusTurnSpeed             + GeneratedStatBonus.BonusTurnSpeed;
    Combined.BonusLuck                  = BaseStatBonus.BonusLuck                  + GeneratedStatBonus.BonusLuck;
    Combined.BonusMindModifierPercent   = BaseStatBonus.BonusMindModifierPercent   + GeneratedStatBonus.BonusMindModifierPercent;
    Combined.BonusBodyModifierPercent   = BaseStatBonus.BonusBodyModifierPercent   + GeneratedStatBonus.BonusBodyModifierPercent;
    Combined.BonusSpiritModifierPercent = BaseStatBonus.BonusSpiritModifierPercent + GeneratedStatBonus.BonusSpiritModifierPercent;
    Combined.Amp = BaseStatBonus.Amp;
    Combined.Amp.Accumulate(GeneratedStatBonus.Amp);
    return Combined;
}

FResistanceBonus UEquipmentDataBase::GetCombinedResistance() const
{
    FResistanceBonus Combined = BaseResistance;
    Combined.Accumulate(GeneratedResistance);
    return Combined;
}

#if WITH_EDITOR
EDataValidationResult UEquipmentDataBase::IsDataValid(FDataValidationContext &Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    if (Name.IsEmpty())
    {
        Context.AddWarning(FText::FromString(TEXT("Equipment must have a unique name")));
    }

    if (!BoundEffects.IsEmpty() && !BoundOwner)
    {
        Context.AddWarning(FText::FromString(TEXT("BoundEffects are set but BoundOwner is empty: nobody gets them")));
    }
    for (const TObjectPtr<UEffectDefinition> &Def : BoundEffects)
    {
        if (Def && ReferencedEffects.Contains(Def))
        {
            Context.AddWarning(FText::FromString(FString::Printf(
                TEXT("%s is in both ReferencedEffects and BoundEffects"), *Def->GetName())));
        }
    }

    const int32 MaxSpells = GetMaxSpells();
    if (DefaultSpells.Num() > MaxSpells)
    {
        Context.AddWarning(FText::FromString(FString::Printf(
            TEXT("DefaultSpells (%d) exceeds max (%d)"),
            DefaultSpells.Num(), MaxSpells)));
    }

    if (AttachedItem.Kind == EAttachedItemKind::Crystal
        && !CrystalTypeHelpers::IsGemType(AttachedItem.CrystalType))
    {
        Context.AddError(FText::FromString(TEXT(
            "Crystal attachment requires a gem CrystalType (Garnet..Quartz) — an augment stone is not valid here")));
        Result = EDataValidationResult::Invalid;
    }

    if (AttachedItem.Kind == EAttachedItemKind::AugmentStone
        && !CrystalTypeHelpers::IsAugmentStoneType(AttachedItem.CrystalType))
    {
        Context.AddError(FText::FromString(TEXT(
            "Augment stone attachment requires a stone CrystalType (DamageStone, StatStone, ...) — a gem is not valid here")));
        Result = EDataValidationResult::Invalid;
    }

    // D-231
    if (AcceptedCrystalType != ECrystalType::None && !CrystalTypeHelpers::IsGemType(AcceptedCrystalType))
    {
        Context.AddError(FText::FromString(TEXT("AcceptedCrystalType must be a gem (Garnet..Quartz) or None")));
        Result = EDataValidationResult::Invalid;
    }
    else if (AttachedItem.Kind == EAttachedItemKind::Crystal && !GearSockets::AcceptsCrystal(AcceptedCrystalType, AttachedItem.CrystalType))
    {
        Context.AddError(FText::FromString(TEXT("The attached crystal is not the AcceptedCrystalType")));
        Result = EDataValidationResult::Invalid;
    }

    if (AttachedItem.Kind == EAttachedItemKind::Fusion)
    {
        // D-141
        Context.AddError(FText::FromString(TEXT(
            "Fusions are retired (D-141): this attachment is ignored in play. Pick a crystal, an evolution or a stone")));
        Result = EDataValidationResult::Invalid;
        // OBSOLETE (B-352, D-141; delete in the D-124 sweep): the fusion well-formedness checks below.
        if (!CrystalTypeHelpers::IsValidFusionPair(AttachedItem.FusionHalfAType, AttachedItem.FusionHalfBType))
        {
            Context.AddError(FText::FromString(TEXT(
                "Invalid fusion halves — a fusion needs at least one stat-stone and at most one crystal "
                "(no crystal+crystal)")));
            Result = EDataValidationResult::Invalid;
        }
        if ((AttachedItem.bFusionHalfBIsCrystal && CrystalTypeHelpers::IsAugmentStoneType(AttachedItem.FusionHalfBType))
            || (!AttachedItem.bFusionHalfBIsCrystal && CrystalTypeHelpers::IsGemType(AttachedItem.FusionHalfBType)))
        {
            Context.AddError(FText::FromString(TEXT(
                "Half B kind/type mismatch — bFusionHalfBIsCrystal says crystal but the type is an augment "
                "stone (or vice versa). Set the type to match the selected half kind")));
            Result = EDataValidationResult::Invalid;
        }
        if (AttachedItem.FusionBonusStat == ESubStat::None)
        {
            Context.AddError(FText::FromString(TEXT(
                "Fusion bonus stat must be set to a wired sub-stat (not None)")));
            Result = EDataValidationResult::Invalid;
        }
    }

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

#undef LOCTEXT_NAMESPACE
