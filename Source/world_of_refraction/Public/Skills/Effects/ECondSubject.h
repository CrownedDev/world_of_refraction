
#pragma once

#include "CoreMinimal.h"
#include "ECondSubject.generated.h"

UENUM(BlueprintType)
enum class ECondSubject : uint8
{
    Self UMETA(DisplayName = "Self"),
    SelfTeam UMETA(DisplayName = "Self Team (any ally)"),
    Target UMETA(DisplayName = "Target"),
    TargetTeam UMETA(DisplayName = "Target Team (any enemy)")
};
