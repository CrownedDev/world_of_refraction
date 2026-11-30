
#pragma once

#include "CoreMinimal.h"
#include "EInventoryChangeType.generated.h"

UENUM(BlueprintType)
enum class EInventoryChangeType : uint8
{
    /** Something was granted into the inventory (learn / add / draw-in). */
    Added,
    /** Something was consumed or removed from the inventory. */
    Removed,
    /** A crystal / evolution was socketed onto an owned weapon or ring. */
    Equipped,
    /** A bulk (re)load replaced the whole inventory (seed / pool draw). */
    Loaded
};
