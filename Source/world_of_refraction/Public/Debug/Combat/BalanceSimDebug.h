
#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BalanceSimDebug
{
	FString Run(FName Preset, int32 Fights, int32 BaseSeed, bool bUseGAS);
}

#endif
