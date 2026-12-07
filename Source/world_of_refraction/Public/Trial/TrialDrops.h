// D-225, ER-38, D-231
// Apparel drops too (TrialLoot::CanGrant, S-78; cooked by its AlwaysCook rule, S-98). TODO: a duplicate takes today's path until stage 6.
// A boss's first-defeat preset: PickPreset (S-88, ER-39b).

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Trial/TrialPool.h"

class AActor;
struct FEnemyKit;
struct FRolledEnemyKit;
struct FTrialDropView;
enum class ESpellElement : uint8;

struct FTrialDropUse
{
	const UObject *Item = nullptr;
	EItemTier Tier = EItemTier::F_Tier;
};

struct FTrialDrop
{
	UObject *Item = nullptr;
	FCrystalId Crystal;
	EItemTier Tier = EItemTier::F_Tier;
	bool bUsed = false;

	bool IsSet() const { return Item != nullptr || Crystal.Type != ECrystalType::None; }
};

namespace TrialDrops
{
	// TODO: tunables (TrialPoolDesign §6: "3 times likelier, a named number").
	inline constexpr float USED_WEIGHT = 3.0f;
	inline constexpr float UNUSED_WEIGHT = 1.0f;

	WORLD_OF_REFRACTION_API TArray<FTrialDropUse> GatherUsed(TConstArrayView<FRolledEnemyKit> Kits);
	WORLD_OF_REFRACTION_API float GetWeight(const UObject *Item, TConstArrayView<FTrialDropUse> Used);
	WORLD_OF_REFRACTION_API FTrialDrop Pick(TConstArrayView<UObject *> Pool, TConstArrayView<FTrialDropUse> Used, ESpellElement TrialElement,
											const FTrialTierRange &Range, FRandomStream &Roll);
	WORLD_OF_REFRACTION_API bool Grant(AActor *Owner, const FTrialDrop &Drop);

	/** S-88 (TrialPoolDesign §6): a boss's first defeat gives one of its always-has pieces or skills (at the piece's
	 *  tier, a skill at its own), on top of the normal drop. Empty kit: nothing. */
	WORLD_OF_REFRACTION_API FTrialDrop PickPreset(const FEnemyKit &Kit, FRandomStream &Roll);

	/** S-88: the hidden counter (whole player, across runs) of this boss's defeats; 0 before the first. */
	WORLD_OF_REFRACTION_API FName GetBossDefeatCounter(const UObject *Boss);
	WORLD_OF_REFRACTION_API FTrialDropView MakeView(const FTrialDrop &Drop);
	WORLD_OF_REFRACTION_API FString GetDropString(const FTrialDrop &Drop);
}
