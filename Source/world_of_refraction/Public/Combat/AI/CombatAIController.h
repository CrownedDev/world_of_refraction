
#pragma once

#include "AIController.h"
#include "CoreMinimal.h"
#include "CombatAIController.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API ACombatAIController : public AAIController
{
	GENERATED_BODY()

public:
	ACombatAIController();

	virtual void OnUnPossess() override;
};
