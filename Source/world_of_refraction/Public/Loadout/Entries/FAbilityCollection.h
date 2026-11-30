
#pragma once

#include "CoreMinimal.h"
#include "Inventory/InventoryConstants.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemQuality.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "FAbilityCollection.generated.h"

class UAbilityData;

/** FAbilityInstance Per-instance owned-ability record (cluster i of the spell-instance arc — the ability twin of FSpellInstance). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FAbilityInstance
{
    GENERATED_BODY()

    /** The owned ability asset. The equip chain copies this out as a bare pointer (cluster i is inert). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Ability")
    UAbilityData *Ability = nullptr;

    /** Per-instance tier — seeded from the asset at learn time, mutated by leveling (deferred).
     *  UNREAD by combat until cluster ii threads it through the equip chain. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Ability")
    EItemTier Tier = EItemTier::F_Tier;

    /** Per-instance quality — placeholder until the weighted-roll cluster; never mutated by leveling. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Ability")
    EItemQuality Quality = EItemQuality::C_Quality;

    /** Stable per-instance identity, minted at learn time. Invalid (default) = legacy/asset-fallback. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Ability")
    FGuid InstanceID;

    FAbilityInstance() = default;

    explicit FAbilityInstance(UAbilityData *InAbility)
        : Ability(InAbility), InstanceID(FGuid::NewGuid()) {}
};

/** FAbilityCollection Manages a character's learned ability inventory (runtime state) Capacity: 50 abilities, supports learn/unlearn Abilities are filtered by weapon type when assigning to loadout NOTE: This tracks which abilities a character OWNS, not which are EQUIPPED. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FAbilityCollection
{
    GENERATED_BODY()

    /** Array of learned abilities (per-instance — wraps the asset with Tier/Quality/InstanceID). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities")
    TArray<FAbilityInstance> LearnedAbilities;

    bool CanLearn() const
    {
        return LearnedAbilities.Num() < InventoryConstants::MAX_LEARNED_ABILITIES;
    }

    int32 GetRemainingCapacity() const
    {
        return InventoryConstants::MAX_LEARNED_ABILITIES - LearnedAbilities.Num();
    }

    int32 GetCount() const
    {
        return LearnedAbilities.Num();
    }

    int32 GetMaxCapacity() const
    {
        return InventoryConstants::MAX_LEARNED_ABILITIES;
    }

    bool LearnAbility(UAbilityData* Ability);

    bool UnlearnAbility(UAbilityData* Ability)
    {
        if (!Ability)
        {
            return false;
        }
        return LearnedAbilities.RemoveAll([Ability](const FAbilityInstance &I) { return I.Ability == Ability; }) > 0;
    }

    bool HasAbility(UAbilityData* Ability) const
    {
        return Ability && LearnedAbilities.ContainsByPredicate([Ability](const FAbilityInstance &I) { return I.Ability == Ability; });
    }

    bool TryGetAbilityTier(const UAbilityData *Ability, EItemTier &OutTier) const
    {
        for (const FAbilityInstance &Instance : LearnedAbilities)
        {
            if (Instance.Ability == Ability)
            {
                OutTier = Instance.Tier;
                return true;
            }
        }
        return false;
    }

    FAbilityInstance *FindAbilityInstanceMutable(const UAbilityData *Ability)
    {
        for (FAbilityInstance &Instance : LearnedAbilities)
        {
            if (Instance.Ability == Ability)
            {
                return &Instance;
            }
        }
        return nullptr;
    }

    TArray<UAbilityData*> GetAbilitiesForWeaponType(EWeaponType WeaponType) const;

    int32 GetAbilityCountForWeaponType(EWeaponType WeaponType) const;

    void Clear()
    {
        LearnedAbilities.Empty();
    }
};
