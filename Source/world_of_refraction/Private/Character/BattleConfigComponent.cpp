// BattleConfigComponent.cpp

#include "Character/BattleConfigComponent.h"

#include "Party/Party.h"

UBattleConfigComponent::UBattleConfigComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBattleConfigComponent::SetBattleContext(UParty *InOwningParty, int32 InTeamIndex, const FText &InDisplayContext)
{
	OwningParty = InOwningParty;
	TeamIndex = InTeamIndex;
	DisplayContext = InDisplayContext;

	GridPosition.TeamIndex = InTeamIndex;
}

void UBattleConfigComponent::SetGridPosition(const FCombatGridPosition &InGridPosition)
{
	GridPosition = InGridPosition;
	GridPosition.TeamIndex = TeamIndex;
}
