// WoRActionCosts.h
// B-043a (StatMathsRedesign.md §2.6, Q-043a): a skill's EP cost and its infusion HP backlash paid as
// Instant GameplayEffects (UWoRGE_EnergyCost, UWoRGE_HPBacklash). Behind `wor.Costs.UseGAS`
// (default 0). It takes effect only while `wor.Effects.UseGAS` is also 1, because only then does
// the Vitals set hand a GAS change to the game's EP / HP path, and only for a payer whose ASC has
// the Vitals set. Otherwise the callers pay the old way. Either way the amount is the one cost
// formula's (UActionExecutor::CalculateActionEnergyCost, the backlash stored at commit).
// Debug: Debug/GAS/WoRCostDebug.h (wor.Costs.Print).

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
