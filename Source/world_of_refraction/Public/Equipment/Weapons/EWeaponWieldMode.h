
#pragma once

#include "CoreMinimal.h"
#include "EWeaponWieldMode.generated.h"

/** How a weapon is wielded. */
UENUM(BlueprintType)
enum class EWeaponWieldMode : uint8
{
    Single        UMETA(DisplayName = "Single"),
    Dual          UMETA(DisplayName = "Dual"),
    OffHandShield UMETA(DisplayName = "Off-Hand Shield")
};
