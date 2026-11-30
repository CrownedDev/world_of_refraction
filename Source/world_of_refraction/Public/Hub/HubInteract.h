// HubInteract.h
// B-158 (D-076): the hub / trial "E" interaction, shared by AWoRHubController (the one hub
// controller) and the retired AExplorationPlayerController: gather the in-range interactables
// (trial door, merchant, recruit, map feature), nearest first, and interact with the first.
// World of Refraction - Hub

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
