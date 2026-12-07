// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/WoRFightSubsystem.h"
#include "Combat/TurnRotation.h"
#include "TurnManager.generated.h"

namespace TurnManagerTeams
{
	constexpr int32 LOCAL_TEAM_INDEX = 0;
	constexpr int32 OPPOSING_TEAM_INDEX = 1;
}

class USkillEffectManager;
struct FWoRStatLayers;

/** The KIND of a scheduled/current turn. */
UENUM(BlueprintType)
enum class ETurnType : uint8
{
	Normal,
	Bonus,
	Execution
};

/**
 * Turn debt tracking for individual combatants
 */
USTRUCT(BlueprintType)
struct FCombatantTurnDebt
{
	GENERATED_BODY()

	UPROPERTY()
	AActor *Actor = nullptr;

	UPROPERTY()
	int32 TeamIndex = 0;

	UPROPERTY()
	int32 PositionInTeam = 0;

	UPROPERTY()
	int32 TurnsTaken = 0;

	/** The base turn speed (B-042v), read by GetEffectiveTurnSpeed for the GAS turn speed. B-170h2: it no longer
	 *  orders turns (the fixed rotation does); the Turn Speed family goes with B-170h3. */
	UPROPERTY()
	int32 CachedSpeed = 0;

	/** First strike (B-185): this combatant's side was struck first, so it waits until the
	 *  other side has taken its opening round. Cleared for everyone when that round is done. */
	UPROPERTY()
	bool bWaitsForOpening = false;

	/** This combatant's next turns removed by SkipNextTurn. (D-133) */
	UPROPERTY()
	int32 TurnsToSkip = 0;
};

/** A pinned bonus turn (Emerald). */
USTRUCT()
struct FScheduledTurn
{
	GENERATED_BODY()

	UPROPERTY()
	AActor *Actor = nullptr;

	UPROPERTY()
	int32 TurnsRemaining = 0;

	UPROPERTY()
	int32 Count = 1; // bonus turns this entry grants when it fires (S-rank=2)

	/** What kind of pinned turn this is. */
	UPROPERTY()
	ETurnType Type = ETurnType::Bonus;

	/** Opaque payload handle. */
	UPROPERTY()
	int32 PayloadId = INDEX_NONE;

	/** Frozen spell speed (caster CalculateSpellSpeed at arm). */
	UPROPERTY()
	float SortKey = 0.0f;

	/** Granted by GrantBonusTurn. Lands immediately after the current turn: it sits at the front of the queue, behind only earlier land-next grants. (D-133) */
	UPROPERTY()
	bool bLandsNext = false;
};

/** One slot of a turn-order preview. */
USTRUCT(BlueprintType)
struct FPreviewTurnEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Turn Manager")
	AActor *Actor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Turn Manager")
	bool bIsBonusTurn = false;

	// RESERVED: hard-pinned positional turns (feel pass). Always false until then —
	// no producer sets it; appended at the END so existing BP reads stay layout-safe.
	UPROPERTY(BlueprintReadOnly, Category = "Turn Manager")
	bool bIsForced = false;

	/** The kind of turn at this slot — Normal (debt pick), Bonus (Emerald), or Execution (inserted ritual fire). */
	UPROPERTY(BlueprintReadOnly, Category = "Turn Manager")
	ETurnType Type = ETurnType::Normal;

	/** The scheduled entry's opaque payload handle, carried out of AdvanceSimState the same way Type is (W-B). */
	UPROPERTY(BlueprintReadOnly, Category = "Turn Manager")
	int32 PayloadId = INDEX_NONE;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTurnStarted, AActor *, Actor, int32, TurnNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCombatEnded, int32, FinalTurnCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSpeedChanged, AActor *, Actor);
// D-064
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRoundAdded);

/** TurnManager - per-fight world subsystem (B-336) Orders turns by the fixed rotation (B-170b, ActionPips.md §3.2: the sides alternate, the leading side first; FTurnRotation), with pinned turns (bonus, a ritual's Execution turn) fired ahead of the next seat. */
UCLASS()
class WORLD_OF_REFRACTION_API UTurnManager : public UWoRFightSubsystem
{
	GENERATED_BODY()

public:
	UTurnManager();

	/** Initialize combat with two teams. OpeningTeam (B-185 first strike): that team (0 = local
	 *  party, 1 = opposing) takes its whole opening round before the other side moves;
	 *  -1 (INDEX_NONE) = no advantage. */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void InitializeCombat(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty, int32 OpeningTeam = -1);

	/** End combat */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void EndCombat();

	/** S-102: a fight left before its end (quit, reload, the world closing) still counts as run fight time, logged as unfinished.
	 *  Once per fight: EndCombat after it adds nothing. */
	void RecordUnfinishedFightTime();
	bool IsFightClockOpen() const { return FightClockStart > 0.0; }

	virtual void Deinitialize() override;

	/** Advance to next turn */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void AdvanceToNextTurn();

	/** Get current actor */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	AActor *GetCurrentActor() const;

	int32 GetEffectiveTurnSpeed(const AActor *Actor) const;

	bool GetTurnSpeedLayers(const AActor *Actor, FWoRStatLayers &OutLayers) const;

	/** True when the CURRENT turn is a bonus turn being taken (Emerald). */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	bool GetCurrentTurnIsBonus() const { return bCurrentTurnIsBonus; }

	/** The kind of the CURRENT turn (Normal / Bonus / Execution). */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	ETurnType GetCurrentTurnType() const { return CurrentTurnType; }

	/** The payload handle of the CURRENT turn — the orchestrator's key to the frozen ritual when this is an Execution turn (W-B). */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	int32 GetCurrentTurnPayloadId() const { return CurrentTurnPayloadId; }

	/** Preview next N turns. */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	TArray<FPreviewTurnEntry> PreviewTurnOrder(int32 NumTurns) const;

	/** Is combat active */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	bool IsCombatActive() const { return bCombatActive; }
	int32 GetTurnCount() const { return GlobalTurnCount; }

	/** Notify that actor's speed changed: its base turn speed is read again and OnSpeedChanged broadcast (the GAS
	 *  attribute sync listens). Speed no longer moves turns (B-170h2); the callers go with B-170h3. */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void OnActorSpeedChanged(AActor *Actor);

	/** Notify that actor died */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void OnActorDied(AActor *Actor);

	/** Notify that actor was resurrected */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void OnActorResurrected(AActor *Actor);

	/** OBSOLETE (B-341, B-170h2): a no-op. Extra Action grants through GrantBonusTurn (D-133); the turn debt it
	 *  credited went with the speed timeline (B-170h2). Kept for Blueprint callers until B-170h3. */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void RequestExtraTurn(AActor *Actor, bool bIsBonusTurn = false);

	/** OBSOLETE (B-170h2): a no-op. The fixed rotation has no place delays: Wind's break takes an action instead
	 *  (B-170d). Kept for Blueprint callers until B-170h3. */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void DelayNextTurn(AActor *Actor, int32 Places);

	// D-133

	/** Count bonus turns for Actor, landing immediately after the current turn (ahead of the speed pick and of ready pinned turns; behind earlier land-next grants). (D-052, Q-297) */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void GrantBonusTurn(AActor *Actor, int32 Count = 1);

	/** Remove Actor's next Count turns (Normal or Bonus; a ritual's Execution turn still fires). */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void SkipNextTurn(AActor *Actor, int32 Count = 1);

	/** Skips Actor still has waiting (0 when not in the fight). Debug and specs. */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	int32 GetTurnsToSkip(const AActor *Actor) const;

	/** OBSOLETE (B-341): Emerald grants through GrantBonusTurn (lands next) since D-133; kept for
	 *  the specs that pin the delayed path until PIE.
	 *  Schedule Count pinned bonus turn(s) for Actor, firing after DelayTurns turns
	 *  (Emerald). DelayTurns >= 0 is valid: 0 fires on the very next scheduler step (the
	 *  S-rank immediate case, Count=2 → two back-to-back). Pinned: the fire preempts the
	 *  rotation's next seat; every turn taken burns the delay. A dead/invalid grantee's
	 *  entry is dropped at fire time without emitting a turn. */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void ScheduleBonusTurn(AActor *Actor, int32 DelayTurns, int32 Count = 1);

	/** Schedule an Execution Turn (W-A) — an inserted special turn that fires a deferred ritual. */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager")
	void ScheduleExecutionTurn(AActor *Caster, int32 DelayTurns, int32 PayloadId, float SpellSpeed);

	// Q-624c
	static bool CountsTurnOf(const FScheduledTurn &Entry, const AActor *TurnTaker);

	UPROPERTY(BlueprintAssignable, Category = "Turn Manager|Events")
	FOnTurnStarted OnTurnStarted;

	/** Broadcast when the live turn order adds a round (never for the belt preview). */
	UPROPERTY(BlueprintAssignable, Category = "Turn Manager|Events")
	FOnRoundAdded OnRoundAdded;

	UPROPERTY(BlueprintAssignable, Category = "Turn Manager|Events")
	FOnCombatEnded OnCombatEnded;

	UPROPERTY(BlueprintAssignable, Category = "Turn Manager|Events")
	FOnSpeedChanged OnSpeedChanged;

	/** Get all actors on a specific team */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	TArray<AActor *> GetTeamMembers(int32 TeamIndex) const;

	/** Get the team index for an actor (-1 if not in combat) */
	UFUNCTION(BlueprintPure, Category = "Turn Manager")
	int32 GetActorTeam(AActor *Actor) const;

	UFUNCTION(BlueprintCallable, Category = "Turn Manager|Debug")
	void DebugPrintTurnOrder();

	/** Formatted snapshot of the pinned bonus-turn queue (Emerald) — each scheduled
	 *  actor + its remaining normal-turn delay + count. For log/screen inspection. */
	UFUNCTION(BlueprintPure, Category = "Turn Manager|Debug")
	FString GetPendingTurnsString() const;

	/** Dump the bonus-turn queue to the log + on-screen (mirrors DebugPrintTurnOrder).
	 *  Inspect the scheduler mid-combat without constructing the Emerald-use path. */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager|Debug")
	void DebugPrintPendingTurns();

	/** Log TurnBelt in DebugPrintTurnOrder's slot format so output diffs by eye.
	 *  Console trigger is wor.Turns.PrintBelt (in the .cpp) — a subsystem
	 *  is not on the engine's Exec dispatch chain. */
	UFUNCTION(BlueprintCallable, Category = "Turn Manager|Debug")
	void DebugPrintBelt();

	FString GetTurnModeString() const;

private:

	UPROPERTY()
	TArray<FCombatantTurnDebt> Combatants;

	/** Pinned pending bonus turns (Emerald). */
	UPROPERTY()
	TArray<FScheduledTurn> PendingTurns;

	/** Materialized upcoming turns (excludes the current turn). */
	UPROPERTY()
	TArray<FPreviewTurnEntry> TurnBelt;

	UPROPERTY()
	AActor *CurrentActor;

	/** Whether the current turn is a bonus turn being taken (Emerald). */
	UPROPERTY()
	bool bCurrentTurnIsBonus = false;

	/** The kind of the current turn (Normal / Bonus / Execution). */
	UPROPERTY()
	ETurnType CurrentTurnType = ETurnType::Normal;

	/** The payload handle of the current turn (Execution → the orchestrator's frozen-ritual key; INDEX_NONE otherwise). */
	UPROPERTY()
	int32 CurrentTurnPayloadId = INDEX_NONE;

	UPROPERTY()
	AActor *PreviousActor;

	UPROPERTY()
	int32 GlobalTurnCount;

	// S-98: when InitializeCombat ran, for the run's [RunTime] fight line; 0 once the fight's time is recorded (S-102)
	double FightClockStart = 0.0;

	void RecordFightClock(bool bFinished);

	UPROPERTY()
	bool bCombatActive;

	FTurnRotation Rotation;

	bool AdvanceSimState(TArray<FCombatantTurnDebt> &State,
						 TArray<FScheduledTurn> &Pending,
						 FTurnRotation &RotationState,
						 FPreviewTurnEntry &OutEntry,
						 bool *bOutRoundAdded = nullptr) const;

	void RebuildBelt();

	void CacheActorStats(FCombatantTurnDebt &Combatant);

	int32 ComputeCachedTurnSpeed(const AActor *Actor) const;

	bool BuildTurnSpeedLayers(const AActor *Actor, int32 CachedSpeed, FWoRStatLayers &OutLayers) const;
	int32 EffectiveTurnSpeedOf(const AActor *Actor, int32 CachedSpeed) const;
	const FCombatantTurnDebt *FindCombatantEntry(const AActor *Actor) const;

	/** Lazy-acquired SkillEffectManager pointer used by BuildTurnSpeedLayers to fold ModifyTurnSpeed / TurnSpeedBuff / TurnSpeedDebuff into the effective speed. */
	UPROPERTY()
	mutable USkillEffectManager *SkillEffectManagerRef = nullptr;

	USkillEffectManager *GetSkillEffectManager() const;
};