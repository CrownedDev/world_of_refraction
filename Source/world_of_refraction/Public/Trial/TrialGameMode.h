
#pragma once

#include "CoreMinimal.h"
#include "Player/WoRGameModeBase.h"
#include "TrialGameMode.generated.h"

namespace TrialReturn
{
	constexpr float RETURN_SPACING_CM = 150.f;

	WORLD_OF_REFRACTION_API FTransform GetReturnStand(const FTransform &Stand, int32 Index);
}

UCLASS()
class WORLD_OF_REFRACTION_API ATrialGameMode : public AWoRGameModeBase
{
    GENERATED_BODY()

};
