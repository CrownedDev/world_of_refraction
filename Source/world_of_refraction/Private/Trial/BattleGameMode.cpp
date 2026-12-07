
#include "Trial/BattleGameMode.h"
#include "Combat/WoRFightSubsystem.h"
#include "Combat/Transition/ReturnFade.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "Combat/Damage/WoRHitKind.h"
#include "Skills/Effects/StatusBuildupManager.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Character/Forms/CharacterFormSubsystem.h"
#include "Character/Forms/SpiritLook.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/CombatControl.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Engine/GameInstance.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/EquipmentDataBase.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Loadout/LoadoutComponent.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "TimerManager.h"
#include "Combat/Encounter/EnemyZone.h"
#include "Combat/Boss/BossTriggers.h"
#include "Memory/MemoryConditions.h"
#include "Memory/MemoryUnlock.h"
#include "Memory/HiddenCounterSubsystem.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/GuardRules.h"
#include "Reaction/FightTriggers.h"
#include "Reaction/ReactionTrigger.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/DefeatRules.h"
#include "Trial/EnemyKitRoll.h"
#include "Trial/TrialPoolLook.h"
#include "Character/PlayerBuild.h"
#include "Inventory/InventoryComponent.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Currency/MentorTokens.h"
#include "UI/Combat/CombatResultsWidget.h"
#include "GameFramework/PlayerController.h"
#include "Player/WoRGameState.h"
#include "Player/WoRPlayerState.h"
#include "Hub/HubTrainingDummy.h"

namespace BattleGameModeConstants
{
    constexpr float TEAM_X_OFFSET = 300.0f;
    constexpr float COMBATANT_Y_SPACING = 150.0f;
    constexpr int32 DROP_SEED_SALT = 0x5D50;
    // S-88: the first-defeat preset's roll, apart from the normal drop's
    constexpr int32 PRESET_SEED_SALT = 0x5E70;
}

ABattleGameMode::ABattleGameMode()
{
    PlayerStateClass = AWoRPlayerState::StaticClass();
    GameStateClass = AWoRGameState::StaticClass();
    bUseSeamlessTravel = true;
}

void ABattleGameMode::BeginPlay()
{
    Super::BeginPlay();

    WoRFightEntryTiming::Mark(TEXT("battle map loaded"));
    GetWorldTimerManager().SetTimerForNextTick(this, &ABattleGameMode::BootstrapCombat);
}

void ABattleGameMode::BootstrapCombat()
{
    UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
    if (!TrialRun || !TrialRun->HasPendingEncounter())
    {
        UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] No pending encounter stashed - battle level idles"));
        return;
    }

    WoRFightEntryTiming::Mark(TEXT("first battle frame"));
    UClass *PlayerPawnClass = WoRHitchLog::LoadNoted(DefaultPlayerPawnClass, TEXT("battle player pawn"));
    UClass *EnemyPawnClass = WoRHitchLog::LoadNoted(DefaultEnemyPawnClass, TEXT("battle enemy pawn"));
    UClass *LoadedOrchestratorClass = WoRHitchLog::LoadNoted(OrchestratorClass, TEXT("combat orchestrator"));
    // S-103: the run holds them, so the travel back to the field doesn't drop them and the next fight finds them loaded
    for (UClass *Loaded : {PlayerPawnClass, EnemyPawnClass, LoadedOrchestratorClass})
    {
        TrialRun->KeepForRun(Loaded);
    }

    auto LogUnresolved = [](const TCHAR *FieldName, const FSoftObjectPath &Path)
    {
        UE_LOG(LogTemp, Error, TEXT("[BattleGameMode] %s unset or failed to load: %s"),
               FieldName, Path.IsNull() ? TEXT("<unset>") : *Path.ToString());
    };

    if (!PlayerPawnClass)
    {
        LogUnresolved(TEXT("DefaultPlayerPawnClass"), DefaultPlayerPawnClass.ToSoftObjectPath());
    }
    if (!EnemyPawnClass)
    {
        LogUnresolved(TEXT("DefaultEnemyPawnClass"), DefaultEnemyPawnClass.ToSoftObjectPath());
    }
    if (!LoadedOrchestratorClass)
    {
        LogUnresolved(TEXT("OrchestratorClass"), OrchestratorClass.ToSoftObjectPath());
    }

    if (!PlayerPawnClass || !EnemyPawnClass || !LoadedOrchestratorClass)
    {
        AbortToTrial(TEXT("battle class refs unresolved - see the per-field errors above"));
        return;
    }

    APlayerController *PC = ResolvePartyLeader();
    const AActor *StartSpot = FindPlayerStart(PC);
    const FVector Origin = StartSpot ? StartSpot->GetActorLocation() : FVector::ZeroVector;

    TArray<AActor *> LocalParty;
    TArray<AActor *> OpposingParty;
    TArray<EEncounterRank> OpposingRanks;
    TArray<int32> OpposingTierSteps;

    const TArray<UCharacterData *> BattlePartyData = TrialRun->GetPendingBattleParty();
    const TArray<UCharacterData *> OpposingPartyData = TrialRun->GetPendingOpposingParty();

    if (BattlePartyData.Num() == 0)
    {
        AbortToTrial(TEXT("Battle Party empty at battle start - the encounter stashed no members. "
                          "Check the encounter trigger path or PartySession lazy-create"));
        return;
    }

    const UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
    const UParty *TrialParty = PartySession ? PartySession->GetLocalParty() : nullptr;
    if (PartySession)
    {
        const int32 TrialCount = TrialParty ? TrialParty->GetMemberCount() : 0;
        if (!TrialParty)
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[BattleGameMode] No Trial Party exists - the encounter path did not create one. "
                        "Battle proceeds on the stashed roster (%d)"),
                   BattlePartyData.Num());
        }
        else if (BattlePartyData.Num() > TrialCount)
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[BattleGameMode] Battle Party (%d) exceeds Trial Party (%d) - membership gate leaked"),
                   BattlePartyData.Num(), TrialCount);
        }
        else
        {
            UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Battle Party %d of Trial Party %d"),
                   BattlePartyData.Num(), TrialCount);
        }
    }

    // D-003, D-004
    APawn *LeaderPawn = nullptr;
    APawn *FirstPlayerMemberPawn = nullptr;
    for (int32 i = 0; i < BattlePartyData.Num(); ++i)
    {
        int32 Occurrence = 0;
        for (int32 Earlier = 0; Earlier < i; ++Earlier)
        {
            Occurrence += BattlePartyData[Earlier] == BattlePartyData[i] ? 1 : 0;
        }
        const int32 Slot = PartySession ? PartySession->GetNthMemberSlotByData(BattlePartyData[i], Occurrence, /*bLivingOnly=*/true) : INDEX_NONE;
        const FPartyMember *Member = TrialParty && TrialParty->Members.IsValidIndex(Slot) ? &TrialParty->Members[Slot] : nullptr;
        UClass *MemberPawnClass = Member ? WoRHitchLog::LoadNoted(Member->PawnClass, TEXT("party member pawn")) : nullptr;
        TrialRun->KeepForRun(MemberPawnClass);

        const FVector Location = Origin + FVector(-BattleGameModeConstants::TEAM_X_OFFSET,
                                                  i * BattleGameModeConstants::COMBATANT_Y_SPACING, 0.0f);
        APawn *Spawned = SpawnCombatant(MemberPawnClass ? MemberPawnClass : PlayerPawnClass, BattlePartyData[i], FTransform(Location),
                                        Member ? Member->MemberId : FGuid());
        if (!Spawned)
        {
            continue;
        }
        // D-238
        if (ACharacter *SpawnedCharacter = Member ? Cast<ACharacter>(Spawned) : nullptr)
        {
            WoRSpiritLook::DressMember(*SpawnedCharacter, *Member, GetGameInstance()->GetSubsystem<UCharacterFormSubsystem>());
        }
        if (!CanEnterCombat(Spawned))
        {
            UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] %s has no gear - left out of the fight (D-016)"),
                   *BattlePartyData[i]->GetName());
            Spawned->Destroy();
            continue;
        }
        // Q-21
        const bool bPlayerControlled = !Member || !Member->bAISeat;
        CombatControl::SetPlayerDriven(Spawned, bPlayerControlled);
        if (Member && Member->bAISeat)
        {
            CombatControl::SetAISeatDifficulty(Spawned, Member->AISeatDifficulty);
        }
        if (Slot == PartyConstants::LEADER_SLOT)
        {
            LeaderPawn = Spawned;
        }
        if (bPlayerControlled && !FirstPlayerMemberPawn)
        {
            FirstPlayerMemberPawn = Spawned;
        }
        LocalParty.Add(Spawned);
    }
    const UCharacterFormSubsystem *Forms = GetGameInstance()->GetSubsystem<UCharacterFormSubsystem>();
    // D-225
    const TArray<FRolledEnemyKit> Kits = EnemyKitRoll::RollTeam(OpposingPartyData, EnemyKitRoll::MakeInput(TrialRun->GetActiveTrial(), TrialRun->GetPendingZone()),
                                                                TrialRun->GetRunSeed(), EnemyKitRoll::MakeEncounterKey(TrialRun->GetPendingEncounterSources()));
    FightUsed = TrialDrops::GatherUsed(Kits);
    for (int32 i = 0; i < OpposingPartyData.Num(); ++i)
    {
        const FVector Location = Origin + FVector(BattleGameModeConstants::TEAM_X_OFFSET,
                                                  i * BattleGameModeConstants::COMBATANT_Y_SPACING, 0.0f);
        if (APawn *Spawned = SpawnCombatant(EnemyPawnClass, OpposingPartyData[i], FTransform(Location), FGuid(), &Kits[i]))
        {
            ApplyEnemyScale(*Spawned, OpposingPartyData[i]->GetEnemyScale());  // S-74
            OpposingParty.Add(Spawned);
            OpposingRanks.Add(TrialRun->GetPendingEnemyRank(i));
            OpposingTierSteps.Add(TrialRun->GetPendingEnemyTierSteps(i));
            const UCharacterFormData *Form = Forms ? Forms->FindFormForCharacter(OpposingPartyData[i]) : nullptr;
            const ACharacter *FormPawn = Cast<ACharacter>(Spawned);
            if (Form && FormPawn && FormPawn->GetMesh() && Form->DressMesh(*FormPawn->GetMesh()))
            {
                UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] %s fights as form %s"), *GetNameSafe(OpposingPartyData[i]), *Form->GetName());
            }
        }
    }
    if (LocalParty.Num() == 0 || OpposingParty.Num() == 0)
    {
        AbortToTrial(FString::Printf(TEXT("combatant spawn failed (LocalParty %d/%d, OpposingParty %d/%d)"),
                                     LocalParty.Num(), BattlePartyData.Num(), OpposingParty.Num(), OpposingPartyData.Num()));
        return;
    }
    WoRFightEntryTiming::Mark(TEXT("party and enemies spawned"));

    if (PC)
    {
        APawn *PreviousPawn = PC->GetPawn();

        // Q-071b
        APawn *PossessTarget = LeaderPawn ? LeaderPawn : FirstPlayerMemberPawn ? FirstPlayerMemberPawn : CastChecked<APawn>(LocalParty[0]);
        PC->Possess(PossessTarget);

        if (PreviousPawn && PreviousPawn != PC->GetPawn())
        {
            PreviousPawn->Destroy();
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] No PC0 at bootstrap - combat starts unpossessed"));
    }

    if (UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(this))
    {
        Grid->ClearAllPositions();
    }

    ACombatOrchestrator *SpawnedOrchestrator =
        GetWorld()->SpawnActor<ACombatOrchestrator>(LoadedOrchestratorClass, Origin, FRotator::ZeroRotator);
    if (!SpawnedOrchestrator)
    {
        AbortToTrial(TEXT("orchestrator spawn failed"));
        return;
    }
    Orchestrator = SpawnedOrchestrator;
    SpawnedOrchestrator->OnCombatResultReady.AddDynamic(this, &ABattleGameMode::HandleCombatEnd);

    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Starting combat %d v %d (difficulty %s, rank %s)"),
           LocalParty.Num(), OpposingParty.Num(), *UEnum::GetValueAsString(TrialRun->GetPendingDifficulty()),
           *UEnum::GetValueAsString(TrialRun->GetPendingRank()));
    const FEncounterZoneInfo Zone = TrialRun->GetPendingZone();
    // Q-293c, D-120
    const float EnemyStrength = TrialRun->GetEnemyStrengthMultiplier();
    const float EnemyHealth = TrialGate::GetEnemyHealthMultiplier(TrialRun->GetTrialDifficulty());
    for (int32 EnemyIndex = 0; EnemyIndex < OpposingParty.Num(); ++EnemyIndex)
    {
        AActor *Enemy = OpposingParty[EnemyIndex];
        // Q-224c
        const EEncounterRank EnemyRank = OpposingRanks.IsValidIndex(EnemyIndex) ? OpposingRanks[EnemyIndex] : TrialRun->GetPendingRank();
        SpawnedOrchestrator->SetEnemyRank(Enemy, EnemyRank);
        const int32 EnemyTierSteps = OpposingTierSteps.IsValidIndex(EnemyIndex) ? OpposingTierSteps[EnemyIndex] : 0;
        SpawnedOrchestrator->SetEnemyTierSteps(Enemy, EnemyTierSteps);
        if (!TrialGate::ApplyEnemyStrength(Enemy, EnemyHealth, EnemyStrength))
        {
            UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] %s: trial difficulty not applied (no character data or effect manager)"),
                   *GetNameSafe(Enemy));
        }
        else if (!TrialGate::ApplyEnemyRankHealth(Enemy, EnemyHealth, EnemyRank, EnemyTierSteps))
        {
            UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] %s: rank health (%s) not applied"),
                   *GetNameSafe(Enemy), *UEnum::GetValueAsString(EnemyRank));
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Trial difficulty %s, zone tier %d: enemy HP x%.2f, damage x%.2f"),
           *TrialGate::GetDifficultyName(TrialRun->GetTrialDifficulty()).ToString(), Zone.Tier, EnemyHealth, EnemyStrength);

    const TArray<FReactionTrigger> Reactions = ReactionTriggers::GatherTriggers();
    FightTriggers = NewObject<UFightTriggers>(this);
    const TArray<FFiredReaction> Fired = FightTriggers->StartReactions(Reactions, LocalParty, OpposingParty);
    const int32 ReactionEffects = ReactionTriggers::ApplyFired(Fired);
    const bool bPractice = TrialRun->IsPracticeFight();
    if (bPractice)
    {
        for (AActor *Fighter : LocalParty)
        {
            WoRPractice::MarkFighter(Fighter, /*bDummy=*/false);
        }
        for (AActor *Fighter : OpposingParty)
        {
            WoRPractice::MarkFighter(Fighter, /*bDummy=*/true);
        }
    }
    else
    {
        MemoryUnlock::UnlockAtFightStart(GetGameInstance(), Fired, LocalParty, OpposingParty);
    }
    for (AActor *Enemy : OpposingParty)
    {
        const UCharacterDataComponent *EnemyData = Enemy ? Enemy->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        if (UBossData *BossData = EnemyData ? UBossData::FindFor(EnemyData->CharacterData) : nullptr)
        {
            UBossPhaseComponent *Phases = NewObject<UBossPhaseComponent>(Enemy);
            Enemy->AddInstanceComponent(Phases);
            Phases->RegisterComponent();
            Phases->Setup(BossData);
        }
    }

    // D-100
    const int32 BossTriggersFired = FightTriggers->StartBosses(LocalParty, OpposingParty);
    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Reactions: %d of %d fired (%d effects); boss triggers fired: %d"),
           Fired.Num(), Reactions.Num(), ReactionEffects, BossTriggersFired);

    SpawnedOrchestrator->SetEncounterRank(TrialRun->GetPendingRank());
    SpawnedOrchestrator->SetFirstStrike(TrialRun->GetPendingFirstStrike());
    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] First strike: %s"), *UEnum::GetValueAsString(TrialRun->GetPendingFirstStrike()));
    PartyStartHP.Reset();
    for (const AActor *Member : LocalParty)
    {
        if (const UCharacterDataComponent *MemberData = Member ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr)
        {
            PartyStartHP.Add(Member, MemberData->CurrentHP);
        }
    }
    FightUsage.Reset();
    WatchFightUsage(true);
    FightTriggers->Watch(true);
    ApplyFieldStrike(*TrialRun, LocalParty, OpposingParty);
    WoRFightEntryTiming::Mark(TEXT("orchestrator, reactions and difficulty set"));
    SpawnedOrchestrator->StartCombat(LocalParty, OpposingParty, TrialRun->GetPendingDifficulty());
    WoRFightEntryTiming::End();
}

int32 ABattleGameMode::ApplyFieldStrikeTo(UStatusBuildupManager &Buildup, AActor *Source, const TArray<AActor *> &Enemies,
                                         const FFieldStrike &Strike)
{
    const bool bCarriesSomething = Strike.Element != ESpellElement::None || Strike.Physical != EPhysicalDamageType::None;
    if (!Strike.IsSet() || !bCarriesSomething || !Source)
    {
        return 0;
    }
    const FWoRHitKind Hit = FWoRHitKind::FromPair(Strike.Element, Strike.Physical, Strike.bIce ? EWoRDamageType::Ice : EWoRDamageType::None);
    int32 Struck = 0;
    for (AActor *Enemy : Enemies)
    {
        if (!Enemy)
        {
            continue;
        }
        const float Before = Buildup.GetStatusBarBuildup(Enemy);
        if (Buildup.AddStatusBuildupForHit(Source, Enemy, Strike.Buildup, Hit) || Buildup.GetStatusBarBuildup(Enemy) > Before)
        {
            ++Struck;
        }
    }
    return Struck;
}

void ABattleGameMode::ApplyFieldStrike(UTrialRunSubsystem &TrialRun, const TArray<AActor *> &LocalParty,
                                       const TArray<AActor *> &OpposingParty)
{
    // Q-214f
    const FFieldStrike Strike = TrialRun.GetPendingFieldStrike();
    TrialRun.SetPendingFieldStrike(FFieldStrike());
    UStatusBuildupManager *Buildup = WoRFight::Get<UStatusBuildupManager>(this);
    if (!Strike.IsSet() || !Buildup || LocalParty.Num() == 0)
    {
        return;
    }
    const int32 Struck = ApplyFieldStrikeTo(*Buildup, LocalParty[0], OpposingParty, Strike);
    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Field strike: %s%s / %s buildup %.0f on %d of %d enemies"),
           *UEnum::GetValueAsString(Strike.Element), Strike.bIce ? TEXT(" (Ice)") : TEXT(""),
           *UEnum::GetValueAsString(Strike.Physical), Strike.Buildup, Struck, OpposingParty.Num());
}

APawn *ABattleGameMode::SpawnCombatant(UClass *PawnClass, UCharacterData *Data, const FTransform &SpawnTransform, const FGuid &MemberId,
                                       const FRolledEnemyKit *Kit)
{
    if (!Data)
    {
        return nullptr;
    }

    APawn *Pawn = GetWorld()->SpawnActorDeferred<APawn>(PawnClass, SpawnTransform, nullptr, nullptr,
                                                        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Pawn)
    {
        UE_LOG(LogTemp, Error, TEXT("[BattleGameMode] Deferred spawn failed for %s"), *Data->GetName());
        return nullptr;
    }

    if (UCharacterDataComponent *CharComp = Pawn->FindComponentByClass<UCharacterDataComponent>())
    {
        CharComp->CharacterData = Data;
        CharComp->PartyMemberId = MemberId;
        UInventoryComponent *Inventory = Pawn->FindComponentByClass<UInventoryComponent>();
        if (Kit && Kit->HasGear() && Inventory)
        {
            Inventory->SetRolledKit(*Kit);
        }
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("[BattleGameMode] %s has no UCharacterDataComponent - %s cannot fight"),
               *PawnClass->GetName(), *Data->GetName());
        Pawn->Destroy();
        return nullptr;
    }

    UGameplayStatics::FinishSpawningActor(Pawn, SpawnTransform);
    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Spawned %s as %s"), *Data->GetName(), *Pawn->GetName());
    return Pawn;
}

void ABattleGameMode::ApplyEnemyScale(AActor &Enemy, float Scale)
{
    const float Size = EnemySizeRules::ClampScale(Scale);
    if (FMath::IsNearlyEqual(Size, EnemySizeRules::MIN_SCALE))
    {
        return;
    }
    const ACharacter *Character = Cast<ACharacter>(&Enemy);
    const UCapsuleComponent *Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
    const float HalfHeightBefore = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;
    Enemy.SetActorScale3D(FVector(Size));
    const float Lift = Capsule ? Capsule->GetScaledCapsuleHalfHeight() - HalfHeightBefore : 0.0f;
    Enemy.AddActorWorldOffset(FVector(0.0f, 0.0f, Lift));
    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] %s sized x%.2f (S-74), lifted %.0f"), *Enemy.GetName(), Size, Lift);
}

bool ABattleGameMode::CanEnterCombat(const AActor *Combatant)
{
    const UCharacterDataComponent *CharComp = Combatant ? Combatant->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    if (!CharComp || !CharComp->CharacterData)
    {
        return false;
    }
    if (CharComp->CharacterData->CharacterClass == ECharacterClass::Caster)
    {
        return true;
    }
    const ULoadoutComponent *Loadout = Combatant->FindComponentByClass<ULoadoutComponent>();
    return Loadout && (Loadout->GetPrimaryWeapon() || Loadout->GetPrimaryRing() || Loadout->GetPrimaryEvolution() ||
                       Loadout->HasSecondaryEquipment() || Loadout->GetActiveRing());
}

APlayerController *ABattleGameMode::ResolvePartyLeader()
{
    UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
    const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
    APlayerController *Leader = Party ? Party->ResolveLeader(GetWorld()) : nullptr;
    if (!Leader)
    {
        UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] %s - using the first local player"),
               Party ? TEXT("The party's leader isn't in this level") : TEXT("No party (battle map opened directly?)"));
        Leader = GetWorld()->GetFirstPlayerController();
    }
    if (Party && Leader)
    {
        PartySession->RebindLeader(Leader);
    }
    return Leader;
}

void ABattleGameMode::AbortToTrial(const FString &Reason)
{
    UE_LOG(LogTemp, Error, TEXT("[BattleGameMode] Battle aborted: %s - returning to trial"), *Reason);
    if (UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>())
    {
        TrialRun->ExitEncounter();
    }
}

void ABattleGameMode::HandleCombatEnd(const FCombatResult &Result)
{
    if (Orchestrator.IsValid())
    {
        Orchestrator->OnCombatResultReady.RemoveDynamic(this, &ABattleGameMode::HandleCombatEnd);
    }
    WatchFightUsage(false);
    if (FightTriggers)
    {
        FightTriggers->Watch(false);
    }

    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Combat ended (%s, %d turns)"),
           *UEnum::GetValueAsString(Result.FinalState), Result.TotalTurns);
    if (WoRHitchLog::IsOn())
    {
        WoRHitchLog::Note(FString::Printf(TEXT("fight end: %s, results"), *UEnum::GetValueAsString(Result.FinalState)));  // S-105
    }

    // Q-611
    UTrialRunSubsystem *PracticeRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
    if (PracticeRun && PracticeRun->IsPracticeFight())
    {
        UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Practice fight over: nothing kept, back to the hub"));
        PracticeRun->ExitEncounter();
        return;
    }

    if (Orchestrator.IsValid())
    {
        if (UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>())
        {
            int32 BankedCount = 0;
            for (AActor *Combatant : Orchestrator->GetLocalParty())
            {
                if (!Combatant)
                {
                    continue;
                }

                const UCharacterDataComponent *CharComp = Combatant->FindComponentByClass<UCharacterDataComponent>();
                if (!CharComp || !CharComp->CharacterData)
                {
                    continue;
                }

                const int32 SlotIndex = PartySession->GetMemberSlotOf(CharComp);
                if (SlotIndex != INDEX_NONE)
                {
                    PartySession->SetMemberVitals(SlotIndex, CharComp->CurrentHP, CharComp->CurrentEP);
                    const ULoadoutComponent *Loadout = Combatant->FindComponentByClass<ULoadoutComponent>();
                    const UBrokenDarknessManager *BDManager = Combatant->FindComponentByClass<UBrokenDarknessManager>();
                    PartySession->SetMemberCarriedState(SlotIndex,
                                                        Loadout ? Loadout->SnapshotCarriedGear() : FCarriedGearState(),
                                                        BDManager ? BDManager->SnapshotCarriedAbsorption() : FCarriedAbsorptionState());
                    // Q-348b
                    PartySession->SetMemberBrokenDarkness(SlotIndex, CharComp->IsBrokenDarkness(), BDManager ? BDManager->GetAccruedStrain() : 0.0f);
                    ++BankedCount;
                }
            }
            UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Banked vitals for %d/%d player-side combatant(s)"),
                   BankedCount, Orchestrator->GetLocalParty().Num());
        }
    }

    if (Result.FinalState == ECombatState::Victory)
    {
        if (UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>())
        {
            // D-006
            TrialRun->RecordFightReward(GetWorld(), TrialRun->GetPendingRank());
            GrantFightDrops(*TrialRun);
            GrantFirstDefeatPresets(*TrialRun);
            TrialRun->MarkPendingEncounterBeaten();
            // D-160, D-154, Q-361b
            // OBSOLETE.
            if (TrialRun->GetPendingRank() == EEncounterRank::Boss)
            {
                TrialRun->MarkRunBossBeaten();
                WoRMentorTokens::PayPlayersTogether(GetWorld(), MentorTokenRules::PER_BOSS_TOGETHER, TEXT("a boss beaten together"));
            }
            CheckFightWonMemories();
        }
    }

    // D-155, D-160
    if (Result.FinalState == ECombatState::Defeat)
    {
        ApplyWipe();
    }
    if (Result.FinalState == ECombatState::Fled)
    {
        if (UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>())
        {
            TrialRun->MarkPendingEncountersFled();  // S-83c
        }
    }

    if (!ShowResults(Result))
    {
        ReturnToTrial();
    }
}

void ABattleGameMode::ApplyWipe()
{
    const UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
    if (!TrialRun || !Orchestrator.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] Wipe: no trial run or orchestrator - nothing taken"));
        return;
    }
    TArray<FName> MemberKeys;
    for (const AActor *Member : Orchestrator->GetLocalParty())
    {
        const UCharacterDataComponent *MemberData = Member ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        if (MemberData && MemberData->FindCarriedPartyMember())
        {
            MemberKeys.Add(UPoolSubsystem::GetCharacterKey(MemberData));
        }
    }
    // TODO(D-103 co-op): GetLocalParty is the server's side; every player's members should pay once co-op fights land.
    LastWipeResult = WoRDefeat::ApplyWipe(GetWorld(), TrialRun->GetPendingRank(), MemberKeys, LastBlowBy);
    bWipeEndsRun = LastWipeResult.bRunEnds;
    if (USaveSubsystem *Save = GetGameInstance()->GetSubsystem<USaveSubsystem>())
    {
        Save->SaveNow(GetWorld(), true);
    }
}

void ABattleGameMode::CheckFightWonMemories()
{
    const UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
    if (!TrialRun || !Orchestrator.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] Fight won: no trial run or orchestrator - memory conditions not checked"));
        return;
    }
    FMemoryEvent Event = MemoryConditions::MakeEvent(GetGameInstance(), EMemorySource::FightWon);
    Event.Party.Reset();
    for (const AActor *Member : Orchestrator->GetLocalParty())
    {
        FMemoryEventMember &Added = Event.Party.Add_GetRef(MemoryConditions::MakeMember(Member));
        if (const FMemoryFightUsage *Used = FightUsage.Find(Member))
        {
            Added.Used = *Used;
            UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] %s used: %s"), *Member->GetName(), *GetFightUsageString(*Used));
        }
    }
    for (UCharacterData *Beaten : TrialRun->GetPendingOpposingParty())
    {
        Event.Beaten.Add(Beaten);
        const UBossData *BossData = UBossData::FindFor(Beaten);
        if (BossData && BossData->MemoryOnDefeat)
        {
            Event.Named.AddUnique(BossData->MemoryOnDefeat);
        }
    }
    Event.bNoDamageTaken = WasPartyUnhurt();
    FMemoryEvent BossEvent = Event;
    BossEvent.Source = EMemorySource::Boss;
    MemoryConditions::CheckEvent(GetGameInstance(), BossEvent, {});
    Event.Named.Reset();
    MemoryConditions::CheckEvent(GetGameInstance(), Event);
}

void ABattleGameMode::HandleActionStarted(AActor *Executor, const FAction &Action, int32 EnergyCost)
{
    if (PartyStartHP.Contains(Executor))
    {
        MemoryConditions::RecordAction(FightUsage.FindOrAdd(Executor), Executor, Action);
    }
}

void ABattleGameMode::HandleTargetKilled(AActor *Killer, AActor *Victim)
{
    if (PartyStartHP.Contains(Killer) && !PartyStartHP.Contains(Victim))
    {
        MemoryConditions::RecordKill(FightUsage.FindOrAdd(Killer), Killer);
        AddHiddenCount(Killer, HiddenCounters::KILLS);
    }
    // D-187
    if (PartyStartHP.Contains(Victim))
    {
        const bool bByFoe = Killer && !PartyStartHP.Contains(Killer);
        const UCharacterDataComponent *KillerData = bByFoe ? Killer->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        LastBlowBy = !bByFoe ? FText::GetEmpty()
                     : KillerData && KillerData->CharacterData ? FText::FromString(KillerData->CharacterData->Name)
                                                               : FText::FromString(Killer->GetName());
    }
}

void ABattleGameMode::HandleDefenseResolved(AActor *Defender, AActor * /*Attacker*/, EDefenseType DefenseType, bool bPerfect,
                                            int32 /*ImpactIndex*/, float /*AttackEnergyCost*/)
{
    // D-084
    if (PartyStartHP.Contains(Defender) && GuardRules::IsPerfectGuard(DefenseType, bPerfect))
    {
        AddHiddenCount(Defender, HiddenCounters::PARRIES);
    }
}

void ABattleGameMode::AddHiddenCount(const AActor *Member, const TCHAR *Counter)
{
    const UCharacterDataComponent *Data = Member ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    const UCharacterData *Character = Data ? Data->CharacterData : nullptr;
    if (!Character)
    {
        return;
    }
    if (AWoRPlayerState *Friend = MemoryUnlock::FindRemotePlayerOf(GetGameInstance(), Character))
    {
        Friend->Client_AddCounter(FName(Counter), const_cast<UCharacterData *>(Character));
        return;
    }
    const UGameInstance *GI = GetGameInstance();
    if (UHiddenCounterSubsystem *Counters = GI ? GI->GetSubsystem<UHiddenCounterSubsystem>() : nullptr)
    {
        Counters->Add(FName(Counter), Character);
    }
}

void ABattleGameMode::WatchFightUsage(bool bWatch)
{
    UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(this);
    if (!Executor)
    {
        UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] No action executor - skill and weapon use won't count for memories"));
        return;
    }
    UDefenseSystem *Defense = WoRFight::Get<UDefenseSystem>(this);
    if (bWatch)
    {
        Executor->OnActionStarted.AddUniqueDynamic(this, &ABattleGameMode::HandleActionStarted);
        Executor->OnTargetKilled.AddUniqueDynamic(this, &ABattleGameMode::HandleTargetKilled);
        if (Defense)
        {
            Defense->OnDefenseResolved.AddUniqueDynamic(this, &ABattleGameMode::HandleDefenseResolved);
        }
    }
    else
    {
        Executor->OnActionStarted.RemoveDynamic(this, &ABattleGameMode::HandleActionStarted);
        Executor->OnTargetKilled.RemoveDynamic(this, &ABattleGameMode::HandleTargetKilled);
        if (Defense)
        {
            Defense->OnDefenseResolved.RemoveDynamic(this, &ABattleGameMode::HandleDefenseResolved);
        }
    }
}

void ABattleGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    WatchFightUsage(false);
    if (FightTriggers)
    {
        FightTriggers->Watch(false);
    }
    Super::EndPlay(EndPlayReason);
}

FString ABattleGameMode::GetFightUsageString(const FMemoryFightUsage &Usage)
{
    const auto Names = [](const auto &Objects)
    {
        return Objects.IsEmpty() ? FString(TEXT("none")) : FString::JoinBy(Objects, TEXT(", "), [](const UObject *Object) { return GetNameSafe(Object); });
    };
    return FString::Printf(TEXT("skills: %s | Breakthroughs: %s | finishing weapons: %s"), *Names(Usage.Skills),
                           *Names(Usage.Breakthroughs), *Names(Usage.FinishingWeapons));
}

bool ABattleGameMode::WasPartyUnhurt() const
{
    for (const TPair<TWeakObjectPtr<const AActor>, int32> &Start : PartyStartHP)
    {
        const AActor *Member = Start.Key.Get();
        const UCharacterDataComponent *MemberData = Member ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        if (!MemberData || MemberData->CurrentHP < Start.Value)
        {
            return false;
        }
    }
    return !PartyStartHP.IsEmpty();
}

void ABattleGameMode::GrantFightDrops(UTrialRunSubsystem &TrialRun)
{
    DroppedLines.Reset();
    const FEnemyKitRollInput Input = EnemyKitRoll::MakeInput(TrialRun.GetActiveTrial(), TrialRun.GetPendingZone());
    if (Input.Pool.IsEmpty() || !Orchestrator.IsValid())
    {
        return;
    }
    const int32 FightSeed = HashCombine(GetTypeHash(TrialRun.GetRunSeed()), GetTypeHash(EnemyKitRoll::MakeEncounterKey(TrialRun.GetPendingEncounterSources())));
    int32 PlayerIndex = 0;
    for (AActor *Member : Orchestrator->GetLocalParty())
    {
        const UCharacterDataComponent *CharComp = Member ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        if (!CharComp || !WoRPlayerBuild::IsPlayerCharacter(CharComp->CharacterData))
        {
            continue;
        }
        // TODO: co-op (D-103): a guest's character gets its drop on the host's copy, kept by B-564's hand-back; unproven with two players.
        FRandomStream Roll(HashCombine(FightSeed, GetTypeHash(BattleGameModeConstants::DROP_SEED_SALT + PlayerIndex++)));
        const FTrialDrop Drop = TrialDrops::Pick(Input.Pool, FightUsed, Input.TrialElement, Input.ZoneRange, Roll);
        UInventoryComponent *Inventory = Member->FindComponentByClass<UInventoryComponent>();
        // Q-570
        bool bNoInventoryNotice = false;
        bool &OldNotice = Inventory ? Inventory->bSuppressDuplicateNotice : bNoInventoryNotice;
        TGuardValue<bool> QuietOldNotice(OldNotice, OldNotice || Cast<UWeaponData>(Drop.Item) != nullptr);
        const bool bGiven = TrialDrops::Grant(Member, Drop);
        UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Drop for %s: %s%s"), *GetNameSafe(Member), *TrialDrops::GetDropString(Drop), bGiven ? TEXT("") : TEXT(" (not given)"));
        if (bGiven)
        {
            DroppedLines.Add(WoRTrialPoolLook::GetDroppedLine(TrialDrops::MakeView(Drop)));
            TrialRun.RecordItemFound(DroppedLines.Last());  // S-98: the hub return summary lists it
            NoteDroppedDuplicate(TrialRun, *CharComp, Inventory, Drop);
        }
        else if (Inventory)
        {
            // Q-570
            USpellData *Spell = Cast<USpellData>(Drop.Item);
            UAbilityData *Ability = Cast<UAbilityData>(Drop.Item);
            const bool bKnown = (Spell && Inventory->HasSpell(Spell)) || (Ability && Inventory->HasAbility(Ability));
            const int32 Essence = bKnown ? TrialDuplicates::ConvertKnownSkill(Member, Cast<USkillDataBase>(Drop.Item)) : 0;
            if (Essence > 0)
            {
                DroppedLines.Add(TrialDuplicates::GetConvertedLine(TrialDrops::MakeView(Drop), Essence));
            }
        }
    }
}

void ABattleGameMode::GrantFirstDefeatPresets(UTrialRunSubsystem &TrialRun)
{
    // TrialPoolDesign §6 (D-225): a boss's first defeat gives one of its always-has pieces too
    UHiddenCounterSubsystem *Counters = GetGameInstance()->GetSubsystem<UHiddenCounterSubsystem>();
    if (!Counters || !Orchestrator.IsValid() || TrialRun.GetPendingRank() != EEncounterRank::Boss)
    {
        return;
    }
    const int32 FightSeed = HashCombine(GetTypeHash(TrialRun.GetRunSeed()), GetTypeHash(EnemyKitRoll::MakeEncounterKey(TrialRun.GetPendingEncounterSources())));
    for (const UCharacterData *Beaten : TrialRun.GetPendingOpposingParty())
    {
        const UBossData *BossData = Beaten ? UBossData::FindFor(Beaten) : nullptr;
        const FName Counter = TrialDrops::GetBossDefeatCounter(BossData);
        if (Counter.IsNone())
        {
            continue;
        }
        if (Counters->Get(Counter, nullptr) > 0)
        {
            Counters->Add(Counter, nullptr);
            UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] %s beaten again (%d times): no first-defeat preset"), *Beaten->GetName(), Counters->Get(Counter, nullptr));
            continue;
        }
        bool bGivenAny = false;
        int32 PlayerIndex = 0;
        for (AActor *Member : Orchestrator->GetLocalParty())
        {
            const UCharacterDataComponent *CharComp = Member ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr;
            // TODO: co-op (D-103): a guest's first defeat is on its own save's counters; the host's record decides for now.
            if (!CharComp || !WoRPlayerBuild::IsPlayerCharacter(CharComp->CharacterData))
            {
                continue;
            }
            FRandomStream Roll(HashCombine(FightSeed, GetTypeHash(BattleGameModeConstants::PRESET_SEED_SALT + PlayerIndex++)));
            const FTrialDrop Preset = TrialDrops::PickPreset(Beaten->EnemyKit, Roll);
            const bool bGiven = TrialDrops::Grant(Member, Preset);
            UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] %s's first defeat: preset for %s: %s%s"), *Beaten->GetName(), *GetNameSafe(Member),
                   *TrialDrops::GetDropString(Preset), bGiven ? TEXT("") : TEXT(" (not given)"));
            if (bGiven)
            {
                bGivenAny = true;
                DroppedLines.Add(WoRTrialPoolLook::GetDroppedLine(TrialDrops::MakeView(Preset)));
                TrialRun.RecordItemFound(DroppedLines.Last());  // S-98: the hub return summary lists it
            }
        }
        // an empty always-has list or a failed grant keeps the first win for a later one
        if (bGivenAny)
        {
            Counters->Add(Counter, nullptr);
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] %s's first defeat gave no preset (empty always-has list?): not recorded"), *Beaten->GetName());
        }
    }
}

void ABattleGameMode::NoteDroppedDuplicate(UTrialRunSubsystem &TrialRun, const UCharacterDataComponent &CharComp, const UInventoryComponent *Inventory,
                                           const FTrialDrop &Drop) const
{
    const UWeaponData *Weapon = Cast<UWeaponData>(Drop.Item);
    if (!Weapon || !Inventory || Inventory->GetWeaponCount() == 0)
    {
        return; // B-530: adapters are no duplicates; crystals stack; evolutions and apparel are a TODO (Q-570)
    }
    FTrialDuplicate Duplicate;
    Duplicate.CharacterKey = UPoolSubsystem::GetCharacterKey(&CharComp);
    Duplicate.NewID = Inventory->GetWeaponAt(Inventory->GetWeaponCount() - 1).PersistentID;
    Duplicate.HeldID = TrialDuplicates::FindHeldWeapon(*Inventory, Weapon, Duplicate.NewID);
    const FPartyMember *Record = CharComp.FindCarriedPartyMember();
    if (!Duplicate.IsSet() || (Record && Record->Picks.bGuest))
    {
        // TODO: co-op (D-103): a guest's duplicate keeps both (Add); its own prompt needs the choice sent to its machine.
        return;
    }
    // S-35 (D-293.7): every drop goes to the inventory, where a run's copy can be converted to Essence; the duplicate prompt is retired.
    // OBSOLETE: the queue (AddPendingDuplicate), TrialDuplicates::OpenNextPrompt and UDuplicateDropWidget stay until Crown's PIE pass.
    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] %s already has a %s: both are kept; Convert to Essence is in the inventory (S-35)"),
           *Duplicate.CharacterKey.ToString(), *Weapon->GetName());
}

bool ABattleGameMode::ShowResults(const FCombatResult &Result)
{
    APlayerController *PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    if (!PC)
    {
        return false;
    }

    UClass *WidgetClass = ResultsWidgetClass.IsNull() ? UCombatResultsWidget::StaticClass()
                                                      : WoRHitchLog::LoadNoted(ResultsWidgetClass, TEXT("results screen"));
    if (!WidgetClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("[BattleGameMode] ResultsWidgetClass unresolved (%s) - skipping results"),
               *ResultsWidgetClass.ToString());
        return false;
    }

    ResultsWidget = CreateWidget<UCombatResultsWidget>(PC, WidgetClass);
    if (!ResultsWidget)
    {
        return false;
    }

    constexpr int32 ResultsZOrder = 100;
    ResultsWidget->AddToViewport(ResultsZOrder);
    ResultsWidget->OnContinue.AddDynamic(this, &ABattleGameMode::HandleResultsContinue);
    ResultsWidget->ShowResult(Result);
    ResultsWidget->SetDroppedLines(DroppedLines);

    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(ResultsWidget->TakeWidget());
    PC->SetInputMode(InputMode);
    PC->SetShowMouseCursor(true);
    return true;
}

void ABattleGameMode::HandleResultsContinue()
{
    if (ResultsWidget)
    {
        ResultsWidget->OnContinue.RemoveDynamic(this, &ABattleGameMode::HandleResultsContinue);
    }
    WoRHitchLog::Note(TEXT("results continue: leaving the fight"));  // S-105
    // S-106: the results fade to black, and the save and the field's load run under it
    const TWeakObjectPtr<ABattleGameMode> WeakThis(this);
    auto Leave = [WeakThis]()
    {
        if (ABattleGameMode *Self = WeakThis.Get())
        {
            if (Self->ResultsWidget)
            {
                Self->ResultsWidget->RemoveFromParent();
                Self->ResultsWidget = nullptr;
            }
            Self->ReturnToTrial();
        }
    };
    UReturnFadeSubsystem *Fade = UReturnFadeSubsystem::Get(this);
    if (!Fade || !Fade->FadeOutThen(Leave))
    {
        Leave();
    }
}

void ABattleGameMode::ReturnToTrial()
{
    UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] Returning to trial"));

    if (UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>())
    {
        // D-155; D-189: beating the boss ends the run with the full payout (the fight's own rank, so a restored flag can't end a later fight)
        const bool bBossJustBeaten = TrialRun->GetPendingRank() == EEncounterRank::Boss && TrialRun->IsRunBossBeaten();
        if (bWipeEndsRun || bBossJustBeaten)
        {
            UE_LOG(LogTemp, Log, TEXT("[BattleGameMode] The run is over (%s): back to the hub"),
                   bWipeEndsRun ? TEXT("out of wipes, D-155") : TEXT("the boss is beaten, D-189"));
            TrialRun->ExitTrialNextTick();
        }
        else
        {
            TrialRun->ExitEncounter();
        }
    }
}
