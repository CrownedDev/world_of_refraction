
#pragma once

#include "AI/EAIDifficulty.h"
#include "Character/EWorldPillar.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "Combat/Encounter/EFirstStrike.h"
#include "Field/FieldSkillTypes.h"
#include "Combat/Encounter/EnemyZone.h"
#include "Combat/Resistance/EWoRDamageType.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialDuplicates.h"
#include "Trial/RunRewards.h"
#include "Character/ECharacterClass.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TrialRunSubsystem.generated.h"

class UCharacterData;
class UMemoryData;
class UMerchantData;
struct FMerchantStockEntry;
class UTrialData;
class UPrimaryDataAsset;
class UClassDefaultLoadoutData;
class UAreaWeatherData;
class UEquipmentDataBase;
struct FClassDefaultLoadout;
class UWorld;
struct FActorsInitializedParams;
struct FStreamableHandle;

namespace MiniBossRevival
{
	// Q-187b
	// TODO: tune.
	constexpr int32 MAX_REVIVALS = 3;

	// Q-187b
	constexpr int32 TIER_STEPS_PER_REVIVAL = 1;
}

namespace RunStartRules
{
	// D-289: every party member starts each run at Mind / Body / Spirit 1 / 1 / 1, whatever its asset or class row says.
	constexpr int32 PILLAR_LEVEL = 1;
}

/** D-289: what the portal shop sold one character for the next run; the points last that run, the gear is given run-only at its start. */
USTRUCT()
struct FPortalBuys
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Mind = 0;
	UPROPERTY()
	int32 Body = 0;
	UPROPERTY()
	int32 Spirit = 0;
	UPROPERTY()
	TArray<TObjectPtr<UEquipmentDataBase>> Gear;

	int32 &For(EWorldPillar Pillar) { return Pillar == EWorldPillar::Body ? Body : Pillar == EWorldPillar::Spirit ? Spirit : Mind; }
	int32 Get(EWorldPillar Pillar) const { return Pillar == EWorldPillar::Body ? Body : Pillar == EWorldPillar::Spirit ? Spirit : Mind; }
	int32 GetPoints() const { return Mind + Body + Spirit; }
};

UCLASS(Config = Game)
class WORLD_OF_REFRACTION_API UTrialRunSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase &Collection) override;
    virtual void Deinitialize() override;

    /** Load Trial's level and mark it active. */
    UFUNCTION(BlueprintCallable, Category = "Trial")
    void EnterTrial(UTrialData *Trial);

    /** What the door asked, for the run EnterTrial starts next. VariationIndex is into the trial's Variations (INDEX_NONE when it has none). Kept until the run ends. */
    UFUNCTION(BlueprintCallable, Category = "Trial|Gate")
    void SetGateChoice(int32 InVariationIndex, ETrialDifficulty InDifficulty);

    UFUNCTION(BlueprintPure, Category = "Trial|Gate")
    ETrialDifficulty GetTrialDifficulty() const { return TrialDifficulty; }

    UFUNCTION(BlueprintPure, Category = "Trial|Gate")
    int32 GetVariationIndex() const { return VariationIndex; }

    const FTrialVariation *GetChosenVariation() const;

    /** Enemies' max HP and damage for this run, × this (Q-183). */
    UFUNCTION(BlueprintPure, Category = "Trial|Gate")
    float GetEnemyStrengthMultiplier() const { return TrialGate::GetEnemyStrengthMultiplier(TrialDifficulty); }

    /** The run's payout, × this (D-006, Q-183). TODO: read by the run-end payout (B-096). */
    UFUNCTION(BlueprintPure, Category = "Trial|Gate")
    float GetPayoutMultiplier() const { return TrialGate::GetPayoutMultiplier(TrialDifficulty); }

    // D-137, D-221
    void StartRunGearAndGold();

    // D-239, D-221
    bool StartRecruitOnKit(const UCharacterData *Data, FName CharacterKey);

    /** D-224, D-288: the skills a kit starts the run with (starting skills, slotted picks, innate spell picks). */
    static TArray<const UObject *> GetKitRunSkills(const FClassDefaultLoadout &Kit);

    /** Q-S83: a run recruit's class-kit skills, run-only: they stay behind when it leaves, not with the host. */
    TArray<const UObject *> GetRecruitKitSkills(const UCharacterData *Data) const;

    /** D-288: the member's starting loadout set at the Gate; every run starts on it until it is changed (before the class table). */
    void SetStartKit(FName CharacterKey, const FClassDefaultLoadout &Kit);
    const FClassDefaultLoadout *GetStartKit(FName CharacterKey) const { return StartKits.Find(CharacterKey); }
    const TMap<FName, FClassDefaultLoadout> &GetAllStartKits() const { return StartKits; }
    /** Replaces every Gate kit with the save's (a load or a new game clears the old ones). */
    void RestoreStartKits(const TMap<FName, FClassDefaultLoadout> &Saved) { StartKits = Saved; }

    /** D-289: a member's pillar at the run start: 1, plus the points the portal shop sold it for this run. */
    int32 GetRunStartLevel(FName CharacterKey, EWorldPillar Pillar) const
    {
        const FPortalBuys *Buys = PortalBuys.Find(CharacterKey);
        return RunStartRules::PILLAR_LEVEL + (Buys ? Buys->Get(Pillar) : 0);
    }
    const FPortalBuys *GetPortalBuys(FName CharacterKey) const { return PortalBuys.Find(CharacterKey); }
    FPortalBuys &EditPortalBuys(FName CharacterKey) { return PortalBuys.FindOrAdd(CharacterKey); }
    const TMap<FName, FPortalBuys> &GetAllPortalBuys() const { return PortalBuys; }
    /** Replaces every portal buy with the save's. */
    void RestorePortalBuys(const TMap<FName, FPortalBuys> &Saved) { PortalBuys = Saved; }
    /** D-289: the portal shop's gear joins the open run layer as run-only gear, owned by its buyer (called at the run start). */
    void GivePortalGear(class UPoolSubsystem &Pool);

    /** Return to the config-authored HubLevel and clear the active trial. Safe
     *  to call when no trial is active (it is just "go to the hub"). Ignored
     *  (with a log) when HubLevel is unset. */
    UFUNCTION(BlueprintCallable, Category = "Trial")
    void ExitTrial();

    bool HasHubLevel() const { return !HubLevel.IsNull(); }

    FString GetHubLevelPackage() const { return HubLevel.IsNull() ? FString() : HubLevel.GetLongPackageName(); }

    void ExitTrialNextTick();

    /** Stash the encounter roster and swap to Trial's EncounterLevel. (D-091) */
    UFUNCTION(BlueprintCallable, Category = "Trial|Encounter")
    void EnterEncounter(UTrialData *Trial, const TArray<UCharacterData *> &BattleParty,
                        const TArray<UCharacterData *> &OpposingParty, EAIDifficulty Difficulty,
                        EEncounterRank Rank);

    /** Return to the trial level the encounter came from (fallback: HubLevel).
     *  The OpenLevel is deferred one tick — this is called from
     *  OnCombatResultReady, mid-orchestrator-teardown. */
    UFUNCTION(BlueprintCallable, Category = "Trial|Encounter")
    void ExitEncounter();

    // Q-611
    bool EnterPracticeEncounter();

    bool IsPracticeFight() const { return bPracticeFight; }

    static bool IsPracticeFight(const UObject *WorldContext);

    /** True while a stashed roster awaits an ABattleGameMode to consume it. */
    UFUNCTION(BlueprintPure, Category = "Trial|Encounter")
    bool HasPendingEncounter() const { return PendingBattleParty.Num() > 0 && PendingOpposingParty.Num() > 0; }

    UFUNCTION(BlueprintPure, Category = "Trial|Encounter")
    TArray<UCharacterData *> GetPendingBattleParty() const { return TArray<UCharacterData *>(PendingBattleParty); }

    UFUNCTION(BlueprintPure, Category = "Trial|Encounter")
    TArray<UCharacterData *> GetPendingOpposingParty() const { return TArray<UCharacterData *>(PendingOpposingParty); }

    UFUNCTION(BlueprintPure, Category = "Trial|Encounter")
    EAIDifficulty GetPendingDifficulty() const { return PendingDifficulty; }

    UFUNCTION(BlueprintPure, Category = "Trial|Encounter")
    EEncounterRank GetPendingRank() const { return PendingRank; }

    void SetPendingEncounterSources(const TArray<FName> &EncounterIds) { PendingEncounterSources = EncounterIds; }
    const TArray<FName> &GetPendingEncounterSources() const { return PendingEncounterSources; }

    // Q-224c
    void SetPendingEnemyRanks(const TArray<EEncounterRank> &Ranks) { PendingEnemyRanks = Ranks; }

    EEncounterRank GetPendingEnemyRank(int32 Index) const
    {
        return PendingEnemyRanks.Num() == PendingOpposingParty.Num() && PendingEnemyRanks.IsValidIndex(Index) ? PendingEnemyRanks[Index] : PendingRank;
    }

    // D-102

    int32 GetRunEarnedLevels(FName CharacterKey, EWorldPillar Pillar) const;
    void AddRunEarnedLevels(FName CharacterKey, EWorldPillar Pillar, int32 Count);
    // D-102
    int32 GetRunLevelPurchases(FName CharacterKey) const;

    // D-157
    int32 GetRunOverCap(FName CharacterKey, EWorldPillar Pillar) const;
    bool AddRunOverCap(FName CharacterKey, EWorldPillar Pillar);
    void AddRunLevelPurchase(FName CharacterKey);
    void ForgetRunLevels(FName CharacterKey);

    // Q-223
    int32 GetUnspentLevels(FName CharacterKey) const;

    const TMap<FName, int32> &GetAllUnspentLevels() const { return UnspentLevels; }

    // Q-565
    void AddPendingDuplicate(const FTrialDuplicate &Duplicate)
    {
        if (Duplicate.IsSet())
        {
            PendingDuplicates.Add(Duplicate);
        }
    }
    bool TakePendingDuplicate(FTrialDuplicate &OutDuplicate)
    {
        if (PendingDuplicates.IsEmpty())
        {
            return false;
        }
        OutDuplicate = PendingDuplicates[0];
        PendingDuplicates.RemoveAt(0);
        return true;
    }
    const TArray<FTrialDuplicate> &GetPendingDuplicates() const { return PendingDuplicates; }

    void MarkKitTypeSeen(FName EnemyType) { SeenKitTypes.Add(EnemyType); }
    bool IsKitTypeSeen(FName EnemyType) const { return SeenKitTypes.Contains(EnemyType); }
    int32 GetSeenKitTypeCount() const { return SeenKitTypes.Num(); }
    // Q-586
    void MarkIntelLearned(FName EnemyType, EWoRDamageType DamageType) { LearnedIntel.FindOrAdd(EnemyType).Add(DamageType); }
    bool IsIntelLearned(FName EnemyType, EWoRDamageType DamageType) const
    {
        const TSet<EWoRDamageType> *Learned = LearnedIntel.Find(EnemyType);
        return Learned && Learned->Contains(DamageType);
    }
    int32 GetTotalUnspentLevels() const;
    void AddUnspentLevels(FName CharacterKey, int32 Count);
    bool TakeUnspentLevel(FName CharacterKey);

    TArray<FName> GetRunLevelKeys() const
    {
        TArray<FName> Keys;
        RunLevels.GetKeys(Keys);
        return Keys;
    }

    FString GetRunLevelsString() const;

    void MarkPendingEncounterBeaten();

    /** S-83c: the map reloads with the player where the fled fight began, inside its reach; its walk-in waits until the player steps out. */
    void MarkPendingEncountersFled();

    bool IsWalkInHeld(FName EncounterId) const { return FledEncounters.Contains(EncounterId); }

    void ReleaseWalkIn(FName EncounterId);

    void MarkEncounterBeaten(FName EncounterId, EEncounterRank Rank);

    bool IsEncounterBeaten(FName EncounterId) const { return BeatenEncounters.Contains(EncounterId); }

    int32 GetBeatenEncounterCount() const { return BeatenEncounters.Num(); }

    // Q-187b

    bool IsBeatenMiniBoss(FName EncounterId) const { return BeatenMiniBosses.Contains(EncounterId); }

    /** D-289: true the first time a rest spot's free points are claimed this run, false after. */
    bool ClaimFreePoints(FName RestSpotId)
    {
        bool bClaimed = false;
        FreePointSpots.Add(RestSpotId, &bClaimed);
        return !bClaimed;
    }
    /** D-289 (refined): points a hero bought at the starting rest area this run. */
    int32 GetRunStartSpotBuys(FName CharacterKey) const { return RunStartSpotBuys.FindRef(CharacterKey); }
    void AddRunStartSpotBuy(FName CharacterKey) { ++RunStartSpotBuys.FindOrAdd(CharacterKey); }

    int32 GetEncounterRevivals(FName EncounterId) const { return EncounterRevivals.FindRef(EncounterId); }

    bool CanReviveEncounter(FName EncounterId) const;

    bool ReviveEncounter(FName EncounterId);

    void ReloadTrialLevel();

    void SetPendingTierSteps(int32 Steps) { PendingTierSteps = FMath::Max(0, Steps); }
    int32 GetPendingTierSteps() const { return PendingTierSteps; }

    void SetPendingEnemyTierSteps(const TArray<int32> &Steps);

    int32 GetPendingEnemyTierSteps(int32 Index) const
    {
        return PendingEnemyTierSteps.Num() == PendingOpposingParty.Num() && PendingEnemyTierSteps.IsValidIndex(Index) ? PendingEnemyTierSteps[Index] : 0;
    }

    void SetPendingMiniBossSources(const TArray<FName> &EncounterIds) { PendingMiniBossSources = EncounterIds; }

    FString GetRevivalsString() const;

    TArray<FName> GetBeatenMiniBosses() const { return BeatenMiniBosses.Array(); }
    const TMap<FName, int32> &GetEncounterRevivalCounts() const { return EncounterRevivals; }

    void RestoreMiniBossRevivals(const TArray<FName> &MiniBosses, const TMap<FName, int32> &Revivals);

    void NoteRestStand(const FTransform &Stand) { RestStand = Stand; bHasRestStand = true; }

    void SetPendingReturnStand(const FTransform &Stand) { PendingReturnStand = Stand; bHasPendingReturnStand = true; }
    void ClearPendingReturnStand() { bHasPendingReturnStand = false; }

    bool ConsumePendingReturnStand(FTransform &OutStand);

    bool GetRestStand(FTransform &OutStand) const { OutStand = RestStand; return bHasRestStand; }

    // D-154
    void MarkRunBossBeaten() { bRunBossBeaten = true; }
    bool IsRunBossBeaten() const { return bRunBossBeaten; }

    void RecordFightReward(UWorld *World, EEncounterRank Rank);

    void RecordChestReward();

    // D-006
    const FRunPayout &GetRunTally() const { return RunTally; }

    FRunPayout GetRunEndPayout() const { return GetRunEndPayoutIf(bLeavingEarly); }

    /** S-29: the run-end payout as if the party left early (bLeaving) or not: Extract's Earned / You get table. */
    FRunPayout GetRunEndPayoutIf(bool bLeaving) const;

    int32 PayRunEnd(UWorld *World);

    float GetRunPayoutMultiplier() const { return PayoutMultiplier; }

    // D-189
    bool IsRunWipedOut() const;

    // D-189
    bool IsRunLost() const { return IsRunWipedOut() && !bRunBossBeaten; }
    void SetPayoutMultiplier(float Multiplier) { PayoutMultiplier = FMath::Max(Multiplier, 0.0f); }

    // Q-096, D-172
    float RefreshPayoutMultiplier(const TArray<AActor *> &Fighters);

    void LeaveRunEarly();
    bool IsLeavingEarly() const { return bLeavingEarly; }

    // D-176
    void AbandonRun();
    bool IsAbandoned() const { return bAbandoned; }

    // D-172, D-176, Q-408
    void SettleRunAsQuit(bool bTravelIfAway = true);

    void RestoreRunTally(const FRunPayout &Tally) { RunTally = Tally; }

    // D-155, Q-155

    int32 GetRunWipes() const { return RunWipes; }
    int32 GetRunMainBossLosses() const { return RunMainBossLosses; }

    bool RecordWipe(EEncounterRank Rank);

    // OBSOLETE (B-362b, D-160: a wipe drops the run's Prisms instead; no game caller; delete after PIE).
    int32 LoseRunPoints(FName CharacterKey, int32 MaxPoints);

    // D-237
    int32 TakeWipePoints(FName CharacterKey, int32 Points, FRandomStream &Stream);

    // D-237
    void KeepRunLevels();

    // D-160, D-159
    int32 DropPrisms(int32 Amount);

    int32 TakeDrop();

    // OBSOLETE (B-362c, D-160 changed: one path, the pickup; no game caller; delete after PIE).
    int32 TakeDropIfPendingFight();

    int32 GetDroppedPrisms() const { return DroppedPrisms; }

    // D-160
    int32 DropPrismsForPlayer(const FString &PlayerKey, int32 Amount);

    int32 TakeDropForPlayer(const FString &PlayerKey);

    int32 GetDroppedPrismsForPlayer(const FString &PlayerKey) const;

    int32 GetTotalDroppedPrisms() const;
    // OBSOLETE (B-362c): the drop fight's map teams; logged only.
    const TArray<FName> &GetDropEncounters() const { return DropEncounters; }

    bool GetDropSpot(FVector &OutSpot) const;

    void RestoreDrop(int32 Amount, bool bHasSpot, const FVector &Spot);

    bool GetPendingFightSpot(FVector &OutSpot) const;

    void SetPendingFightSpot(const FVector &Spot);

    bool IsActiveTrialWorld(const UWorld *World) const;

    // TODO: B-187 calls NoteRestSpotUsed from the rest spot and the trial level places the returning party there.
    FName GetLastRestSpot() const { return LastRestSpot; }
    void NoteRestSpotUsed(FName RestSpotId) { LastRestSpot = RestSpotId; }

    // D-156
    bool IsAtRestSpot() const { return bAtRestSpot; }
    void SetAtRestSpot(bool bInAtRestSpot) { bAtRestSpot = bInAtRestSpot; }

    void RestoreRunLosses(int32 Wipes, int32 MainBossLosses, FName RestSpotId);

    void RecordFound(FName FeatureId, const FText &What);

    /** S-98: Line (the drop's "found" line) also goes on the hub's return summary. */
    void RecordItemFound(const FText &Line = FText::GetEmpty());

    /** S-103: holds what a fight loaded (its pawn and orchestrator classes) until the run ends, so the travel back to the
     *  field doesn't let the GC drop them and the next fight doesn't load them again. Nothing outside a run. */
    void KeepForRun(UObject *Loaded);
    int32 GetRunKeptLoadCount() const { return RunKeptLoads.Num(); }
    int32 GetRunItemsFound() const { return RunItemsFound; }
    double GetRunSeconds() const;
    void RestoreRunStats(int32 ItemsFound, double Seconds);

    /** S-98: a fight of the run took Seconds (its turns, from the turn manager's start to its end); logs a [RunTime] line.
     *  S-102: !bFinished = left before its end (quit, reload): still fight time, the line says unfinished. */
    void RecordFightTime(double Seconds, int32 Turns, bool bFinished = true);
    int32 GetRunFightsTimed() const { return RunFightsTimed; }
    double GetRunFightSeconds() const { return RunFightSeconds; }

    // S-98: the [RunTime] lines that measure the 20-minute run (log only; Crown: no timer on screen)
    static FString GetFightTimeString(int32 FightNumber, double Seconds, int32 Turns, EEncounterRank Rank);
    /** S-98: what the last run brought back, for the hub's placeholder panel; empty once the next run starts. */
    const FText &GetReturnSummary() const { return ReturnSummary; }
    static FText MakeReturnSummary(const FText &TrialName, const FText &Ending, bool bQuit, const TArray<FText> &Finds, const FRunPayout &Payout);

    static FString GetRunTimeString(const FString &TrialName, const TCHAR *Ending, double RunSeconds, int32 FightsTimed, double FightSeconds,
                                    int32 FightsWon, int32 ItemsFound);

    bool HasFound(FName FeatureId) const { return FoundFeatures.Contains(FeatureId); }

    int32 GetFoundCount() const { return FoundFeatures.Num(); }

    bool CollectMemory(UMemoryData *Memory);

    const TArray<TObjectPtr<UMemoryData>> &GetRunMemories() const { return RunMemories; }

    // Q-208

    bool IsRunActive() const { return ActiveTrial != nullptr && RunSeed != 0; }

    const TSet<FName> &GetBeatenEncounters() const { return BeatenEncounters; }
    const TMap<FName, FText> &GetFoundFeatures() const { return FoundFeatures; }

    void RestoreRun(UTrialData *Trial, int32 InRunSeed, int32 InVariationIndex, ETrialDifficulty InDifficulty,
                    const TArray<FName> &Beaten, const TMap<FName, FText> &Found, const TArray<UMemoryData *> &Memories);

    bool ResumeRun();

    bool IsHubWorld(const UWorld *World) const;

    void SetPendingFirstStrike(EFirstStrike FirstStrike) { PendingFirstStrike = FirstStrike; }

    UFUNCTION(BlueprintPure, Category = "Trial|Encounter")
    EFirstStrike GetPendingFirstStrike() const { return PendingFirstStrike; }

    void SetPendingFieldStrike(const FFieldStrike &Strike) { PendingFieldStrike = Strike; }

    const FFieldStrike &GetPendingFieldStrike() const { return PendingFieldStrike; }

    void SetPendingZone(const FEncounterZoneInfo &Zone) { PendingZone = Zone; }

    UFUNCTION(BlueprintPure, Category = "Trial|Encounter")
    FEncounterZoneInfo GetPendingZone() const { return PendingZone; }

    /** The trial whose level we are in (or transitioning to), or null in the
     *  hub. Survives the level load — this subsystem is GameInstance-scoped. */
    UFUNCTION(BlueprintPure, Category = "Trial")
    UTrialData *GetActiveTrial() const { return ActiveTrial; }

    int32 GetRunSeed() const { return RunSeed; }

    TArray<FMerchantStockEntry> GetMerchantStock(const UMerchantData *Merchant) const;

    FString GetMerchantStockString(const UMerchantData *Merchant) const;

    // D-221
    const FClassDefaultLoadout *FindClassDefaults(ECharacterClass Class) const;

    /** S-83b (D-288): a run recruit's kit: its class kit with the starter list's first picks over it, as a member with no Gate kit starts. */
    bool MakeRecruitKit(ECharacterClass Class, FClassDefaultLoadout &OutKit) const;

    void SetClassDefaultLoadouts(const TSoftObjectPtr<UClassDefaultLoadoutData> &Kits) { ClassDefaultLoadouts = Kits; }
    const TSoftObjectPtr<UClassDefaultLoadoutData> &GetClassDefaultLoadouts() const { return ClassDefaultLoadouts; }

    FString GetClassDefaultsString() const;

    /** Formatted snapshot: active trial (or none) + configured hub level. */
    UFUNCTION(BlueprintPure, Category = "Debug")
    FString GetTrialRunString() const;

private:
    void NotifyRunProgressChanged() const;

    void ShowLoadingScreen();

    void TravelTo(const TSoftObjectPtr<UWorld> &Level);

    void FinishRun();

    /** The map ExitTrial returns to — authored in DefaultGame.ini. */
    UPROPERTY(Config)
    TSoftObjectPtr<UWorld> HubLevel;

    /** The hub's own weather, applied when HubLevel loads; authored in DefaultGame.ini. (Q-S3) */
    UPROPERTY(Config)
    TSoftObjectPtr<UAreaWeatherData> HubWeather;

    /** The class default kits, authored in DefaultGame.ini. (D-221) */
    UPROPERTY(Config)
    TSoftObjectPtr<UClassDefaultLoadoutData> ClassDefaultLoadouts;

    // D-288. Saved in FSavedPool::StartKits (D-059).
    UPROPERTY(Transient)
    TMap<FName, FClassDefaultLoadout> StartKits;

    // D-289. Saved in FSavedPool::PortalBuys (D-059); emptied at the run end.
    UPROPERTY(Transient)
    TMap<FName, FPortalBuys> PortalBuys;

    /** The battle level a practice fight opens, and the enemy it puts there (DefaultGame.ini). */
    UPROPERTY(Config)
    TSoftObjectPtr<UWorld> PracticeLevel;
    UPROPERTY(Config)
    TSoftObjectPtr<UCharacterData> PracticeDummy;

    // D-064
    bool bPracticeFight = false;
    friend class FPracticeFightSpec;
    friend class FTrialClassDefaultsSpec;  // S-83b: a kept run's end (FinishRun)

    void EndAbandonedPractice();

    /** Strong (B-070): in a packaged build nothing else may hold the trial asset,
     *  so a weak pointer let GC drop it mid-run. Cleared on ExitTrial. */
    UPROPERTY(Transient)
    TObjectPtr<UTrialData> ActiveTrial;

    /** The trial pool's things a vendor may show, gathered once when the trial becomes the active one (TrialLoot::GatherPool loads and sorts every loot asset). Cleared with ActiveTrial. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UPrimaryDataAsset>> TrialVendorPool;
    void GatherTrialVendorPool();

    int32 RunSeed = 0;

    int32 VariationIndex = INDEX_NONE;
    ETrialDifficulty TrialDifficulty = TrialGate::DEFAULT_DIFFICULTY;

    /** Encounter roster awaiting the battle level (T-C1). HARD refs — these
     *  pin the authored assets across the OpenLevel (see header ⚠️). */
    UPROPERTY()
    TArray<TObjectPtr<UCharacterData>> PendingBattleParty;

    UPROPERTY()
    TArray<TObjectPtr<UCharacterData>> PendingOpposingParty;

    EAIDifficulty PendingDifficulty = EAIDifficulty::Medium;

    // D-065
    EFirstStrike PendingFirstStrike = EFirstStrike::None;

    // D-065
    FFieldStrike PendingFieldStrike;

    // D-065
    FEncounterZoneInfo PendingZone;

    TArray<FName> PendingEncounterSources;

    // D-065
    TArray<EEncounterRank> PendingEnemyRanks;

    struct FRunLevels
    {
        int32 Mind = 0;
        int32 Body = 0;
        int32 Spirit = 0;
        int32 Purchases = 0;
        // D-157
        int32 OverMind = 0;
        int32 OverBody = 0;
        int32 OverSpirit = 0;
        int32 &OverFor(EWorldPillar Pillar) { return Pillar == EWorldPillar::Body ? OverBody : Pillar == EWorldPillar::Spirit ? OverSpirit : OverMind; }
        int32 GetOver(EWorldPillar Pillar) const { return Pillar == EWorldPillar::Body ? OverBody : Pillar == EWorldPillar::Spirit ? OverSpirit : OverMind; }
        int32 &For(EWorldPillar Pillar) { return Pillar == EWorldPillar::Body ? Body : Pillar == EWorldPillar::Spirit ? Spirit : Mind; }
        int32 Get(EWorldPillar Pillar) const { return Pillar == EWorldPillar::Body ? Body : Pillar == EWorldPillar::Spirit ? Spirit : Mind; }
    };
    // TODO: not in the save yet (Q-223).
    TMap<FName, FRunLevels> RunLevels;
    TMap<FName, int32> UnspentLevels;

    TSet<FName> BeatenEncounters;

    // S-83c: map-only, not saved; a reload from a save puts the player at a rest spot
    TSet<FName> FledEncounters;

    TSet<FName> BeatenMiniBosses;

    // D-289. TODO: not in the save yet, like the unspent levels it gives (Q-223).
    TSet<FName> FreePointSpots;
    TMap<FName, int32> RunStartSpotBuys;

    TMap<FName, int32> EncounterRevivals;

    int32 PendingTierSteps = 0;
    TArray<int32> PendingEnemyTierSteps;
    TArray<FName> PendingMiniBossSources;

    FTransform RestStand;
    bool bHasRestStand = false;
    FTransform PendingReturnStand;
    bool bHasPendingReturnStand = false;

    // D-065
    // TODO: not in the save yet (a resumed run forgets it, as Q-223's run levels).
    bool bRunBossBeaten = false;

    FRunPayout RunTally;
    float PayoutMultiplier = RunRewards::BASE_PAYOUT_MULTIPLIER;
    bool bLeavingEarly = false;
    // D-176
    bool bAbandoned = false;

    int32 RunWipes = 0;
    int32 RunMainBossLosses = 0;
    FName LastRestSpot;

    bool bAtRestSpot = false;

    int32 DroppedPrisms = 0;
    TMap<FString, int32> OtherPlayerDrops;
    TArray<FTrialDuplicate> PendingDuplicates;
    TSet<FName> SeenKitTypes;
    TMap<FName, TSet<EWoRDamageType>> LearnedIntel;
    TArray<FName> DropEncounters;
    FVector DropSpot = FVector::ZeroVector;
    bool bDropHasSpot = false;

    FVector PendingFightSpot = FVector::ZeroVector;
    bool bHasPendingFightSpot = false;

    void HandleWorldActorsInitialized(const FActorsInitializedParams &Params);
    FDelegateHandle WorldActorsInitializedHandle;

    /** S-7b: the trial's battle map assets and the party's fight effects, loaded while the trial map is walked so the
     *  first fight's map load is warm; held for the run, released when it ends. */
    TSharedPtr<FStreamableHandle> BattlePreload;
    void PreloadBattle(UWorld &TrialWorld);
    void ReleaseBattlePreload();

    // D-065
    TMap<FName, FText> FoundFeatures;

    // D-065
    int32 RunItemsFound = 0;
    double RunSecondsBefore = 0.0;
    double RunClockStart = 0.0;
    // S-98; shortcut: a save keeps no fight times, so a run loaded mid-way counts its fights from the load
    int32 RunFightsTimed = 0;
    double RunFightSeconds = 0.0;
    // S-98; shortcut: like the fight times, a run loaded mid-way lists its finds from the load
    TArray<FText> RunFindLines;

    // S-103: see KeepForRun
    UPROPERTY(Transient)
    TArray<TObjectPtr<UObject>> RunKeptLoads;
    FText ReturnSummary;

    /** Memories collected this run. Run state like FoundFeatures (D-065). */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMemoryData>> RunMemories;

    // D-065
    EEncounterRank PendingRank = EEncounterRank::Normal;

    TSoftObjectPtr<UWorld> EncounterReturnLevel;
};
