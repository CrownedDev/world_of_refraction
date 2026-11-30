
#pragma once

#include "CoreMinimal.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "FRingLoadoutEntry.generated.h"

class USpellData;

/**
 * FRingLoadoutEntry
 * Ring configured for combat - delegates to inventory entry for spells
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FRingLoadoutEntry
{
    GENERATED_BODY()

    /** The ring from inventory (includes crystal/evolution state and assigned spells) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ring")
    FRingInventoryEntry RingEntry;

    bool IsValid() const
    {
        return RingEntry.Ring != nullptr;
    }

    bool IsEvolved() const
    {
        return RingEntry.IsEvolved();
    }

    int32 GetLockedSpellCount() const;

    int32 GetCustomizableSpellCount() const;

    // D-083
    TArray<USpellData *> GetAllSpells(bool bAsIfIntact = false) const;

    TArray<USpellData *> GetAllSpellsUncapped(bool bAsIfIntact = false) const;

    // Q-147
    int32 GetSpellSlotCap() const;

    int32 GetSpellsOverCap() const;

    // D-145

    TArray<USpellData *> GetSpellSlots(bool bAsIfIntact = false) const;

    bool ReplaceSpell(int32 Slot, USpellData *Spell);

    bool RestoreSpell(int32 Slot);

    FString GetSpellSlotString() const;

    TArray<USpellData *> GetLockedSpells() const;

    TArray<USpellData *> GetCustomizableSpells() const;

    int32 GetSpellCount() const
    {
        return RingEntry.GetSpellCount();
    }

    bool ValidateSpells(const struct FSpellCollection &OwnedSpells) const;

    void InitializeFromRing();

    void Clear()
    {
        RingEntry = FRingInventoryEntry();
    }
};