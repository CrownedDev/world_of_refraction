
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

	/** S-91: the trial Fire Lord (its real data and phases) against three F-tier Generics, Easy, Boss rank. */
	FBalanceMatchup FireLordMatchup();

	const TArray<FName> &PresetNames();
}
