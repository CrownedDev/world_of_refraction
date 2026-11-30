// D-106

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"

namespace ElementColorVision
{
	enum class EColorVision : uint8
	{
		Normal,
		Protan,
		Deutan,
		Tritan
	};

	constexpr float READABLE_DELTA_E = 10.0f;

	struct FPairDistance
	{
		ESpellElement A = ESpellElement::None;
		ESpellElement B = ESpellElement::None;
		EColorVision Where = EColorVision::Normal;
		float DeltaE = 0.0f;
	};

	WORLD_OF_REFRACTION_API const TArray<ESpellElement> &Elements();

	WORLD_OF_REFRACTION_API FLinearColor Simulate(const FLinearColor &Linear, EColorVision Vision);

	WORLD_OF_REFRACTION_API float DeltaE2000(const FLinearColor &A, const FLinearColor &B);

	WORLD_OF_REFRACTION_API float DeltaE2000Lab(const FVector &LabA, const FVector &LabB);

	WORLD_OF_REFRACTION_API TArray<FPairDistance> ElementPairsClosestFirst();

	WORLD_OF_REFRACTION_API FString GetElementPaletteString();
}
