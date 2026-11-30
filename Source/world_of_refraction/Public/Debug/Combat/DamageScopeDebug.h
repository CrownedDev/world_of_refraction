// D-166

#pragma once

#include "CoreMinimal.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Definitions/ESpellElement.h"

class AActor;
class UWorld;

namespace WoRDamageScopeDebug
{
	WORLD_OF_REFRACTION_API bool IsScopedType(ESkillEffectType Type);

	WORLD_OF_REFRACTION_API FString GetScopesString(AActor *Actor);

	// D-167
	WORLD_OF_REFRACTION_API FString GetAllDamageString(AActor *Actor, ESpellElement SampleElement = ESpellElement::Fire);

	WORLD_OF_REFRACTION_API void PrintScopes(UWorld *World);
}
