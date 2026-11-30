// D-225, ER-38, D-231
// TODO): apparel isn't given yet (TrialLoot::CanGrant); a boss's first-defeat extra drop from its always-has list isn't built; a duplicate takes today's path until stage 6.

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Trial/TrialPool.h"

class AActor;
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
	WORLD_OF_REFRACTION_API FTrialDropView MakeView(const FTrialDrop &Drop);
	WORLD_OF_REFRACTION_API FString GetDropString(const FTrialDrop &Drop);
}
