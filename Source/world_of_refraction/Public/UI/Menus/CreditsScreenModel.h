
#pragma once

#include "CoreMinimal.h"

struct FCreditsSection
{
	FText Heading;
	TArray<FText> Lines;
};

namespace WoRCredits
{
	constexpr float SCROLL_SPEED = 60.0f;
	constexpr float FASTER_SCALE = 5.0f;

	WORLD_OF_REFRACTION_API FText GetGameTitle();
	WORLD_OF_REFRACTION_API TArray<FCreditsSection> BuildSections();

	WORLD_OF_REFRACTION_API float GetScrollStep(float DeltaSeconds, bool bFaster);

	WORLD_OF_REFRACTION_API FString GetCreditsString();
}
