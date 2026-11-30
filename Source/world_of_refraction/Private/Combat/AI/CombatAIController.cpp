
#include "Combat/AI/CombatAIController.h"

ACombatAIController::ACombatAIController()
{
	bStartAILogicOnPossess = false;

	PrimaryActorTick.bCanEverTick = false;
}

void ACombatAIController::OnUnPossess()
{
	Super::OnUnPossess();

	Destroy();
}
