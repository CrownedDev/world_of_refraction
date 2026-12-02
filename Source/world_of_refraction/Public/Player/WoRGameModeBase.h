
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WoRGameModeBase.generated.h"

class ACombatCharacter;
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

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** S-61: only the leader has a pawn in the field, so each other party member gets a hidden stand-in
     *  (the components a battle gives it) for the menus to read. Spawns the missing, removes the gone. */
    static void SyncMemberStandIns(UWorld &World, TArray<TObjectPtr<ACombatCharacter>> &StandIns);

private:
    UFUNCTION()
    void HandlePartyChanged(UParty *Party);

    UPROPERTY(Transient)
    TArray<TObjectPtr<ACombatCharacter>> MemberStandIns;

    FTransform ReturnStand;
    bool bHasReturnStand = false;
    int32 PlayersReturned = 0;
};
