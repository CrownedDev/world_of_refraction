// D-170, Q-394

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "Character/ECharacterClass.h"
#include "Equipment/Rings/EAdapterForm.h"
#include "Skills/Definitions/ESpellSource.h"
#include "CastVisuals.generated.h"

class AActor;
class UImpactVisualDefaults;
class UNiagaraSystem;
class URingData;
class UWeaponData;
struct FAction;

/** Which VFX a Generic wearing both a weapon and an adapter shows for its spells (class data, Q-394). (D-170) */
UENUM(BlueprintType)
enum class ECastVFXPreference : uint8
{
	Adapter UMETA(DisplayName = "Adapter"),
	Weapon UMETA(DisplayName = "Weapon")
};

enum class ECastVFXSource : uint8
{
	Weapon,
	AdapterDefault,
	Skill
};

struct WORLD_OF_REFRACTION_API FCastVisualInputs
{
	bool bHasAction = true;
	ECharacterClass CharacterClass = ECharacterClass::Generic;
	bool bIsSpell = false;
	ESpellSource SpellSource = ESpellSource::Innate;
	// CL-17
	const UWeaponData *Weapon = nullptr;
	const URingData *Adapter = nullptr;
	TSoftObjectPtr<UNiagaraSystem> SkillVFX;
};

struct WORLD_OF_REFRACTION_API FCastVisualChoice
{
	// D-170
	ECastVFXSource Source = ECastVFXSource::Skill;
	bool bFellBackToSkill = false;
	EAdapterForm AdapterForm = EAdapterForm::Ring;
	TSoftObjectPtr<UNiagaraSystem> VFX;
};

namespace CastVisuals
{
	// D-170
	constexpr EAdapterForm DEFAULT_ADAPTER_FORM = EAdapterForm::Ring;

	// Q-394
	constexpr ECastVFXPreference FALLBACK_GENERIC_PREFERENCE = ECastVFXPreference::Adapter;

	// D-170
	WORLD_OF_REFRACTION_API ECastVFXSource PickSource(const FCastVisualInputs &Inputs, ECastVFXPreference GenericPreference);

	WORLD_OF_REFRACTION_API FCastVisualChoice Resolve(const FCastVisualInputs &Inputs, const UImpactVisualDefaults *Defaults);

	WORLD_OF_REFRACTION_API FCastVisualInputs GatherInputs(const AActor *Caster, const FAction *Action, bool bIsSpell,
															 const TSoftObjectPtr<UNiagaraSystem> &SkillVFX);

	WORLD_OF_REFRACTION_API FCastVisualChoice ResolveForCaster(const AActor *Caster, const FAction *Action, bool bIsSpell,
															   const TSoftObjectPtr<UNiagaraSystem> &SkillVFX);

	WORLD_OF_REFRACTION_API FString GetChoiceString(const FCastVisualChoice &Choice);
}
