// Q-043b, Q-043g, Q-043c, Q-043d, Q-043e, Q-043f

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpec.h"
#include "GameplayTagContainer.h"
#include "Combat/Actions/ActionExecutor.h"

class AActor;
class UAbilitySystemComponent;
class USkillDataBase;
class UWoRGameplayAbility;
struct FGameplayAbilitySpec;

namespace WoRSkillAbilities
{
	WORLD_OF_REFRACTION_API bool UsesAbilities();
	WORLD_OF_REFRACTION_API void SetUsesAbilities(bool bEnabled);

	WORLD_OF_REFRACTION_API FGameplayTagContainer GetShapeTags(const USkillDataBase &Skill);

	WORLD_OF_REFRACTION_API USkillDataBase *GetActionSkill(const FAction &Action);

	WORLD_OF_REFRACTION_API FAction MakePlainAction(USkillDataBase *Skill);

	WORLD_OF_REFRACTION_API UAbilitySystemComponent *GetGrantingASC(AActor *Actor);

	WORLD_OF_REFRACTION_API FGameplayAbilitySpec *FindSkillSpec(AActor *Actor, const USkillDataBase *Skill);

	WORLD_OF_REFRACTION_API FGameplayAbilitySpecHandle GrantSkill(AActor *Actor, USkillDataBase *Skill);

	WORLD_OF_REFRACTION_API int32 GrantSkills(AActor *Actor, const TArray<USkillDataBase *> &Skills);

	WORLD_OF_REFRACTION_API TArray<USkillDataBase *> GetLoadoutSkills(const AActor *Actor);

	WORLD_OF_REFRACTION_API int32 GrantLoadoutSkills(AActor *Actor);

	WORLD_OF_REFRACTION_API int32 ClearSkills(AActor *Actor);

	WORLD_OF_REFRACTION_API TArray<FGameplayAbilitySpec> GetSkillSpecs(AActor *Actor);

	WORLD_OF_REFRACTION_API bool TryExecuteThroughAbility(AActor *Actor, const FAction &Action, const FOnActionComplete &OnComplete);

	WORLD_OF_REFRACTION_API UWoRGameplayAbility *FindImpactListener(AActor *Actor);

	WORLD_OF_REFRACTION_API bool SendImpactEvent(AActor *Actor, int32 Index);

	WORLD_OF_REFRACTION_API UWoRGameplayAbility *FindProjectileListener(AActor *Actor);

	WORLD_OF_REFRACTION_API bool SendProjectileEvent(AActor *Actor, const FGameplayTag &Event, AActor *Target, int32 CastEntryIndex);

	WORLD_OF_REFRACTION_API bool StartBurstThroughAbility(AActor *Actor, float Interval);

	WORLD_OF_REFRACTION_API FGameplayTag GetSpellResolveEventTag(EWoRSpellResolveKind Kind);

	WORLD_OF_REFRACTION_API bool GetSpellResolveKind(const FGameplayTag &EventTag, EWoRSpellResolveKind &OutKind);

	WORLD_OF_REFRACTION_API UWoRGameplayAbility *FindSpellResolveListener(AActor *Actor);

	WORLD_OF_REFRACTION_API bool SendSpellResolveEvent(AActor *Actor, const FWoRSpellResolve &Resolve);

	WORLD_OF_REFRACTION_API UWoRGameplayAbility *FindActionRunner(AActor *Actor, const FAction &Action);

	// Q-043f
	WORLD_OF_REFRACTION_API bool CommitCostThroughAbility(AActor *Actor, const FAction &Action, int32 Cost);
}
