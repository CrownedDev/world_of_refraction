// Q-188

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class AActor;

namespace TrialLoot
{
	const FGameplayTagContainer *GetSourceTags(const UObject *Item);

	FText GetItemName(const UObject *Item);

	// TODO: this loads every equipment and skill asset to read its tags; filter on searchable asset-registry tags (or cache per pool) once the item count grows.
	TArray<UObject *> GatherPool(const FGameplayTag &Pool);

	FString GetPoolString(const FGameplayTag &Pool);

	bool CanGrant(const UObject *Item);

	// TODO: weight the roll (drop chance, Luck) like the enemy-kit draw (§7.9).
	UObject *PickFromPool(const TArray<UObject *> &Candidates, const FGameplayTag &Pool, int32 Seed);

	bool GrantTo(AActor *Owner, UObject *Item);
}
