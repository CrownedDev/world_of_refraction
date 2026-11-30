
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Combat/Camera/CombatCameraDirector.h"
#include "BossCinematicRecorder.generated.h"

UCLASS(Transient)
class UBossCinematicRecorder : public UObject
{
	GENERATED_BODY()

public:
	TArray<bool> HudHidden;

	TArray<EBossCinematicKind> Finished;

	void Listen(UCombatCameraDirector *Director)
	{
		if (Director)
		{
			Director->OnCinematicHudHidden.AddDynamic(this, &UBossCinematicRecorder::HandleHudHidden);
			Director->OnBossCinematicFinished.AddDynamic(this, &UBossCinematicRecorder::HandleFinished);
		}
	}

	UFUNCTION()
	void HandleHudHidden(bool bHidden) { HudHidden.Add(bHidden); }

	UFUNCTION()
	void HandleFinished(EBossCinematicKind Kind) { Finished.Add(Kind); }
};
