// Q-369, Q-369b, D-170
// TODO: a projectile's crit with a CritImpact entry still shows the Impact entry.

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "Combat/Defense/EDefenseType.h"
#include "Skills/Definitions/ESpellElement.h"

class AActor;
class UNiagaraSystem;
class UCosmeticsData;
class UImpactVisualDefaults;
class USkillDataBase;

enum class EImpactOutcome : uint8
{
	Hit,
	Crit,
	Guard,
	PerfectGuard,
	Dodge
};

enum class EImpactVisualSource : uint8
{
	None,
	SkillEntry,
	// Q-369b
	SkillCritEntry,
	ElementDefault,
	GenericDefault,
	GuardSpark,
	DodgeWhiff,
	PerfectGuardFlash,
	ProjectileArrival
};

struct WORLD_OF_REFRACTION_API FImpactVisualChoice
{
	TSoftObjectPtr<UNiagaraSystem> VFX;
	EImpactVisualSource Source = EImpactVisualSource::None;
	float Scale = 1.0f;

	bool ShouldSpawn() const { return !VFX.IsNull(); }
};

namespace ImpactVisuals
{
	inline const FName HIT_POINT_SOCKET(TEXT("HitPoint"));

	WORLD_OF_REFRACTION_API EImpactOutcome OutcomeFor(EDefenseType DefenseType, bool bSuccess, bool bPerfect, bool bCritical);

	constexpr float FALLBACK_CRIT_SCALE = 1.5f;

	WORLD_OF_REFRACTION_API FImpactVisualChoice Choose(EImpactOutcome Outcome, const USkillDataBase *Skill, ESpellElement Element,
														const UImpactVisualDefaults *Defaults, const UCosmeticsData *DefenderCosmetics,
														bool bIsProjectileArrival);

	WORLD_OF_REFRACTION_API FVector GetSpawnLocation(const AActor *Target);

	WORLD_OF_REFRACTION_API void SpawnForImpact(AActor *Target, EImpactOutcome Outcome, const USkillDataBase *Skill, ESpellElement Element,
												bool bIsProjectileArrival);

	WORLD_OF_REFRACTION_API FString GetChoiceString(EImpactOutcome Outcome, const FImpactVisualChoice &Choice);
}
