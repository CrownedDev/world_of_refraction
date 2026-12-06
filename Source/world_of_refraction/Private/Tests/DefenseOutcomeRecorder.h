
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Combat/Defense/DefenseSystem.h"
#include "DefenseOutcomeRecorder.generated.h"

UCLASS(Transient)
class UDefenseOutcomeRecorder : public UObject
{
	GENERATED_BODY()

public:
	TArray<int32> ImpactIndices;
	TArray<EDefenseType> DefenseTypes;
	int32 WindowsOpened = 0;  // S-80

	void Listen(UDefenseSystem *Defense, AActor *Defender)
	{
		Watched = Defender;
		if (Defense)
		{
			Defense->OnDefenseResolved.AddDynamic(this, &UDefenseOutcomeRecorder::RecordResolved);
			Defense->OnDefenseWindowOpened.AddDynamic(this, &UDefenseOutcomeRecorder::RecordOpened);
		}
	}

	UFUNCTION()
	void RecordOpened(AActor *Defender, float AttackSize, float WindowDuration)
	{
		if (Defender && Defender == Watched.Get())
		{
			++WindowsOpened;
		}
	}

	UFUNCTION()
	void RecordResolved(AActor *Defender, AActor *Attacker, EDefenseType DefenseType, bool bPerfect, int32 ImpactIndex, float AttackEnergyCost)
	{
		if (Defender && Defender == Watched.Get())
		{
			ImpactIndices.Add(ImpactIndex);
			DefenseTypes.Add(DefenseType);
		}
	}

private:
	TWeakObjectPtr<AActor> Watched;
};
