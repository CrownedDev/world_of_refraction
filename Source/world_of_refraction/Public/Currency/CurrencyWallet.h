// D-046

#pragma once

#include "CoreMinimal.h"

class AActor;
class UCurrencyComponent;

namespace CurrencyWallet
{
	WORLD_OF_REFRACTION_API UCurrencyComponent *FindFor(const AActor *Actor);

	WORLD_OF_REFRACTION_API FString GetWalletOwnerString(const AActor *Actor);
}
