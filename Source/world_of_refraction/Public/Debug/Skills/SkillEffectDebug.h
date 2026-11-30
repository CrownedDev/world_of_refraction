
#pragma once

#include "CoreMinimal.h"

struct FSkillEffect;

namespace SkillEffectDebug
{
    WORLD_OF_REFRACTION_API FString DescribeEffect(const FSkillEffect &Effect);

    WORLD_OF_REFRACTION_API void LogEffect(const FSkillEffect &Effect);
}
