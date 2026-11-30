// D-232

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

    /** B-662 (D-203, Crown's extension): from the menu level, puts the loading screen up and opens the hub (Continue; Begin
     *  goes through UTrialRunSubsystem::ExitTrial, which already shows it). False, doing nothing, outside the menu level or with no hub level. */
    WORLD_OF_REFRACTION_API bool TravelToHub(UWorld *World);
}
