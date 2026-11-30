// WoRSkillAbilities.h
// B-043b (GAS stage 4 part 2, Q-043b): a combatant's skills as granted UWoRGameplayAbility specs, and the
// orchestrator's hand-off that starts an action through its skill's ability.
// - Granting: the orchestrator grants each combatant's loadout skills at fight start (GrantLoadoutSkills:
//   weapon attacks, abilities, spells) and clears them at fight end (ClearSkills, which cancels a running
//   one). A skill the loadout gains mid-fight (weapon switch, a Broken Darkness pool) is granted when first
//   used. Granting changes nothing in play.
// - `wor.Abilities.UseGAS` (default 0): at 1, TryExecuteThroughAbility starts a spell or ability action through
//   TryActivateAbility on its skill's spec; the ability runs the same UActionExecutor::ExecuteActionAsync.
//   At 0, or for an action with no skill (Defend, Item, Flee, Switch Weapon), an actor with no ASC, or an
//   activation GAS refuses, the caller runs the old call. B-043g (Q-043g): a ritual's fire (bIsDeferredFire, from
//   FireScheduledExecution) runs through its ability too, as a second activation that commits nothing (paid at arm).
// - Impacts (B-043c, Q-043c): while an ability runs a non-spell action, the executor hands each impact to
//   SendImpactEvent, which sends it to the ability's WaitGameplayEvent(Event.Combat.Impact) task; with no such
//   ability the executor resolves the impact itself, as before.
// - Projectiles (B-043d, Q-043d): while an ability runs a projectile action, the executor sends each arrival and
//   dodge to it (SendProjectileEvent) and hands it the burst stagger (StartBurstThroughAbility); with no such
//   ability the executor resolves them and runs its own timer, as before.
// - Flightless spell resolutions (B-043e, Q-043e): while an ability runs an action whose skill resolves an AOE or
//   Instant cast entry, or a support (self / ally) cast, the executor hands each resolution (one per AOE / Instant
//   defender, one per support cast) to SendSpellResolveEvent, which sends Event.Combat.SpellResolve.AOE / .Instant /
//   .Support to the ability's WaitGameplayEvent task; the task takes it from the executor and resolves it. With no
//   such ability the executor resolves it itself, as before. Effects stay spawned in the executor.
// - Costs (B-043f, Q-043f): at the executor's pay point (after its gates) the ability running the action commits
//   and pays the EP (CommitCostThroughAbility); with no such ability the executor pays it, as before.
// Debug: Debug/GAS/WoRAbilityDebug.h (wor.Abilities.Print). Spec: WoR.GAS.Abilities.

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
