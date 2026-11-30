// FightEffectPreload.h
// B-663: the fight's effects load at fight setup, not on their first cast. ACombatOrchestrator::StartCombat gathers
// every Niagara system the fight may play (each combatant's loadout skills and the shared impact / cast / trail /
// infusion defaults), loads them async and warms them one per frame (B-663b: in the editor a deferred compile is started,
// never waited for, and the engine's per-frame poll finishes it; the PSO precache that loading launches is asked again,
// a no-op once done). One log line gives the count, the time and what is still compiling. The orchestrator
// keeps the handle for the fight and releases it at the end.
// Debug: GetPathsString; the "[FightEffects]" log line.

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class UImpactVisualDefaults;
class USkillDataBase;
struct FStreamableHandle;

namespace WoRFightEffects
{
	/** Every Niagara system Skills and Defaults name: each skill's VFX entries and cast trails, the element and generic
	 *  hits, the adapter cast flashes, the weapon trail, the infusion glows and the default infusion looks (a
	 *  character's own picked look is not included). Unique, no empty paths; null skills and defaults skipped. */
	WORLD_OF_REFRACTION_API TArray<FSoftObjectPath> GatherPaths(const TArray<USkillDataBase *> &Skills, const UImpactVisualDefaults *Defaults);

	/** Loads Paths async and warms each system once in, one per frame. Keep the handle for the fight; null with nothing to load. */
	WORLD_OF_REFRACTION_API TSharedPtr<FStreamableHandle> Preload(const TArray<FSoftObjectPath> &Paths);

	/** Debug: the count, then one path per line. */
	WORLD_OF_REFRACTION_API FString GetPathsString(const TArray<FSoftObjectPath> &Paths);
}
