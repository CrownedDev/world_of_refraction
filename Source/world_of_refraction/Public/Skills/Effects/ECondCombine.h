
#pragma once

#include "CoreMinimal.h"
#include "ECondCombine.generated.h"

UENUM(BlueprintType)
enum class ECondCombine : uint8
{
    And UMETA(DisplayName = "And"),
    Or UMETA(DisplayName = "Or")
};
