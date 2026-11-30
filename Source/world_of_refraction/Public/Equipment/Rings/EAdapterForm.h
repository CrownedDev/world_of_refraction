// D-107

#pragma once

#include "CoreMinimal.h"
#include "EAdapterForm.generated.h"

UENUM(BlueprintType)
enum class EAdapterForm : uint8
{
	Ring UMETA(DisplayName = "Ring"),
	Pistol UMETA(DisplayName = "Pistol"),
	Trainer UMETA(DisplayName = "Trainer")
};
