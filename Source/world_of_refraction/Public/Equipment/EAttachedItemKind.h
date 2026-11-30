
#pragma once

#include "CoreMinimal.h"
#include "EAttachedItemKind.generated.h"

UENUM(BlueprintType)
enum class EAttachedItemKind : uint8
{
    None      UMETA(DisplayName = "None"),
    Crystal   UMETA(DisplayName = "Crystal"),
    Evolution UMETA(DisplayName = "Evolution"),
    // Appended after Evolution (=3); position is the serialized value, so do not
    // reorder/insert above — SaveGame Kind on disk must stay stable.
    AugmentStone UMETA(DisplayName = "Augment Stone"),
    // Appended after AugmentStone (=4); same serialized-position rule. (D-141)
    Fusion UMETA(DisplayName = "Fusion (retired)", Hidden)
};
