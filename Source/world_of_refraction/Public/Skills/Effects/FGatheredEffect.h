
#pragma once

#include "CoreMinimal.h"
#include "Skills/Effects/FSkillEffect.h"
#include "FGatheredEffect.generated.h"

USTRUCT(BlueprintType)
struct FGatheredEffect
{
    GENERATED_BODY()

    /** The owning UEffectDefinition's GetUniqueID() — the *100 ID window (used at R2). */
    UPROPERTY()
    int32 DefID = 0;

    /** Position of Effect within that def's Effects[] (0-based; the TRUE bundle index,
     *  stable regardless of any starting/conditional partition the gatherer applies). */
    UPROPERTY()
    int32 BundleIndex = 0;

    /** The gathered effect, by value. */
    UPROPERTY()
    FSkillEffect Effect;

    /** The item it came from, as an effect source (EffectIdentity::MakeSourceKey, D-053):
     *  the same item again refreshes, another item adds its own. 0 = unstamped. */
    UPROPERTY()
    int32 SourceKey = 0;

    FGatheredEffect() = default;
    FGatheredEffect(int32 InDefID, int32 InBundleIndex, const FSkillEffect &InEffect, int32 InSourceKey = 0)
        : DefID(InDefID), BundleIndex(InBundleIndex), Effect(InEffect), SourceKey(InSourceKey)
    {
    }
};
