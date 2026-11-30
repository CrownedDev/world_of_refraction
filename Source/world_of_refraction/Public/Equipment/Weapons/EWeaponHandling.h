// D-209

#pragma once

#include "CoreMinimal.h"
#include "EWeaponHandling.generated.h"

/** How a weapon can be held (D-209). */
UENUM(BlueprintType)
enum class EWeaponHandling : uint8
{
    SingleOnly   UMETA(DisplayName = "Single only"),
    DualOnly     UMETA(DisplayName = "Dual only"),
    SingleOrDual UMETA(DisplayName = "Single or dual")
};
