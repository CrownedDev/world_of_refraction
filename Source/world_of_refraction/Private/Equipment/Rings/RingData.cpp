
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Loadout/LoadoutConstants.h"

int32 URingData::GetMaxSpells() const
{
    return LoadoutConstants::MAX_RING_SPELLS;
}

#if WITH_EDITOR
EDataValidationResult URingData::IsDataValid(FDataValidationContext &Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    if (AttachedItem.Kind == EAttachedItemKind::None)
    {
        Context.AddWarning(FText::FromString(TEXT("Ring has no crystal - cannot be used in combat")));
    }
    else
    {
        // D-141
        if (AttachedItem.Kind == EAttachedItemKind::AugmentStone)
        {
            Context.AddWarning(FText::FromString(TEXT(
                "An authored stone on an adapter sits in its element socket until B-351b; it still gives its bonus")));
        }

        if (AttachedItem.Kind == EAttachedItemKind::Fusion
            && !CrystalTypeHelpers::IsElementalFusion(AttachedItem.FusionHalfAType, AttachedItem.FusionHalfBType))
        {
            Context.AddError(FText::FromString(TEXT(
                "Augmented fusions (two stones) are weapon-only — a ring accepts only elemental fusions (with a crystal half)")));
            Result = EDataValidationResult::Invalid;
        }

        if (IsEvolved() && !AttachedItem.Evolution)
        {
            Context.AddError(FText::FromString(TEXT("Evolution crystal has no Evolution assigned")));
            Result = EDataValidationResult::Invalid;
        }

        EItemTier CrystalTier = Tier;
        bool bHasCrystalTier = false;
        if (AttachedItem.Kind == EAttachedItemKind::Crystal)
        {
            CrystalTier = AttachedItem.CrystalTier;
            bHasCrystalTier = true;
        }
        else if (AttachedItem.Kind == EAttachedItemKind::Evolution && AttachedItem.Evolution)
        {
            CrystalTier = AttachedItem.Evolution->Tier;
            bHasCrystalTier = true;
        }

        if (bHasCrystalTier && CrystalTier != Tier)
        {
            Context.AddWarning(FText::FromString(FString::Printf(
                TEXT("Ring tier (%s) does not match crystal tier (%s) — ring tier is informational only"),
                *UEnum::GetValueAsString(Tier),
                *UEnum::GetValueAsString(CrystalTier))));
        }
    }

    return Result;
}
#endif
