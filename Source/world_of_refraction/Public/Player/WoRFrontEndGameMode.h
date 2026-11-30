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

    // D-203
    WORLD_OF_REFRACTION_API bool TravelToHub(UWorld *World);
}
