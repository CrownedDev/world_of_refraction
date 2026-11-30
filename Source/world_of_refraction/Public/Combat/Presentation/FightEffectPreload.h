
#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class UImpactVisualDefaults;
class USkillDataBase;
struct FStreamableHandle;

namespace WoRFightEffects
{
	WORLD_OF_REFRACTION_API TArray<FSoftObjectPath> GatherPaths(const TArray<USkillDataBase *> &Skills, const UImpactVisualDefaults *Defaults);

	WORLD_OF_REFRACTION_API TSharedPtr<FStreamableHandle> Preload(const TArray<FSoftObjectPath> &Paths);

	WORLD_OF_REFRACTION_API FString GetPathsString(const TArray<FSoftObjectPath> &Paths);
}
