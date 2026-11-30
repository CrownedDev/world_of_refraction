// D-165, Q-235d

#pragma once

#include "CoreMinimal.h"
#include "Conditions/WoRCondition.h"
#include "BoundQuest.generated.h"

class UHiddenQuestData;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FBoundQuest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
	TObjectPtr<UHiddenQuestData> Quest = nullptr;

	/** Met at a memory event while the item is worn (empty: being worn is enough). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
	FWoRConditionSet Conditions;
};
