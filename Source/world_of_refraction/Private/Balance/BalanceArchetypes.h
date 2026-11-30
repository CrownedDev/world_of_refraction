// BalanceArchetypes.h
// B-292 (docs/Design/BalanceSimulator.md §4): the archetype table and the matchup presets. Numbers come from
// docs/analysis/BaselineNumbers.md §3-4; pillars are clamped to the cap of 7 (B-222).

#pragma once

#include "CoreMinimal.h"
#include "Balance/BalanceSimTypes.h"

namespace BalanceArchetypes
{
	const TArray<FBalanceArchetype> &All();

	const FBalanceArchetype *Find(FName Id);

	TArray<FBalanceMatchup> Preset(FName Name);

	int32 PresetFights(FName Name);

	FBalanceMatchup ParityStatusMatchup();

	const TArray<FName> &PresetNames();
}
