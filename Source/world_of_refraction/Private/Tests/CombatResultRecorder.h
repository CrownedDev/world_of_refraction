
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Combat/CombatOrchestrator.h"
#include "CombatResultRecorder.generated.h"

UCLASS(Transient)
class UCombatResultRecorder : public UObject
{
	GENERATED_BODY()

public:
	TArray<ECombatState> EndStates;

	void Listen(ACombatOrchestrator *Orchestrator)
	{
		Orchestrator->OnCombatResultReady.AddDynamic(this, &UCombatResultRecorder::Record);
	}

	UFUNCTION()
	void Record(const FCombatResult &Result) { EndStates.Add(Result.FinalState); }
};
