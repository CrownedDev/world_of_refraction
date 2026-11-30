
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Equipment/Weapons/WeaponData.h"

#include <atomic>

namespace
{
    static std::atomic<int32> GWeaponInstanceCounter{1};
}

FWeaponInventoryEntry FWeaponInventoryEntry::CreateFromAuthoredWeapon(UWeaponData *InWeapon)
{
    FWeaponInventoryEntry Entry = CreateFromWeapon(InWeapon);
    if (InWeapon && InWeapon->HasCrystal())
    {
        Entry.AttachedItem = FRuntimeAttachedItem::FromAttachedItem(InWeapon->AttachedItem);

        // TODO: (B-518, D-224) stage 6 stops this copy: the list is OBSOLETE and no longer plays (the picks are the list).
        Entry.AssignedSpells = InWeapon->DefaultSpells;
    }
    return Entry;
}

FWeaponInventoryEntry FWeaponInventoryEntry::CreateFromWeapon(UWeaponData *InWeapon)
{
    FWeaponInventoryEntry Entry;
    Entry.Weapon = InWeapon;
    Entry.InstanceID = GWeaponInstanceCounter.fetch_add(1);
    // D-224

    if (InWeapon)
    {
        Entry.StatBonus = InWeapon->BaseStatBonus;
        Entry.ResistanceBonus = InWeapon->BaseResistance;

        Entry.Tier = InWeapon->Tier;
        // TODO(shop-roll): purchased items currently get this C_Quality placeholder.
        Entry.Quality = EItemQuality::C_Quality;
    }

    return Entry;
}
