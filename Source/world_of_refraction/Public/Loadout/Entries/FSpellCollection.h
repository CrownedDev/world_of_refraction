
#pragma once

#include "CoreMinimal.h"
#include "Inventory/InventoryConstants.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemQuality.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Definitions/SpellSchool.h"
#include "FSpellCollection.generated.h"

class USpellData;

/** FSpellInstance Per-instance owned-spell record (cluster i of the spell-instance arc). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSpellInstance
{
    GENERATED_BODY()

    /** The owned spell asset. The equip chain copies this out as a bare pointer (cluster i is inert). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Spell")
    USpellData *Spell = nullptr;

    /** Per-instance tier — seeded from the asset at learn time, mutated by leveling (deferred).
     *  UNREAD by combat until cluster ii threads it through the equip chain. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Spell")
    EItemTier Tier = EItemTier::F_Tier;

    /** Per-instance quality — placeholder until the weighted-roll cluster; never mutated by leveling. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Spell")
    EItemQuality Quality = EItemQuality::C_Quality;

    /** Stable per-instance identity, minted at learn time. Invalid (default) = legacy/asset-fallback. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Spell")
    FGuid InstanceID;

    FSpellInstance() = default;

    explicit FSpellInstance(USpellData *InSpell)
        : Spell(InSpell), InstanceID(FGuid::NewGuid()) {}
};

/** FSpellCollection Manages a character's learned spell inventory (runtime state) Capacity: 50 spells, supports learn/unlearn NOTE: This tracks which spells a character OWNS, not which are EQUIPPED. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSpellCollection
{
    GENERATED_BODY()

    /** Array of learned spells (per-instance — wraps the asset with Tier/Quality/InstanceID). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spells")
    TArray<FSpellInstance> LearnedSpells;

    bool CanLearn() const
    {
        return LearnedSpells.Num() < InventoryConstants::MAX_LEARNED_SPELLS;
    }

    int32 GetRemainingCapacity() const
    {
        return InventoryConstants::MAX_LEARNED_SPELLS - LearnedSpells.Num();
    }

    int32 GetCount() const
    {
        return LearnedSpells.Num();
    }

    int32 GetMaxCapacity() const
    {
        return InventoryConstants::MAX_LEARNED_SPELLS;
    }

    bool LearnSpell(USpellData *Spell);

    bool UnlearnSpell(USpellData *Spell)
    {
        if (!Spell)
        {
            return false;
        }
        return LearnedSpells.RemoveAll([Spell](const FSpellInstance &I) { return I.Spell == Spell; }) > 0;
    }

    bool HasSpell(USpellData *Spell) const
    {
        return Spell && LearnedSpells.ContainsByPredicate([Spell](const FSpellInstance &I) { return I.Spell == Spell; });
    }

    int32 CountSpell(USpellData *Spell) const
    {
        if (!Spell)
        {
            return 0;
        }
        int32 Count = 0;
        for (const FSpellInstance &I : LearnedSpells)
        {
            if (I.Spell == Spell)
            {
                Count++;
            }
        }
        return Count;
    }

    bool TryGetSpellTier(const USpellData *Spell, EItemTier &OutTier) const
    {
        for (const FSpellInstance &Instance : LearnedSpells)
        {
            if (Instance.Spell == Spell)
            {
                OutTier = Instance.Tier;
                return true;
            }
        }
        return false;
    }

    FSpellInstance *FindSpellInstanceMutable(const USpellData *Spell)
    {
        for (FSpellInstance &Instance : LearnedSpells)
        {
            if (Instance.Spell == Spell)
            {
                return &Instance;
            }
        }
        return nullptr;
    }

    TArray<USpellData *> GetSpellsByElement(ESpellElement Element) const;

    TArray<USpellData *> GetSpellsBySchool(ESpellSchool School) const;

    TArray<USpellData *> GetSpellsByElementAndSchool(ESpellElement Element, ESpellSchool School) const;

    void Clear()
    {
        LearnedSpells.Empty();
    }
};
