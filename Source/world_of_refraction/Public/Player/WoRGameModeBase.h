// WoRGameModeBase.h
// B-529: the game mode every field map shares (the hub and the trial maps): the player state with the wallet, the
// co-op game state and seamless travel, and the local leader's pawn standing as the party's first member before its
// character data initialises, and the return stand after a rest-spot revive or a practice fight (B-187c, B-611). A map's Blueprint game mode derives from
// this (editor step: BP_Hub_GameMode's parent).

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
