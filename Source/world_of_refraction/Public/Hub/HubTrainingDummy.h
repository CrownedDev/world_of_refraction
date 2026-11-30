
#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialMapFeature.h"
#include "HubTrainingDummy.generated.h"

namespace WoRPractice
{
WORLD_OF_REFRACTION_API void MarkFighter(AActor *Fighter, bool bDummy);

WORLD_OF_REFRACTION_API FString GetPracticeFightString(const UObject *WorldContext);
}

UCLASS()
class WORLD_OF_REFRACTION_API AHubTrainingDummy : public ATrialMapFeature
{
	GENERATED_BODY()

public:
	virtual void Interact(APawn *Pawn) override;
	virtual FInteractPrompt GetPrompt() const override;

protected:
	virtual FString GetHintText() const override;
};
