
#include "Loadout/FCombatLoadout.h"
#include "Algo/BinarySearch.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/ElementHelpers.h"
#include "Skills/Definitions/AbilityData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Loadout/FSavedLoadout.h"
#include "Loadout/SpellPoolConstants.h"
#include "Loadout/WornGear.h"
#include "Loadout/Entries/FSpellCollection.h"
#include "Loadout/Entries/FAbilityCollection.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Pool/PoolSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

TArray<FString> FCombatLoadout::ValidateBDSpellLoadout(
    const TArray<USpellData *> &InnateSpells,
    const TArray<FBDElementSpellPool> &BDSpellPools,
    int32 Discount,
    bool bCheckWeight,
    int32 Budget)
{
    const int32 MaxPoints = Budget == INDEX_NONE ? SpellPoolConstants::BD_SPELL_BUDGET : Budget;
    TArray<FString> Errors;

    if (InnateSpells.Num() > SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL)
    {
        Errors.Add(FString::Printf(TEXT("Broken Darkness: too many Darkness spells (%d/%d)"),
                                   InnateSpells.Num(), SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL));
    }
    for (const USpellData *Spell : InnateSpells)
    {
        if (Spell && !ElementHelpers::SpellElementMatchesHost(Spell->Element, ESpellElement::Darkness))
        {
            Errors.Add(FString::Printf(
                TEXT("Broken Darkness: Darkness-pool spell '%s' is not a Darkness element spell"),
                *Spell->Name));
        }
    }

    if (BDSpellPools.Num() > LoadoutConstants::MAX_BD_ELEMENT_POOLS)
    {
        Errors.Add(FString::Printf(TEXT("Broken Darkness: too many element pools (%d/%d)"),
                                   BDSpellPools.Num(), LoadoutConstants::MAX_BD_ELEMENT_POOLS));
    }
    for (const FBDElementSpellPool &Pool : BDSpellPools)
    {
        if (Pool.Spells.Num() > SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL)
        {
            Errors.Add(FString::Printf(TEXT("Broken Darkness: %s pool has too many spells (%d/%d)"),
                                       *UEnum::GetValueAsString(Pool.Element),
                                       Pool.Spells.Num(), SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL));
        }
        for (const USpellData *Spell : Pool.Spells)
        {
            if (Spell && !ElementHelpers::SpellElementMatchesHost(Spell->Element, Pool.Element))
            {
                Errors.Add(FString::Printf(
                    TEXT("Broken Darkness: spell '%s' in %s pool does not match the pool element"),
                    *Spell->Name, *UEnum::GetValueAsString(Pool.Element)));
            }
        }
    }

    if (bCheckWeight)
    {
        int32 Used = 0;
        for (const USpellData *Spell : InnateSpells)
        {
            if (Spell)
            {
                Used += SpellPoolConstants::SpellSlotEffectiveCost(Spell->Tier, Discount);
            }
        }
        for (const FBDElementSpellPool &Pool : BDSpellPools)
        {
            for (const USpellData *Spell : Pool.Spells)
            {
                if (Spell)
                {
                    Used += SpellPoolConstants::SpellSlotEffectiveCost(Spell->Tier, Discount);
                }
            }
        }
        if (Used > MaxPoints)
        {
            Errors.Add(FString::Printf(
                TEXT("Broken Darkness spell budget exceeded: %d/%d points used (discount -%d)"),
                Used, MaxPoints, Discount));
        }
    }

    return Errors;
}

int32 FCombatLoadout::GetInnateSpellCountForSchool(ESpellSchool School) const
{
    int32 Count = 0;
    for (const USpellData *Spell : InnateSpells)
    {
        if (Spell && Spell->GetSchool() == School)
        {
            Count++;
        }
    }
    return Count;
}

namespace
{
    // the pools count only for Broken Darkness (CL-35), as the rule checks do
    template <class TVisit>
    void ForEachBudgetSpell(const FCombatLoadout &Loadout, bool bBrokenDarkness, TVisit Visit)
    {
        for (USpellData *Spell : Loadout.InnateSpells)
        {
            Visit(Spell);
        }
        if (!bBrokenDarkness)
        {
            return;
        }
        for (const FBDElementSpellPool &Pool : Loadout.BDSpellPools)
        {
            for (USpellData *Spell : Pool.Spells)
            {
                Visit(Spell);
            }
        }
    }
}

int32 FCombatLoadout::GetSpellPointsUsed(int32 Discount, bool bBrokenDarkness) const
{
    int32 Used = 0;
    ForEachBudgetSpell(*this, bBrokenDarkness, [&Used, Discount](const USpellData *Spell)
    {
        Used += Spell ? SpellPoolConstants::SpellSlotEffectiveCost(Spell->Tier, Discount) : 0;
    });
    return Used;
}

TArray<USpellData *> FCombatLoadout::GetSpellsOverBudget(int32 Discount, int32 Budget, bool bBrokenDarkness) const
{
    int32 Used = 0;
    TSet<USpellData *> Within;
    TArray<USpellData *> Over;
    ForEachBudgetSpell(*this, bBrokenDarkness, [&](USpellData *Spell)
    {
        if (!Spell)
        {
            return;
        }
        Used += SpellPoolConstants::SpellSlotEffectiveCost(Spell->Tier, Discount);
        if (Used <= Budget)
        {
            Within.Add(Spell);
        }
        else
        {
            Over.AddUnique(Spell);
        }
    });
    Over.RemoveAll([&Within](const USpellData *Spell) { return Within.Contains(Spell); });
    return Over;
}

bool FCombatLoadout::HasDuplicateItemTypes() const
{
    TSet<ECrystalType> SeenTypes;

    for (const FItemLoadoutSlot &Slot : ItemSlots)
    {
        if (Slot.IsEmpty())
        {
            continue;
        }

        ECrystalType Type = Slot.CrystalId.Type;
        if (SeenTypes.Contains(Type))
        {
            return true;
        }
        SeenTypes.Add(Type);
    }

    return false;
}

int32 FCombatLoadout::GetTotalItemUses() const
{
    int32 Total = 0;

    for (const FItemLoadoutSlot &Slot : ItemSlots)
    {
        Total += Slot.Quantity;
    }

    return Total;
}

TArray<UAbilityData *> FCombatLoadout::GetAllAbilities() const
{
    TArray<UAbilityData *> Result;

    if (HasPrimaryWeapon())
    {
        // D-145
        Result.Append(PrimaryWeapon.GetSkillSlotAbilities());
    }

    if (SecondarySlotType == ESecondarySlotType::Weapon && SecondaryWeapon.IsValid())
    {
        Result.Append(SecondaryWeapon.GetSkillSlotAbilities());
    }

    return Result;
}

TArray<USpellData *> FCombatLoadout::GetBDCastPool(ESpellElement Active, ESpellElement &OutPoolElement) const
{
    if (Active != ESpellElement::Darkness)
    {
        TArray<USpellData *> CastPool;
        for (const FBDElementSpellPool &Pool : BDSpellPools)
        {
            if (Pool.Element == Active)
            {
                for (USpellData *Spell : Pool.Spells)
                {
                    if (Spell)
                    {
                        CastPool.AddUnique(Spell);
                    }
                }
            }
        }
        // D-301: each Generic starting spell is copied into every element pool. The copy lives only in this
        // returned list, never in the inventory, loadout or save, so it can't be sold, given or dismantled.
        // D-301.2b: copies only fill the pool's free places, in pick order, so the latest-picked copy is the first pushed out.
        for (USpellData *Spell : InnateSpells)
        {
            if (CastPool.Num() >= SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL)
            {
                break;
            }
            if (Spell && Spell->Element == ESpellElement::Generic)
            {
                CastPool.AddUnique(Spell);
            }
        }
        if (CastPool.Num() > 0)
        {
            OutPoolElement = Active;
            return CastPool;
        }
    }
    OutPoolElement = ESpellElement::Darkness;
    return InnateSpells;
}

TArray<USpellData *> FCombatLoadout::GetBDCastableSpells(ESpellElement Active) const
{
    TArray<USpellData *> Castable;
    for (USpellData *Spell : InnateSpells)
    {
        if (Spell)
        {
            Castable.AddUnique(Spell);
        }
    }
    ESpellElement CastPool = ESpellElement::Darkness;
    for (USpellData *Spell : GetBDCastPool(Active, CastPool))
    {
        Castable.AddUnique(Spell);
    }
    return Castable;
}

TArray<USpellData *> FCombatLoadout::GetAllSpells() const
{
    TArray<USpellData *> Result;

    if (PrimarySlotType == EPrimarySlotType::Evolution)
    {
        Result.Append(EvolutionSpells);
    }

    if (HasPrimaryWeapon())
    {
        Result.Append(PrimaryWeapon.GetAllSpells());
    }

    if (PrimarySlotType == EPrimarySlotType::Ring && PrimaryRing.IsValid())
    {
        Result.Append(PrimaryRing.GetAllSpells());
    }

    if (SecondarySlotType == ESecondarySlotType::Weapon && SecondaryWeapon.IsValid())
    {
        Result.Append(SecondaryWeapon.GetAllSpells());
    }

    Result.Append(InnateSpells);

    for (const FRingLoadoutEntry &Entry : RingLoadout)
    {
        if (Entry.IsValid())
        {
            Result.Append(Entry.GetAllSpells());
        }
    }

    return Result;
}

TArray<FItemLoadoutSlot> FCombatLoadout::GetUsableItemSlots() const
{
    TArray<FItemLoadoutSlot> Result;

    for (const FItemLoadoutSlot &Slot : ItemSlots)
    {
        if (!Slot.IsEmpty())
        {
            Result.Add(Slot);
        }
    }

    return Result;
}

void FCombatLoadout::Clear()
{
    LoadoutName = TEXT("Default Loadout");

    PrimarySlotType = EPrimarySlotType::None;
    PrimaryWeapon.Clear();
    PrimaryRing.Clear();
    PrimaryEvolution = FEvolutionAttachment();
    EvolutionSpells.Empty();

    SecondarySlotType = ESecondarySlotType::None;
    SecondaryWeapon.Clear();

    RingLoadout.Empty();
    InnateSpells.Empty();
    BDSpellPools.Empty();
    ItemSlots.Empty();

    bShowPrimary = true;
    ActiveRingIndex = 0;
}

void FCombatLoadout::InitializeForClass(ECharacterClass CharClass)
{
    Clear();

    switch (CharClass)
    {
    case ECharacterClass::Generic:
        PrimarySlotType = EPrimarySlotType::None;
        SecondarySlotType = ESecondarySlotType::None;
        break;

    case ECharacterClass::Caster:
        PrimarySlotType = EPrimarySlotType::None;
        InnateSpells.SetNum(0);
        break;

    case ECharacterClass::Resonator:
        PrimarySlotType = EPrimarySlotType::None;
        RingLoadout.SetNum(0);
        break;
    }

    ItemSlots.SetNum(InventoryConstants::MAX_ITEM_LOADOUT_SLOTS);
}

namespace
{
    const UObject *OwnedGearAsset(const FWeaponInventoryEntry &Entry) { return Entry.Weapon; }
    const UObject *OwnedGearAsset(const FRingInventoryEntry &Entry) { return Entry.Ring; }

    template <class TEntry, class TAsset>
    TEntry ResolveOwnedGearEntry(const TArray<TEntry> *Owned, TAsset *Asset, const FGuid &Ref, const TCHAR *SlotName,
                                 const TCHAR *Kind, TEntry (*CreateFromAsset)(TAsset *))
    {
        if (Ref.IsValid())
        {
            if (Owned)
            {
                for (const TEntry &Entry : *Owned)
                {
                    if (Entry.PersistentID != Ref)
                    {
                        continue;
                    }
                    if (OwnedGearAsset(Entry) != Asset)
                    {
                        UE_LOG(LogTemp, Warning,
                               TEXT("[FCombatLoadout] %s instance ref %s resolves to a DIFFERENT asset ('%s' != slot '%s') — falling back to asset build"),
                               SlotName, *Ref.ToString(), *GetNameSafe(OwnedGearAsset(Entry)), *GetNameSafe(Asset));
                        break;
                    }
                    UE_LOG(LogTemp, Verbose, TEXT("[FCombatLoadout] %s resolved owned %s instance %s"), SlotName, Kind, *Ref.ToString());
                    return Entry;
                }
                UE_LOG(LogTemp, Warning, TEXT("[FCombatLoadout] %s instance ref %s set but NOT FOUND in owned %ss — falling back to asset build"),
                       SlotName, *Ref.ToString(), Kind);
            }
            else
            {
                UE_LOG(LogTemp, Verbose, TEXT("[FCombatLoadout] %s instance ref set but no inventory context — asset build"), SlotName);
            }
        }
        return CreateFromAsset(Asset);
    }
}

FCombatLoadout FCombatLoadout::CreateFromSavedLoadout(const FSavedLoadout &SavedLoadout)
{
    return CreateFromSavedLoadout(SavedLoadout, nullptr, nullptr);
}

FSavedLoadout FCombatLoadout::ToSavedLoadout(ECharacterClass CharacterClass) const
{
    const auto Refs = [](const TArray<USpellData *> &Spells)
    {
        TArray<FSpellRef> Out;
        for (USpellData *Spell : Spells)
        {
            Out.Emplace(Spell);
        }
        return Out;
    };
    FSavedLoadout Saved;
    Saved.LoadoutName = LoadoutName;
    Saved.RequiredClass = CharacterClass;
    Saved.bShowPrimary = bShowPrimary;
    Saved.PrimarySlotType = PrimarySlotType;
    Saved.PrimaryWeapon = PrimaryWeapon.WeaponEntry.Weapon;
    Saved.PrimaryWeaponInstance = PrimaryWeapon.WeaponEntry.PersistentID;
    Saved.PrimaryWeaponAbilities = PrimaryWeapon.AssignedAbilities;
    Saved.PrimaryRing = PrimaryRing.RingEntry.Ring;
    Saved.PrimaryRingInstance = PrimaryRing.RingEntry.PersistentID;
    Saved.PrimaryEvolution = PrimaryEvolution.Item;
    Saved.PrimaryEvolutionInstance = PrimaryEvolutionInstance;
    Saved.EvolutionSpells = Refs(EvolutionSpells);
    Saved.SecondarySlotType = SecondarySlotType;
    Saved.SecondaryWeapon = SecondaryWeapon.WeaponEntry.Weapon;
    Saved.SecondaryWeaponInstance = SecondaryWeapon.WeaponEntry.PersistentID;
    Saved.SecondaryWeaponAbilities = SecondaryWeapon.AssignedAbilities;
    // D-209
    Saved.PrimaryOffHandWeapon = PrimaryWeapon.OffHandEntry.Weapon;
    Saved.PrimaryOffHandInstance = PrimaryWeapon.OffHandEntry.PersistentID;
    Saved.SecondaryOffHandWeapon = SecondaryWeapon.OffHandEntry.Weapon;
    Saved.SecondaryOffHandInstance = SecondaryWeapon.OffHandEntry.PersistentID;
    for (const FRingLoadoutEntry &Ring : RingLoadout)
    {
        FResonatorRingSlot &Slot = Saved.EquippedRings.AddDefaulted_GetRef();
        Slot.Ring = Ring.RingEntry.Ring;
        Slot.RingInstance = Ring.RingEntry.PersistentID;
        Slot.AssignedSpells = Refs(Ring.RingEntry.AssignedSpells);
    }
    for (const FApparelEntry &Piece : Apparel)
    {
        Saved.Apparel.Add(Piece.Apparel);
        Saved.ApparelInstances.Add(Piece.PersistentID);
    }
    Saved.InnateSpells = Refs(InnateSpells);
    for (const FBDElementSpellPool &Pool : BDSpellPools)
    {
        FSavedBDElementSpellPool &Out = Saved.BDSpellPools.AddDefaulted_GetRef();
        Out.Element = Pool.Element;
        Out.Spells = Refs(Pool.Spells);
    }
    Saved.EntryPicks = ToWornGear(CharacterClass).Equipment;  // D-224
    return Saved;
}

FCombatLoadout FCombatLoadout::CreateFromSavedLoadout(const FSavedLoadout &SavedLoadout,
                                                      const UInventoryComponent *OwnedInventory,
                                                      const UEvolutionInventoryComponent *OwnedEvolutions)
{
    const auto ResolveWeaponEntry = [OwnedInventory](UWeaponData *Asset, const FGuid &Ref, const TCHAR *SlotName)
    {
        return ResolveOwnedGearEntry(OwnedInventory ? &OwnedInventory->Weapons : nullptr, Asset, Ref, SlotName, TEXT("weapon"),
                                     &FWeaponInventoryEntry::CreateFromAuthoredWeapon);
    };
    const auto ResolveRingEntry = [OwnedInventory](URingData *Asset, const FGuid &Ref, const TCHAR *SlotName)
    {
        return ResolveOwnedGearEntry(OwnedInventory ? &OwnedInventory->Rings : nullptr, Asset, Ref, SlotName, TEXT("ring"),
                                     &FRingInventoryEntry::CreateFromAuthoredRing);
    };

    FCombatLoadout Result;

    Result.LoadoutName = SavedLoadout.LoadoutName;
    Result.PrimarySlotType = SavedLoadout.PrimarySlotType;

    if (SavedLoadout.RequiredClass == ECharacterClass::Resonator &&
        Result.PrimarySlotType == EPrimarySlotType::Ring)
    {
        UE_LOG(LogTemp, Warning, TEXT("[FCombatLoadout] Resonator saved loadout '%s' has invalid Ring primary - clearing to None"),
               *SavedLoadout.LoadoutName);
        Result.PrimarySlotType = EPrimarySlotType::None;
    }

    switch (SavedLoadout.PrimarySlotType)
    {
    case EPrimarySlotType::Weapon:
        if (SavedLoadout.PrimaryWeapon)
        {
            Result.PrimaryWeapon.WeaponEntry = ResolveWeaponEntry(
                SavedLoadout.PrimaryWeapon, SavedLoadout.PrimaryWeaponInstance, TEXT("PrimaryWeapon"));
            Result.PrimaryWeapon.InitializeFromWeapon();
            Result.PrimaryWeapon.AssignedAbilities = SavedLoadout.PrimaryWeaponAbilities;

            FString CrystalDesc = TEXT("none");
            if (Result.PrimaryWeapon.WeaponEntry.HasCrystal())
            {
                const FRuntimeAttachedItem &Att = Result.PrimaryWeapon.WeaponEntry.AttachedItem;
                if (Att.IsCrystal())
                {
                    CrystalDesc = ItemIdentity::GetDisplayName(Att.Crystal.Id);
                }
                else if (Att.IsEvolution() && Att.Evolution.Item)
                {
                    CrystalDesc = Att.Evolution.Item->ItemName;
                }
            }
            UE_LOG(LogTemp, Verbose, TEXT("[FCombatLoadout] Weapon '%s' HasCrystal=%d Crystal=%s"),
                   *SavedLoadout.PrimaryWeapon->Name,
                   Result.PrimaryWeapon.WeaponEntry.HasCrystal(),
                   *CrystalDesc);
        }
        break;

    case EPrimarySlotType::Ring:
        if (SavedLoadout.PrimaryRing)
        {
            Result.PrimaryRing.RingEntry = ResolveRingEntry(
                SavedLoadout.PrimaryRing, SavedLoadout.PrimaryRingInstance, TEXT("PrimaryRing"));
            Result.PrimaryRing.InitializeFromRing();
        }
        break;

    case EPrimarySlotType::Evolution:
        Result.PrimaryEvolution.Item = SavedLoadout.PrimaryEvolution;
        Result.PrimaryEvolution.CurrentDurability =
            SavedLoadout.PrimaryEvolution ? SavedLoadout.PrimaryEvolution->MaxDurability : 0;
        Result.PrimaryEvolution.Tier =
            SavedLoadout.PrimaryEvolution ? SavedLoadout.PrimaryEvolution->Tier : EItemTier::F_Tier;

        Result.PrimaryEvolutionInstance = SavedLoadout.PrimaryEvolutionInstance;

        if (SavedLoadout.PrimaryEvolutionInstance.IsValid())
        {
            const FEvolutionInventoryEntry *Found = nullptr;
            if (OwnedEvolutions)
            {
                for (const FEvolutionInventoryEntry &Owned : OwnedEvolutions->Entries)
                {
                    if (Owned.InstanceID == SavedLoadout.PrimaryEvolutionInstance)
                    {
                        Found = &Owned;
                        break;
                    }
                }
            }
            if (Found && Found->Item != SavedLoadout.PrimaryEvolution)
            {
                UE_LOG(LogTemp, Warning, TEXT("[FCombatLoadout] PrimaryEvolution instance ref %s resolves to a DIFFERENT asset — ignoring instance roll"),
                       *SavedLoadout.PrimaryEvolutionInstance.ToString());
                Found = nullptr;
            }
            if (Found)
            {
                Result.PrimaryEvolution.Tier = Found->Tier;
                Result.PrimaryEvolution.GeneratedStatBonus = Found->GeneratedStatBonus;
                Result.PrimaryEvolution.GeneratedResistance = Found->GeneratedResistance;
                Result.PrimaryEvolution.StatPool = Found->StatPool;
                Result.PrimaryEvolution.StatMaxPool = Found->StatMaxPool;
                Result.PrimaryEvolution.ResistancePool = Found->ResistancePool;
                Result.PrimaryEvolution.ResistanceMaxPool = Found->ResistanceMaxPool;
                UE_LOG(LogTemp, Verbose, TEXT("[FCombatLoadout] PrimaryEvolution resolved owned instance %s"),
                       *SavedLoadout.PrimaryEvolutionInstance.ToString());
            }
            else if (OwnedEvolutions)
            {
                UE_LOG(LogTemp, Warning, TEXT("[FCombatLoadout] PrimaryEvolution instance ref %s set but NOT FOUND in owned evolutions — asset state only"),
                       *SavedLoadout.PrimaryEvolutionInstance.ToString());
            }
            else
            {
                UE_LOG(LogTemp, Verbose, TEXT("[FCombatLoadout] PrimaryEvolution instance ref set but no evolution-inventory context — asset state only"));
            }
        }

        Result.EvolutionSpells = FSpellRef::ExtractSpells(SavedLoadout.EvolutionSpells);
        break;

    case EPrimarySlotType::None:
        break;
    }

    if (SavedLoadout.RequiredClass == ECharacterClass::Generic)
    {
        Result.SecondarySlotType = SavedLoadout.SecondarySlotType;

        if (SavedLoadout.SecondarySlotType == ESecondarySlotType::Weapon && SavedLoadout.SecondaryWeapon)
        {
            Result.SecondaryWeapon.WeaponEntry = ResolveWeaponEntry(
                SavedLoadout.SecondaryWeapon, SavedLoadout.SecondaryWeaponInstance, TEXT("SecondaryWeapon"));
            Result.SecondaryWeapon.InitializeFromWeapon();
            Result.SecondaryWeapon.AssignedAbilities = SavedLoadout.SecondaryWeaponAbilities;
            if (SavedLoadout.SecondaryOffHandWeapon)  // D-209
            {
                Result.SecondaryWeapon.OffHandEntry = ResolveWeaponEntry(
                    SavedLoadout.SecondaryOffHandWeapon, SavedLoadout.SecondaryOffHandInstance, TEXT("SecondaryOffHandWeapon"));
            }
        }

        // D-209
        if (Result.PrimaryWeapon.IsValid() && SavedLoadout.PrimaryOffHandWeapon &&
            (SavedLoadout.PrimarySlotType == EPrimarySlotType::Weapon || SavedLoadout.PrimarySlotType == EPrimarySlotType::None))
        {
            Result.PrimaryWeapon.OffHandEntry = ResolveWeaponEntry(
                SavedLoadout.PrimaryOffHandWeapon, SavedLoadout.PrimaryOffHandInstance, TEXT("PrimaryOffHandWeapon"));
        }
    }

    // D-210
    if (SavedLoadout.RequiredClass == ECharacterClass::Resonator || SavedLoadout.RequiredClass == ECharacterClass::Generic)
    {
        for (const FResonatorRingSlot &Slot : SavedLoadout.EquippedRings)
        {
            if (Slot.Ring)
            {
                FRingLoadoutEntry RingEntry;
                RingEntry.RingEntry = ResolveRingEntry(Slot.Ring, Slot.RingInstance, TEXT("ResonatorRingSlot"));
                RingEntry.InitializeFromRing();
                if (Slot.AssignedSpells.Num() > 0)
                {
                    RingEntry.RingEntry.AssignedSpells = FSpellRef::ExtractSpells(Slot.AssignedSpells);
                }
                Result.RingLoadout.Add(RingEntry);
            }
        }
    }

    if (SavedLoadout.RequiredClass == ECharacterClass::Caster)
    {
        Result.InnateSpells = FSpellRef::ExtractSpells(SavedLoadout.InnateSpells);
        Result.BDSpellPools.Reset();
        Result.BDSpellPools.Reserve(SavedLoadout.BDSpellPools.Num());
        for (const FSavedBDElementSpellPool &SavedPool : SavedLoadout.BDSpellPools)
        {
            Result.BDSpellPools.Add(SavedPool.ToRuntimePool());
        }
    }

    Result.bAutoEquipItemsOnCombatStart = SavedLoadout.bAutoEquipItemsOnCombatStart;
    Result.ItemSlots.SetNum(InventoryConstants::MAX_ITEM_LOADOUT_SLOTS);
    for (int32 i = 0; i < SavedLoadout.EquippedItems.Num() && i < Result.ItemSlots.Num(); ++i)
    {
        Result.ItemSlots[i].CrystalId = SavedLoadout.EquippedItems[i].CrystalId;
        Result.ItemSlots[i].Quantity = SavedLoadout.EquippedItems[i].Quantity;
    }

    Result.bShowPrimary = SavedLoadout.bShowPrimary;

    // D-164
    const UGameInstance *GI = OwnedInventory && OwnedInventory->GetWorld() ? OwnedInventory->GetWorld()->GetGameInstance() : nullptr;
    const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
    for (int32 Index = 0; Index < SavedLoadout.Apparel.Num(); ++Index)
    {
        UApparelData *Asset = SavedLoadout.Apparel[Index];
        const FGuid Ref = SavedLoadout.ApparelInstances.IsValidIndex(Index) ? SavedLoadout.ApparelInstances[Index] : FGuid();
        const FApparelEntry *Owned = Pool ? Pool->FindApparelInPool(Ref) : nullptr;
        if (Owned && Owned->Apparel == Asset)
        {
            ApparelRules::AddApparel(Result, *Owned);
        }
        else if (Asset)
        {
            if (Ref.IsValid())
            {
                UE_LOG(LogTemp, Warning, TEXT("[FCombatLoadout] apparel %s: owned piece %s not found - built from the asset"), *Asset->GetName(),
                       *Ref.ToString(EGuidFormats::Short));
            }
            ApparelRules::AddApparel(Result, FApparelEntry::CreateFromApparel(Asset));
        }
    }

    UE_LOG(LogTemp, Verbose, TEXT("[FCombatLoadout] Created from SavedLoadout '%s' (PrimarySlotType: %d)"),
           *SavedLoadout.LoadoutName, static_cast<int32>(SavedLoadout.PrimarySlotType));
    Result.ApplyEntryPicks(SavedLoadout.EntryPicks);
    return Result;
}

// D-110

namespace
{
    template <typename FVisit>
    void ForEachReadLegacySlot(const FCombatLoadout &Loadout, ECharacterClass CharacterClass, FVisit &&Visit)
    {
        if ((Loadout.PrimarySlotType == EPrimarySlotType::Weapon || Loadout.PrimarySlotType == EPrimarySlotType::None) &&
            Loadout.PrimaryWeapon.IsValid())
        {
            Visit(WornGearLayout::PRIMARY_INDEX, &Loadout.PrimaryWeapon, nullptr);
        }
        else if (Loadout.PrimarySlotType == EPrimarySlotType::Ring && Loadout.PrimaryRing.IsValid())
        {
            Visit(WornGearLayout::PRIMARY_INDEX, nullptr, &Loadout.PrimaryRing);
        }
        if (CharacterClass == ECharacterClass::Generic && Loadout.SecondarySlotType == ESecondarySlotType::Weapon &&
            Loadout.SecondaryWeapon.IsValid())
        {
            Visit(WornGearLayout::SECONDARY_INDEX, &Loadout.SecondaryWeapon, nullptr);
        }
        // D-210
        if (CharacterClass == ECharacterClass::Resonator || CharacterClass == ECharacterClass::Generic)
        {
            for (int32 RingIndex = 0; RingIndex < Loadout.RingLoadout.Num(); ++RingIndex)
            {
                if (Loadout.RingLoadout[RingIndex].IsValid())
                {
                    Visit(WornGearLayout::FIRST_ADAPTER_INDEX + RingIndex, nullptr, &Loadout.RingLoadout[RingIndex]);
                }
            }
        }
    }

    int32 FindSlotAtPlace(const FCombatLoadout &Loadout, int32 Place, EGearKind Kind)
    {
        return Loadout.Slots.IndexOfByPredicate([Place, Kind](const FLoadoutSlot &Slot) { return Slot.Place == Place && Slot.Kind() == Kind; });
    }

    void ComputeActiveSlotIndices(FCombatLoadout &Loadout, ECharacterClass CharacterClass)
    {
        const bool bGeneric = CharacterClass == ECharacterClass::Generic;
        using namespace WornGearLayout;
        const int32 PrimaryWeaponSlot = FindSlotAtPlace(Loadout, PRIMARY_INDEX, EGearKind::Weapon);
        const int32 SecondaryWeaponSlot = FindSlotAtPlace(Loadout, SECONDARY_INDEX, EGearKind::Weapon);
        Loadout.ActiveWeaponSlot = INDEX_NONE;
        if (Loadout.PrimarySlotType == EPrimarySlotType::Weapon || Loadout.PrimarySlotType == EPrimarySlotType::None)
        {
            Loadout.ActiveWeaponSlot = (bGeneric && !Loadout.bShowPrimary) ? SecondaryWeaponSlot : PrimaryWeaponSlot;
        }
        else if (bGeneric)
        {
            Loadout.ActiveWeaponSlot = SecondaryWeaponSlot;
        }
        const bool bActiveRingPlaced = Loadout.ActiveRingIndex >= 0;
        Loadout.ActiveAdapterSlot = CharacterClass != ECharacterClass::Resonator ? FindSlotAtPlace(Loadout, PRIMARY_INDEX, EGearKind::Adapter)
                                    : bActiveRingPlaced ? FindSlotAtPlace(Loadout, FIRST_ADAPTER_INDEX + Loadout.ActiveRingIndex, EGearKind::Adapter)
                                                        : INDEX_NONE;
        if (bGeneric && Loadout.ActiveAdapterSlot == INDEX_NONE)
        {
            // D-210
            Loadout.ActiveAdapterSlot = Loadout.Slots.IndexOfByPredicate([](const FLoadoutSlot &Slot)
                                                                         { return Slot.Place >= FIRST_ADAPTER_INDEX && Slot.Kind() == EGearKind::Adapter; });
        }
    }
}

void FCombatLoadout::BuildSlotsFromOldFields(ECharacterClass CharacterClass)
{
    Slots.Reset();
    ForEachReadLegacySlot(*this, CharacterClass,
                          [this](int32 Place, const FWeaponLoadoutEntry *Weapon, const FRingLoadoutEntry *Ring)
                          {
                              FLoadoutSlot &Slot = Slots.Add_GetRef(Weapon ? FLoadoutSlot::FromWeaponLoadoutEntry(*Weapon)
                                                                           : FLoadoutSlot::FromRingLoadoutEntry(*Ring));
                              Slot.Place = Place;
                          });
    ComputeActiveSlotIndices(*this, CharacterClass);
}

void FCombatLoadout::RefreshActiveSlots(ECharacterClass CharacterClass)
{
    ComputeActiveSlotIndices(*this, CharacterClass);
}

void FCombatLoadout::EnsureSlotsInStep(ECharacterClass CharacterClass)
{
    int32 Walked = 0;
    bool bInStep = true;
    ForEachReadLegacySlot(*this, CharacterClass,
                          [this, &Walked, &bInStep](int32 Place, const FWeaponLoadoutEntry *Weapon, const FRingLoadoutEntry *Ring)
                          {
                              const UObject *Asset = Weapon ? static_cast<const UObject *>(Weapon->WeaponEntry.Weapon)
                                                            : static_cast<const UObject *>(Ring->RingEntry.Ring);
                              const FGuid &GearID = Weapon ? Weapon->WeaponEntry.PersistentID : Ring->RingEntry.PersistentID;
                              const FLoadoutSlot *Slot = Slots.IsValidIndex(Walked) ? &Slots[Walked] : nullptr;
                              bInStep = bInStep && Slot && Slot->Place == Place && Slot->Kind() == (Weapon ? EGearKind::Weapon : EGearKind::Adapter) &&
                                        Slot->Gear.Asset == Asset && Slot->GearID == GearID;
                              ++Walked;
                          });
    if (!bInStep || Walked != Slots.Num())
    {
        BuildSlotsFromOldFields(CharacterClass);
        return;
    }
    ComputeActiveSlotIndices(*this, CharacterClass);
}

void FCombatLoadout::RebuildLegacyFromSlots(ECharacterClass CharacterClass)
{
    using namespace WornGearLayout;
    PrimaryWeapon = FWeaponLoadoutEntry();
    SecondaryWeapon = FWeaponLoadoutEntry();
    PrimaryRing = FRingLoadoutEntry();
    RingLoadout.Reset();
    bool bPrimaryWeapon = false;
    bool bPrimaryRing = false;
    bool bSecondaryWeapon = false;
    for (const FLoadoutSlot &Slot : Slots)
    {
        if (Slot.IsEmpty())
        {
            continue;
        }
        if (Slot.Place == PRIMARY_INDEX && Slot.Gear.IsWeapon())
        {
            PrimaryWeapon = Slot.ToWeaponLoadoutEntry();
            bPrimaryWeapon = true;
        }
        else if (Slot.Place == PRIMARY_INDEX && Slot.Gear.IsAdapter())
        {
            PrimaryRing = Slot.ToRingLoadoutEntry();
            bPrimaryRing = true;
        }
        else if (Slot.Place == SECONDARY_INDEX && Slot.Gear.IsWeapon())
        {
            SecondaryWeapon = Slot.ToWeaponLoadoutEntry();
            bSecondaryWeapon = true;
        }
        else if (Slot.Place >= FIRST_ADAPTER_INDEX && Slot.Gear.IsAdapter())
        {
            const int32 RingIndex = Slot.Place - FIRST_ADAPTER_INDEX;
            if (RingLoadout.Num() <= RingIndex)
            {
                RingLoadout.SetNum(RingIndex + 1);
            }
            RingLoadout[RingIndex] = Slot.ToRingLoadoutEntry();
            continue;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("[FCombatLoadout] RebuildLegacyFromSlots: %s in place %d has no old field; left out"), *Slot.Gear.GetGearString(), Slot.Place);
            continue;
        }
    }
    if (bPrimaryWeapon && PrimarySlotType != EPrimarySlotType::Weapon && PrimarySlotType != EPrimarySlotType::None)
    {
        PrimarySlotType = EPrimarySlotType::Weapon;
    }
    else if (bPrimaryRing)
    {
        PrimarySlotType = EPrimarySlotType::Ring;
    }
    if (bSecondaryWeapon)
    {
        SecondarySlotType = ESecondarySlotType::Weapon;
    }
    ComputeActiveSlotIndices(*this, CharacterClass);
}

void FCombatLoadout::EditSlots(ECharacterClass CharacterClass, TFunctionRef<void(FCombatLoadout &)> Edit)
{
    BuildSlotsFromOldFields(CharacterClass);
    const bool bPrimaryWeaponHeld = FindSlotAtPlace(*this, WornGearLayout::PRIMARY_INDEX, EGearKind::Weapon) != INDEX_NONE;
    const bool bPrimaryRingHeld = FindSlotAtPlace(*this, WornGearLayout::PRIMARY_INDEX, EGearKind::Adapter) != INDEX_NONE;
    const bool bSecondaryHeld = FindSlotAtPlace(*this, WornGearLayout::SECONDARY_INDEX, EGearKind::Weapon) != INDEX_NONE;
    Edit(*this);
    const bool bWeaponPrimary = (PrimarySlotType == EPrimarySlotType::Weapon || PrimarySlotType == EPrimarySlotType::None) && bPrimaryWeaponHeld;
    const FWeaponLoadoutEntry HiddenPrimaryWeapon = bWeaponPrimary ? FWeaponLoadoutEntry() : PrimaryWeapon;
    const FRingLoadoutEntry HiddenPrimaryRing = PrimarySlotType == EPrimarySlotType::Ring && bPrimaryRingHeld ? FRingLoadoutEntry() : PrimaryRing;
    const bool bSecondaryMirrored = CharacterClass == ECharacterClass::Generic && SecondarySlotType == ESecondarySlotType::Weapon && bSecondaryHeld;
    const FWeaponLoadoutEntry HiddenSecondary = bSecondaryMirrored ? FWeaponLoadoutEntry() : SecondaryWeapon;
    const bool bAdaptersMirrored = CharacterClass == ECharacterClass::Resonator || CharacterClass == ECharacterClass::Generic;
    const TArray<FRingLoadoutEntry> HiddenAdapters = bAdaptersMirrored ? TArray<FRingLoadoutEntry>() : RingLoadout;
    RebuildLegacyFromSlots(CharacterClass);
    if (!PrimaryWeapon.IsValid())
    {
        PrimaryWeapon = HiddenPrimaryWeapon;
    }
    if (!PrimaryRing.IsValid())
    {
        PrimaryRing = HiddenPrimaryRing;
    }
    if (!SecondaryWeapon.IsValid())
    {
        SecondaryWeapon = HiddenSecondary;
    }
    if (RingLoadout.IsEmpty())
    {
        RingLoadout = HiddenAdapters;
    }
}

void FCombatLoadout::EditGearEntries(ECharacterClass CharacterClass, TFunctionRef<void(int32, FWeaponLoadoutEntry *, FRingLoadoutEntry *)> Edit)
{
    using namespace WornGearLayout;
    EditSlots(CharacterClass, [&Edit](FCombatLoadout &Edited)
    {
        bool bPrimaryWeaponSlot = false;
        bool bPrimaryAdapterSlot = false;
        bool bSecondarySlot = false;
        TSet<int32> AdapterSlots;
        for (FLoadoutSlot &Slot : Edited.Slots)
        {
            const int32 Place = Slot.Place;
            if (Slot.Kind() == EGearKind::Weapon)
            {
                (Place == PRIMARY_INDEX ? bPrimaryWeaponSlot : bSecondarySlot) = true;
                FWeaponLoadoutEntry Entry = Slot.ToWeaponLoadoutEntry();
                Edit(Place, &Entry, nullptr);
                Slot = FLoadoutSlot::FromWeaponLoadoutEntry(Entry);
            }
            else
            {
                if (Place == PRIMARY_INDEX)
                {
                    bPrimaryAdapterSlot = true;
                }
                else
                {
                    AdapterSlots.Add(Place - FIRST_ADAPTER_INDEX);
                }
                FRingLoadoutEntry Entry = Slot.ToRingLoadoutEntry();
                Edit(Place, nullptr, &Entry);
                Slot = FLoadoutSlot::FromRingLoadoutEntry(Entry);
            }
            Slot.Place = Place;
        }
        Edited.Slots.RemoveAll([](const FLoadoutSlot &Slot) { return Slot.IsEmpty(); });
        if (!bPrimaryWeaponSlot)
        {
            Edit(PRIMARY_INDEX, &Edited.PrimaryWeapon, nullptr);
        }
        if (!bSecondarySlot)
        {
            Edit(SECONDARY_INDEX, &Edited.SecondaryWeapon, nullptr);
        }
        if (!bPrimaryAdapterSlot)
        {
            Edit(PRIMARY_INDEX, nullptr, &Edited.PrimaryRing);
        }
        for (int32 RingIndex = 0; RingIndex < Edited.RingLoadout.Num(); ++RingIndex)
        {
            if (!AdapterSlots.Contains(RingIndex))
            {
                Edit(FIRST_ADAPTER_INDEX + RingIndex, nullptr, &Edited.RingLoadout[RingIndex]);
            }
        }
    });
}

FLoadoutSlot *FCombatLoadout::FindSlotAt(int32 Place)
{
    return Slots.FindByPredicate([Place](const FLoadoutSlot &Slot) { return Slot.Place == Place; });
}

const FLoadoutSlot *FCombatLoadout::FindSlotAt(int32 Place) const
{
    return Slots.FindByPredicate([Place](const FLoadoutSlot &Slot) { return Slot.Place == Place; });
}

FLoadoutSlot &FCombatLoadout::PutSlotAt(int32 Place, const FLoadoutSlot &Slot)
{
    ClearSlotAt(Place);
    const int32 Index = Algo::LowerBoundBy(Slots, Place, [](const FLoadoutSlot &Existing) { return Existing.Place; });
    FLoadoutSlot &Put = Slots.Insert_GetRef(Slot, Index);
    Put.Place = Place;
    return Put;
}

bool FCombatLoadout::ClearSlotAt(int32 Place)
{
    return Slots.RemoveAll([Place](const FLoadoutSlot &Slot) { return Slot.Place == Place; }) > 0;
}

const FWeaponLoadoutEntry *FCombatLoadout::GetLegacyWeaponEntry(int32 SlotIndex) const
{
    if (!Slots.IsValidIndex(SlotIndex))
    {
        return nullptr;
    }
    const FLoadoutSlot &Slot = Slots[SlotIndex];
    if (Slot.Kind() != EGearKind::Weapon)
    {
        return nullptr;
    }
    return Slot.Place == WornGearLayout::PRIMARY_INDEX ? &PrimaryWeapon : Slot.Place == WornGearLayout::SECONDARY_INDEX ? &SecondaryWeapon : nullptr;
}

const FRingLoadoutEntry *FCombatLoadout::GetLegacyRingEntry(int32 SlotIndex) const
{
    if (!Slots.IsValidIndex(SlotIndex))
    {
        return nullptr;
    }
    const FLoadoutSlot &Slot = Slots[SlotIndex];
    if (Slot.Kind() != EGearKind::Adapter)
    {
        return nullptr;
    }
    if (Slot.Place == WornGearLayout::PRIMARY_INDEX)
    {
        return &PrimaryRing;
    }
    const int32 RingIndex = Slot.Place - WornGearLayout::FIRST_ADAPTER_INDEX;
    return RingIndex >= 0 && RingLoadout.IsValidIndex(RingIndex) ? &RingLoadout[RingIndex] : nullptr;
}

void FCombatLoadout::ApplyAutoEquip(FCombatLoadout &Loadout, AActor *OwningActor)
{
    if (!OwningActor)
    {
        return;
    }
    if (!Loadout.bAutoEquipItemsOnCombatStart)
    {
        return;
    }

    UCrystalInventoryComponent *CrystalInv =
        OwningActor->FindComponentByClass<UCrystalInventoryComponent>();
    UInventoryComponent *Inv = OwningActor->FindComponentByClass<UInventoryComponent>();
    if (!CrystalInv || !Inv)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[FCombatLoadout::ApplyAutoEquip] No UCrystalInventoryComponent/UInventoryComponent on %s; skipping auto-equip"),
               *OwningActor->GetName());
        return;
    }

    for (FItemLoadoutSlot &Slot : Loadout.ItemSlots)
    {
        if (Slot.CrystalId.Type == ECrystalType::None)
        {
            continue;
        }
        if (Slot.Quantity >= InventoryConstants::MAX_QUANTITY_PER_ITEM_SLOT)
        {
            continue;
        }

        const int32 Available = CrystalInv->GetCount(Slot.CrystalId);
        const int32 Capacity = InventoryConstants::MAX_QUANTITY_PER_ITEM_SLOT - Slot.Quantity;
        const int32 ToEquip = FMath::Min(Available, Capacity);
        if (ToEquip > 0)
        {
            Inv->RemoveCrystal(Slot.CrystalId, ToEquip);
            Slot.Quantity += ToEquip;
        }
    }
}