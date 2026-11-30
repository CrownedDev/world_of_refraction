// Q-190

#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialMapFeature.h"
#include "MemoryFragment.generated.h"

class UMemoryData;

UCLASS()
class WORLD_OF_REFRACTION_API AMemoryFragment : public ATrialMapFeature
{
	GENERATED_BODY()

public:
	AMemoryFragment();

	virtual void Interact(APawn *Pawn) override;
	virtual FInteractPrompt GetPrompt() const override;

	UMemoryData *GetMemory() const { return Memory; }

	bool IsTaken() const;

public:
	virtual void RefreshFromRun() override;

protected:
	virtual void BeginPlay() override;
	virtual FString GetHintText() const override;

	UPROPERTY(EditInstanceOnly, Category = "Memory")
	TObjectPtr<UMemoryData> Memory;

private:
	void RemoveFromMap();
};
