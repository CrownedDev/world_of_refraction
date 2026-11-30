// Q-337d, D-130, Q-337e

#pragma once

#include "CoreMinimal.h"
#include "Conditions/WoRCondition.h"
#include "SkillConditionGroup.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSkillConditionGroup
{
	GENERATED_BODY()

	/** The checks under the trigger: every one of these must hold (the default authoring, Q-337e). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	FWoRConditionSet AllOf;

	/** Kept only for migrated old OR rows (Q-337e): when not empty, at least one of these must hold too. New skills
	 *  leave it empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "Condition")
	FWoRConditionSet AnyOf;

	bool IsEmpty() const { return AllOf.Conditions.IsEmpty() && AnyOf.Conditions.IsEmpty(); }

	template <typename PredicateType>
	bool ContainsByPredicate(PredicateType Predicate) const
	{
		return AllOf.Conditions.ContainsByPredicate(Predicate) || AnyOf.Conditions.ContainsByPredicate(Predicate);
	}
};
