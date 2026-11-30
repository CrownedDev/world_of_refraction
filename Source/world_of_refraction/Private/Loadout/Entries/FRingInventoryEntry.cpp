
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Equipment/Rings/RingData.h"

#include <atomic>

namespace
{
    static std::atomic<int32> GRingInstanceCounter{1};
}

ESpellElement FRingInventoryEntry::GetElement() const
{
    if (HasCrystal() && !AttachedItem.IsBroken())
    {
        return AttachedItem.GetElement();
    }
    return ESpellElement::None;
}

FRingInventoryEntry FRingInventoryEntry::CreateFromAuthoredRing(URingData *InRing)
{
    FRingInventoryEntry Entry = CreateFromRing(InRing);
    if (InRing && InRing->HasCrystal())
    {
        Entry.AttachedItem = FRuntimeAttachedItem::FromAttachedItem(InRing->AttachedItem);

        // TODO: (B-518, D-224) stage 6 stops this copy: the list is OBSOLETE and no longer plays (the picks are the list).
        Entry.AssignedSpells = InRing->DefaultSpells;
    }
    return Entry;
}

FRingInventoryEntry FRingInventoryEntry::CreateFromRing(URingData *InRing)
{
    FRingInventoryEntry Entry;
    Entry.Ring = InRing;
    Entry.InstanceID = GRingInstanceCounter.fetch_add(1);
    // D-224

    if (InRing)
    {
        Entry.StatBonus = InRing->BaseStatBonus;
        Entry.ResistanceBonus = InRing->BaseResistance;

        Entry.Tier = InRing->Tier;
        // TODO(shop-roll): purchased items currently get this C_Quality placeholder.
        Entry.Quality = EItemQuality::C_Quality;
    }

    return Entry;
}
