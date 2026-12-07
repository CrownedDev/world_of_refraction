
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Combat/Camera/CombatCameraDirector.h"
#include "Combat/CombatOrchestrator.h"
#include "BossCinematicRecorder.generated.h"

UCLASS(Transient)
class UBossCinematicRecorder : public UObject
{
	GENERATED_BODY()

public:
	TArray<bool> HudHidden;

	TArray<EBossCinematicKind> Finished;

	TArray<AActor *> Requested;  // S-107b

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

	void ListenRequests(ACombatOrchestrator *Orchestrator)
	{
		if (Orchestrator)
		{
			Orchestrator->OnActionRequested.AddDynamic(this, &UBossCinematicRecorder::HandleRequested);
		}
	}

	UFUNCTION()
	void HandleRequested(AActor *Actor) { Requested.Add(Actor); }
};
