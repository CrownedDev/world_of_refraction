#pragma once
#include "CoreMinimal.h"
#include "EInfusionMode.generated.h"

/** How an infusion splits its charge bonus between damage and status. */
UENUM(BlueprintType)
enum class EInfusionMode : uint8
{
    Physical = 0  UMETA(DisplayName = "Physical"),   // damage gets the bigger bonus
    Status   = 1  UMETA(DisplayName = "Status"),     // status gets the bigger bonus
    Balanced = 2  UMETA(DisplayName = "Balanced")    // the middle to both (default)
};

inline FString GetInfusionModeString(EInfusionMode Mode)
{
    switch (Mode)
    {
    case EInfusionMode::Physical: return TEXT("Physical");
    case EInfusionMode::Status:   return TEXT("Status");
    case EInfusionMode::Balanced: return TEXT("Balanced");
    default:                      return TEXT("Unknown");
    }
}
