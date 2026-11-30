// Q-407

#pragma once

#include "CoreMinimal.h"

class ULevelSequence;

namespace SignatureCameraCap
{
	// Q-407
	// TODO: tune in PIE (docs/PIE/B-407.md).
	constexpr float MaxSignatureSeconds = 2.0f;

	// TODO: tune.
	constexpr float CapToleranceSeconds = 0.05f;

	WORLD_OF_REFRACTION_API bool IsOverCap(float SequenceSeconds);

	WORLD_OF_REFRACTION_API float GetCutSeconds(float SequenceSeconds, bool bEnemyCaster);

	WORLD_OF_REFRACTION_API float GetSequenceSeconds(const ULevelSequence *Sequence);
}
