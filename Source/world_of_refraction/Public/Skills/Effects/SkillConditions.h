// D-130, Q-337c, Q-337e

#pragma once

#include "CoreMinimal.h"
#include "Conditions/WoRConditions.h"
#include "Skills/Effects/FSkillCondition.h"
#include "Skills/Effects/SkillConditionGroup.h"

struct FSkillEffect;

enum class ESkillCheck : uint8
{
	State,
	Defense,
	ActionResult,
};

namespace SkillConditions
{
	WORLD_OF_REFRACTION_API EWoRConditionTrigger TriggerFor(ESkillTrigger Trigger);

	WORLD_OF_REFRACTION_API EWoRConditionWho WhoFor(ECondSubject Subject);

	WORLD_OF_REFRACTION_API FWoRCondition ToCondition(const FSkillCondition &Condition, ESkillCheck Check);

	WORLD_OF_REFRACTION_API bool Participates(const FSkillCondition &Condition, ESkillCheck Check, bool bHasTarget);

	WORLD_OF_REFRACTION_API TArray<FWoRConditionSet> ToSets(const TArray<FSkillCondition> &Conditions, ESkillCheck Check, bool bHasTarget);

	WORLD_OF_REFRACTION_API TArray<FSkillCondition> FromLegacy(ESkillTrigger Primary, float PrimaryThreshold, ESkillTrigger Secondary,
															   float SecondaryThreshold, bool bRequireBoth);

	WORLD_OF_REFRACTION_API TArray<EWoRConditionTrigger> GetFiring(ESkillCheck Check, const TArray<ESkillTrigger> &Fired);

	WORLD_OF_REFRACTION_API void PrepareContext(FWoRConditionContext &Context, ESkillCheck Check, const TArray<ESkillTrigger> &Fired);

	WORLD_OF_REFRACTION_API bool IsGroupMet(const TArray<FSkillCondition> &Conditions, ESkillCheck Check, const FWoRConditionContext &Context,
											bool bHasTarget);

	WORLD_OF_REFRACTION_API FString GetGroupString(const TArray<FSkillCondition> &Conditions, ESkillCheck Check, bool bHasTarget);

	WORLD_OF_REFRACTION_API FSkillConditionGroup ToAuthored(const TArray<FSkillCondition> &Conditions);

	WORLD_OF_REFRACTION_API FSkillConditionGroup GroupOf(const FSkillEffect &Effect);

	WORLD_OF_REFRACTION_API bool IsDefenseOutcome(EWoRConditionTrigger Trigger);

	WORLD_OF_REFRACTION_API bool Participates(const FWoRCondition &Condition, ESkillCheck Check, bool bHasTarget);

	WORLD_OF_REFRACTION_API TArray<FWoRConditionSet> ToSets(const FSkillConditionGroup &Group, ESkillCheck Check, bool bHasTarget);

	WORLD_OF_REFRACTION_API bool IsGroupMet(const FSkillConditionGroup &Group, ESkillCheck Check, const FWoRConditionContext &Context,
											bool bHasTarget);

	WORLD_OF_REFRACTION_API FString GetGroupString(const FSkillConditionGroup &Group, ESkillCheck Check, bool bHasTarget);

	WORLD_OF_REFRACTION_API FString GetUnmigratedEffectsString();

	// Q-337e
	WORLD_OF_REFRACTION_API FString GetConditionTreeString(const FSkillConditionGroup &Group);

	WORLD_OF_REFRACTION_API FString GetAnyOfEffectsString();

	WORLD_OF_REFRACTION_API FString GetConditionTreesString();
}
