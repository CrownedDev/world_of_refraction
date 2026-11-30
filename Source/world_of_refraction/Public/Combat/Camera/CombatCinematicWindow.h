// D-162, Q-370

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "CombatCinematicWindow.generated.h"

UCLASS(meta = (DisplayName = "Cinematic Window"))
class WORLD_OF_REFRACTION_API UCombatCinematicWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;
};
