#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Inventory/InventoryConstants.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Combat/CombatConstants.h"
#include "Character/FPillarWeights.h"
#include "Character/CharacterDataComponent.h"
#include "Currency/EconomyYield.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/Entries/FRingInventoryEntry.h"

namespace
{
    float ResolveEvolutionOwnerLuck(const UActorComponent *Comp)
    {
        if (Comp)
        {
            if (const AActor *Owner = Comp->GetOwner())
            {
                if (const UCharacterDataComponent *CDC = Owner->FindComponentByClass<UCharacterDataComponent>())
                {
                    return CDC->GetEquipmentModifiedLuck();
                }
            }
        }
        return 0.0f;
    }
}

UEvolutionInventoryComponent::UEvolutionInventoryComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool UEvolutionInventoryComponent::AddInstance(UEvolutionItemData *Item, bool bPastCap)
{
    if (!Item || (!bPastCap && CountRunEvolutions() >= InventoryConstants::MAX_EVOLUTION_ITEMS))
    {
        return false;
    }

    FEvolutionInventoryEntry Entry(Item);
    Entry.Tier = Item->Tier;
    Entry.Quality = EItemQuality::C_Quality;
    Entry.CurrentDurability = Item->MaxDurability;

    // Q-335
    // OBSOLETE (B-335, D-127; delete in the D-124 sweep): the stat / resistance roll below (from the MaxPool seed to RerollResistance).
    if (Item->bRandomGenerateOnPickup)
    {
        Entry.StatMaxPool = (Item->StatMaxPoolOverride != CombatConstants::POOL_OVERRIDE_USE_TIER)
                                ? Item->StatMaxPoolOverride
                                : FEquipmentStatBonus::GetSubstatBudget(Item->Tier);
        Entry.ResistanceMaxPool = (Item->ResistanceMaxPoolOverride != CombatConstants::POOL_OVERRIDE_USE_TIER)
                                      ? Item->ResistanceMaxPoolOverride
                                      : FResistanceBonus::GetResistanceBudget(Item->Tier);

        Entry.GeneratedStatBonus.RerollSubstats(Entry.StatMaxPool, FPillarWeights());
        Entry.GeneratedStatBonus.RerollPillars(Item->Tier);
        Entry.GeneratedResistance.RerollResistance(Entry.ResistanceMaxPool);

        Entry.Quality = EconomyYield::RollQuality(ResolveEvolutionOwnerLuck(this));
    }

    Entries.Add(Entry);
    return true;
}

bool UEvolutionInventoryComponent::RemoveInstance(FGuid InstanceID)
{
    const int32 Index = Entries.IndexOfByPredicate(
        [&InstanceID](const FEvolutionInventoryEntry &E) { return E.InstanceID == InstanceID; });
    if (Index == INDEX_NONE)
    {
        return false;
    }
    Entries.RemoveAt(Index);
    return true;
}

int32 UEvolutionInventoryComponent::CountRunEvolutions() const
{
    int32 Count = Entries.Num();

    if (const AActor *Owner = GetOwner())
    {
        if (const UInventoryComponent *Inv = Owner->FindComponentByClass<UInventoryComponent>())
        {
            for (const FWeaponInventoryEntry &W : Inv->Weapons)
            {
                if (W.AttachedItem.IsEvolution() && !W.AttachedItem.Evolution.InstanceID.IsValid())
                {
                    ++Count;
                }
            }
            for (const FRingInventoryEntry &R : Inv->Rings)
            {
                if (R.AttachedItem.IsEvolution() && !R.AttachedItem.Evolution.InstanceID.IsValid())
                {
                    ++Count;
                }
            }
        }
    }
    return Count;
}

bool UEvolutionInventoryComponent::HasInstance(UEvolutionItemData *Item) const
{
    if (!Item)
    {
        return false;
    }
    for (const FEvolutionInventoryEntry &Entry : Entries)
    {
        if (Entry.Item == Item)
        {
            return true;
        }
    }
    return false;
}
