// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/Actions/ActionStructs.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "AI/EAIDifficulty.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "Combat/Encounter/EFirstStrike.h"
#include "Combat/Grid/ECombatRow.h"
#include "Combat/Camera/CombatCameraTypes.h"
#include "AI/AIDecisionManager.h"
#include "Skills/Definitions/ESpellDeliveryType.h"
#include "Skills/Definitions/SkillVFXEntry.h"
#include "CombatOrchestrator.generated.h"

class UTurnManager;
struct FCombatGridPosition;
class UCharacterDataComponent;
class USkillEffectManager;
class UActionExecutor;
class UAnimMontage;
class UCombatHUD;
class UCombatCameraDirector;
struct FStreamableHandle;

/**
 * Combat state enum
 */
UENUM(BlueprintType)
enum class ECombatState : uint8
{
	Idle,		  // No combat active
	Initializing, // Setting up combatants
	InProgress,	  // Combat active, processing turns
	Victory,	  // Player team won
	Defeat,		  // Enemy team won
	Draw,		  // Both teams eliminated (edge case)
	Fled		  // Player team fled a normal fight (D-091)
};

/**
 * Result of a completed combat
 */
USTRUCT(BlueprintType)
struct FCombatResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	ECombatState FinalState = ECombatState::Idle;

	UPROPERTY(BlueprintReadOnly)
	int32 TotalTurns = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 LocalPartySurvivors = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 OpposingPartySurvivors = 0;

	UPROPERTY(BlueprintReadOnly)
	AActor *LastActorStanding = nullptr;
};

/** One armed deferred activation (D8): a skill cast with ActivationDelay > 0. */
USTRUCT()
struct FDeferredActivation
{
	GENERATED_BODY()

	UPROPERTY()
	FAction Action;

	UPROPERTY()
	AActor *Caster = nullptr;

	UPROPERTY()
	int32 TurnsRemaining = 0;
};

class UNiagaraSystem;
class USpellData;
class ASkillProjectile;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatStateChanged, ECombatState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatResultReady, const FCombatResult &, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActorTurnStarted, AActor *, Actor, int32, TurnNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnActionRequested, AActor *, Actor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActionExecuted, AActor *, Actor, const FActionResult &, Result);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWorldStatDraftReady, int32, PoolAmount);

// D-102
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLevelDropsReady, int32, Levels);

/**
 * CombatOrchestrator - Coordinates all combat subsystems
 *
 * Responsibilities:
 * - Initialize/end combat via TurnManager
 * - Listen to turn events and coordinate responses
 * - Process status effects at turn boundaries (via SkillEffectManager)
 * - Accept and execute actions from UI/AI (via ActionExecutor)
 * - Check win conditions
 *
 * Integrated Systems:
 * - TurnManager (turn order, speed changes)
 * - SkillEffectManager (start/end of turn processing)
 * - ActionExecutor (validate and execute actions)
 *
 * Future integrations:
 * - BattleUIManager (show action menu for players)
 * - AIDecisionManager (make decisions for AI)
 */
UCLASS()
class WORLD_OF_REFRACTION_API ACombatOrchestrator : public AActor
{
	GENERATED_BODY()

public:
	ACombatOrchestrator();

	/** Start combat between two parties. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void StartCombat(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty, EAIDifficulty Difficulty = EAIDifficulty::Medium);

	/** Fired once combat has started (after TurnManager::InitializeCombat). */
	UFUNCTION(BlueprintNativeEvent, Category = "Combat|UI")
	void OnCombatStartedUI(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty);
	virtual void OnCombatStartedUI_Implementation(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty);

	/** Native combat HUD (null until the native OnCombatStartedUI runs). */
	UFUNCTION(BlueprintPure, Category = "Combat|UI")
	UCombatHUD *GetCombatHUD() const { return CombatHUD; }

	UCombatCameraDirector *GetCameraDirector() const { return CameraDirector; }

	/** Force end combat (e.g., flee, cutscene interrupt) */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ForceEndCombat(ECombatState ForcedState = ECombatState::Idle);

	/**
	 * Submit action asynchronously (for defense windows, animations)
	 * Turn ends when async execution completes
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	void SubmitActionAsync(const FAction &Action);

	/**
	 * Validate an action without executing
	 * @param Action The action to validate
	 * @return Validation result with error message if invalid
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Action")
	FActionValidationResult ValidateAction(const FAction &Action) const;

	/** Called when current actor's action completes (internal - advances turn) */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void OnActionCompleted();

	UFUNCTION(BlueprintPure, Category = "Combat")
	ECombatState GetCombatState() const { return CombatState; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	AActor *GetCurrentActor() const { return CurrentActor; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	int32 GetCurrentTurnNumber() const { return CurrentTurnNumber; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	const TArray<AActor *> &GetLocalParty() const { return LocalPartyCombatants; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	const TArray<AActor *> &GetOpposingParty() const { return OpposingPartyCombatants; }

	/** Check if it's currently this actor's turn */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsActorsTurn(AActor *Actor) const { return CurrentActor == Actor && CombatState == ECombatState::InProgress; }

	bool IsWaitingForAsyncAction() const { return bWaitingForAsyncAction; }

	/** Check if actor is AI-controlled */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsActorAIControlled(AActor *Actor) const;

	// D-190
	void NoteTurnActivity();

	bool IsAIFinishingIdleTurn(const AActor *Actor) const { return Actor && IdleTakenActor.Get() == Actor; }

	static float GetIdleTurnSeconds();

	/** S-91: the orchestrator whose fight is in progress, else the first in the world (a HUD built as its fight starts).
	 *  Not GetActorOfClass: an ended or placed idle orchestrator first in the world hid the live fight (S-90). */
	static ACombatOrchestrator *FindCurrent(const UWorld *World);

	// D-042, Q-149
	static ECombatRow GetPlaceholderEnemyStartRow(const AActor *Enemy);

	// D-026
	FText GetControlSwitchRefusedReason(AActor *Actor) const;

	/** Debug only since B-346 (Q-21-audit: seats are fixed for the fight; `wor.Combat.SwitchControl`). (D-026) */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool SwitchMemberControl(AActor *Actor);

	/** Get living enemies for an actor */
	UFUNCTION(BlueprintPure, Category = "Combat|Targeting")
	TArray<AActor *> GetLivingEnemies(AActor *ForActor) const;

	/** Get living allies for an actor */
	UFUNCTION(BlueprintPure, Category = "Combat|Targeting")
	TArray<AActor *> GetLivingAllies(AActor *ForActor) const;

	/** Get current AI difficulty */
	UFUNCTION(BlueprintPure, Category = "Combat|AI")
	EAIDifficulty GetCombatDifficulty() const { return CombatDifficulty; }

	/** The fight's rank (set before StartCombat); only a Normal fight can be fled. (D-091) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Flee")
	void SetEncounterRank(EEncounterRank Rank) { EncounterRank = Rank; }

	UFUNCTION(BlueprintPure, Category = "Combat|Flee")
	EEncounterRank GetEncounterRank() const { return EncounterRank; }

	/** Who struck first on the map (set before StartCombat); that side takes the opening round. */
	UFUNCTION(BlueprintCallable, Category = "Combat|FirstStrike")
	void SetFirstStrike(EFirstStrike InFirstStrike) { FirstStrike = InFirstStrike; }

	UFUNCTION(BlueprintPure, Category = "Combat|FirstStrike")
	EFirstStrike GetFirstStrike() const { return FirstStrike; }

	/** Why Actor can't flee right now (combat not running, not on the local party, a mini-boss or
	 *  boss fight); empty when it can. A stunned actor is refused by ValidateAction (D-023). */
	UFUNCTION(BlueprintPure, Category = "Combat|Flee")
	FText GetFleeRefusedReason(AActor *Actor) const;

	/** Why Actor can't step one row toward the front (bForward) or the back now (no fight, not its turn, stunned, already moved this turn, already in the last row); empty when it can. (D-096) */
	UFUNCTION(BlueprintPure, Category = "Combat|Row")
	FText GetRowMoveRefusedReason(AActor *Actor, bool bForward) const;

	static FText GetRowEdgeRefusal(ECombatRow Row, bool bForward);

	// D-096, D-134
	// OBSOLETE (B-588): the menu's Step Forward / Back became Position (TryMoveToRow); kept until PIE, with the MoveRowForward / MoveRowBack free commands.
	bool TryMoveRow(AActor *Actor, bool bForward, FText &OutRefusedReason);

	// D-263
	FText GetMoveToRowRefusedReason(AActor *Actor, ECombatRow Row) const;

	// D-263, PA-32
	bool TryMoveToRow(AActor *Actor, ECombatRow Row, FText &OutRefusedReason);

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnCombatStateChanged OnCombatStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnCombatResultReady OnCombatResultReady;

	/** §7 C3 — fired at combat end on a player WIN when PendingWorldStatPool > 0. The 5-pick-3
	 *  draft UI binds this (deferred); nothing consumes it yet.
	 *  OBSOLETE (B-223, D-102): replaced by OnLevelDropsReady; delete after Crown's PIE pass. */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnWorldStatDraftReady OnWorldStatDraftReady;

	/** Fired at combat end on a player win that dropped pillar levels (already added to the trial run's unspent levels). (D-102) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnLevelDropsReady OnLevelDropsReady;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnActorTurnStarted OnActorTurnStarted;

	/** Broadcast when waiting for action input (UI should show action menu) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnActionRequested OnActionRequested;

	/** S-107b: an action request waits for an enemy's arm beat to end. */
	bool IsHoldingForArmBeat() const { return bHoldingForArmBeat; }

	/** Broadcast when action execution completes (for UI feedback) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnActionExecuted OnActionExecuted;

	/** If true, auto-advances turn after delay (for testing without UI/AI) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Debug")
	bool bAutoAdvanceTurns = false;

	/** Automatically start combat on BeginPlay using tagged actors */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Debug")
	bool bAutoStartCombat = false;

	/** Delay before auto-advancing (simulates action time) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Debug", meta = (EditCondition = "bAutoAdvanceTurns"))
	float AutoAdvanceDelay = 1.0f;

	/** AI difficulty level for this combat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|AI")
	EAIDifficulty CombatDifficulty = EAIDifficulty::Medium;

	/** This fight's rank; per-fight state on the orchestrator (D-064). (D-091) */
	UPROPERTY(VisibleInstanceOnly, Category = "Combat|Flee")
	EEncounterRank EncounterRank = EEncounterRank::Normal;

	/** Per-fight state on the orchestrator (D-064). */
	UPROPERTY(VisibleInstanceOnly, Category = "Combat|FirstStrike")
	EFirstStrike FirstStrike = EFirstStrike::None;

	// D-096
	bool bRowMoveUsedThisTurn = false;

	FText GetRowMoveTurnRefusal(AActor *Actor, FCombatGridPosition &OutPosition) const;

	/** Why Actor can't pay Action's action cost now: above its Max Actions ("Costs more actions than you can hold.") or above its bank ("Needs 2 actions."). (Q-170b) */
	UFUNCTION(BlueprintPure, Category = "Combat|Actions")
	FText GetActionCostRefusedReason(AActor *Actor, const FAction &Action) const;

	FString GetTurnSpendsString() const;

	/** Override actor for debug commands (if set, uses this instead of CurrentActor) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Debug")
	AActor *DebugOverrideActor = nullptr;

	AActor *GetDebugActor() const;
	AActor *GetDebugOpponent(AActor *Actor) const;

	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	void DebugPrintCombatState();

	/** Current encounter's accumulated World Stat Point pool (filled by enemy kills; reset at
	 *  combat start). Read by the draft event / debug. */
	UFUNCTION(BlueprintPure, Category = "Combat|WorldStats")
	int32 GetPendingWorldStatPool() const { return PendingWorldStatPool; }

	int32 GetPendingLevelDropSources() const { return PendingLevelDropSources.Num(); }

	void SetEnemyRank(const AActor *Enemy, EEncounterRank Rank) { EnemyRanks.Add(Enemy, Rank); }

	EEncounterRank GetEnemyRank(const AActor *Enemy) const
	{
		const EEncounterRank *OwnRank = EnemyRanks.Find(Enemy);
		return OwnRank ? *OwnRank : EncounterRank;
	}

	/** S-60 (Q-S60): a Boss-rank enemy heals itself at most once per fight; other ranks always may. */
	/** S-79 (Q-S79d): nor on the boss's first turn after it reaches a phase, so a phase line under the heal line does not open with a heal. */
	bool CanSelfHeal(const AActor *Enemy) const;

	bool IsBossHealHeld(const AActor *Enemy) const;

	/** S-108: Caster has a wind-up armed that has not fired yet. */
	bool HasArmedSkill(const AActor *Caster) const;

	/** S-155: the armed wind-ups of Target's foes that will reach it (aimed at it, or at all of the caster's enemies) and fire before
	 *  Target's next normal turn (the turn belt preview), so a Defend made now still holds when they land (ET-20). */
	TArray<FDeferredActivation> GetArmedHitsLandingBeforeNextTurn(const AActor *Target) const;

	/** S-79 (Q-S79c): how much of Damage a Boss-rank attacker may still deal Target this turn (its hits on one target add up to at most
	 *  BOSS_TURN_DAMAGE_CAP_SHARE of that target's max HP); records what it lets through. Other attackers pass unchanged. */
	int32 CapBossTurnDamage(const AActor *Attacker, const AActor *Target, int32 Damage, int32 TargetMaxHP);

	void NoteSelfHeal(const AActor *Enemy)
	{
		if (IsBossEnemy(Enemy))
		{
			SelfHealedBosses.Add(Enemy);
			UE_LOG(LogTemp, Log, TEXT("[CombatOrchestrator] %s used its one self-heal this fight (S-60)"), *GetNameSafe(Enemy));
		}
	}

	/** Only the opposing side: an AI ally in a boss fight falls back to the fight's rank, which must not limit it. */
	bool IsBossEnemy(const AActor *Enemy) const
	{
		return Enemy && GetEnemyRank(Enemy) == EEncounterRank::Boss
			&& OpposingPartyCombatants.ContainsByPredicate([Enemy](const AActor *Each) { return Each == Enemy; });
	}

	// Q-187b
	void SetEnemyTierSteps(const AActor *Enemy, int32 Steps) { EnemyTierSteps.Add(Enemy, FMath::Max(0, Steps)); }

	/** DEBUG-ONLY: dump the entire pending pool into the player team's Mind via AddEarnedWorldStat, then clear the pool. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Combat|WorldStats")
	void DebugApplyPendingWorldStats();

	/** DEBUG: print the pending pool + each player-team member's live Mind/Body/Spirit. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Combat|WorldStats")
	void DebugPrintWorldStats() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Debug")
	int32 DebugDamageAmount = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Debug")
	float DebugStatusBuildupAmount = 25.0f;

	// Change functions to no parameters
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugDamageLocalParty();

	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugDamageOpposingParty();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Combat|Debug")
	void DebugSpendEPLocalParty();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Combat|Debug")
	void DebugSpendEPOpposingParty();

	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugApplyStatusBuildup();

	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	void DebugKillActor(AActor *Actor);

	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	void DebugHealAllTeam(int32 TeamIndex);

	/** Execute a test action (basic attack on random enemy) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug", meta = (CallInEditor = "true"))
	void DebugExecuteTestAction();

	/** Test attack with movement - current actor attacks first enemy */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugTestAttackMovement();

	/** Execute ability with movement - tests full ability pipeline */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugTestAbilityMovement();

	/** Execute spell with movement - tests full spell pipeline */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugTestSpellMovement();

	/** Trigger an async attack via ExecuteActionAsync (active weapon's WeaponAttack vs opposing team[0]) */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugExecuteAsyncAttack();

	/** Trigger an async spell via ExecuteActionAsync (first available spell vs opposing team[0]) */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugExecuteAsyncSpell();

	/** Test spell from PRIMARY slot specifically */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugTestPrimarySpell();

	/** Test spell from SECONDARY slot specifically */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugTestSecondarySpell();

	/** Trigger an async ability via ExecuteActionAsync (first available ability vs opposing team[0]) */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugExecuteAsyncAbility();

	/** Draw grid visualization with actor positions */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug", meta = (CallInEditor = "true"))
	void DebugDrawCombatGrid(float Duration = 5.0f);

	/** Start combat using tagged actors in level and snap to grid positions */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug", meta = (CallInEditor = "true"))
	void DebugStartCombatWithLevelActors();

	/** Test item on enemy (Garnet damage) - tests target facing + animation */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugTestItemOnEnemy();

	/** Test item on self (Sapphire heal) - tests self animation */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugTestItemOnSelf();

	/** Test item on ally (Sapphire heal) - tests ally facing + animation */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugTestItemOnAlly();

	/** Print the active combatant's equipped primary weapon crystal state. */
	UFUNCTION(CallInEditor, Category = "Debug|CrystalWear")
	void DebugCrystalState();

	/** Print the active combatant's substat-modified wear prediction table (F->S). */
	UFUNCTION(CallInEditor, Category = "Debug|CrystalWear")
	void DebugWearTable();

	/** Sim worst case: S-tier action, L2 infused, on the active combatant's crystal. */
	UFUNCTION(CallInEditor, Category = "Debug|CrystalWear")
	void DebugSimCast_S_L2();

	/** Sim light case: matched-tier action (== crystal tier), L1 infused — isolates infusion-only wear. */
	UFUNCTION(CallInEditor, Category = "Debug|CrystalWear")
	void DebugSimCast_Matched_L1();

	/** Manually advance to next turn (debug - use when bAutoAdvanceTurns is false) */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugManualAdvanceTurn();

	/** Toggle auto-advance turns on/off */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugToggleAutoAdvance();

	/** Select target by index and trigger Selection camera (0, 1, 2 for enemies) */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugSelectTarget(int32 EnemyIndex);

	/** Execute attack on selected target with full camera flow */
	UFUNCTION(CallInEditor, Category = "Combat|Debug")
	void DebugAttackSelectedTarget();

	/** Currently selected target for debug */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Debug")
	int32 DebugSelectedTargetIndex = 0;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class FVoidRandomActionSpec;
	friend class FBossTurnCapsSpec;

	UPROPERTY()
	ECombatState CombatState;

	UPROPERTY()
	TArray<AActor *> LocalPartyCombatants;

	UPROPERTY()
	TArray<AActor *> OpposingPartyCombatants;

	/** §7 C3 — World Stat Points earned THIS encounter (enemy kills, caliber-scaled). Reset at
	 *  combat start; fed by OnCombatantDied; surfaced via OnWorldStatDraftReady on a player win. */
	UPROPERTY()
	int32 PendingWorldStatPool = 0; // OBSOLETE (B-223): the per-kill pool; delete after Crown's PIE pass

	// D-102
	TArray<TPair<EItemTier, EEncounterRank>> PendingLevelDropSources;

	TMap<TWeakObjectPtr<const AActor>, EEncounterRank> EnemyRanks;

	TSet<TWeakObjectPtr<const AActor>> SelfHealedBosses;

	// S-79 (Q-S79d): phases each boss had reached at its last turn start; a boss in HealHeldBosses is on its phase's first turn
	TMap<TWeakObjectPtr<const AActor>, int32> BossPhasesSeen;
	TSet<TWeakObjectPtr<const AActor>> HealHeldBosses;

	// S-79 (Q-S79c): boss damage each target took this turn
	TMap<TWeakObjectPtr<const AActor>, int32> BossTurnDamage;

	TMap<TWeakObjectPtr<const AActor>, int32> EnemyTierSteps;

	/** Death listener bound per-combatant in StartCombat (both teams), unbound at combat end — mirrors TurnManager's OnDied lifecycle. */
	UFUNCTION()
	void OnCombatantDied(AActor *Victim);

	// D-045
	// OBSOLETE (B-346): not called; an AI seat stays AI all fight (Q-21-audit).
	void TakeOverIfNoPlayerMemberLeft();

	UPROPERTY()
	AActor *CurrentActor;

	UPROPERTY()
	int32 CurrentTurnNumber;

	UPROPERTY()
	UTurnManager *TurnManagerRef;

	UPROPERTY()
	USkillEffectManager *SkillEffectManagerRef;

	UPROPERTY()
	UActionExecutor *ActionExecutorRef;

	FTimerHandle AutoAdvanceTimerHandle;

	// D-190
	FTimerHandle IdleTurnTimer;
	TWeakObjectPtr<AActor> IdleClockActor;
	TWeakObjectPtr<AActor> IdleTakenActor;
	void StartIdleTurnClock(AActor *Actor);
	void StopIdleTurnClock();
	void HandleIdleTurnTimeout();

	FTimerHandle KillShotHoldTimer;
	TWeakObjectPtr<AActor> LastEnemyDown;

	bool StartKillShotHold();
	void FinishKillShotHold();
	bool IsHoldingKillShot() const;

	UPROPERTY()
	UAIDecisionManager *AIDecisionManagerRef = nullptr;

	/** Owns the native combat HUD widgets. Created lazily on first combat start. */
	UPROPERTY(Transient)
	TObjectPtr<UCombatHUD> CombatHUD;

	/** Combat camera (B-157 sets its template sequences on BP_CombatOrchestrator). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCombatCameraDirector> CameraDirector;

	void TeardownCombatHUD();

	void BeginFirstTurn(int32 OpeningTeam);

	/** A boss cinematic ended: turn 1 starts (opening) or the held action request goes out (phase); B-406b: a held Execution turn fires its ritual. */
	UFUNCTION()
	void HandleBossCinematicFinished(EBossCinematicKind Kind);

	/** The camera director hides / shows the whole combat HUD around a boss cinematic. */
	UFUNCTION()
	void HandleCinematicHudHidden(bool bHudHidden);

	/** S-122b: the camera's turn-start hold has played: a request held for it goes out. */
	UFUNCTION()
	void HandleTurnStartHoldEnded();

	void ReleaseCombatResources();

	bool bWaitingForAsyncAction = false;

	bool bHoldingForBossOpening = false;
	bool bHoldingForBossCinematic = false;
	bool bHoldingForArmBeat = false;  // S-107b: the next action request waits for the arm beat (its HUD hide); S-122b: or the camera's turn-start hold
	void SendHeldArmBeatRequest();
	int32 PendingOpeningTeam = INDEX_NONE;

	TSharedPtr<FStreamableHandle> FightEffectsHandle;

	// Q-170c
	bool bTurnContinuesAfterAction = false;

	/** Combatants that have had a turn this fight. A first turn plays the fight-start bank without a regain (Q-170c2); per-fight state on the battle actor (D-064). */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> ActorsPastFirstTurn;

	TArray<FString> TurnSpends;

	bool BeginTurnActions(AActor *Actor);

	bool PayActionCost(const FAction &Action, FString &OutRefusedReason);

	// Q-170j
	bool CanContinueTurn(AActor *Actor) const;

	// Q-170c
	void EndTurnByChoice();

	void ExpireBonusActionsAtTurnEnd(AActor *Actor);

	/** Armed deferred activations (W-B). */
	UPROPERTY()
	TMap<int32, FDeferredActivation> DeferredPayloads;

	int32 NextPayloadId = 0;

	/** Bound to ActionExecutor::OnActionDeferredArmed — stashes the frozen ritual
	 *  in DeferredPayloads and schedules an Execution turn (W-B). */
	UFUNCTION()
	void HandleActionDeferredArmed(AActor *Caster, const FAction &Action, int32 DelayTurns);

	void FireScheduledExecution();

	bool StartActionAsync(const FAction &Action, FString &OutInvalidReason);

	// D-091
	void BeginFlee();

	void ProceedWithTurnStart();

	UFUNCTION()
	void HandleTurnStarted(AActor *Actor, int32 TurnNumber);

	// S-79
	void NoteBossTurnStart(AActor *Actor);

	UFUNCTION()
	void HandleCombatEnded(int32 FinalTurnCount);

	// Q-246
	void FinishCombat(ECombatState Result, bool bTurnManagerEnded);

	void SetCombatState(ECombatState NewState);
	void PrepareAllLoadoutsForBattle();

	void ConsumeAllUsedItems();
	void BindTurnManagerEvents();
	void UnbindTurnManagerEvents();

	void ProcessStartOfTurnEffects(AActor *Actor);
	void ProcessEndOfTurnEffects(AActor *Actor);

	void RequestActionFromActor(AActor *Actor);

	void HandleAsyncActionCompleted(const FActionResult &Result);

	ECombatState CheckWinCondition();
	int32 CountLivingMembers(const TArray<AActor *> &Team);
	bool IsActorAlive(AActor *Actor) const;

	int32 GetActorTeamIndex(AActor *Actor) const;
	TArray<AActor *> GetEnemyTeam(AActor *Actor) const;

	FCombatResult BuildCombatResult();

	// Q-159c, Q-246, Q-115b
	void ApplyBetweenCombatRepair();

	void ApplyBetweenCombatCrystalDestruction();

	UBrokenDarknessManager *GetBrokenDarknessManager(AActor *Actor) const;

	TArray<AActor *> GetCombatantsInRange(AActor *Origin, float Range);

	void ProcessBrokenDarknessOverflow(AActor *Actor);
};