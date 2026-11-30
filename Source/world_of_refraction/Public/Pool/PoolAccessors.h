
#pragma once

#include "CoreMinimal.h"
#include "Pool/PoolQueryTypes.h"

namespace PoolAccessors
{
    ESpellElement GetElement(const FWeaponInventoryEntry &Entry);
    ESpellElement GetElement(const FRingInventoryEntry &Entry);
    ESpellElement GetElement(const FEvolutionInventoryEntry &Entry);
    ESpellElement GetElement(const FSpellInstance &Instance);
    ESpellElement GetElement(const FCrystalId &Id);

    EItemTier GetTier(const FWeaponInventoryEntry &Entry);
    EItemTier GetTier(const FRingInventoryEntry &Entry);
    EItemTier GetTier(const FEvolutionInventoryEntry &Entry);
    EItemTier GetTier(const FSpellInstance &Instance);
    EItemTier GetTier(const FAbilityInstance &Instance);
    EItemTier GetTier(const FCrystalId &Id);

    EItemQuality GetQuality(const FWeaponInventoryEntry &Entry);
    EItemQuality GetQuality(const FRingInventoryEntry &Entry);
    EItemQuality GetQuality(const FEvolutionInventoryEntry &Entry);
    EItemQuality GetQuality(const FSpellInstance &Instance);
    EItemQuality GetQuality(const FAbilityInstance &Instance);

    EWeaponType GetWeaponType(const FWeaponInventoryEntry &Entry);
    EWeaponType GetWeaponType(const FAbilityInstance &Instance);

    ESpellSchool GetSchool(const FSpellInstance &Instance);

    EItemBucket GetBucket(const FCrystalId &Id);

    bool MatchesFilter(const FPoolFilter &F, const FWeaponInventoryEntry &Entry);
    bool MatchesFilter(const FPoolFilter &F, const FRingInventoryEntry &Entry);
    bool MatchesFilter(const FPoolFilter &F, const FEvolutionInventoryEntry &Entry);
    bool MatchesFilter(const FPoolFilter &F, const FSpellInstance &Instance);
    bool MatchesFilter(const FPoolFilter &F, const FAbilityInstance &Instance);
    bool MatchesFilter(const FPoolFilter &F, const FCrystalId &Id);
}
