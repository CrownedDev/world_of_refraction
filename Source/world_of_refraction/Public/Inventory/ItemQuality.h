
#pragma once

#include "CoreMinimal.h"
#include "ItemQuality.generated.h"

/** Universal per-instance drop-quality grade, weakest (F) to strongest (S). */
UENUM(BlueprintType)
enum class EItemQuality : uint8
{
	F_Quality UMETA(DisplayName = "F-Quality (Weakest)"),
	E_Quality UMETA(DisplayName = "E-Quality"),
	D_Quality UMETA(DisplayName = "D-Quality"),
	C_Quality UMETA(DisplayName = "C-Quality"),
	B_Quality UMETA(DisplayName = "B-Quality"),
	A_Quality UMETA(DisplayName = "A-Quality"),
	S_Quality UMETA(DisplayName = "S-Quality (Strongest)")
};
