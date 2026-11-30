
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
