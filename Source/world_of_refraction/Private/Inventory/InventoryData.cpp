
#include "Inventory/InventoryData.h"
#include "Equipment/Crystals/StatStone.h"
#include "WoRLog.h"

#include "Skills/Definitions/AbilityData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Inventory/InventoryConstants.h"
#include "Inventory/ItemTier.h"
#include "Equipment/Rings/RingData.h"
#include "Skills/Definitions/SpellData.h"
#include "Equipment/Weapons/WeaponData.h"

TArray<FString> UInventoryData::GetValidationErrors(TOptional<bool> bCharacterIsBrokenDarkness, int32 SpellDiscount,
                                                   bool bCheckSpellBudget) const
{
    TArray<FString> Errors;

    if (SavedLoadouts.Num() > 0 &&
        !SavedLoadouts.IsValidIndex(DefaultActiveLoadoutIndex))
    {
        Errors.Add(FString::Printf(
            TEXT("DefaultActiveLoadoutIndex %d is out of range for SavedLoadouts (%d entries)"),
            DefaultActiveLoadoutIndex, SavedLoadouts.Num()));
    }

    {
        TMap<EItemTier, int32> GemByTier;
        TMap<EItemTier, int32> StoneByTier;
        for (const TPair<FCrystalId, int32> &Pair : CrystalStock)
        {
            if (Pair.Value < 0)
            {
                Errors.Add(FString::Printf(
                    TEXT("CrystalStock entry (Type=%d, Tier=%d, StoneStat=%d) has negative count %d"),
                    static_cast<int32>(Pair.Key.Type),
                    static_cast<int32>(Pair.Key.Tier),
                    static_cast<int32>(Pair.Key.StoneStat),
                    Pair.Value));
            }
            // D-142
            if (Pair.Key.Type == ECrystalType::StatStone && StatStone::RowType(Pair.Key) == ECrystalType::StatStone)
            {
                Errors.Add(FString::Printf(
                    TEXT("CrystalStock StatStone (Tier=%d) has no sub-stat with a stone row (StoneStat=%d): pick one, or use the Damage Stone kind for Raw Damage"),
                    static_cast<int32>(Pair.Key.Tier),
                    static_cast<int32>(Pair.Key.StoneStat)));
            }
            const int32 Clamped = FMath::Max(0, Pair.Value);
            (CrystalTypeHelpers::IsGemType(Pair.Key.Type) ? GemByTier : StoneByTier)
                .FindOrAdd(Pair.Key.Tier) += Clamped;
        }
        auto CheckCaps = [&Errors](const TMap<EItemTier, int32> &ByTier, const TCHAR *Label)
        {
            for (const TPair<EItemTier, int32> &TierPair : ByTier)
            {
                if (TierPair.Value > InventoryConstants::CRYSTAL_PER_TIER_CAP)
                {
                    Errors.Add(FString::Printf(
                        TEXT("CrystalStock %s sum for Tier=%d is %d, exceeds CRYSTAL_PER_TIER_CAP (%d)"),
                        Label,
                        static_cast<int32>(TierPair.Key),
                        TierPair.Value,
                        InventoryConstants::CRYSTAL_PER_TIER_CAP));
                }
            }
        };
        CheckCaps(GemByTier, TEXT("gem"));
        CheckCaps(StoneByTier, TEXT("stone"));
    }

    if (EvolutionEquipment.Num() > InventoryConstants::MAX_EVOLUTION_ITEMS)
    {
        Errors.Add(FString::Printf(
            TEXT("EvolutionEquipment has %d entries, exceeds MAX_EVOLUTION_ITEMS (%d)"),
            EvolutionEquipment.Num(), InventoryConstants::MAX_EVOLUTION_ITEMS));
    }

    for (int32 LoadoutIdx = 0; LoadoutIdx < SavedLoadouts.Num(); ++LoadoutIdx)
    {
        const FSavedLoadout &Loadout = SavedLoadouts[LoadoutIdx];
        const FString Prefix = FString::Printf(
            TEXT("Loadout[%d] '%s': "), LoadoutIdx, *Loadout.LoadoutName);

        for (const FString &Err : Loadout.GetValidationErrors(bCharacterIsBrokenDarkness, SpellDiscount, bCheckSpellBudget))
        {
            Errors.Add(Prefix + Err);
        }

        if (UWeaponData *Weapon = Loadout.GetPrimaryWeapon())
        {
            if (!Weapons.Contains(Weapon))
            {
                Errors.Add(Prefix + FString::Printf(
                    TEXT("Primary weapon '%s' not in inventory Weapons list"),
                    *Weapon->GetName()));
            }
        }

        if (Loadout.SecondarySlotType == ESecondarySlotType::Weapon && Loadout.SecondaryWeapon)
        {
            if (!Weapons.Contains(Loadout.SecondaryWeapon))
            {
                Errors.Add(Prefix + FString::Printf(
                    TEXT("Secondary weapon '%s' not in inventory Weapons list"),
                    *Loadout.SecondaryWeapon->GetName()));
            }
        }

        if (URingData *Ring = Loadout.GetPrimaryRing())
        {
            if (!Rings.Contains(Ring))
            {
                Errors.Add(Prefix + FString::Printf(
                    TEXT("Primary ring '%s' not in inventory Rings list"),
                    *Ring->GetName()));
            }
        }

        if (UEvolutionItemData *Evolution = Loadout.GetPrimaryEvolution())
        {
            if (!EvolutionEquipment.Contains(Evolution))
            {
                Errors.Add(Prefix + FString::Printf(
                    TEXT("Primary evolution crystal '%s' not in inventory EvolutionEquipment list"),
                    *Evolution->GetName()));
            }
        }

        for (const FResonatorRingSlot &Slot : Loadout.EquippedRings)
        {
            if (Slot.Ring && !Rings.Contains(Slot.Ring))
            {
                Errors.Add(Prefix + FString::Printf(
                    TEXT("Equipped ring '%s' not in inventory Rings list"),
                    *Slot.Ring->GetName()));
            }
        }

        for (USpellData *Spell : Loadout.GetAllSpells())
        {
            if (Spell && !Spells.Contains(Spell))
            {
                Errors.Add(Prefix + FString::Printf(
                    TEXT("Spell '%s' not in inventory Spells list"),
                    *Spell->GetName()));
            }
        }

        for (UAbilityData *Ability : Loadout.GetAllAbilities())
        {
            if (Ability && !Abilities.Contains(Ability))
            {
                Errors.Add(Prefix + FString::Printf(
                    TEXT("Ability '%s' not in inventory Abilities list"),
                    *Ability->GetName()));
            }
        }
    }

    return Errors;
}

bool UInventoryData::HasValidationErrors() const
{
    return GetValidationErrors().Num() > 0;
}

void UInventoryData::GetStandaloneValidation(TArray<FString> &OutErrors, TArray<FString> &OutWarnings) const
{
    OutErrors = GetValidationErrors(TOptional<bool>(), /*SpellDiscount*/ 0, /*bCheckSpellBudget*/ false);
    OutWarnings.Reset();
    for (const FString &Message : GetValidationErrors())
    {
        if (!OutErrors.Contains(Message))
        {
            OutWarnings.Add(Message);
        }
    }
}

#if WITH_EDITOR
EDataValidationResult UInventoryData::IsDataValid(FDataValidationContext &Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    TArray<FString> Errors;
    TArray<FString> Warnings;
    GetStandaloneValidation(Errors, Warnings);
    for (const FString &Error : Errors)
    {
        Context.AddError(FText::FromString(Error));
        Result = EDataValidationResult::Invalid;
    }
    for (const FString &Warning : Warnings)
    {
        Context.AddWarning(FText::FromString(Warning + TEXT(" (no character; its owner's Validate is the real check)")));
    }

    return Result;
}

void UInventoryData::PostEditChangeProperty(FPropertyChangedEvent &PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);

    for (int32 i = 0; i < SavedLoadouts.Num(); ++i)
    {
        if (SavedLoadouts[i].LoadoutName.IsEmpty())
        {
            SavedLoadouts[i].LoadoutName = FString::Printf(TEXT("Loadout %d"), i + 1);
        }
    }

    for (FSavedLoadout &Loadout : SavedLoadouts)
    {
        if (Loadout.RequiredClass != ECharacterClass::Generic)
        {
            Loadout.SecondarySlotType = ESecondarySlotType::None;
            Loadout.SecondaryWeapon = nullptr;
            Loadout.SecondaryWeaponAbilities.Empty();
        }

        if (Loadout.RequiredClass != ECharacterClass::Caster)
        {
            Loadout.InnateSpells.Empty();
            Loadout.BDSpellPools.Empty();
        }

        // D-210
        if (Loadout.RequiredClass == ECharacterClass::Caster)
        {
            Loadout.EquippedRings.Empty();
        }

        if (Loadout.RequiredClass == ECharacterClass::Resonator &&
            Loadout.PrimarySlotType == EPrimarySlotType::Ring)
        {
            Loadout.PrimarySlotType = EPrimarySlotType::None;
            Loadout.PrimaryRing = nullptr;
        }

        if (Loadout.PrimarySlotType != EPrimarySlotType::Weapon)
        {
            Loadout.PrimaryWeapon = nullptr;
            Loadout.PrimaryWeaponAbilities.Empty();
        }

        if (Loadout.PrimarySlotType != EPrimarySlotType::Ring)
        {
            Loadout.PrimaryRing = nullptr;
        }

        if (Loadout.PrimarySlotType != EPrimarySlotType::Evolution)
        {
            Loadout.PrimaryEvolution = nullptr;
        }

        if (Loadout.SecondarySlotType != ESecondarySlotType::Weapon)
        {
            Loadout.SecondaryWeapon = nullptr;
            Loadout.SecondaryWeaponAbilities.Empty();
        }
    }
}
#endif

TArray<FString> UInventoryData::GetActiveLoadoutOptions() const
{
    TArray<FString> Options;
    Options.Reserve(SavedLoadouts.Num());
    for (const FSavedLoadout &Loadout : SavedLoadouts)
    {
        Options.Add(Loadout.LoadoutName);
    }
    return Options;
}

FPrimaryAssetId UInventoryData::GetPrimaryAssetId() const
{
    return FPrimaryAssetId(TEXT("InventoryData"), GetFName());
}

void UInventoryData::PostLoad()
{
    Super::PostLoad();

    // TODO: remove the deprecated maps + this fold after one save cycle.
    if (CrystalStock.Num() == 0 && (ItemCrystals.Num() > 0 || RefinedCrystals.Num() > 0))
    {
        for (const TPair<FCrystalId, int32> &Pair : ItemCrystals)
        {
            CrystalStock.FindOrAdd(Pair.Key) += Pair.Value;
        }
        for (const TPair<FCrystalId, int32> &Pair : RefinedCrystals)
        {
            CrystalStock.FindOrAdd(Pair.Key) += Pair.Value;
        }
        ItemCrystals.Empty();
        RefinedCrystals.Empty();
    }
}

namespace InventoryDataDebug
{
    template <typename TAsset>
    FString JoinNames(const TArray<TAsset *> &Assets)
    {
        TArray<FString> Names;
        for (const TAsset *Asset : Assets)
        {
            Names.Add(Asset ? Asset->GetName() : TEXT("(empty)"));
        }
        return Names.IsEmpty() ? TEXT("(none)") : FString::Join(Names, TEXT(", "));
    }
}

FString UInventoryData::GetInventoryDataString() const
{
    using InventoryDataDebug::JoinNames;
    int32 CrystalCount = 0;
    for (const TPair<FCrystalId, int32> &Entry : CrystalStock)
    {
        CrystalCount += Entry.Value;
    }

    FString Output = FString::Printf(TEXT("INVENTORY: %s\n"), *GetName());
    Output += FString::Printf(TEXT("  Weapons (%d): %s\n"), Weapons.Num(), *JoinNames(Weapons));
    Output += FString::Printf(TEXT("  Rings (%d): %s\n"), Rings.Num(), *JoinNames(Rings));
    Output += FString::Printf(TEXT("  Crystals: %d in %d stacks | Evolution items: %s\n"), CrystalCount, CrystalStock.Num(),
                              *JoinNames(EvolutionEquipment));
    Output += FString::Printf(TEXT("  Spells (%d): %s\n"), Spells.Num(), *JoinNames(Spells));
    Output += FString::Printf(TEXT("  Abilities (%d): %s\n"), Abilities.Num(), *JoinNames(Abilities));
    for (int32 Index = 0; Index < SavedLoadouts.Num(); ++Index)
    {
        Output += FString::Printf(TEXT("  Loadout %d: %s%s\n"), Index, *SavedLoadouts[Index].LoadoutName,
                                  Index == DefaultActiveLoadoutIndex ? TEXT(" (default)") : TEXT(""));
    }

    TArray<FString> Errors;
    TArray<FString> Warnings;
    GetStandaloneValidation(Errors, Warnings);
    for (const FString &Error : Errors)
    {
        Output += FString::Printf(TEXT("  ERROR: %s\n"), *Error);
    }
    for (const FString &Warning : Warnings)
    {
        Output += FString::Printf(TEXT("  WARNING: %s\n"), *Warning);
    }
    return Output;
}

void UInventoryData::PrintInventoryData() const
{
    UE_LOG(LogWoR, Log, TEXT("%s"), *GetInventoryDataString());
}
