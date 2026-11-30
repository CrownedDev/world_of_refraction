
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WoRGameModeBase.generated.h"

class UParty;

UCLASS()
class WORLD_OF_REFRACTION_API AWoRGameModeBase : public AGameModeBase
{
    GENERATED_BODY()

public:
    // D-046
    AWoRGameModeBase();

    virtual APawn *SpawnDefaultPawnAtTransform_Implementation(AController *NewPlayer, const FTransform &SpawnTransform) override;

    static bool StandAsPartyLeader(APawn *Pawn, const UParty *Party);

    virtual void RestartPlayer(AController *NewPlayer) override;

private:
    FTransform ReturnStand;
    bool bHasReturnStand = false;
    int32 PlayersReturned = 0;
};
