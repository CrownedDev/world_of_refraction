// D-097, Q-239, D-117, D-159
// TODO: tune.

#pragma once

#include "CoreMinimal.h"

class UCurrencyComponent;
class UObject;
class UPoolSubsystem;
enum class ECurrencyType : uint8;

namespace ItemSlotUpgrade
{
	// TODO: tune.
	constexpr int32 BASE_PRICE = 200;

	// TODO: tune.
	constexpr int32 PRICE_STEP = 100;

	// D-159
	WORLD_OF_REFRACTION_API ECurrencyType GetCurrency();

	WORLD_OF_REFRACTION_API int32 GetPrice(int32 SlotCount);

	WORLD_OF_REFRACTION_API bool CanGrow(int32 SlotCount);

	WORLD_OF_REFRACTION_API bool IsAvailableHere(const UObject *Context);

	// Q-239
	WORLD_OF_REFRACTION_API FText GetRefusal(const UObject *Context, const UPoolSubsystem &Pool, FName CharacterKey, const UCurrencyComponent *Wallet);

	WORLD_OF_REFRACTION_API bool TryBuy(const UObject *Context, UPoolSubsystem &Pool, FName CharacterKey, UCurrencyComponent *Wallet,
										FText &OutRefusal);

	WORLD_OF_REFRACTION_API FString GetUpgradeString(const UPoolSubsystem &Pool, FName CharacterKey);
}
