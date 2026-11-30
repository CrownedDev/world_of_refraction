// WoRFrontEndGameMode.h
// B-537 (D-232): the menu level's game mode. The game starts in a small level that holds only the title: no pawn, and
// the hub's controller for the UI root (a Blueprint child names it; editor step, docs/PIE/B-537.md). The controller
// opens the title each time this level loads; Continue / Begin travel to the hub; the game menu's Quit outside a run
// travels back here.

#pragma once

#include "CoreMinimal.h"
#include "Player/WoRGameModeBase.h"
#include "WoRFrontEndGameMode.generated.h"

class UGameInstance;
class UWorld;

UCLASS()
class WORLD_OF_REFRACTION_API AWoRFrontEndGameMode : public AWoRGameModeBase
{
    GENERATED_BODY()

public:
    AWoRFrontEndGameMode();

    virtual bool PlayerCanRestart_Implementation(APlayerController *Player) override;
};

namespace WoRFrontEnd
{
    enum class EQuitTo : uint8
    {
        Hub,  // D-176
        FrontEnd,
        Desktop,
    };

    WORLD_OF_REFRACTION_API bool HasFrontEnd(const FString &DefaultMapPackage, const FString &HubMapPackage);

    // Never under tests.
    WORLD_OF_REFRACTION_API bool ShouldFallBackToFrontEnd(bool bHasSave, bool bHasLeader, bool bHasFrontEnd, bool bAutomationTesting);

    WORLD_OF_REFRACTION_API EQuitTo GetQuitTarget(bool bInRun, bool bHasFrontEnd);

    WORLD_OF_REFRACTION_API FString GetDefaultMapPackage();

    WORLD_OF_REFRACTION_API bool HasFrontEnd(const UGameInstance *GameInstance);

    WORLD_OF_REFRACTION_API bool IsFrontEndWorld(const UWorld *World);

    WORLD_OF_REFRACTION_API bool TravelToFrontEnd(UWorld *World);
}
