// Q-043a

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"

class AActor;
class UAbilitySystemComponent;

namespace WoRCosts
{
	WORLD_OF_REFRACTION_API bool PaysThroughGASEnabled();
	WORLD_OF_REFRACTION_API void SetPaysThroughGAS(bool bEnabled);

	WORLD_OF_REFRACTION_API bool PaysThroughGAS(const AActor *Payer);

	WORLD_OF_REFRACTION_API FGameplayEffectSpecHandle MakeEnergyCostSpec(UAbilitySystemComponent *ASC, int32 Amount);

	WORLD_OF_REFRACTION_API FGameplayEffectSpecHandle MakeBacklashSpec(UAbilitySystemComponent *ASC, int32 Amount);

	WORLD_OF_REFRACTION_API bool TryPayEnergy(AActor *Payer, int32 Amount);

	WORLD_OF_REFRACTION_API bool TryPayBacklash(AActor *Payer, int32 Amount);
}
