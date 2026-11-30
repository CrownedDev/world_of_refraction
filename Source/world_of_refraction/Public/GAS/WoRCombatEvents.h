// Q-044j
// TODO: B-043 - an attacker-side event (lifesteal, on-crit triggers) and the crit flag; a guard against a listener that deals damage re-entering OnDamageDealt (Hit and DefenseResolved are sent before the handler's own trigger work); skip dead actors if a passive must not fire on them.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class AActor;
struct FGameplayEventData;

namespace WoRCombatEvents
{
	WORLD_OF_REFRACTION_API bool Send(AActor *Target, const FGameplayTag &Event, AActor *Instigator = nullptr,
									  float Magnitude = 0.0f);

	WORLD_OF_REFRACTION_API FString GetEventDebugString(const FGameplayEventData &Payload);
}
