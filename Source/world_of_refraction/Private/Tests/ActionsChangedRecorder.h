
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ActionsChangedRecorder.generated.h"

UCLASS(Transient)
class UActionsChangedRecorder : public UObject
{
	GENERATED_BODY()

public:
	TArray<TPair<int32, int32>> Broadcasts;

	UFUNCTION()
	void Record(int32 NewCurrent, int32 NewMax)
	{
		Broadcasts.Add(TPair<int32, int32>(NewCurrent, NewMax));
	}
};
