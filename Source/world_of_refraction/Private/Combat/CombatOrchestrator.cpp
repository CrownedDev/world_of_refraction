// Copyright Epic Games, Inc. All Rights Reserved.

#include "Combat/CombatOrchestrator.h"
#include "Combat/Tier/CombatTier.h"
#include "GameFramework/Pawn.h"
#include "Combat/TurnManager.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Actions/ActionPipsRules.h"
#include "Combat/Actions/ActionPipsText.h"
#include "Combat/TurnRotation.h"
#include "GAS/Abilities/WoRSkillAbilities.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Infusion/InfusionChargeManager.h"
#include "Character/CharacterDataComponent.h"
#include "Character/Forms/CharacterFormSubsystem.h"
#include "Combat/CombatConstants.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Combat/FleeRules.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/CurrencyWallet.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "UI/Combat/CombatHUD.h"
#include "Combat/Camera/CombatCameraDirector.h"
#include "Combat/Presentation/FightEffectPreload.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "Combat/Presentation/ImpactVisualDefaults.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/PlayerController.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Character/CharacterData.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/EAttachedItemKind.h"
#include "Equipment/Durability/DurabilityConstants.h"
#include "Equipment/Durability/CrystalBreak.h"
#include "Inventory/ItemEffectType.h"
#include "Combat/Mechanics/WeatherStateManager.h"
#include "Save/SaveSubsystem.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "Equipment/Crystals/CrystalManager.h"
#include "TimerManager.h"
#include "Combat/CombatControl.h"
#include "Player/RunStateComponent.h"
#include "Party/PartySessionSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Combat/Mechanics/TurnStartEnergy.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "WoRLog.h"

namespace CombatOwnedGearSync
{
	// Q-085
	void WriteActiveLoadoutsToOwned(const TArray<AActor *> &Team)
	{
		for (AActor *Actor : Team)
		{
			if (UInventoryComponent *Inv = Actor ? Actor->FindComponentByClass<UInventoryComponent>() : nullptr)
			{
				Inv->WriteLoadoutToOwned(Inv->ActiveLoadoutIndex);
			}
		}
	}
}

ACombatOrchestrator::ACombatOrchestrator()
{
	PrimaryActorTick.bCanEverTick = false;

	CombatState = ECombatState::Idle;
	CurrentActor = nullptr;
	CurrentTurnNumber = 0;

	TurnManagerRef = nullptr;
	SkillEffectManagerRef = nullptr;
	ActionExecutorRef = nullptr;
	bWaitingForAsyncAction = false;

	CameraDirector = CreateDefaultSubobject<UCombatCameraDirector>(TEXT("CameraDirector"));
}

void ACombatOrchestrator::BeginPlay()
{
	Super::BeginPlay();

	UGameInstance *GI = GetGameInstance();
	if (GI)
	{
		TurnManagerRef = WoRFight::Get<UTurnManager>(GI);
		SkillEffectManagerRef = WoRFight::Get<USkillEffectManager>(GI);
		ActionExecutorRef = WoRFight::Get<UActionExecutor>(GI);
	}

	if (!TurnManagerRef)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Failed to get TurnManager subsystem!"));
	}

	if (!SkillEffectManagerRef)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Failed to get SkillEffectManager subsystem!"));
	}

	if (!ActionExecutorRef)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Failed to get ActionExecutor subsystem!"));
	}
	else
	{
		ActionExecutorRef->OnActionDeferredArmed.AddDynamic(this, &ACombatOrchestrator::HandleActionDeferredArmed);
	}

	AIDecisionManagerRef = WoRFight::Get<UAIDecisionManager>(GI);

	if (!AIDecisionManagerRef)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Failed to get AIDecisionManager subsystem!"));
	}

	if (bAutoStartCombat)
	{
		GetWorld()->GetTimerManager().SetTimerForNextTick([this]()
														  { DebugStartCombatWithLevelActors(); });
	}
}

void ACombatOrchestrator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AIDecisionManagerRef)
	{
		AIDecisionManagerRef->ClearCombatOrchestrator();
	}
	if (UGameInstance *GI = GetGameInstance())
	{
		if (UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(GI))
		{
			Menu->ClearCombatOrchestrator();
		}
	}

	UnbindTurnManagerEvents();
	if (ActionExecutorRef)
	{
		ActionExecutorRef->OnActionDeferredArmed.RemoveDynamic(this, &ACombatOrchestrator::HandleActionDeferredArmed);
	}
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);

	TeardownCombatHUD();

	Super::EndPlay(EndPlayReason);
}

void ACombatOrchestrator::OnCombatStartedUI_Implementation(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty)
{
	UWorld *World = GetWorld();
	APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->GetLocalPlayer())
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] No local player controller - native combat HUD skipped"));
		return;
	}

	if (!CombatHUD)
	{
		CombatHUD = NewObject<UCombatHUD>(this);
	}
	CombatHUD->Build(PC, LocalParty, OpposingParty);
}

void ACombatOrchestrator::TeardownCombatHUD()
{
	if (CombatHUD)
	{
		CombatHUD->Teardown();
	}
}

void ACombatOrchestrator::StartCombat(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty, EAIDifficulty Difficulty)
{
	const EFirstStrike FightFirstStrike = FirstStrike;
	FirstStrike = EFirstStrike::None;

	if (CombatState != ECombatState::Idle)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] StartCombat called while combat already active. Forcing end."));
		ForceEndCombat();
	}

	CombatDifficulty = Difficulty;

	// Q-21
	if (URunStateComponent *Run = URunStateComponent::Find(this); Run && HasAuthority())
	{
		Run->ResetRotation();
	}

	if (AIDecisionManagerRef)
	{
		AIDecisionManagerRef->SetCombatOrchestrator(this);
	}

	if (UGameInstance *GI = GetGameInstance())
	{
		if (UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(GI))
		{
			Menu->SetCombatOrchestrator(this);
		}
	}

	if (!TurnManagerRef)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Cannot start combat - TurnManager not available!"));
	}

	if (LocalParty.Num() == 0 || OpposingParty.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Cannot start combat - empty team(s)!"));
		return;
	}

	if (UBattleRandomSubsystem *BattleRandom = UBattleRandomSubsystem::Get(this))
	{
		BattleRandom->BeginBattle();
	}

	LocalPartyCombatants = LocalParty;
	OpposingPartyCombatants = OpposingParty;

	PendingWorldStatPool = 0;
	PendingLevelDropSources.Reset();
	SelfHealedBosses.Reset();
	BossPhasesSeen.Reset();
	HealHeldBosses.Reset();
	BossTurnDamage.Reset();
	for (const TArray<AActor *> *Team : {&LocalPartyCombatants, &OpposingPartyCombatants})
	{
		for (AActor *Actor : *Team)
		{
			if (UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr)
			{
				CharComp->ClearWaitingActionChanges();  // D-064
				CharComp->SetFightHealCap(0.0f);  // S-79: set again at a boss's turn start, once its rank is known
				CharComp->OnDied.AddUniqueDynamic(this, &ACombatOrchestrator::OnCombatantDied);
			}
		}
	}

	CurrentTurnNumber = 0;
	CurrentActor = nullptr;
	bWaitingForAsyncAction = false;
	bHoldingForBossOpening = false;
	bHoldingForBossCinematic = false;
	bHoldingForArmBeat = false;
	bTurnContinuesAfterAction = false;
	ActorsPastFirstTurn.Reset();
	TurnSpends.Reset();

	SetCombatState(ECombatState::Initializing);

	if (SkillEffectManagerRef)
	{
		SkillEffectManagerRef->ResetForNewCombat();
	}

	PrepareAllLoadoutsForBattle();

	for (const TArray<AActor *> *Team : {&LocalPartyCombatants, &OpposingPartyCombatants})
	{
		for (AActor *Actor : *Team)
		{
			WoRSkillAbilities::GrantLoadoutSkills(Actor);
		}
	}
	WoRFightEntryTiming::Mark(TEXT("loadouts prepared"));

	if (GetWorld() && GetWorld()->GetGameViewport())
	{
		TArray<USkillDataBase *> FightSkills;
		TArray<FSoftObjectPath> FighterPaths;
		for (const TArray<AActor *> *Team : {&LocalPartyCombatants, &OpposingPartyCombatants})
		{
			for (const AActor *Actor : *Team)
			{
				FightSkills.Append(WoRSkillAbilities::GetLoadoutSkills(Actor));
				const UCharacterDataComponent *Comp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
				const UBossPhaseComponent *Boss = Actor ? Actor->FindComponentByClass<UBossPhaseComponent>() : nullptr;
				FighterPaths.Append(WoRFightEffects::GatherFighterPaths(Comp && Comp->CharacterData ? Comp->CharacterData->Cosmetics : nullptr,
																		Boss ? Boss->GetBossData() : nullptr));
			}
		}
		TArray<FSoftObjectPath> PreloadPaths = WoRFightEffects::GatherPaths(FightSkills, UImpactVisualDefaults::Get());
		for (const FSoftObjectPath &Path : FighterPaths)
		{
			PreloadPaths.AddUnique(Path);
		}
		FightEffectsHandle = WoRFightEffects::Preload(PreloadPaths, GetWorld());
		WoRFightEntryTiming::Mark(TEXT("effect preload requested"));
	}

	if (UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(this))
	{
		FVector ArenaCenter = GetActorLocation();

		// D-042, D-134
		const UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
		TArray<FGridStartPreference> LocalPreferences;
		for (AActor *Member : LocalPartyCombatants)
		{
			FGridStartPreference &Preference = LocalPreferences.AddDefaulted_GetRef();
			const UCharacterDataComponent *Comp = Member ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr;
			const int32 Slot = PartySession && Comp ? PartySession->GetMemberSlotOf(Comp) : INDEX_NONE;
			ECombatRow Row;
			int32 Column;
			if (Slot != INDEX_NONE && PartySession->GetMemberFormation(Slot, Row, Column))
			{
				Preference = FGridStartPreference::RowOnly(Row); // the column is OBSOLETE (B-342)
			}
		}
		TArray<FGridStartPreference> OpposingPreferences;
		for (AActor *Enemy : OpposingPartyCombatants)
		{
			OpposingPreferences.Add(FGridStartPreference::RowOnly(GetPlaceholderEnemyStartRow(Enemy)));
		}
		Grid->AssignTeamWithPreferences(LocalPartyCombatants, 0, LocalPreferences);
		Grid->AssignTeamWithPreferences(OpposingPartyCombatants, 1, OpposingPreferences);
		Grid->PlaceAllActors(ArenaCenter);
		Grid->UpdateAllActorFacing(ArenaCenter);

		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Grid positions assigned and actors placed"));
	}

	if (UWeatherStateManager *WeatherManager = WoRFight::Get<UWeatherStateManager>(this))
	{
		WeatherManager->InitialiseLeaders(LocalPartyCombatants, OpposingPartyCombatants);
	}

	if (UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(this))
	{
		Executor->SetArenaCenter(GetActorLocation());
	}

	if (!TurnManagerRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] TurnManager not available - grid positioned but turns won't advance"));
		return;
	}

	TurnManagerRef->EndCombat();

	BindTurnManagerEvents();

	UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Starting combat: LocalParty (%d) vs OpposingParty (%d)"),
		   LocalParty.Num(), OpposingParty.Num());

	SetCombatState(ECombatState::InProgress);

	if (CameraDirector)
	{
		CameraDirector->OnBossCinematicFinished.AddUniqueDynamic(this, &ACombatOrchestrator::HandleBossCinematicFinished);
		CameraDirector->OnCinematicHudHidden.AddUniqueDynamic(this, &ACombatOrchestrator::HandleCinematicHudHidden);
		CameraDirector->OnTurnStartHoldEnded.AddUniqueDynamic(this, &ACombatOrchestrator::HandleTurnStartHoldEnded);
		CameraDirector->BeginCombat(LocalParty, OpposingParty, ActionExecutorRef);
	}
	WoRFightEntryTiming::Mark(TEXT("grid, weather and camera set"));

	// Q-170
	for (const TArray<AActor *> *Team : {&LocalPartyCombatants, &OpposingPartyCombatants})
	{
		for (AActor *Actor : *Team)
		{
			if (UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr)
			{
				CharComp->ResetActionsForFight();
			}
		}
	}

	const int32 OpeningTeam = FightFirstStrike == EFirstStrike::Party   ? TurnManagerTeams::LOCAL_TEAM_INDEX
							: FightFirstStrike == EFirstStrike::Enemy ? TurnManagerTeams::OPPOSING_TEAM_INDEX
																 : INDEX_NONE;
	PendingOpeningTeam = OpeningTeam;
	const bool bWasWaitingForAsyncAction = bWaitingForAsyncAction;
	bHoldingForBossOpening = true;
	bWaitingForAsyncAction = true;
	AActor *const *RankedEntrance = OpposingPartyCombatants.FindByPredicate(
		[this](const AActor *Enemy) { return Enemy && FCombatCameraRules::HasCodeEntrance(GetEnemyRank(Enemy)); });  // S-92
	if (CameraDirector && CameraDirector->PlayBossOpening(RankedEntrance ? *RankedEntrance : nullptr))
	{
		if (bHoldingForBossOpening)
		{
			UE_LOG(LogWoRCombat, Log, TEXT("[CombatOrchestrator] Turn 1 waits for the boss's opening cinematic"));
		}
		return;
	}
	bHoldingForBossOpening = false;
	bWaitingForAsyncAction = bWasWaitingForAsyncAction;
	BeginFirstTurn(OpeningTeam);
}

void ACombatOrchestrator::BeginFirstTurn(int32 OpeningTeam)
{
	TurnManagerRef->InitializeCombat(LocalPartyCombatants, OpposingPartyCombatants, OpeningTeam);

	WoRFightEntryTiming::Mark(TEXT("turn order built"));
	if (CombatState == ECombatState::InProgress)
	{
		OnCombatStartedUI(LocalPartyCombatants, OpposingPartyCombatants);
		WoRFightEntryTiming::Mark(TEXT("combat HUD built"));
	}
}

void ACombatOrchestrator::HandleBossCinematicFinished(EBossCinematicKind Kind)
{
	const bool bOpening = bHoldingForBossOpening;
	const bool bHeldRequest = bHoldingForBossCinematic || bHoldingForArmBeat;  // S-107b: a cinematic that cut an arm beat releases its hold
	bHoldingForBossOpening = false;
	bHoldingForBossCinematic = false;
	bHoldingForArmBeat = false;
	if (CombatState != ECombatState::InProgress || (!bOpening && !bHeldRequest))
	{
		return;
	}
	bWaitingForAsyncAction = false;
	const bool bHeldRitualFire = !bOpening && TurnManagerRef && TurnManagerRef->GetCurrentTurnType() == ETurnType::Execution;
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatOrchestrator] %s cinematic ended: %s"), *UEnum::GetValueAsString(Kind),
		   bOpening ? TEXT("turn 1 starts") : bHeldRitualFire ? TEXT("the held ritual fires") : TEXT("the held action request goes out"));
	if (bOpening)
	{
		BeginFirstTurn(PendingOpeningTeam);
	}
	else if (bHeldRitualFire)
	{
		FireScheduledExecution();
	}
	else if (CurrentActor)
	{
		RequestActionFromActor(CurrentActor);
	}
}

void ACombatOrchestrator::HandleCinematicHudHidden(bool bHudHidden)
{
	if (CombatHUD)
	{
		CombatHUD->SetHiddenForCinematic(bHudHidden);
	}
	if (!bHudHidden && bHoldingForArmBeat && GetWorld())
	{
		// S-107b: next tick, after the camera has handed the turn over (the menu must open on the new actor)
		GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ACombatOrchestrator::SendHeldArmBeatRequest);
	}
}

void ACombatOrchestrator::HandleTurnStartHoldEnded()
{
	if (bHoldingForArmBeat && GetWorld())
	{
		// next tick, as for the arm beat: the camera has just handed the turn over
		GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ACombatOrchestrator::SendHeldArmBeatRequest);
	}
}

void ACombatOrchestrator::SendHeldArmBeatRequest()
{
	// a boss cinematic that cut the beat sends it when it ends (HandleBossCinematicFinished)
	if (!bHoldingForArmBeat ||
		(CameraDirector && (CameraDirector->IsBossCinematicPlaying() || CameraDirector->IsArmBeatHidingHud() || CameraDirector->IsTurnStartHeld())))
	{
		return;
	}
	bHoldingForArmBeat = false;
	if (CombatState == ECombatState::InProgress && CurrentActor)
	{
		bWaitingForAsyncAction = false;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatOrchestrator] Camera hold over: %s's held action request goes out"), *CurrentActor->GetName());
		RequestActionFromActor(CurrentActor);
	}
}

void ACombatOrchestrator::ForceEndCombat(ECombatState ForcedState)
{
	StopIdleTurnClock();
	IdleTakenActor.Reset();
	if (CombatState == ECombatState::Idle)
		return;

	UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Force ending combat with state %d"), (int32)ForcedState);

	TeardownCombatHUD();

	FinishCombat(ForcedState, /*bTurnManagerEnded=*/false);
}

void ACombatOrchestrator::FinishCombat(ECombatState Result, bool bTurnManagerEnded)
{
	// Q-246
	UnbindTurnManagerEvents();

	if (SkillEffectManagerRef && bTurnManagerEnded)
	{
		SkillEffectManagerRef->ClearAllEffects();
	}

	// ER-35, Q-115b
	const bool bPractice = UTrialRunSubsystem::IsPracticeFight(this);
	if (!bPractice && (Result == ECombatState::Victory || Result == ECombatState::Defeat))
	{
		ApplyBetweenCombatCrystalDestruction();
		// Q-096
		UTrialRunSubsystem *TrialRun = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
		if (TrialRun && HasAuthority())
		{
			TrialRun->RefreshPayoutMultiplier(LocalPartyCombatants);
		}
		ApplyBetweenCombatRepair();
	}

	if (!bPractice)
	{
		CombatOwnedGearSync::WriteActiveLoadoutsToOwned(LocalPartyCombatants);
	}

	if (!bPractice && Result == ECombatState::Victory)
	{
		if (UCharacterFormSubsystem *Forms = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCharacterFormSubsystem>() : nullptr)
		{
			Forms->RecordFightWon(LocalPartyCombatants);
		}
	}

	if (!bTurnManagerEnded && TurnManagerRef)
	{
		TurnManagerRef->EndCombat();
	}

	SetCombatState(Result);

	FCombatResult CombatResult = BuildCombatResult();
	OnCombatResultReady.Broadcast(CombatResult);

	if (Result == ECombatState::Victory && PendingWorldStatPool > 0)
	{
		OnWorldStatDraftReady.Broadcast(PendingWorldStatPool);
	}
	// D-102, Q-223, Q-223b
	int32 LevelDrops = 0;
	UTrialRunSubsystem *LevelDropRun = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (Result == ECombatState::Victory && LevelDropRun && LevelDropRun->IsRunActive())
	{
		for (const AActor *Member : LocalPartyCombatants)
		{
			const UCharacterDataComponent *MemberData = Member ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr;
			// Q-360c
			const FName MemberKey = UPoolSubsystem::GetCharacterKey(MemberData);
			if (MemberKey.IsNone() || !MemberData->FindCarriedPartyMember())
			{
				continue;
			}
			int32 MemberDrops = 0;
			for (const TPair<EItemTier, EEncounterRank> &Source : PendingLevelDropSources)
			{
				MemberDrops += TrialGate::RollLevelDrops(this, Source.Key, Source.Value);
			}
			LevelDropRun->AddUnspentLevels(MemberKey, MemberDrops);
			LevelDrops += MemberDrops;
		}
	}
	PendingLevelDropSources.Reset();
	if (LevelDrops > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] The win dropped %d pillar level(s) across the party"), LevelDrops);
		OnLevelDropsReady.Broadcast(LevelDrops);
	}

	// D-064
	for (const TArray<AActor *> *Team : {&LocalPartyCombatants, &OpposingPartyCombatants})
	{
		for (AActor *Actor : *Team)
		{
			if (UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr)
			{
				CharComp->ClearWaitingActionChanges();
			}
		}
	}

	ReleaseCombatResources();

	LocalPartyCombatants.Empty();
	OpposingPartyCombatants.Empty();
	CurrentActor = nullptr;
	CurrentTurnNumber = 0;
	bWaitingForAsyncAction = false;
	DeferredPayloads.Empty();

	SetCombatState(ECombatState::Idle);
}

void ACombatOrchestrator::ReleaseCombatResources()
{
	if (FightEffectsHandle.IsValid())
	{
		FightEffectsHandle->ReleaseHandle();
		FightEffectsHandle.Reset();
	}
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
		World->GetTimerManager().ClearTimer(KillShotHoldTimer);
	}
	LastEnemyDown.Reset();

	UnbindTurnManagerEvents();

	for (AActor *Member : LocalPartyCombatants)
	{
		CombatControl::SetPlayerDriven(Member, false);
	}

	if (CameraDirector)
	{
		CameraDirector->EndCombat();
	}

	UGameInstance *GI = GetGameInstance();

	for (const TArray<AActor *> *Team : {&LocalPartyCombatants, &OpposingPartyCombatants})
	{
		for (AActor *Actor : *Team)
		{
			if (IsValid(Actor))
			{
				WoRSkillAbilities::ClearSkills(Actor);
			}
		}
	}

	if (ActionExecutorRef)
	{
		ActionExecutorRef->ResetForCombat();
	}
	if (UDefenseSystem *Defense = WoRFight::Get<UDefenseSystem>(GI))
	{
		Defense->ResetForCombat();
	}
	if (UInfusionChargeManager *Infusion = WoRFight::Get<UInfusionChargeManager>(GI))
	{
		Infusion->ResetForCombat();
	}

	if (UWeatherStateManager *WeatherManager = WoRFight::Get<UWeatherStateManager>(GI))
	{
		WeatherManager->EndCombat();
	}

	if (SkillEffectManagerRef)
	{
		SkillEffectManagerRef->ClearAllEffects();
		SkillEffectManagerRef->ResetForNewCombat();
	}

	UStatusBuildupManager *BuildupManager = WoRFight::Get<UStatusBuildupManager>(GI);
	for (const TArray<AActor *> *Team : {&LocalPartyCombatants, &OpposingPartyCombatants})
	{
		for (AActor *Actor : *Team)
		{
			if (!IsValid(Actor))
			{
				continue;
			}
			if (BuildupManager)
			{
				BuildupManager->ResetStatusBar(Actor);
			}
			if (UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>())
			{
				CharComp->OnDied.RemoveDynamic(this, &ACombatOrchestrator::OnCombatantDied);
			}
		}
	}

	if (BuildupManager)
	{
		BuildupManager->ResetForCombat();
	}

	ConsumeAllUsedItems();

	if (UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(GI))
	{
		Grid->ClearAllPositions();
	}

	if (AIDecisionManagerRef)
	{
		AIDecisionManagerRef->ClearCombatOrchestrator();
	}
	if (UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(GI))
	{
		Menu->ClearCombatOrchestrator();
	}

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Combat resources released"));
}

void ACombatOrchestrator::SubmitActionAsync(const FAction &Action)
{
	StopIdleTurnClock();
	if (WoRHitchLog::IsOn())
	{
		WoRHitchLog::Note(FString::Printf(TEXT("action %s by %s"), *Action.GetActionName(), *GetNameSafe(CurrentActor)));
	}
	FString InvalidReason;
	if (StartActionAsync(Action, InvalidReason) || InvalidReason.IsEmpty())
	{
		return;
	}

	// Never strand the turn: the auto-advance timer is already cleared and the caller (AI timer / menu click) has no return value to recover with.
	AActor *Actor = CurrentActor;
	if (IsActorAIControlled(Actor) || IsAIFinishingIdleTurn(Actor))
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] %s AI action invalid (%s) - passing turn"),
			   *Actor->GetName(), *InvalidReason);
		OnActionCompleted();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] %s action invalid (%s) - re-requesting"),
			   *Actor->GetName(), *InvalidReason);
		RequestActionFromActor(Actor);
	}
}

bool ACombatOrchestrator::StartActionAsync(const FAction &Action, FString &OutInvalidReason)
{
	OutInvalidReason.Reset();

	if (CombatState != ECombatState::InProgress)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] Action submitted but combat not in progress"));
		return false;
	}

	if (!CurrentActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] Action submitted with no current actor"));
		return false;
	}

	if (!ActionExecutorRef)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] ActionExecutor not available!"));
		return false;
	}

	if (bWaitingForAsyncAction)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] Already waiting for async action to complete"));
		return false;
	}

	if (Action.ActionType == EActionType::EndTurn)
	{
		EndTurnByChoice();
		return true;
	}

	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);

	const FActionValidationResult Validation = ActionExecutorRef->ValidateAction(CurrentActor, Action);
	if (!Validation.bIsValid)
	{
		OutInvalidReason = Validation.ErrorMessage.IsEmpty() ? FString(TEXT("invalid action")) : Validation.ErrorMessage;
		return false;
	}

	if (Action.ActionType == EActionType::Flee)
	{
		const FText FleeRefused = GetFleeRefusedReason(CurrentActor);
		if (!FleeRefused.IsEmpty())
		{
			OutInvalidReason = FleeRefused.ToString();
			return false;
		}
	}

	if (!PayActionCost(Action, OutInvalidReason))
	{
		return false;
	}

	if (Action.ActionType == EActionType::Flee)
	{
		bWaitingForAsyncAction = true;
		BeginFlee();
		return true;
	}

	bWaitingForAsyncAction = true;

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] %s executing %s asynchronously..."),
		   *CurrentActor->GetName(), *Action.GetActionName());

	const FOnActionComplete OnComplete = FOnActionComplete::CreateUObject(this, &ACombatOrchestrator::HandleAsyncActionCompleted);
	if (!WoRSkillAbilities::TryExecuteThroughAbility(CurrentActor, Action, OnComplete))
	{
		ActionExecutorRef->ExecuteActionAsync(CurrentActor, Action, OnComplete);
	}
	return true;
}

FText ACombatOrchestrator::GetFleeRefusedReason(AActor *Actor) const
{
	if (CombatState != ECombatState::InProgress)
	{
		return NSLOCTEXT("CombatOrchestrator", "FleeNoFight", "There is no fight to flee.");
	}
	if (!Actor || !LocalPartyCombatants.Contains(Actor))
	{
		return NSLOCTEXT("CombatOrchestrator", "FleeNotParty", "Only your party can flee.");
	}
	if (!FleeRules::CanFleeRank(EncounterRank))
	{
		return NSLOCTEXT("CombatOrchestrator", "FleeBoss", "You can't flee this fight.");
	}
	return FText::GetEmpty();
}

namespace
{
	// D-096
	constexpr int32 ORCHESTRATOR_ROW_STEP = 1;

	// D-096, D-134
	FCombatGridPosition OrchestratorStepTarget(const FCombatGridPosition &From, bool bForward)
	{
		FCombatGridPosition Target = From;
		Target.Row = CombatRowHelpers::GetRowFromIndex(From.GetRowIndex() + (bForward ? ORCHESTRATOR_ROW_STEP : -ORCHESTRATOR_ROW_STEP));
		return Target;
	}
}

FText ACombatOrchestrator::GetRowEdgeRefusal(ECombatRow Row, bool bForward)
{
	if (bForward && Row == ECombatRow::Front)
	{
		return NSLOCTEXT("CombatOrchestrator", "RowAtFront", "Already in the front row.");
	}
	if (!bForward && Row == ECombatRow::Back)
	{
		return NSLOCTEXT("CombatOrchestrator", "RowAtBack", "Already in the back row.");
	}
	return FText::GetEmpty();
}

FText ACombatOrchestrator::GetRowMoveRefusedReason(AActor *Actor, bool bForward) const
{
	FCombatGridPosition Position;
	if (const FText Refusal = GetRowMoveTurnRefusal(Actor, Position); !Refusal.IsEmpty())
	{
		return Refusal;
	}
	if (const FText Edge = GetRowEdgeRefusal(Position.Row, bForward); !Edge.IsEmpty())
	{
		return Edge;
	}
	// D-134, Q-180
	FCombatGridPosition FreeSlot;
	const UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(this);
	if (!Grid->FindFreeSlotInRow(Position.TeamIndex, OrchestratorStepTarget(Position, bForward).Row, FreeSlot))
	{
		return NSLOCTEXT("CombatOrchestrator", "RowFull", "That row is full.");
	}
	return FText::GetEmpty();
}

FText ACombatOrchestrator::GetMoveToRowRefusedReason(AActor *Actor, ECombatRow Row) const
{
	FCombatGridPosition Position;
	if (const FText Refusal = GetRowMoveTurnRefusal(Actor, Position); !Refusal.IsEmpty())
	{
		return Refusal;
	}
	if (Position.Row == Row)
	{
		return NSLOCTEXT("CombatOrchestrator", "RowAlreadyThere", "Already in that row.");
	}
	FCombatGridPosition FreeSlot;
	if (!WoRFight::Get<UCombatGridSubsystem>(this)->FindFreeSlotInRow(Position.TeamIndex, Row, FreeSlot))
	{
		return NSLOCTEXT("CombatOrchestrator", "RowFull", "That row is full.");
	}
	return FText::GetEmpty();
}

FText ACombatOrchestrator::GetRowMoveTurnRefusal(AActor *Actor, FCombatGridPosition &OutPosition) const
{
	if (CombatState != ECombatState::InProgress)
	{
		return NSLOCTEXT("CombatOrchestrator", "RowNoFight", "There is no fight.");
	}
	if (!Actor || Actor != CurrentActor)
	{
		return NSLOCTEXT("CombatOrchestrator", "RowNotTurn", "Only on your turn.");
	}
	if (SkillEffectManagerRef && SkillEffectManagerRef->IsStunned(Actor))
	{
		return NSLOCTEXT("CombatOrchestrator", "RowStunned", "Can't move while stunned.");
	}
	if (bRowMoveUsedThisTurn)
	{
		return NSLOCTEXT("CombatOrchestrator", "RowUsed", "Already moved this turn.");
	}
	// D-282
	if (const UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>())
	{
		FText Refusal = ActionPipsText::GetPositionRefusedReason(CharComp->GetTurnActionUse());
		if (Refusal.IsEmpty())
		{
			Refusal = ActionPipsText::GetCostRefusedReason(ActionPipsConstants::POSITION_COST, CharComp->CurrentActions, CharComp->GetMaxActions());
		}
		if (!Refusal.IsEmpty())
		{
			return Refusal;
		}
	}
	const UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(this);
	if (!Grid || !Grid->GetActorPosition(Actor, OutPosition))
	{
		return NSLOCTEXT("CombatOrchestrator", "RowNoGrid", "Not on the battle grid.");
	}
	return FText::GetEmpty();
}

bool ACombatOrchestrator::TryMoveRow(AActor *Actor, bool bForward, FText &OutRefusedReason)
{
	OutRefusedReason = GetRowMoveRefusedReason(Actor, bForward);
	if (!OutRefusedReason.IsEmpty())
	{
		return false;
	}
	FCombatGridPosition Position;
	WoRFight::Get<UCombatGridSubsystem>(this)->GetActorPosition(Actor, Position);
	return TryMoveToRow(Actor, OrchestratorStepTarget(Position, bForward).Row, OutRefusedReason);
}

bool ACombatOrchestrator::TryMoveToRow(AActor *Actor, ECombatRow Row, FText &OutRefusedReason)
{
	OutRefusedReason = GetMoveToRowRefusedReason(Actor, Row);
	if (!OutRefusedReason.IsEmpty())
	{
		return false;
	}
	if (!WoRFight::Get<UCombatGridSubsystem>(this)->MoveActorToRow(Actor, Row, GetActorLocation()))
	{
		OutRefusedReason = NSLOCTEXT("CombatOrchestrator", "RowBlocked", "Can't move there.");
		return false;
	}
	bRowMoveUsedThisTurn = true;
	if (UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>())
	{
		CharComp->SpendActions(ActionPipsConstants::POSITION_COST);  // D-282
		CharComp->NotePositionUsed();
		TurnSpends.Add(FString::Printf(TEXT("Position -%d"), ActionPipsConstants::POSITION_COST));
	}
	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] %s moved to the %s row"), *Actor->GetName(),
		   *CombatRowHelpers::GetRowName(Row));
	const auto MoveLeftNothing = [](const AActor *Mover)
	{
		const UCharacterDataComponent *Data = Mover ? Mover->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		return Data && (Data->CurrentActions <= 0 || !ActionPipsRules::CanActMore(Data->CurrentActions, Data->GetTurnActionUse()));
	};
	if (MoveLeftNothing(Actor))
	{
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, MoveLeftNothing, Mover = TWeakObjectPtr<AActor>(Actor)]()
		{
			if (Mover.IsValid() && CurrentActor == Mover.Get() && !bWaitingForAsyncAction && MoveLeftNothing(Mover.Get()))
			{
				EndTurnByChoice();
			}
		}));
	}
	return true;
}

void ACombatOrchestrator::BeginFlee()
{
	// D-046
	int32 TotalGoldLost = 0;
	TSet<UCurrencyComponent *> ChargedWallets;
	const bool bPractice = UTrialRunSubsystem::IsPracticeFight(this);
	for (AActor *Member : bPractice ? TArray<AActor *>() : LocalPartyCombatants)
	{
		UCurrencyComponent *Currency = CurrencyWallet::FindFor(Member);
		if (!Currency || ChargedWallets.Contains(Currency))
		{
			continue;
		}
		ChargedWallets.Add(Currency);
		const int32 Lost = FleeRules::GoldLost(Currency->GetBalance(ECurrencyType::Gold));
		if (Lost > 0 && Currency->Spend(ECurrencyType::Gold, Lost))
		{
			TotalGoldLost += Lost;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] %s fled the fight - party lost %d Gold"),
		   *GetNameSafe(CurrentActor), TotalGoldLost);

	FActionResult Result;
	Result.Executor = CurrentActor;
	Result.ActionType = EActionType::Flee;
	Result.bSuccess = true;
	OnActionExecuted.Broadcast(CurrentActor, Result);

	GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		ForceEndCombat(ECombatState::Fled);
	}));
}

FActionValidationResult ACombatOrchestrator::ValidateAction(const FAction &Action) const
{
	if (!ActionExecutorRef)
	{
		return FActionValidationResult(false, TEXT("ActionExecutor not available"));
	}

	AActor *Actor = CurrentActor;
	if (!Actor)
	{
		return FActionValidationResult(false, TEXT("No current actor"));
	}

	FActionValidationResult Result = ActionExecutorRef->ValidateAction(CurrentActor, Action);
	if (Result.bIsValid)
	{
		const FText CostRefusal = GetActionCostRefusedReason(Actor, Action);
		if (!CostRefusal.IsEmpty())
		{
			return FActionValidationResult(false, CostRefusal.ToString(), Result.EnergyCost);
		}
	}
	return Result;
}

void ACombatOrchestrator::HandleAsyncActionCompleted(const FActionResult &Result)
{
	bWaitingForAsyncAction = false;

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Async action completed: %s (Damage: %d, Healing: %d)"),
		   Result.bSuccess ? TEXT("SUCCESS") : TEXT("FAILED"),
		   Result.TotalDamageDealt,
		   Result.TotalHealingDone);
	if (CurrentActor)
	{
		OnActionExecuted.Broadcast(CurrentActor, Result);
	}

	OnActionCompleted();
}

void ACombatOrchestrator::OnActionCompleted()
{
	if (bWaitingForAsyncAction)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] OnActionCompleted ignored - waiting for async action"));
		return;
	}

	if (CombatState != ECombatState::InProgress)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] OnActionCompleted called but combat not in progress"));
		return;
	}

	if (IsHoldingKillShot())
	{
		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] OnActionCompleted ignored - the kill shot is holding"));
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);

	// Q-170c
	const bool bActionKeepsTurn = bTurnContinuesAfterAction;
	bTurnContinuesAfterAction = false;
	if (bActionKeepsTurn && CanContinueTurn(CurrentActor))
	{
		const ECombatState MidTurnWinState = CheckWinCondition();
		if (MidTurnWinState != ECombatState::InProgress)
		{
			UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Win condition met mid-turn: %d"), (int32)MidTurnWinState);
			if (MidTurnWinState == ECombatState::Victory && StartKillShotHold())
			{
				return;
			}
			FinishCombat(MidTurnWinState, /*bTurnManagerEnded=*/false);
			return;
		}
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatOrchestrator] %s acts again: %s"), *CurrentActor->GetName(), *GetTurnSpendsString());
		RequestActionFromActor(CurrentActor);
		return;
	}

	ExpireBonusActionsAtTurnEnd(CurrentActor);

	ProcessEndOfTurnEffects(CurrentActor);

	ECombatState WinState = CheckWinCondition();
	if (WinState != ECombatState::InProgress)
	{
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Win condition met: %d"), (int32)WinState);

		if (WinState == ECombatState::Victory && StartKillShotHold())
		{
			return;
		}
		FinishCombat(WinState, /*bTurnManagerEnded=*/false);
		return;
	}

	TurnManagerRef->AdvanceToNextTurn();
}

bool ACombatOrchestrator::StartKillShotHold()
{
	AActor *Victim = LastEnemyDown.Get();
	UWorld *World = GetWorld();
	if (!CameraDirector || !Victim || !World)
	{
		return false;
	}
	const float HoldSeconds = CameraDirector->PlayKillShot(Victim, GetEnemyRank(Victim));
	if (HoldSeconds <= 0.0f)
	{
		return false;
	}
	bWaitingForAsyncAction = true;
	World->GetTimerManager().SetTimer(KillShotHoldTimer, this, &ACombatOrchestrator::FinishKillShotHold, HoldSeconds, false);
	return true;
}

void ACombatOrchestrator::FinishKillShotHold()
{
	KillShotHoldTimer.Invalidate();
	if (CombatState != ECombatState::InProgress)
	{
		return;
	}
	FinishCombat(ECombatState::Victory, /*bTurnManagerEnded=*/false);
}

bool ACombatOrchestrator::IsHoldingKillShot() const
{
	const UWorld *World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(KillShotHoldTimer);
}

static int32 GetReachedBossPhases(const AActor *Boss)
{
	const UBossPhaseComponent *Phases = Boss ? Boss->FindComponentByClass<UBossPhaseComponent>() : nullptr;
	return Phases ? Phases->GetReachedPhaseCount() : 0;
}

bool ACombatOrchestrator::IsBossHealHeld(const AActor *Enemy) const
{
	// a phase reached since the boss's last turn start (mid-turn, or by a handler after this one) holds it too
	return HealHeldBosses.Contains(Enemy) || GetReachedBossPhases(Enemy) != BossPhasesSeen.FindRef(Enemy);
}

bool ACombatOrchestrator::CanSelfHeal(const AActor *Enemy) const
{
	return !IsBossEnemy(Enemy) || (!SelfHealedBosses.Contains(Enemy) && !IsBossHealHeld(Enemy));
}

bool ACombatOrchestrator::HasArmedSkill(const AActor *Caster) const
{
	for (const TPair<int32, FDeferredActivation> &Payload : DeferredPayloads)
	{
		if (Caster && Payload.Value.Caster == Caster)
		{
			return true;
		}
	}
	return false;
}

TArray<FDeferredActivation> ACombatOrchestrator::GetArmedHitsLandingBeforeNextTurn(const AActor *Target) const
{
	TArray<FDeferredActivation> Landing;
	if (!Target || !TurnManagerRef || DeferredPayloads.IsEmpty())
	{
		return Landing;
	}
	const TArray<AActor *> Foes = GetLivingEnemies(const_cast<AActor *>(Target));
	for (const FPreviewTurnEntry &Turn : TurnManagerRef->PreviewTurnOrder(CombatConstants::TURN_BELT_HORIZON))
	{
		if (Turn.Type == ETurnType::Normal && Turn.Actor == Target)
		{
			break;  // its next turn ends its Defend before anything later lands
		}
		const FDeferredActivation *Armed = Turn.Type == ETurnType::Execution ? DeferredPayloads.Find(Turn.PayloadId) : nullptr;
		const USkillDataBase *Skill = Armed ? WoRSkillAbilities::GetActionSkill(Armed->Action) : nullptr;
		const bool bAtAllFoes = Skill && Skill->TargetType == ETargetType::Enemy && Skill->TargetCount == ETargetCount::All;
		if (Armed && Foes.Contains(Armed->Caster) && (bAtAllFoes || Armed->Action.Targets.Contains(Target)))
		{
			Landing.Add(*Armed);
		}
	}
	return Landing;
}

void ACombatOrchestrator::NoteBossTurnStart(AActor *Actor)
{
	BossTurnDamage.Reset();
	if (!IsBossEnemy(Actor))
	{
		return;
	}
	if (UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>())
	{
		CharComp->SetFightHealCap(CombatConstants::BOSS_HEAL_CAP_SHARE);
	}
	const int32 Reached = GetReachedBossPhases(Actor);
	if (Reached != BossPhasesSeen.FindRef(Actor))
	{
		BossPhasesSeen.Add(Actor, Reached);
		HealHeldBosses.Add(Actor);
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] %s is on its first turn of phase %d: no self-heal this turn (S-79)"), *Actor->GetName(), Reached);
	}
	else
	{
		HealHeldBosses.Remove(Actor);
	}
}

int32 ACombatOrchestrator::CapBossTurnDamage(const AActor *Attacker, const AActor *Target, int32 Damage, int32 TargetMaxHP)
{
	const bool bOwnSide = OpposingPartyCombatants.ContainsByPredicate([Target](const AActor *Each) { return Each == Target; });
	if (Damage <= 0 || !Target || TargetMaxHP <= 0 || bOwnSide || !IsBossEnemy(Attacker))
	{
		return Damage;
	}
	const int32 Cap = FMath::Max(1, FMath::FloorToInt(TargetMaxHP * CombatConstants::BOSS_TURN_DAMAGE_CAP_SHARE));
	int32 &Taken = BossTurnDamage.FindOrAdd(Target);
	const int32 Allowed = FMath::Clamp(Cap - Taken, 0, Damage);
	Taken += Allowed;
	if (Allowed < Damage)
	{
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] %s's hit on %s held to %d of %d: the boss turn cap is %d (%.0f%% of max HP, S-79)"),
			   *Attacker->GetName(), *Target->GetName(), Allowed, Damage, Cap, CombatConstants::BOSS_TURN_DAMAGE_CAP_SHARE * 100.0f);
	}
	return Allowed;
}

void ACombatOrchestrator::HandleTurnStarted(AActor *Actor, int32 TurnNumber)
{
	CurrentActor = Actor;
	CurrentTurnNumber = TurnNumber;
	bTurnContinuesAfterAction = false;
	TurnSpends.Reset();
	NoteBossTurnStart(Actor);
	if (WoRHitchLog::IsOn())
	{
		WoRHitchLog::Note(FString::Printf(TEXT("turn %d starts: %s"), TurnNumber, *GetNameSafe(Actor)));
	}

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Turn %d started: %s"),
		   TurnNumber, *Actor->GetName());

	// Q-044d
	if (TurnManagerRef && TurnManagerRef->GetCurrentTurnType() == ETurnType::Execution)
	{
		ProcessStartOfTurnEffects(CurrentActor);
		ProcessBrokenDarknessOverflow(CurrentActor);
		if (!IsActorAlive(CurrentActor))
		{
			UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] %s died at its Execution turn start, ritual dropped"),
				   *CurrentActor->GetName());
			DeferredPayloads.Remove(TurnManagerRef->GetCurrentTurnPayloadId());
			OnActionCompleted();
			return;
		}
		UWorld *World = GetWorld();
		if (!World)
		{
			FireScheduledExecution();
			return;
		}
		bWaitingForAsyncAction = true;
		const int32 FireTurn = CurrentTurnNumber;
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, FireTurn]()
		{
			if (CombatState != ECombatState::InProgress || CurrentTurnNumber != FireTurn || !TurnManagerRef ||
				TurnManagerRef->GetCurrentTurnType() != ETurnType::Execution)
			{
				return;
			}
			bWaitingForAsyncAction = false;
			FireScheduledExecution();
		}));
		return;
	}

	ProceedWithTurnStart();
}

void ACombatOrchestrator::ProceedWithTurnStart()
{
	IdleTakenActor.Reset();
	StopIdleTurnClock();
	// ET-19
	if (ULoadoutComponent *Loadout = CurrentActor ? CurrentActor->FindComponentByClass<ULoadoutComponent>() : nullptr)
	{
		Loadout->ResetTurnSwitch();
	}
	bRowMoveUsedThisTurn = false;  // D-096

	ProcessStartOfTurnEffects(CurrentActor);

	ProcessBrokenDarknessOverflow(CurrentActor);

	if (!IsActorAlive(CurrentActor))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] %s died at turn start, skipping action"),
			   *CurrentActor->GetName());
		OnActionCompleted();
		return;
	}

	// D-088
	if (!BeginTurnActions(CurrentActor))
	{
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatOrchestrator] %s has no actions: turn skipped"), *CurrentActor->GetName());
		// TODO: B-170e: show "No actions" on the HUD (an FText in the shared turn words, D-062).
		OnActionCompleted();
		return;
	}

	// S-122b review: a request held for the last turn is moot; the camera can end that hold inside the broadcast below,
	// and a leftover flag would send this turn's request a second time next tick
	bHoldingForArmBeat = false;
	OnActorTurnStarted.Broadcast(CurrentActor, CurrentTurnNumber);

	// D-001
	RequestActionFromActor(CurrentActor);
}

bool ACombatOrchestrator::BeginTurnActions(AActor *Actor)
{
	UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!CharComp)
	{
		return true;
	}
	if (ActorsPastFirstTurn.Contains(Actor))
	{
		CharComp->RegainActions();
	}
	else
	{
		ActorsPastFirstTurn.Add(Actor);
	}
	CharComp->ResetSkillsUsedThisTurn();  // Q-170j
	// D-282
	CharComp->ApplyTurnStartActionGains();
	CharComp->ApplyWaitingActionChanges();
	return CharComp->CurrentActions > 0;
}

FText ACombatOrchestrator::GetActionCostRefusedReason(AActor *Actor, const FAction &Action) const
{
	const UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!CharComp)
	{
		return FText::GetEmpty();
	}
	// D-282
	return ActionPipsText::GetActionRefusedReason(Action.GetActionCategory(), Action.ActionType == EActionType::Flee, Action.GetActionCost(),
												  CharComp->CurrentActions, CharComp->GetMaxActions(), CharComp->GetTurnActionUse());
}

bool ACombatOrchestrator::PayActionCost(const FAction &Action, FString &OutRefusedReason)
{
	bTurnContinuesAfterAction = false;
	const FText Refusal = GetActionCostRefusedReason(CurrentActor, Action);
	if (!Refusal.IsEmpty())
	{
		OutRefusedReason = Refusal.ToString();
		return false;
	}
	UCharacterDataComponent *CharComp = CurrentActor ? CurrentActor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	// D-282
	const int32 Cost = Action.ActionType == EActionType::Flee && CharComp ? CharComp->CurrentActions : Action.GetActionCost();
	if (Cost > 0 && CharComp && !CharComp->SpendActions(Cost))
	{
		OutRefusedReason = TEXT("the actions could not be spent");
		return false;
	}
	if (CharComp)
	{
		CharComp->NoteActionUsed(Action.GetActionCategory());
	}
	TurnSpends.Add(FString::Printf(TEXT("%s -%d"), *Action.GetActionName(), Cost));
	// D-282
	const bool bEndsTurn = Action.ActionType == EActionType::Flee || Action.bIsDeferredFire;
	bTurnContinuesAfterAction = !bEndsTurn;
	return true;
}

bool ACombatOrchestrator::CanContinueTurn(AActor *Actor) const
{
	if (!Actor || !IsActorAlive(Actor))
	{
		return false;
	}
	if (TurnManagerRef && TurnManagerRef->GetCurrentTurnType() == ETurnType::Execution)
	{
		return false;
	}
	const bool bVoidBroken = SkillEffectManagerRef && SkillEffectManagerRef->HasEffectOfType(Actor, ESkillEffectType::RandomSkill);
	if (bVoidBroken)
	{
		return false;
	}
	if (SkillEffectManagerRef && SkillEffectManagerRef->IsStunned(Actor))
	{
		return false;  // D-001
	}
	const UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (CharComp && CharComp->CurrentActions > 0 && !ActionPipsRules::CanActMore(CharComp->CurrentActions, CharComp->GetTurnActionUse()))
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatOrchestrator] %s used every category this turn: the turn ends, %d action(s) stay banked"),
			   *Actor->GetName(), CharComp->CurrentActions);
		return false;  // D-282
	}
	return CharComp && CharComp->CurrentActions > 0;
}

void ACombatOrchestrator::ExpireBonusActionsAtTurnEnd(AActor *Actor)
{
	if (TurnManagerRef && TurnManagerRef->GetCurrentTurnType() == ETurnType::Execution)
	{
		return;
	}
	if (UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr)
	{
		CharComp->ExpireActionsAboveMax();
		CharComp->ResetSkillsUsedThisTurn();  // Q-170j
	}
}

void ACombatOrchestrator::EndTurnByChoice()
{
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	TurnSpends.Add(TEXT("End Turn"));
	UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatOrchestrator] %s ends the turn: %s"), *GetNameSafe(CurrentActor), *GetTurnSpendsString());
	bTurnContinuesAfterAction = false;
	OnActionCompleted();
}

FString ACombatOrchestrator::GetTurnSpendsString() const
{
	const UCharacterDataComponent *CharComp = CurrentActor ? CurrentActor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	return FString::Printf(TEXT("%s's turn: %s (%d left, skills %d/%d, utility %d/%d%s)"), *GetNameSafe(CurrentActor),
						   TurnSpends.Num() > 0 ? *FString::Join(TurnSpends, TEXT(", ")) : TEXT("nothing spent"),
						   CharComp ? CharComp->CurrentActions : 0, CharComp ? CharComp->SkillsUsedThisTurn : 0,
						   ActionPipsConstants::SKILLS_PER_TURN_MAX, CharComp ? CharComp->UtilityUsedThisTurn : 0,
						   ActionPipsConstants::UTILITY_PER_TURN_MAX, CharComp && CharComp->bDefendedThisTurn ? TEXT(", defended") : TEXT(""));
}

void ACombatOrchestrator::HandleActionDeferredArmed(AActor *Caster, const FAction &Action, int32 DelayTurns)
{
	if (!TurnManagerRef)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Ritual armed but no TurnManager — cannot schedule Execution turn"));
		return;
	}

	const int32 PayloadId = NextPayloadId++;
	FDeferredActivation Entry;
	Entry.Action = Action;
	Entry.Caster = Caster;
	DeferredPayloads.Add(PayloadId, Entry);

	float FrozenSpellSpeed = 0.0f;
	if (UCharacterDataComponent *CharComp = Caster ? Caster->FindComponentByClass<UCharacterDataComponent>() : nullptr)
	{
		if (CharComp->CharacterData)
		{
			FrozenSpellSpeed = CharComp->CharacterData->CalculateSpellSpeed();
		}
	}

	TurnManagerRef->ScheduleExecutionTurn(Caster, DelayTurns, PayloadId, FrozenSpellSpeed);

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Ritual armed (payload %d, spellspeed %.2f) — Execution turn in %d normal turn(s)"),
		   PayloadId, FrozenSpellSpeed, DelayTurns);
}

void ACombatOrchestrator::FireScheduledExecution()
{
	if (CameraDirector && CameraDirector->IsBossCinematicPlaying())
	{
		bHoldingForBossCinematic = true;
		bWaitingForAsyncAction = true;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatOrchestrator] %s's ritual fire waits for the boss cinematic"), *GetNameSafe(CurrentActor));
		return;
	}

	if (!ActionExecutorRef)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Execution turn but no ActionExecutor — skipping"));
		OnActionCompleted();
		return;
	}

	const int32 PayloadId = TurnManagerRef->GetCurrentTurnPayloadId();
	FDeferredActivation *Entry = DeferredPayloads.Find(PayloadId);
	if (!Entry)
	{
		UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] Execution turn payload %d not found — skipping"), PayloadId);
		OnActionCompleted();
		return;
	}

	FAction FireAction = Entry->Action;
	FireAction.bIsDeferredFire = true;
	AActor *Caster = Entry->Caster;
	DeferredPayloads.Remove(PayloadId);

	if (!IsActorAlive(Caster))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Execution turn caster %s dead/invalid — skipping fire"),
			   IsValid(Caster) ? *Caster->GetName() : TEXT("<invalid>"));
		OnActionCompleted();
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Execution turn: firing %s (caster %s, payload %d)"),
		   *FireAction.GetActionName(), *Caster->GetName(), PayloadId);

	FString InvalidReason;
	if (!StartActionAsync(FireAction, InvalidReason))
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] Execution fire refused (%s) — advancing"),
			   InvalidReason.IsEmpty() ? TEXT("guard") : *InvalidReason);
		OnActionCompleted();
	}
}

void ACombatOrchestrator::HandleCombatEnded(int32 FinalTurnCount)
{
	UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] TurnManager ended combat at turn %d"), FinalTurnCount);

	if (CombatState == ECombatState::InProgress)
	{
		ECombatState WinState = CheckWinCondition();
		if (WinState == ECombatState::InProgress)
		{
			WinState = ECombatState::Draw;
		}

		// Q-246
		FinishCombat(WinState, /*bTurnManagerEnded=*/true);
	}
}

void ACombatOrchestrator::OnCombatantDied(AActor *Victim)
{
	if (!Victim)
	{
		return;
	}
	// OBSOLETE (B-346): no takeover when your fighters fall; AI seats play on (Q-21-audit, PA-12).
	if (!OpposingPartyCombatants.Contains(Victim))
	{
		return;
	}
	LastEnemyDown = Victim;
	const UCharacterDataComponent *VictimComp = Victim->FindComponentByClass<UCharacterDataComponent>();
	const UCharacterData *VictimData = VictimComp ? VictimComp->CharacterData : nullptr;
	if (!VictimData)
	{
		return;
	}
	const int32 Caliber = VictimData->GetTotalPool();
	const int32 WSP = FMath::Max(1, Caliber / CombatConstants::WORLDSTAT_KILL_DIVISOR);
	PendingWorldStatPool += WSP;

	// D-102
	EEncounterRank Rank = EncounterRank;
	if (const EEncounterRank *OwnRank = EnemyRanks.Find(Victim))
	{
		Rank = *OwnRank;
	}
	// Q-187b, D-064
	const int32 *TierSteps = EnemyTierSteps.Find(Victim);
	PendingLevelDropSources.Emplace(TrialGate::StepTier(WoRCombatTier::GetCombatTier(Victim), TierSteps ? *TierSteps : 0), Rank);

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Enemy %s down (caliber %d) -> +%d WSP (pool now %d)"),
		   *Victim->GetName(), Caliber, WSP, PendingWorldStatPool);
}

ECombatRow ACombatOrchestrator::GetPlaceholderEnemyStartRow(const AActor *Enemy)
{
	const UCharacterDataComponent *Comp = Enemy ? Enemy->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	const bool bCaster = Comp && Comp->CharacterData && Comp->CharacterData->CharacterClass == ECharacterClass::Caster;
	return bCaster ? ECombatRow::Back : ECombatRow::Front;
}

void ACombatOrchestrator::TakeOverIfNoPlayerMemberLeft()
{
	TArray<AActor *> LivingAIMembers;
	for (AActor *Member : LocalPartyCombatants)
	{
		const UCharacterDataComponent *Comp = IsValid(Member) ? Member->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!Comp || !Comp->bIsAlive)
		{
			continue;
		}
		if (!IsActorAIControlled(Member))
		{
			return;
		}
		LivingAIMembers.Add(Member);
	}
	if (LivingAIMembers.Num() == 0)
	{
		return;
	}

	const UGameInstance *GI = GetGameInstance();
	const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	if (PartySession && PartySession->GetLetAIFinish())
	{
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Your fighters are down - the AI finishes the fight (Let AI finish)"));
		return;
	}
	for (AActor *Member : LivingAIMembers)
	{
		CombatControl::SetPlayerDriven(Member, true);
		UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] Your fighters are down - you take over %s (D-045)"), *Member->GetName());
	}
}

FText ACombatOrchestrator::GetControlSwitchRefusedReason(AActor *Actor) const
{
	if (CombatState != ECombatState::InProgress)
	{
		return NSLOCTEXT("CombatOrchestrator", "SwitchNoFight", "There is no fight.");
	}
	if (!Actor || !LocalPartyCombatants.Contains(Actor))
	{
		return NSLOCTEXT("CombatOrchestrator", "SwitchNotParty", "Only your party members can be switched.");
	}
	if (Actor != CurrentActor || bWaitingForAsyncAction)
	{
		return NSLOCTEXT("CombatOrchestrator", "SwitchNotTurn", "Only on their turn.");
	}
	const APawn *Pawn = Cast<APawn>(Actor);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		return NSLOCTEXT("CombatOrchestrator", "SwitchLeader", "The leader is always yours.");
	}
	if (SkillEffectManagerRef && SkillEffectManagerRef->HasEffectOfType(Actor, ESkillEffectType::RandomSkill))
	{
		return NSLOCTEXT("CombatOrchestrator", "SwitchVoidBroken", "Void Break in progress.");
	}
	return FText::GetEmpty();
}

bool ACombatOrchestrator::SwitchMemberControl(AActor *Actor)
{
	const FText Refused = GetControlSwitchRefusedReason(Actor);
	if (!Refused.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] Control switch refused for %s: %s"), *GetNameSafe(Actor), *Refused.ToString());
		return false;
	}

	const bool bToPlayer = IsActorAIControlled(Actor);
	if (bToPlayer && AIDecisionManagerRef)
	{
		AIDecisionManagerRef->CancelPendingDecision();
	}
	else if (!bToPlayer)
	{
		const UGameInstance *GI = GetGameInstance();
		if (UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(GI))
		{
			if (Menu->IsOpen())
			{
				Menu->Close();
			}
		}
	}
	CombatControl::SetPlayerDriven(Actor, bToPlayer);
	UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] %s is now played by %s (D-026)"), *Actor->GetName(),
		   bToPlayer ? TEXT("you") : TEXT("the AI"));
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	RequestActionFromActor(Actor);
	return true;
}

void ACombatOrchestrator::SetCombatState(ECombatState NewState)
{
	if (CombatState != NewState)
	{
		ECombatState OldState = CombatState;
		CombatState = NewState;

		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] State: %d -> %d"), (int32)OldState, (int32)NewState);

		OnCombatStateChanged.Broadcast(NewState);
	}
}

void ACombatOrchestrator::BindTurnManagerEvents()
{
	if (TurnManagerRef)
	{
		TurnManagerRef->OnTurnStarted.AddDynamic(this, &ACombatOrchestrator::HandleTurnStarted);
		TurnManagerRef->OnCombatEnded.AddDynamic(this, &ACombatOrchestrator::HandleCombatEnded);
	}
}

void ACombatOrchestrator::UnbindTurnManagerEvents()
{
	if (TurnManagerRef)
	{
		TurnManagerRef->OnTurnStarted.RemoveDynamic(this, &ACombatOrchestrator::HandleTurnStarted);
		TurnManagerRef->OnCombatEnded.RemoveDynamic(this, &ACombatOrchestrator::HandleCombatEnded);
	}
}

void ACombatOrchestrator::ProcessStartOfTurnEffects(AActor *Actor)
{
	if (!SkillEffectManagerRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] SkillEffectManager not available for start-of-turn processing"));
		return;
	}

	SkillEffectManagerRef->ProcessStartOfTurnEffects(Actor);

	if (UStatusBuildupManager *BuildupManager = WoRFight::Get<UStatusBuildupManager>(this))
	{
		BuildupManager->ProcessStatusBarDecay(Actor);
	}

	// D-089
	TurnStartEnergy::Apply(Actor);

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Processed start-of-turn effects for %s"),
		   *Actor->GetName());
}

void ACombatOrchestrator::ProcessEndOfTurnEffects(AActor *Actor)
{
	// Q-21
	if (URunStateComponent *Run = URunStateComponent::Find(this); Run && HasAuthority())
	{
		Run->NoteTurnTaken(Actor);
	}

	if (!SkillEffectManagerRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] SkillEffectManager not available for end-of-turn processing"));
		return;
	}

	SkillEffectManagerRef->ProcessEndOfTurnEffects(Actor);

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Processed end-of-turn effects for %s"),
		   *Actor->GetName());
}

namespace CombatIdleTurn
{
	// Q-453e
	constexpr float IDLE_TURN_SECONDS = 30.0f;
}

float ACombatOrchestrator::GetIdleTurnSeconds()
{
	return CombatIdleTurn::IDLE_TURN_SECONDS;
}

ACombatOrchestrator *ACombatOrchestrator::FindCurrent(const UWorld *World)
{
	ACombatOrchestrator *First = nullptr;
	if (!World)
	{
		return First;
	}
	for (TActorIterator<ACombatOrchestrator> It(World); It; ++It)
	{
		if (It->GetCombatState() == ECombatState::InProgress)
		{
			return *It;
		}
		First = First ? First : *It;
	}
	return First;
}

void ACombatOrchestrator::StartIdleTurnClock(AActor *Actor)
{
	StopIdleTurnClock();
	const UGameInstance *GI = GetGameInstance();
	const USaveSubsystem *Save = GI ? GI->GetSubsystem<USaveSubsystem>() : nullptr;
	UWorld *World = GetWorld();
	// TODO: B-453e co-op: a guest's menu input never reaches the host, so its seat would be taken while it plays; until the guest sends its activity, the clock runs only in a game with no guests.
	if (!Actor || !World || !Save || !Save->IsAIFinishesIdleTurnOn() || bAutoAdvanceTurns || World->GetNetMode() != NM_Standalone)
	{
		return;
	}
	IdleClockActor = Actor;
	World->GetTimerManager().SetTimer(IdleTurnTimer, this, &ACombatOrchestrator::HandleIdleTurnTimeout, CombatIdleTurn::IDLE_TURN_SECONDS, false);
}

void ACombatOrchestrator::StopIdleTurnClock()
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(IdleTurnTimer);
	}
	IdleClockActor.Reset();
}

void ACombatOrchestrator::NoteTurnActivity()
{
	if (AActor *Actor = IdleClockActor.Get())
	{
		StartIdleTurnClock(Actor);
	}
}

void ACombatOrchestrator::HandleIdleTurnTimeout()
{
	AActor *Actor = IdleClockActor.Get();
	IdleClockActor.Reset();
	const UGameInstance *GI = GetGameInstance();
	const USaveSubsystem *Save = GI ? GI->GetSubsystem<USaveSubsystem>() : nullptr;
	if (!Actor || !IsActorsTurn(Actor) || bWaitingForAsyncAction || IsActorAIControlled(Actor) || !AIDecisionManagerRef ||
		!Save || !Save->IsAIFinishesIdleTurnOn())
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatOrchestrator] Idle clock ran out for %s: nothing to take (turn moved on, busy, AI, or the setting is off now)"),
			   *GetNameSafe(Actor));
		return;
	}
	if (UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(GetGameInstance()))
	{
		if (Menu->IsOpen())
		{
			Menu->Close();
		}
	}
	IdleTakenActor = Actor;
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatOrchestrator] %s idled %.0fs: the AI plays the rest of this turn (B-453e)"), *Actor->GetName(),
		   CombatIdleTurn::IDLE_TURN_SECONDS);
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
	AIDecisionManagerRef->RequestDecision(Actor);
}

void ACombatOrchestrator::RequestActionFromActor(AActor *Actor)
{
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] RequestActionFromActor called with null actor"));
		return;
	}

	if (CameraDirector && CameraDirector->IsBossCinematicPlaying())
	{
		bHoldingForBossCinematic = true;
		bWaitingForAsyncAction = true;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatOrchestrator] %s's action waits for the boss cinematic"), *Actor->GetName());
		return;
	}

	if (CameraDirector && (CameraDirector->IsArmBeatHidingHud() || CameraDirector->IsTurnStartHeld()))
	{
		// S-107b: no command menu (and no AI pick) until the arm beat is over; S-122b: or the camera's turn-start hold (HUD up)
		bHoldingForArmBeat = true;
		bWaitingForAsyncAction = true;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatOrchestrator] %s's action waits for the %s"), *Actor->GetName(),
			   CameraDirector->IsArmBeatHidingHud() ? TEXT("arm beat") : TEXT("camera's turn-start hold"));
		return;
	}

	const UCharacterDataComponent *ActorData = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (ActorData && ActorData->bTrainingDummy)
	{
		bWaitingForAsyncAction = true;
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Dummy = TWeakObjectPtr<AActor>(Actor)]()
		{
			if (CombatState == ECombatState::InProgress && CurrentActor == Dummy.Get())
			{
				UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatOrchestrator] %s (training dummy) passes its turn"), *GetNameSafe(CurrentActor));
				bWaitingForAsyncAction = false;
				EndTurnByChoice();
			}
		}));
		return;
	}

	const bool bVoidBroken = SkillEffectManagerRef && SkillEffectManagerRef->HasEffectOfType(Actor, ESkillEffectType::RandomSkill);
	if (IsActorAIControlled(Actor) || bVoidBroken || IsAIFinishingIdleTurn(Actor))
	{
		if (!AIDecisionManagerRef)
		{
			UE_LOG(LogTemp, Error, TEXT("[CombatOrchestrator] %s is AI-controlled but no AIDecisionManager - skipping turn"),
				   *Actor->GetName());
			// Don't broadcast player UI events for an AI actor with no AI brain.
			// Don't auto-advance either; this is a configuration error worth seeing.
			return;
		}

		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Routing %s to AI decision"), *Actor->GetName());
		GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimerHandle);
		AIDecisionManagerRef->RequestDecision(Actor);
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Broadcasting OnActionRequested for player actor: %s"),
		   *Actor->GetName());
	OnActionRequested.Broadcast(Actor);
	StartIdleTurnClock(Actor);  // D-190

	if (bAutoAdvanceTurns)
	{
		GetWorld()->GetTimerManager().SetTimer(
			AutoAdvanceTimerHandle,
			this,
			&ACombatOrchestrator::OnActionCompleted,
			AutoAdvanceDelay,
			false);

		UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Auto-advancing in %.1fs..."), AutoAdvanceDelay);
	}
}

ECombatState ACombatOrchestrator::CheckWinCondition()
{
	int32 LocalPartyAlive = CountLivingMembers(LocalPartyCombatants);
	int32 OpposingPartyAlive = CountLivingMembers(OpposingPartyCombatants);

	if (LocalPartyAlive == 0 && OpposingPartyAlive == 0)
	{
		return ECombatState::Draw;
	}
	else if (OpposingPartyAlive == 0)
	{
		return ECombatState::Victory;
	}
	else if (LocalPartyAlive == 0)
	{
		return ECombatState::Defeat;
	}

	return ECombatState::InProgress;
}

int32 ACombatOrchestrator::CountLivingMembers(const TArray<AActor *> &Team)
{
	int32 Count = 0;
	for (AActor *Actor : Team)
	{
		if (IsActorAlive(Actor))
		{
			Count++;
		}
	}
	return Count;
}

bool ACombatOrchestrator::IsActorAlive(AActor *Actor) const
{
	if (!Actor)
		return false;

	UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (!CharComp)
		return false;

	return CharComp->bIsAlive;
}

int32 ACombatOrchestrator::GetActorTeamIndex(AActor *Actor) const
{
	if (LocalPartyCombatants.Contains(Actor))
		return 0;
	if (OpposingPartyCombatants.Contains(Actor))
		return 1;
	return -1;
}

TArray<AActor *> ACombatOrchestrator::GetEnemyTeam(AActor *Actor) const
{
	int32 TeamIndex = GetActorTeamIndex(Actor);
	if (TeamIndex == 0)
		return OpposingPartyCombatants;
	if (TeamIndex == 1)
		return LocalPartyCombatants;
	return TArray<AActor *>();
}

FCombatResult ACombatOrchestrator::BuildCombatResult()
{
	FCombatResult Result;
	Result.FinalState = CombatState;
	Result.TotalTurns = CurrentTurnNumber;
	Result.LocalPartySurvivors = CountLivingMembers(LocalPartyCombatants);
	Result.OpposingPartySurvivors = CountLivingMembers(OpposingPartyCombatants);

	if (Result.LocalPartySurvivors > 0)
	{
		for (AActor *Actor : LocalPartyCombatants)
		{
			if (IsActorAlive(Actor))
			{
				Result.LastActorStanding = Actor;
				break;
			}
		}
	}
	else if (Result.OpposingPartySurvivors > 0)
	{
		for (AActor *Actor : OpposingPartyCombatants)
		{
			if (IsActorAlive(Actor))
			{
				Result.LastActorStanding = Actor;
				break;
			}
		}
	}

	return Result;
}

void ACombatOrchestrator::PrepareAllLoadoutsForBattle()
{
	auto PrepareActor = [this](AActor *Actor)
	{
		if (!Actor)
			return;

		UInventoryComponent *Inventory = Actor->FindComponentByClass<UInventoryComponent>();
		ULoadoutComponent *Loadout = Actor->FindComponentByClass<ULoadoutComponent>();

		if (Loadout && Inventory)
		{
			if (Loadout->PrepareForBattle(Inventory))
			{
				UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Prepared loadout for %s"), *Actor->GetName());

				if (SkillEffectManagerRef)
				{
						SkillEffectManagerRef->ArmConditionalEffects(Actor, Loadout->GetActiveConditionalEffectsGathered(Actor));

						TArray<FGatheredEffect> StartingEffects = Loadout->GetActiveEffectsGathered(Actor);
					if (StartingEffects.Num() > 0)
					{
						SkillEffectManagerRef->ApplyEquipmentEffects(Actor, StartingEffects);
						UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Applied %d starting effects to %s"),
							   StartingEffects.Num(), *Actor->GetName());
					}
				}
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("[CombatOrchestrator] Failed to prepare loadout for %s"), *Actor->GetName());
			}
		}
	};

	for (AActor *Actor : LocalPartyCombatants)
	{
		PrepareActor(Actor);
	}

	for (AActor *Actor : OpposingPartyCombatants)
	{
		PrepareActor(Actor);
	}
}

bool ACombatOrchestrator::IsActorAIControlled(AActor *Actor) const
{
	if (!Actor)
	{
		return false;
	}

	const APawn *Pawn = Cast<APawn>(Actor);
	return Pawn && !CombatControl::IsPlayerDriven(Pawn);
}

TArray<AActor *> ACombatOrchestrator::GetLivingEnemies(AActor *ForActor) const
{
	TArray<AActor *> Enemies = GetEnemyTeam(ForActor);

	Enemies.RemoveAll([this](AActor *Actor)
					  { return !IsActorAlive(Actor); });

	return Enemies;
}

TArray<AActor *> ACombatOrchestrator::GetLivingAllies(AActor *ForActor) const
{
	TArray<AActor *> Allies;
	int32 TeamIndex = GetActorTeamIndex(ForActor);

	if (TeamIndex == 0)
	{
		Allies = LocalPartyCombatants;
	}
	else if (TeamIndex == 1)
	{
		Allies = OpposingPartyCombatants;
	}

	Allies.RemoveAll([this, ForActor](AActor *Actor)
					 { return Actor == ForActor || !IsActorAlive(Actor); });

	return Allies;
}

UBrokenDarknessManager *ACombatOrchestrator::GetBrokenDarknessManager(AActor *Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}
	return Actor->FindComponentByClass<UBrokenDarknessManager>();
}

TArray<AActor *> ACombatOrchestrator::GetCombatantsInRange(AActor *Origin, float Range)
{
	TArray<AActor *> Result;

	if (!Origin || Range <= 0.0f)
	{
		return Result;
	}

	FVector OriginLocation = Origin->GetActorLocation();

	for (AActor *Combatant : LocalPartyCombatants)
	{
		if (Combatant && Combatant != Origin && IsActorAlive(Combatant))
		{
			float Distance = FVector::Dist(OriginLocation, Combatant->GetActorLocation());
			if (Distance <= Range)
			{
				Result.Add(Combatant);
			}
		}
	}

	for (AActor *Combatant : OpposingPartyCombatants)
	{
		if (Combatant && Combatant != Origin && IsActorAlive(Combatant))
		{
			float Distance = FVector::Dist(OriginLocation, Combatant->GetActorLocation());
			if (Distance <= Range)
			{
				Result.Add(Combatant);
			}
		}
	}

	return Result;
}

void ACombatOrchestrator::ProcessBrokenDarknessOverflow(AActor *Actor)
{
	UBrokenDarknessManager *BDManager = GetBrokenDarknessManager(Actor);
	if (!BDManager || !BDManager->IsOverloaded())
	{
		return;
	}

	float AuraRange = BDManager->CalculateAuraRange();

	TArray<AActor *> ActorsInRange = GetCombatantsInRange(Actor, AuraRange);

	float StatusMultiplierBonus = 1.0f;
	float EfficiencyMult = 1.0f;

	UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (CharComp && CharComp->CharacterData)
	{
		StatusMultiplierBonus = CharComp->GetEffectiveStatusMultiplier();

		EfficiencyMult = CharComp->GetEffectiveEfficiencyMultiplier();
	}

	BDManager->ProcessOverloadTick(ActorsInRange, StatusMultiplierBonus, EfficiencyMult);

	UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] BD Overflow processed for %s - Range: %.1f, Targets: %d"),
		   *Actor->GetName(), AuraRange, ActorsInRange.Num());
}

TArray<AActor *> UTurnManager::GetTeamMembers(int32 TeamIndex) const
{
	TArray<AActor *> TeamMembers;

	for (const FCombatantTurnDebt &Combatant : Combatants)
	{
		if (Combatant.TeamIndex == TeamIndex && Combatant.Actor)
		{
			TeamMembers.Add(Combatant.Actor);
		}
	}

	return TeamMembers;
}

int32 UTurnManager::GetActorTeam(AActor *Actor) const
{
	if (!Actor)
		return -1;

	for (const FCombatantTurnDebt &Combatant : Combatants)
	{
		if (Combatant.Actor == Actor)
		{
			return Combatant.TeamIndex;
		}
	}

	return -1;
}

void ACombatOrchestrator::ApplyBetweenCombatCrystalDestruction()
{
	int32 CrystalsDestroyed = 0;
	for (AActor *Actor : LocalPartyCombatants)
	{
		CrystalsDestroyed += CrystalBreak::DestroyBrokenOn(Actor);
	}
	for (AActor *Actor : OpposingPartyCombatants)
	{
		CrystalsDestroyed += CrystalBreak::DestroyBrokenOn(Actor);
	}

	if (CrystalsDestroyed > 0)
	{
		UE_LOG(LogTemp, Log,
			   TEXT("[CombatOrchestrator] Combat end: destroyed %d broken crystal(s)"),
			   CrystalsDestroyed);
	}
}

void ACombatOrchestrator::ApplyBetweenCombatRepair()
{
	const int32 RepairAmount = DurabilityConstants::REPAIR_PER_BATTLE;
	int32 CrystalsRepaired = 0;
	for (const TArray<AActor *> *Team : {&LocalPartyCombatants, &OpposingPartyCombatants})
	{
		for (AActor *Actor : *Team)
		{
			CrystalsRepaired += CrystalBreak::RepairOn(Actor, RepairAmount);
		}
	}

	if (CrystalsRepaired > 0)
	{
		UE_LOG(LogTemp, Log,
			   TEXT("[CombatOrchestrator] Between-combat repair: +%d to %d item(s) (gems and evolutions)"),
			   RepairAmount, CrystalsRepaired);
	}
}

void ACombatOrchestrator::ConsumeAllUsedItems()
{
	auto ConsumeForActor = [](AActor *Actor)
	{
		if (!Actor)
			return;

		ULoadoutComponent *Loadout = Actor->FindComponentByClass<ULoadoutComponent>();

		if (Loadout)
		{
			Loadout->ResetBattleState();
			UE_LOG(LogTemp, Verbose, TEXT("[CombatOrchestrator] Reset loadout battle state for %s"), *Actor->GetName());
		}
	};

	for (AActor *Actor : LocalPartyCombatants)
	{
		ConsumeForActor(Actor);
	}

	for (AActor *Actor : OpposingPartyCombatants)
	{
		ConsumeForActor(Actor);
	}
}
