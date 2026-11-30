
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Crystals/FFusionId.h"
#include "Equipment/FAttachedItem.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"

bool FRuntimeAttachedItem::IsBroken() const
{
    if (IsEmpty())
    {
        return false;
    }
    if (IsAugmentStone())
    {
        return false;
    }
    if (IsCrystal())
    {
        return Crystal.IsBroken();
    }
    if (IsEvolution())
    {
        return Evolution.IsBroken();
    }
    if (IsFusion())
    {
        return Fusion.IsBroken();
    }
    return false;
}

bool FRuntimeAttachedItem::IsSpellSource() const
{
    if (IsAugmentStone())
    {
        return false;
    }
    if (IsFusion() && !Fusion.HasGemHalf())
    {
        return false;
    }
    return !IsEmpty();
}

bool FRuntimeAttachedItem::CanProvideSpells() const
{
    return IsSpellSource() && !IsBroken();
}

ESpellElement FRuntimeAttachedItem::GetElement() const
{
    if (IsAugmentStone())
    {
        return ESpellElement::None;
    }
    if (IsCrystal())
    {
        return ItemIdentity::GetElement(Crystal.Id);
    }
    if (IsEvolution() && Evolution.Item)
    {
        return Evolution.Item->GetAssociatedElement();
    }
    if (IsFusion())
    {
        // Don't assume HalfA is the stone — check both; an augmented fusion (two stones, no gem) is non-elemental (None).
        if (CrystalTypeHelpers::IsGemType(Fusion.Id.HalfA.Type))
        {
            return ItemIdentity::GetElement(Fusion.Id.HalfA);
        }
        if (CrystalTypeHelpers::IsGemType(Fusion.Id.HalfB.Type))
        {
            return ItemIdentity::GetElement(Fusion.Id.HalfB);
        }
        return ESpellElement::None;
    }
    return ESpellElement::None;
}

int32 FRuntimeAttachedItem::GetCurrentDurability() const
{
    if (IsAugmentStone())
    {
        return 0;
    }
    if (IsCrystal())
    {
        return Crystal.CurrentDurability;
    }
    if (IsEvolution())
    {
        return Evolution.CurrentDurability;
    }
    if (IsFusion())
    {
        return Fusion.CurrentDurability;
    }
    return 0;
}

int32 FRuntimeAttachedItem::GetMaxDurability() const
{
    if (IsAugmentStone())
    {
        return 0;
    }
    if (IsCrystal())
    {
        return ItemIdentity::GetMaxDurability(Crystal.Id);
    }
    if (IsEvolution() && Evolution.Item)
    {
        return Evolution.Item->MaxDurability;
    }
    if (IsFusion())
    {
        return Fusion.GetMaxDurability();
    }
    return 0;
}

bool FRuntimeAttachedItem::HasStatModifiers() const
{
    return IsEvolution() && Evolution.Item && Evolution.Item->HasStatModifiers();
}

FString FRuntimeAttachedItem::GetStatModifierSummary() const
{
    if (IsEvolution() && Evolution.Item)
    {
        return Evolution.Item->GetStatModifierSummary();
    }
    return FString();
}

bool FRuntimeAttachedItem::ApplyWear(int32 Amount)
{
    if (IsAugmentStone())
    {
        return false;
    }
    if (IsCrystal())
    {
        return Crystal.ApplyWear(Amount);
    }
    if (IsEvolution())
    {
        return Evolution.ApplyWear(Amount);
    }
    if (IsFusion())
    {
        return Fusion.ApplyWear(Amount);
    }
    return false;
}

int32 FRuntimeAttachedItem::RepairBetweenCombats(int32 Amount)
{
    if (IsAugmentStone())
    {
        return 0;
    }
    if (IsCrystal())
    {
        return Crystal.RepairBetweenCombats(Amount);
    }
    if (IsEvolution())
    {
        return Evolution.RepairBetweenCombats(Amount);
    }
    if (IsFusion())
    {
        return Fusion.RepairBetweenCombats(Amount);
    }
    return 0;
}

bool FRuntimeAttachedItem::operator==(const FRuntimeAttachedItem &Other) const
{
    if (Kind != Other.Kind)
    {
        return false;
    }
    switch (Kind)
    {
    case EAttachedItemKind::None:
        return true;
    case EAttachedItemKind::Crystal:
    case EAttachedItemKind::AugmentStone:
        return Crystal.Id == Other.Crystal.Id;
    case EAttachedItemKind::Evolution:
        return Evolution.Item == Other.Evolution.Item;
    case EAttachedItemKind::Fusion:
        return Fusion.Id == Other.Fusion.Id;
    default:
        return false;
    }
}

FRuntimeAttachedItem FRuntimeAttachedItem::FromAttachedItem(const FAttachedItem &Source)
{
    FRuntimeAttachedItem Result;

    switch (Source.Kind)
    {
    case EAttachedItemKind::Crystal:
        Result.Kind = EAttachedItemKind::Crystal;
        Result.Crystal.Id = FCrystalId(Source.CrystalType, Source.CrystalTier);
        Result.Crystal.CurrentDurability = ItemIdentity::GetMaxDurability(Result.Crystal.Id);
        break;

    case EAttachedItemKind::Evolution:
        Result.Kind = EAttachedItemKind::Evolution;
        Result.Evolution.Item = Source.Evolution;
        Result.Evolution.CurrentDurability = Source.Evolution ? Source.Evolution->MaxDurability : 0;
        Result.Evolution.Tier = Source.Evolution ? Source.Evolution->Tier : EItemTier::F_Tier;
        break;

    case EAttachedItemKind::AugmentStone:
        Result.Kind = EAttachedItemKind::AugmentStone;
        Result.Crystal.Id = FCrystalId(Source.CrystalType, Source.CrystalTier);
        Result.Crystal.CurrentDurability = 0;
        break;

    case EAttachedItemKind::Fusion:
        if constexpr (FusionRules::RETIRED)
        {
            // D-141
            UE_LOG(LogTemp, Verbose, TEXT("[FRuntimeAttachedItem] an authored fusion is retired (D-141): the socket stays empty (IsDataValid flags the asset)"));
        }
        else
        {
            // OBSOLETE (B-352, D-141; delete in the D-124 sweep): the authored fusion's runtime identity.
            Result.Kind = EAttachedItemKind::Fusion;
            Result.Fusion.Id.HalfA     = FCrystalId(Source.FusionHalfAType, Source.FusionHalfATier);
            Result.Fusion.Id.HalfB     = FCrystalId(Source.FusionHalfBType, Source.FusionHalfBTier);
            Result.Fusion.Id.BonusStat = Source.FusionBonusStat;
            Result.Fusion.CurrentDurability = Result.Fusion.GetMaxDurability();
        }
        break;

    case EAttachedItemKind::None:
    default:
        break;
    }

    return Result;
}
