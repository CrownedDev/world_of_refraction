// Q-170d, Q-170f

#pragma once

#include "CoreMinimal.h"

struct FCombatantTurnDebt;

namespace TurnRotationConstants
{
	constexpr int32 MAX_PICK_STEPS = 256;

	constexpr int32 SIDE_COUNT = 2;
}

struct FTurnRotationSeat
{
	int32 CombatantIndex = INDEX_NONE;
	bool bEmptySeat = false;
};

struct WORLD_OF_REFRACTION_API FTurnRotation
{
	TArray<FTurnRotationSeat> RoundOrder;

	int32 LeadTeam = 0;

	int32 LastDrawnSlot[TurnRotationConstants::SIDE_COUNT] = {INDEX_NONE, INDEX_NONE};

	bool bOpeningRoundNext = false;

	int32 RoundsBuilt = 0;

	void Reset(int32 OpeningTeam);

	int32 PickNext(TArray<FCombatantTurnDebt> &State, bool *bOutRoundAdded);

	void OnCombatantDied(const TArray<FCombatantTurnDebt> &State, int32 CombatantIndex);

	FString ToString(const TArray<FCombatantTurnDebt> &State) const;

private:
	void BuildRound(TArray<FCombatantTurnDebt> &State);
	int32 DrawNext(const TArray<FCombatantTurnDebt> &State, int32 Team);
};
