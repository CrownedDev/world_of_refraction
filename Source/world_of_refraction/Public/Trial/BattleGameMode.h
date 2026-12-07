// D-155

#pragma once

#include "Combat/Actions/ActionStructs.h"
#include "Combat/CombatOrchestrator.h"
#include "Trial/TrialDrops.h"
#include "CoreMinimal.h"
#include "Combat/Defense/EDefenseType.h"
#include "GameFramework/GameModeBase.h"
#include "Memory/MemoryConditions.h"
#include "Trial/DefeatRules.h"
#include "BattleGameMode.generated.h"

class UCharacterData;
class UCombatResultsWidget;
class UFightTriggers;
class UStatusBuildupManager;
struct FFieldStrike;
struct FRolledEnemyKit;
class UTrialRunSubsystem;

UCLASS()
class WORLD_OF_REFRACTION_API ABattleGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    // D-046
    ABattleGameMode();

    /** Pawn class spawned per LocalParty (player-side) CharacterData. */
    UPROPERTY(EditDefaultsOnly, Category = "Battle")
    TSoftClassPtr<APawn> DefaultPlayerPawnClass;

    /** Pawn class spawned per OpposingParty (enemy-side) CharacterData. */
    UPROPERTY(EditDefaultsOnly, Category = "Battle")
    TSoftClassPtr<APawn> DefaultEnemyPawnClass;

    /** Orchestrator class (BP_CombatOrchestrator — the BP subclass carries the
     *  OnCombatStartedUI HUD hook; raw C++ = no HUD). */
    UPROPERTY(EditDefaultsOnly, Category = "Battle")
    TSoftClassPtr<ACombatOrchestrator> OrchestratorClass;

    /** Results screen shown before returning to the trial. Null = native UCombatResultsWidget. */
    UPROPERTY(EditDefaultsOnly, Category = "Battle")
    TSoftClassPtr<UCombatResultsWidget> ResultsWidgetClass;

    // D-016
    static bool CanEnterCombat(const AActor *Combatant);

    /** S-74: sizes a spawned enemy (EnemySizeRules clamps it to 1..1.5) and lifts a character by its capsule's growth so its feet stay on the floor. */
    static void ApplyEnemyScale(AActor &Enemy, float Scale);

protected:
    virtual void BeginPlay() override;

private:
    void BootstrapCombat();

    APawn *SpawnCombatant(UClass *PawnClass, UCharacterData *Data, const FTransform &SpawnTransform, const FGuid &MemberId = FGuid(),
                          const FRolledEnemyKit *Kit = nullptr);

public:
    static int32 ApplyFieldStrikeTo(UStatusBuildupManager &Buildup, AActor *Source, const TArray<AActor *> &Enemies,
                                    const FFieldStrike &Strike);

private:
    void ApplyFieldStrike(UTrialRunSubsystem &TrialRun, const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty);

    void AbortToTrial(const FString &Reason);

    APlayerController *ResolvePartyLeader();

    UFUNCTION()
    void HandleCombatEnd(const FCombatResult &Result);

    /** Results screen acknowledged (or timed out) -> ReturnToTrial. */
    UFUNCTION()
    void HandleResultsContinue();

    bool ShowResults(const FCombatResult &Result);

    // D-225
    void GrantFightDrops(UTrialRunSubsystem &TrialRun);
    // S-88
    void GrantFirstDefeatPresets(UTrialRunSubsystem &TrialRun);
    void NoteDroppedDuplicate(UTrialRunSubsystem &TrialRun, const class UCharacterDataComponent &CharComp, const class UInventoryComponent *Inventory,
                              const FTrialDrop &Drop) const;

    void ReturnToTrial();

    // D-155, Q-155
    void ApplyWipe();

    // D-100
    void CheckFightWonMemories();

    // TODO: a heal hides a hit; count damage taken once a per-fight damage record exists.
    bool WasPartyUnhurt() const;

    // D-064
    TMap<TWeakObjectPtr<const AActor>, int32> PartyStartHP;

    // D-064
    bool bWipeEndsRun = false;

    // D-187
    FText LastBlowBy;

public:
    const WoRDefeat::FWipeResult &GetLastWipeResult() const { return LastWipeResult; }

private:
    WoRDefeat::FWipeResult LastWipeResult;

    /** A party member's skill and Breakthrough use count toward memory conditions. (Q-209d) */
    UFUNCTION()
    void HandleActionStarted(AActor *Executor, const FAction &Action, int32 EnergyCost);

    /** A party member's kill counts the weapon it held as a finishing blow. (Q-209d) */
    UFUNCTION()
    void HandleTargetKilled(AActor *Killer, AActor *Victim);

    /** A party member's Perfect Guard (a parry, D-084) adds to their player's hidden Parries counter. */
    UFUNCTION()
    void HandleDefenseResolved(AActor *Defender, AActor *Attacker, EDefenseType DefenseType, bool bPerfect, int32 ImpactIndex,
                               float AttackEnergyCost);

    void AddHiddenCount(const AActor *Member, const TCHAR *Counter);

    void WatchFightUsage(bool bWatch);

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    static FString GetFightUsageString(const FMemoryFightUsage &Usage);

    // D-064
    TMap<TWeakObjectPtr<const AActor>, FMemoryFightUsage> FightUsage;

    UPROPERTY(Transient)
    TObjectPtr<UCombatResultsWidget> ResultsWidget;

    // D-064
    TArray<FTrialDropUse> FightUsed;
    TArray<FText> DroppedLines;

    /** Per fight (D-064, B-212): reactions and boss triggers waiting for their mid-fight moment. */
    UPROPERTY(Transient)
    TObjectPtr<UFightTriggers> FightTriggers;

    TWeakObjectPtr<ACombatOrchestrator> Orchestrator;
};
