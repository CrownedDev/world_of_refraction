
#pragma once

#include "CoreMinimal.h"

class UCurrencyComponent;

namespace WoRMaxResources
{
	constexpr int32 TEST_BALANCE = 9999;

	WORLD_OF_REFRACTION_API TArray<FString> TopUp(UCurrencyComponent &Wallet, int32 Target = TEST_BALANCE);
}
