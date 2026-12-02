
#include "Player/WoRGameModeBase.h"

#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Engine/GameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Inventory/GearGive.h"
#include "Pool/PoolSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Player/WoRFrontEndGameMode.h"
#include "Player/WoRGameState.h"
#include "Player/WoRPlayerState.h"
#include "Save/SaveSubsystem.h"
#include "Trial/TrialGameMode.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRLog.h"

AWoRGameModeBase::AWoRGameModeBase()
{
    PlayerStateClass = AWoRPlayerState::StaticClass();
    GameStateClass = AWoRGameState::StaticClass();
    bUseSeamlessTravel = true;
}

bool AWoRGameModeBase::StandAsPartyLeader(APawn *Pawn, const UParty *Party)
{
    UCharacterDataComponent *CharComp = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    UCharacterData *LeaderData = Party && Party->Members.Num() > 0 ? Party->Members[0].CharacterData.Get() : nullptr;
    if (!CharComp || !LeaderData)
    {
        return false;
    }
    if (CharComp->CharacterData != LeaderData)
    {
        UE_LOG(LogTemp, Log, TEXT("[WoRGameMode] %s stands as the party leader %s (class default %s)"), *Pawn->GetName(),
               *LeaderData->GetName(), *GetNameSafe(CharComp->CharacterData));
        CharComp->CharacterData = LeaderData;
    }
    CharComp->PartyMemberId = Party->Members[0].MemberId;
    return true;
}

APawn *AWoRGameModeBase::SpawnDefaultPawnAtTransform_Implementation(AController *NewPlayer, const FTransform &SpawnTransform)
{
    const UPartySessionSubsystem *PartySession = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
    const APlayerController *Player = Cast<APlayerController>(NewPlayer);
    UClass *PawnClass = GetDefaultPawnClassForController(NewPlayer);
    const bool bLocalLeader = Player && Player->IsLocalController() && Party && Party->Members.Num() > 0 &&
                              Party->Members[0].CharacterData &&
                              (!Party->LeaderPlayer.IsValid() || Party->LeaderPlayer.Get() == Player->GetLocalPlayer());
    // D-232
    const USaveSubsystem *Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
    const bool bHasLeader = Party && Party->Members.Num() > 0 && Party->Members[0].CharacterData;
    if (Player && Player->IsLocalController() && GetNetMode() == NM_Standalone &&
        WoRFrontEnd::ShouldFallBackToFrontEnd(Save && Save->HasSave(), bHasLeader, WoRFrontEnd::HasFrontEnd(GetGameInstance()), GIsAutomationTesting))
    {
        UE_LOG(LogWoR, Warning, TEXT("[WoRGameMode] No save and no party leader: going to the menu level instead of %s"),
               *GetNameSafe(PawnClass));
        WoRFrontEnd::TravelToFrontEnd(GetWorld());
    }
    if (!bLocalLeader || !PawnClass)
    {
        return Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, SpawnTransform);
    }

    FActorSpawnParameters SpawnInfo;
    SpawnInfo.Instigator = GetInstigator();
    SpawnInfo.ObjectFlags |= RF_Transient;
    SpawnInfo.bDeferConstruction = true;
    APawn *Pawn = GetWorld()->SpawnActor<APawn>(PawnClass, SpawnTransform, SpawnInfo);
    if (!Pawn)
    {
        UE_LOG(LogTemp, Warning, TEXT("[WoRGameMode] Could not spawn %s for %s"), *PawnClass->GetName(), *GetNameSafe(NewPlayer));
        return nullptr;
    }
    StandAsPartyLeader(Pawn, Party);
    Pawn->FinishSpawning(SpawnTransform);
    return Pawn;
}

void AWoRGameModeBase::RestartPlayer(AController *NewPlayer)
{
    UGameInstance *GI = GetGameInstance();
    UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
    FTransform Stand;
    if (Run && Run->ConsumePendingReturnStand(Stand))
    {
        ReturnStand = Stand;
        bHasReturnStand = true;
        PlayersReturned = 0;
    }
    if (bHasReturnStand && NewPlayer)
    {
        FTransform Where = TrialReturn::GetReturnStand(ReturnStand, PlayersReturned++);
        FHitResult Blocked;
        if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Blocked, ReturnStand.GetLocation(), Where.GetLocation(), ECC_Visibility))
        {
            Where = ReturnStand;
        }
        UE_LOG(LogTemp, Log, TEXT("[WoRGameMode] %s back at the return stand (%s), %d of %d placed"), *NewPlayer->GetName(),
               *Where.GetLocation().ToString(), PlayersReturned, GetNumPlayers());
        RestartPlayerAtTransform(NewPlayer, Where);
        if (PlayersReturned >= GetNumPlayers())
        {
            bHasReturnStand = false;
        }
        return;
    }
    Super::RestartPlayer(NewPlayer);
}

void AWoRGameModeBase::BeginPlay()
{
    Super::BeginPlay();
    UPartySessionSubsystem *PartySession = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    if (!PartySession || IsA<AWoRFrontEndGameMode>())
    {
        return;
    }
    PartySession->OnPartyChanged.AddUniqueDynamic(this, &AWoRGameModeBase::HandlePartyChanged);
    SyncMemberStandIns(*GetWorld(), MemberStandIns);
}

void AWoRGameModeBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UPartySessionSubsystem *PartySession = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPartySessionSubsystem>() : nullptr)
    {
        PartySession->OnPartyChanged.RemoveDynamic(this, &AWoRGameModeBase::HandlePartyChanged);
    }
    Super::EndPlay(EndPlayReason);
}

void AWoRGameModeBase::HandlePartyChanged(UParty *Party)
{
    if (GetWorld())
    {
        SyncMemberStandIns(*GetWorld(), MemberStandIns);
    }
}

void AWoRGameModeBase::SyncMemberStandIns(UWorld &World, TArray<TObjectPtr<ACombatCharacter>> &StandIns)
{
    const UGameInstance *GI = World.GetGameInstance();
    const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
    for (int32 Index = StandIns.Num() - 1; Index >= 0; --Index)
    {
        ACombatCharacter *StandIn = StandIns[Index];
        const UCharacterDataComponent *CharComp = IsValid(StandIn) ? StandIn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        if (CharComp && Party && PartySession->GetMemberSlotOf(CharComp) > PartyConstants::LEADER_SLOT)
        {
            continue;
        }
        if (IsValid(StandIn))
        {
            UE_LOG(LogWoR, Log, TEXT("[WoRGameMode] %s left the party: its stand-in goes"), *GetNameSafe(CharComp ? CharComp->CharacterData : nullptr));
            StandIn->Destroy();
        }
        StandIns.RemoveAt(Index);
    }
    if (!Party)
    {
        return;
    }
    for (int32 Slot = PartyConstants::LEADER_SLOT + 1; Slot < Party->Members.Num(); ++Slot)
    {
        const FPartyMember &Member = Party->Members[Slot];
        if (!Member.CharacterData || WoRGive::FindMemberInventory(&World, UPoolSubsystem::GetCharacterKey(Member), /*bMemberBodyOnly=*/true))
        {
            continue;
        }
        ACombatCharacter *StandIn = World.SpawnActorDeferred<ACombatCharacter>(ACombatCharacter::StaticClass(), FTransform::Identity, nullptr, nullptr,
                                                                              ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        UCharacterDataComponent *CharComp = StandIn ? StandIn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        if (!CharComp)
        {
            UE_LOG(LogWoR, Warning, TEXT("[WoRGameMode] No stand-in for %s: its page stays empty"), *Member.CharacterData->GetName());
            if (StandIn)
            {
                StandIn->Destroy();
            }
            continue;
        }
        CharComp->CharacterData = Member.CharacterData;
        CharComp->PartyMemberId = Member.MemberId;
        StandIn->AutoPossessAI = EAutoPossessAI::Disabled;
        // TODO: co-op (D-103): host-only for now; a guest's menus have no stand-ins.
        StandIn->SetReplicates(false);
        StandIn->SetActorHiddenInGame(true);
        StandIn->SetActorEnableCollision(false);
        StandIn->FinishSpawning(FTransform::Identity);
        StandIn->SetActorTickEnabled(false);
        if (UCharacterMovementComponent *Movement = StandIn->GetCharacterMovement())
        {
            Movement->Deactivate();
        }
        // a dressed stand-in (SpiritLook) is never drawn, so its pose never ticks
        StandIn->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
        StandIns.Add(StandIn);
        UE_LOG(LogWoR, Log, TEXT("[WoRGameMode] %s has no pawn here: a hidden stand-in %s holds its inventory for the menus (S-61)"),
               *Member.CharacterData->GetName(), *StandIn->GetName());
    }
}
