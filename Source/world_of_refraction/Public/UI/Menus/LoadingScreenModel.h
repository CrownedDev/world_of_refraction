// D-203, Q-468, D-212

#pragma once

#include "CoreMinimal.h"

class UGameInstance;

struct FLoadingCard
{
	FName Id;
	FText Title;
	// D-203
	FText Body;

	bool IsValid() const { return !Id.IsNone(); }
};

namespace WoRLoadingScreen
{
	constexpr float SPIN_DEGREES_PER_SECOND = 6.0f;

	constexpr float MIN_SHOW_SECONDS = 1.5f;

	WORLD_OF_REFRACTION_API TArray<FLoadingCard> GatherMetCards(const UGameInstance *GameInstance);

	WORLD_OF_REFRACTION_API FLoadingCard PickCard(const TArray<FLoadingCard> &Cards, FName LastShown, uint32 Seed);

	WORLD_OF_REFRACTION_API float GetSpinAngle(float Seconds);

	WORLD_OF_REFRACTION_API FText GetSavingText();

	WORLD_OF_REFRACTION_API FString GetLoadingString(const UGameInstance *GameInstance);
}
