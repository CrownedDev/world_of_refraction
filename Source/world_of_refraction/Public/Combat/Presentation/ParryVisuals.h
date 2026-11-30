// D-170, Q-393, D-218, Q-503s
// Never picked (an AI seat): the settings, as above.

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "Combat/Defense/EGuardStyle.h"
#include "Combat/Defense/EParryElementPriority.h"
#include "Skills/Definitions/ESpellElement.h"

class AActor;
class UNiagaraSystem;
struct FFieldAttackEntry;

enum class EParryElementSource : uint8
{
	None,
	Weapon,
	Magic
};

struct WORLD_OF_REFRACTION_API FParryVisualInputs
{
	EGuardStyle Guard = EGuardStyle::Unarmed;
	bool bPerfect = false;
	ESpellElement WeaponElement = ESpellElement::None;
	ESpellElement MagicElement = ESpellElement::None;
	EParryElementPriority Priority = EParryElementPriority::Weapon;
	bool bIce = false;
	TSoftObjectPtr<UNiagaraSystem> Spark;
	TSoftObjectPtr<UNiagaraSystem> WeaponGuardEffect;
	TSoftObjectPtr<UNiagaraSystem> UnarmedGuardEffect;
};

struct WORLD_OF_REFRACTION_API FParryVisualChoice
{
	TSoftObjectPtr<UNiagaraSystem> Spark;
	TSoftObjectPtr<UNiagaraSystem> Effect;
	EParryElementSource ElementSource = EParryElementSource::None;
	ESpellElement Element = ESpellElement::None;
	FLinearColor Tint = FLinearColor::White;

	bool ShouldSpawnSpark() const { return !Spark.IsNull(); }
	bool ShouldSpawnEffect() const { return !Effect.IsNull(); }
};

namespace ParryVisuals
{
	inline const FName TINT_CORE_PARAM(TEXT("CoreColor"));
	inline const FName TINT_EDGE_PARAM(TEXT("EdgeColor"));

	WORLD_OF_REFRACTION_API bool IsColouringElement(ESpellElement Element);

	// D-170
	WORLD_OF_REFRACTION_API EParryElementSource PickElementSource(const FParryVisualInputs &Inputs);

	// D-218
	WORLD_OF_REFRACTION_API void ApplyFieldPick(FParryVisualInputs &Inputs, const FFieldAttackEntry &Pick, bool bWeaponInHand);

	WORLD_OF_REFRACTION_API FParryVisualChoice Resolve(const FParryVisualInputs &Inputs);

	WORLD_OF_REFRACTION_API FParryVisualInputs GatherInputs(const AActor *Defender, bool bPerfect);

	WORLD_OF_REFRACTION_API FParryVisualChoice ResolveForDefender(const AActor *Defender, bool bPerfect);

	WORLD_OF_REFRACTION_API FParryVisualChoice SpawnForLandedParry(AActor *Defender, bool bPerfect);

	WORLD_OF_REFRACTION_API FString GetInputsString(const FParryVisualInputs &Inputs);

	WORLD_OF_REFRACTION_API FString GetChoiceString(const FParryVisualChoice &Choice);
}
