// D-076

#pragma once

#include "CoreMinimal.h"
#include "Hub/InteractPrompt.h"

class APawn;

namespace HubInteract
{
    struct FInteractCandidate
    {
        FString Label;
        float DistSquared = TNumericLimits<float>::Max();
        TFunction<void()> Interact;
        FInteractPrompt Prompt;
        FVector Location = FVector::ZeroVector;
        bool bVendor = false;
    };

    WORLD_OF_REFRACTION_API TArray<FInteractCandidate> GatherCandidates(APawn *Pawn);

    WORLD_OF_REFRACTION_API bool InteractWithNearest(APawn *Pawn, const TCHAR *LogTag);

    WORLD_OF_REFRACTION_API FString GetInteractionStateString(APawn *Pawn, const TCHAR *LogTag);
}
