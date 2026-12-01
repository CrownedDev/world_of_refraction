
#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"

class UImpactVisualDefaults;
class USkillDataBase;
class UWorld;
struct FStreamableHandle;

namespace WoRFightEffects
{
	WORLD_OF_REFRACTION_API TArray<FSoftObjectPath> GatherPaths(const TArray<USkillDataBase *> &Skills, const UImpactVisualDefaults *Defaults);

	WORLD_OF_REFRACTION_API TSharedPtr<FStreamableHandle> Preload(const TArray<FSoftObjectPath> &Paths);

	/** S-7b: every asset a battle map hard-references, not the map itself (a held world would outlive its map). */
	WORLD_OF_REFRACTION_API TArray<FSoftObjectPath> GatherLevelAssets(const TSoftObjectPtr<UWorld> &Level);

	/** S-7b: Preload for the trial map: loads in the background, warms one Niagara system a frame and logs any frame over
	 *  50 ms while it runs. The assets stay loaded while the handle is held. OnDone runs once when the warm-up stops
	 *  (S-7c: the loading screen's hold); never with nothing to load (no handle). */
	WORLD_OF_REFRACTION_API TSharedPtr<FStreamableHandle> PreloadBattle(const TArray<FSoftObjectPath> &Paths, TFunction<void()> OnDone = nullptr);

	WORLD_OF_REFRACTION_API FString GetPathsString(const TArray<FSoftObjectPath> &Paths);
}
