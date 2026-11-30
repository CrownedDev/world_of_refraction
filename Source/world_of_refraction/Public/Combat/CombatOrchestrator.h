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

/**
 * One armed deferred activation (D8): a skill cast with ActivationDelay > 0.
 * Costs were paid at arm; the FAction is the frozen intent (stats resolve at
 * fire). Fired FIFO at turn start by the Stage 8c hook.
 */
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

// SPIKE RETIRED (Stage 12 SC8): the FSpike* structs are deleted — the
// production equivalents are FSkillVFXEntry / FSkillCastEntry on the skill
// data (EVFXAttach lives in SkillVFXEntry.h, hoisted Stage 10A).

/**
 * Delegate signatures
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatStateChanged, ECombatState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatResultReady, const FCombatResult &, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActorTurnStarted, AActor *, Actor, int32, TurnNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnActionRequested, AActor *, Actor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActionExecuted, AActor *, Actor, const FActionResult &, Result);

/** Fired at combat end on a PLAYER WIN when the encounter earned World Stat Points (§7 C3).
 *  Carries the pending pool; the deferred 5-pick-3 draft UI binds this to let the player allocate.
 *  INERT until that UI exists (like OnInventoryChanged was) — C3 only FIRES it. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWorldStatDraftReady, int32, PoolAmount);

/** B-223 (D-102): a won fight dropped pillar levels; they wait in the trial run for the player to place. */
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

	// ========================================
	// COMBAT CONTROL
	// ========================================

	/** Start combat between two parties. LocalParty is the local player's side
	 *  (TeamIndex 0), OpposingParty is whatever opposes them (TeamIndex 1).
	 *  Perspective-based: under PvP both sides are player parties, each client
	 *  seeing itself as LocalParty. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void StartCombat(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty, EAIDifficulty Difficulty = EAIDifficulty::Medium);

	/** Fired once combat has started (after TurnManager::InitializeCombat).
	 *  Native default builds the combat HUD via UCombatHUD. A BP override REPLACES
	 *  the native build — delete the BP_CombatOrchestrator override to cut over. */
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

	// ========================================
	// ACTION SUBMISSION
	// ========================================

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

	// ========================================
	// QUERY
	// ========================================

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

	/** True while a submitted action's montages / projectiles are still running (the turn ends when it completes). */
	bool IsWaitingForAsyncAction() const { return bWaitingForAsyncAction; }

	/** Check if actor is AI-controlled */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsActorAIControlled(AActor *Actor) const;

	/** B-453e (D-190): the player did something in the battle menu: the idle clock for their turn starts again. */
	void NoteTurnActivity();

	/** B-453e: the AI plays the rest of Actor's turn because its player idled ("AI finishes my turn when I idle"). */
	bool IsAIFinishingIdleTurn(const AActor *Actor) const { return Actor && IdleTakenActor.Get() == Actor; }

	/** B-453e: a player turn waits this long for a choice before the AI takes it (with the setting on). */
	static float GetIdleTurnSeconds();

	/** D-042 placeholder until enemies have authored cells (Q-149): a Refractor (Caster) starts in the
	 *  Back row, anyone else in the Front row. */
	static ECombatRow GetPlaceholderEnemyStartRow(const AActor *Enemy);

	/** D-026: why Actor can't be switched between you and the AI now (no fight, not your
	 *  party, not its turn, an action running, the leader); empty when it can. */
	FText GetControlSwitchRefusedReason(AActor *Actor) const;

	/** Debug only since B-346 (Q-21-audit: seats are fixed for the fight; `wor.Combat.SwitchControl`).
	 *  D-026 (B-071): switch a party member between you and the AI on its turn, and hand the
	 *  turn to the new driver (the AI decides, or the command menu opens). False when refused. */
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

	/** D-091: the fight's rank (set before StartCombat); only a Normal fight can be fled. */
	UFUNCTION(BlueprintCallable, Category = "Combat|Flee")
	void SetEncounterRank(EEncounterRank Rank) { EncounterRank = Rank; }

	UFUNCTION(BlueprintPure, Category = "Combat|Flee")
	EEncounterRank GetEncounterRank() const { return EncounterRank; }

	/** B-185: who struck first on the map (set before StartCombat); that side takes the opening round. */
	UFUNCTION(BlueprintCallable, Category = "Combat|FirstStrike")
	void SetFirstStrike(EFirstStrike InFirstStrike) { FirstStrike = InFirstStrike; }

	UFUNCTION(BlueprintPure, Category = "Combat|FirstStrike")
	EFirstStrike GetFirstStrike() const { return FirstStrike; }

	/** Why Actor can't flee right now (combat not running, not on the local party, a mini-boss or
	 *  boss fight); empty when it can. A stunned actor is refused by ValidateAction (D-023). */
	UFUNCTION(BlueprintPure, Category = "Combat|Flee")
	FText GetFleeRefusedReason(AActor *Actor) const;

	/** D-096: why Actor can't step one row toward the front (bForward) or the back now (no fight,
	 *  not its turn, stunned, already moved this turn, already in the last row); empty when it can. */
	UFUNCTION(BlueprintPure, Category = "Combat|Row")
	FText GetRowMoveRefusedReason(AActor *Actor, bool bForward) const;

	/** B-230b: the refusal for a step off the grid's edge (forward from the front row, back from the back row), empty
	 *  otherwise. Shared with a client's menu, which has no orchestrator but reads the replicated row. */
	static FText GetRowEdgeRefusal(ECombatRow Row, bool bForward);

	/** D-096: free, once per turn: step one row, into any free slot of that row (B-342, D-134: an ally
	 *  never blocks; only a full row refuses). Row bonuses apply from the new row at once (the grid is
	 *  read per hit). OBSOLETE (B-588): the menu's Step Forward / Back became Position (TryMoveToRow); kept until
	 *  PIE, with the MoveRowForward / MoveRowBack free commands. */
	bool TryMoveRow(AActor *Actor, bool bForward, FText &OutRefusedReason);

	/** B-588 (D-263): why Actor can't move to Row now (no fight, not its turn, stunned, already moved this turn,
	 *  already in that row, that row full); empty when it can. The Position picker's rows read this. */
	FText GetMoveToRowRefusedReason(AActor *Actor, ECombatRow Row) const;

	/** B-588 (D-263, PA-32): free, once per turn: move to any row (Front to Back in one move), into a free slot
	 *  there. Shares the turn's one move with TryMoveRow. */
	bool TryMoveToRow(AActor *Actor, ECombatRow Row, FText &OutRefusedReason);

	// ========================================
	// EVENTS
	// ========================================

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnCombatStateChanged OnCombatStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnCombatResultReady OnCombatResultReady;

	/** §7 C3 — fired at combat end on a player WIN when PendingWorldStatPool > 0. The 5-pick-3
	 *  draft UI binds this (deferred); nothing consumes it yet.
	 *  OBSOLETE (B-223, D-102): replaced by OnLevelDropsReady; delete after Crown's PIE pass. */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnWorldStatDraftReady OnWorldStatDraftReady;

	/** B-223 (D-102): fired at combat end on a player win that dropped pillar levels (already added to the
	 *  trial run's unspent levels). B-223b: Levels is the whole party's total; each member's share is
	 *  UTrialRunSubsystem::GetUnspentLevels. */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnLevelDropsReady OnLevelDropsReady;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnActorTurnStarted OnActorTurnStarted;

	/** Broadcast when waiting for action input (UI should show action menu) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnActionRequested OnActionRequested;

	/** Broadcast when action execution completes (for UI feedback) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnActionExecuted OnActionExecuted;

	// ========================================
	// CONFIGURATION
	// ========================================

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

	/** D-091: this fight's rank; per-fight state on the orchestrator (D-064). */
	UPROPERTY(VisibleInstanceOnly, Category = "Combat|Flee")
	EEncounterRank EncounterRank = EEncounterRank::Normal;

	/** B-185: per-fight state on the orchestrator (D-064). */
	UPROPERTY(VisibleInstanceOnly, Category = "Combat|FirstStrike")
	EFirstStrike FirstStrike = EFirstStrike::None;

	/** D-096: the current actor's free row move is spent; reset at each turn start. */
	bool bRowMoveUsedThisTurn = false;

	/** The refusals every row move shares (no fight, not the turn, stunned, used, off the grid); fills OutPosition. */
	FText GetRowMoveTurnRefusal(AActor *Actor, FCombatGridPosition &OutPosition) const;

	// ========================================
	// ACTION PIPS (B-170c, ActionPips.md §3.3)
	// ========================================

	/** Q-170b: why Actor can't pay Action's action cost now: above its Max Actions ("Costs more actions than you
	 *  can hold.") or above its bank ("Needs 2 actions."). Empty when it can.
	 *  The menu greys a skill with it (B-170e); the submit paths refuse with it. */
	UFUNCTION(BlueprintPure, Category = "Combat|Actions")
	FText GetActionCostRefusedReason(AActor *Actor, const FAction &Action) const;

	/** "Hero's turn: Basic Attack -1, Ability -1 (0 left)": the current turn's action spends (wor.Actions.Print). */
	FString GetTurnSpendsString() const;

	// ========================================
	// DEBUG TOOLS
	// ========================================

	// SPIKE RETIRED (Stage 12 SC8) — the Spike* montages/arrays/handlers are
	// deleted; Crown resaves BP_CombatOrchestrator once so UE drops the
	// orphaned Spike* property data.

	/** Override actor for debug commands (if set, uses this instead of CurrentActor) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Debug")
	AActor *DebugOverrideActor = nullptr;

	/** Helper to get actor for debug commands */
	AActor *GetDebugActor() const;
	/** B-256 (DRY audit A17): the first member of Actor's opposing team, or null (the debug commands' target). */
	AActor *GetDebugOpponent(AActor *Actor) const;

	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	void DebugPrintCombatState();

	// ==================== WORLD STATS (§7 C3 — earn pool) ====================

	/** Current encounter's accumulated World Stat Point pool (filled by enemy kills; reset at
	 *  combat start). Read by the draft event / debug. */
	UFUNCTION(BlueprintPure, Category = "Combat|WorldStats")
	int32 GetPendingWorldStatPool() const { return PendingWorldStatPool; }

	/** B-223: enemies defeated this fight whose level drops are rolled on a win. */
	int32 GetPendingLevelDropSources() const { return PendingLevelDropSources.Num(); }

	/** B-223: Enemy's own rank (its team's, B-224b) for its level drop; set by the battle mode at spawn. An enemy
	 *  without one uses the fight's rank. */
	void SetEnemyRank(const AActor *Enemy, EEncounterRank Rank) { EnemyRanks.Add(Enemy, Rank); }

	/** B-405: Enemy's own rank (SetEnemyRank), else the fight's. Read by the camera (boss height, kill shot). */
	EEncounterRank GetEnemyRank(const AActor *Enemy) const
	{
		const EEncounterRank *OwnRank = EnemyRanks.Find(Enemy);
		return OwnRank ? *OwnRank : EncounterRank;
	}

	/** B-187b: Enemy's tier steps (a revived mini-boss's team, Q-187b) for its level drop; set by the battle mode at
	 *  spawn, as SetEnemyRank. 0 when unset. */
	void SetEnemyTierSteps(const AActor *Enemy, int32 Steps) { EnemyTierSteps.Add(Enemy, FMath::Max(0, Steps)); }

	/** DEBUG-ONLY: dump the entire pending pool into the player team's Mind via AddEarnedWorldStat,
	 *  then clear the pool. NOT the real draft (that's the deferred 5-pick-3 UI on
	 *  OnWorldStatDraftReady) — this just proves the pool→grant pipe end-to-end in PIE. */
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

	// ========================================
	// CRYSTAL WEAR DEBUG (forwards to UCrystalManager WOR_* methods)
	// ========================================
	// CallInEditor must be parameterless; each button is a fixed scenario.
	// All forwarders resolve the active combatant via TurnManager inside
	// the WOR_ methods — no orchestrator-side state needed.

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
	friend class FVoidRandomActionSpec; // B-199: drives RequestActionFromActor on a Void break

	// ========================================
	// INTERNAL STATE
	// ========================================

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

	/** B-223 (D-102): each defeated enemy's tier and rank, rolled (TrialGate::RollLevelDrops) only on a win so the
	 *  fight's own random draws don't shift. */
	TArray<TPair<EItemTier, EEncounterRank>> PendingLevelDropSources;

	/** B-223: each spawned enemy's own rank (SetEnemyRank); two enemies of one asset can differ. */
	TMap<TWeakObjectPtr<const AActor>, EEncounterRank> EnemyRanks;

	/** B-187b: each spawned enemy's tier steps (SetEnemyTierSteps). */
	TMap<TWeakObjectPtr<const AActor>, int32> EnemyTierSteps;

	/** Death listener bound per-combatant in StartCombat (both teams), unbound at combat end —
	 *  mirrors TurnManager's OnDied lifecycle. Enemy (OpposingParty) deaths add caliber WSP to the pool;
	 *  player (LocalParty) deaths are ignored. UFUNCTION so it can bind to the dynamic OnDied delegate. */
	UFUNCTION()
	void OnCombatantDied(AActor *Victim);

	/** OBSOLETE (B-346): not called; an AI seat stays AI all fight (Q-21-audit).
	 *  D-045: once no living local member is player-driven, you take over the AI members
	 *  still standing (from their next turn), unless the party's "Let AI finish" is set. */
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

	/** B-453e (D-190): the idle clock on a player's action, and whose turn the AI took over after it ran out (until the
	 *  next turn starts). */
	FTimerHandle IdleTurnTimer;
	TWeakObjectPtr<AActor> IdleClockActor;
	TWeakObjectPtr<AActor> IdleTakenActor;
	void StartIdleTurnClock(AActor *Actor);
	void StopIdleTurnClock();
	void HandleIdleTurnTimeout();

	// B-405 (R14): the kill shot's hold between the last enemy's death and the end of a won fight.
	FTimerHandle KillShotHoldTimer;
	TWeakObjectPtr<AActor> LastEnemyDown;

	/** B-405: plays the kill shot on the last enemy down and sets the hold timer. False when no kill shot shows (no
	 *  viewer, as in headless tests): the caller ends the fight at once, as before. */
	bool StartKillShotHold();
	/** B-405: the hold is over: the won fight ends (rewards, return to the world). */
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

	/** B-406: turn 1 (TurnManager InitializeCombat) and the HUD; after a boss's opening cinematic when it has one. */
	void BeginFirstTurn(int32 OpeningTeam);

	/** B-406: a boss cinematic ended: turn 1 starts (opening) or the held action request goes out (phase); B-406b: a
	 *  held Execution turn fires its ritual. */
	UFUNCTION()
	void HandleBossCinematicFinished(EBossCinematicKind Kind);

	/** B-406: the camera director hides / shows the whole combat HUD around a boss cinematic. */
	UFUNCTION()
	void HandleCinematicHudHidden(bool bHudHidden);

	/** Shared end-of-combat cleanup for ALL three end paths (win in OnActionCompleted,
	 *  TurnManager-driven HandleCombatEnded, ForceEndCombat): timers, TurnManager +
	 *  per-actor OnDied unbinds, weather, effects, status bars, loadout battle state,
	 *  grid, AI/menu back-refs. Call BEFORE the team arrays are emptied. Idempotent. */
	void ReleaseCombatResources();

	/** Track if we're waiting for async action to complete */
	bool bWaitingForAsyncAction = false;

	/** B-406: waiting (with bWaitingForAsyncAction) on a boss cinematic: the opening before turn 1 (with the team that
	 *  opens), or a phase cinematic before the next action request or, on an Execution turn, the ritual fire (B-406b)
	 *  (no defence timing until the HUD is back). */
	bool bHoldingForBossOpening = false;
	bool bHoldingForBossCinematic = false;
	int32 PendingOpeningTeam = INDEX_NONE;

	/** B-663: the fight's effects, loaded at setup (WoRFightEffects::Preload) and held until the fight ends. */
	TSharedPtr<FStreamableHandle> FightEffectsHandle;

	/** B-170c (Q-170c): the action just paid for leaves the turn open (a skill, spell, item, ritual arming or
	 *  switch in an action-pips fight). Read and cleared by OnActionCompleted, so every other way there (Defend,
	 *  End Turn, a pass, auto-advance, an Execution turn, a death at turn start) ends the turn as before. */
	bool bTurnContinuesAfterAction = false;

	/** B-170c: combatants that have had a turn this fight. A first turn plays the fight-start bank without a
	 *  regain (Q-170c2); per-fight state on the battle actor (D-064). */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> ActorsPastFirstTurn;

	/** B-170c: the current turn's spends, for GetTurnSpendsString. Reset at each turn start. */
	TArray<FString> TurnSpends;

	/** B-170c (ActionPips.md §1): the turn's actions, in Crown's order: (1) the regain (not on the actor's first
	 *  turn), (2) the start-of-turn action changes (B-170d), (3) only then the check. False = no actions, no turn. */
	bool BeginTurnActions(AActor *Actor);

	/** B-170c: in an action-pips fight, refuses an action the bank can't pay (OutRefusedReason) or spends its
	 *  cost and sets bTurnContinuesAfterAction. Outside one, pays nothing and the turn ends after it (as built). */
	bool PayActionCost(const FAction &Action, FString &OutRefusedReason);

	/** B-170c: after an action, whether Actor is asked again: alive, not on an Execution turn, not Void-broken
	 *  (its random turn is one action), not stunned, actions left, fewer than SKILLS_PER_TURN_MAX skills used
	 *  (Q-170j). B-170f: the AI is asked again too, and banks by choosing End Turn. */
	bool CanContinueTurn(AActor *Actor) const;

	/** B-170c (Q-170c): End Turn: the turn ends now and the actions left up to Max stay banked (Q-170f2). */
	void EndTurnByChoice();

	/** Q-170f2 (Crown, 2026-11-12): at the end of Actor's own turn in an action-pips fight, its bonus actions above
	 *  Max are lost (UCharacterDataComponent::ExpireActionsAboveMax). Not on an Execution turn. */
	void ExpireBonusActionsAtTurnEnd(AActor *Actor);

	/** Armed deferred activations (W-B). Keyed by an orchestrator-owned PayloadId
	 *  handed to TurnManager::ScheduleExecutionTurn at arm; looked up by the same
	 *  handle when the scheduled Execution turn fires. Lives HERE, not on
	 *  TurnManager — its AdvanceSimState is replayed 16x per belt-preview rebuild.
	 *  The countdown is OWNED BY TurnManager now (delay burns on Normal turns in
	 *  AdvanceSimState); this map only holds the frozen intent. Cleared on every
	 *  combat-end path. */
	UPROPERTY()
	TMap<int32, FDeferredActivation> DeferredPayloads;

	/** Monotonic source for DeferredPayloads keys / ScheduleExecutionTurn handles. */
	int32 NextPayloadId = 0;

	/** Bound to ActionExecutor::OnActionDeferredArmed — stashes the frozen ritual
	 *  in DeferredPayloads and schedules an Execution turn (W-B). */
	UFUNCTION()
	void HandleActionDeferredArmed(AActor *Caster, const FAction &Action, int32 DelayTurns);

	/** Execution-turn fire (Option 2): looks up the frozen FDeferredActivation by
	 *  the current turn's PayloadId, sets bIsDeferredFire, and runs the ritual
	 *  through the same async start a normal action uses — completion routes through
	 *  HandleAsyncActionCompleted (return → finalize → single AdvanceToNextTurn),
	 *  same as any normal turn. A refused fire advances the turn. */
	void FireScheduledExecution();

	/** Guards, validates and starts Action for CurrentActor on the async path; the turn ends
	 *  in HandleAsyncActionCompleted. False if it didn't start: OutInvalidReason is set when
	 *  the action itself was invalid, empty when a guard refused it (no actor or executor, or
	 *  an action already running). */
	bool StartActionAsync(const FAction &Action, FString &OutInvalidReason);

	/** D-091: the party flees. Takes the Gold cost from every local-party wallet, reports the
	 *  action, and ends the fight as Fled on the next tick (out of the action call stack). */
	void BeginFlee();

	/** Normal turn-start flow AFTER rituals fire: start-of-turn effects (DoT),
	 *  BD overflow, death check, turn broadcast, then RequestActionFromActor.
	 *  Split from HandleTurnStarted (8c rev) so the deferred-fire chain can
	 *  resume it once the due list drains. */
	void ProceedWithTurnStart();

	// ========================================
	// TURN MANAGER EVENT HANDLERS
	// ========================================

	UFUNCTION()
	void HandleTurnStarted(AActor *Actor, int32 TurnNumber);

	UFUNCTION()
	void HandleCombatEnded(int32 FinalTurnCount);

	/** B-246 (DRY audit A7, Q-246): the one end of a fight, however it ends: effects cleared, broken crystals
	 *  destroyed then repair on a finished (won or lost) fight, gear written back, the TurnManager ended
	 *  unless it ended the fight, the result broadcast (and the win-only draft), resources released, every
	 *  per-fight field reset, Idle. */
	void FinishCombat(ECombatState Result, bool bTurnManagerEnded);

	// ========================================
	// INTERNAL METHODS
	// ========================================

	void SetCombatState(ECombatState NewState);
	/** Prepare all combatants' loadouts for battle */
	void PrepareAllLoadoutsForBattle();

	/** Consume used items from all combatants' inventories after battle */
	void ConsumeAllUsedItems();
	void BindTurnManagerEvents();
	void UnbindTurnManagerEvents();

	// Status effect processing (delegates to SkillEffectManager)
	void ProcessStartOfTurnEffects(AActor *Actor);
	void ProcessEndOfTurnEffects(AActor *Actor);

	// Action request (broadcasts to UI/AI)
	void RequestActionFromActor(AActor *Actor);

	// Async action callback
	void HandleAsyncActionCompleted(const FActionResult &Result);

	// Win condition
	ECombatState CheckWinCondition();
	int32 CountLivingMembers(const TArray<AActor *> &Team);
	bool IsActorAlive(AActor *Actor) const;

	// Team helpers
	int32 GetActorTeamIndex(AActor *Actor) const;
	TArray<AActor *> GetEnemyTeam(AActor *Actor) const;

	// Result building
	FCombatResult BuildCombatResult();

	/** Apply +REPAIR_PER_BATTLE via CrystalBreak::RepairOn to every combatant's attached gems
	 *  (not broken ones) and evolutions (broken included, Q-159c), plus a primary-slot
	 *  evolution. Fired by FinishCombat when a fight finishes won or lost, however it ended
	 *  (B-246, Q-246); a flee, draw or abort keeps its wear (Q-115b). */
	void ApplyBetweenCombatRepair();

	/** Phase B — Crystal destruction at combat end.
	 *  Iterates every active combatant's rings and weapons; for any broken crystal,
	 *  clears the slotted crystal reference (preserves the ring/weapon, removes the
	 *  destroyed crystal). Runs BEFORE ApplyBetweenCombatRepair so destroyed crystals
	 *  aren't candidates for repair.
	 *  No UI delegate — destruction is silent; player learns via empty crystal slot
	 *  in next combat's UI (capability queries return no spells / no element). */
	void ApplyBetweenCombatCrystalDestruction();
	// ========================================
	// BROKEN DARKNESS HELPERS
	// ========================================

	/** Get BrokenDarknessManager from an actor */
	UBrokenDarknessManager *GetBrokenDarknessManager(AActor *Actor) const;

	/** Get all combatants within range of an actor (excludes the actor itself) */
	TArray<AActor *> GetCombatantsInRange(AActor *Origin, float Range);

	/** Process BD overflow effects for an actor (aura damage, self-damage, drain) */
	void ProcessBrokenDarknessOverflow(AActor *Actor);
};