// HiddenQuestSubsystem.h
// B-377 (MemoryCatalogue §3.6, Crown 2026-11-08): this player's hidden quest progress. A quest starts when the journal
// records one of its start memories at the right depth (UMemoryJournalSubsystem::OnMemoryRecorded); each memory event
// (MemoryConditions::CheckEvent) checks every started quest's current step; a step done is kept across runs (saved,
// FSavedHiddenQuests), and only the count of the step in progress resets at run end (EndRun, from ExitTrial). The last
// step unlocks the quest's end memory. Notices are private and say nothing of the next step (D-100).
// Debug: GetQuestsString; wor.Quest.Print.
// B-377b: a co-op friend's quests stay on their machine; it reports them to the host, which tells it when its own part of
// an event meets a step (CheckFriendsQuests / ApplyStepMetFromHost) or its worn gear starts one.
// B-397 (D-171): a hidden quest's start is never hinted; once started, this player alone is told ("Hidden quest
// discovered: <title>") and it lists in their journal with the current step's goal, like main and side quests. Each
// machine keeps its own player's quests and notices, so in co-op each player sees only their own.
// Q-397b (Crown): a hidden quest's notices are masked ("Secret quest found. Open the journal to view it."), and the
// journal masks it as "Secret Quest <n>" until shown (UMemoryJournalWidget::ToggleQuestShown). D-196: the player reads
// "Secret quest" everywhere; the code names stay "Hidden".

#pragma once

#include "CoreMinimal.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "Memory/HiddenQuestData.h"
#include "Memory/MemoryData.h"
#include "Save/WoRSaveTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HiddenQuestSubsystem.generated.h"

class UCurseSubsystem;
class UHiddenQuestData;
struct FHiddenQuestStep;
struct FMemoryEvent;
struct FWoRConditionContext;

struct FHiddenQuestProgress
{
	int32 StepsDone = 0;
	bool bFinished = false;
	int32 RunCount = 0;
	// Q-397
	int32 FoundOrder = 0;
};

struct FVisibleQuest
{
	FName QuestId;
	EQuestKind Kind = EQuestKind::Main;
	FText Title;
	FText Goal;
	// D-199, D-171
	TArray<FText> DoneGoals;
	bool bFinished = false;
	// Q-397
	int32 FoundOrder = 0;
	TArray<FMemoryReward> Rewards;
};

UCLASS()
class WORLD_OF_REFRACTION_API UHiddenQuestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	bool StartQuest(const UHiddenQuestData *Quest);

	int32 CheckEvent(const FMemoryEvent &Event, const TArray<UHiddenQuestData *> &Quests);
	int32 CheckEvent(const FMemoryEvent &Event);

	// D-165
	int32 StartGearQuests(const FMemoryEvent &Event);

	void ApplyStepMetFromHost(FName QuestId, int32 StepIndex);

	void EndRun();

	bool IsStarted(FName QuestId) const { return Progress.Contains(QuestId); }
	bool IsFinished(FName QuestId) const;
	int32 GetStepsDone(FName QuestId) const;
	int32 GetRunCount(FName QuestId) const;

	// D-059
	FSavedHiddenQuests Capture() const;
	void Restore(const FSavedHiddenQuests &Saved);

	FString GetQuestsString() const;

	// Q-397
	TArray<FVisibleQuest> GetVisibleQuests();

	// D-198
	bool TrackQuest(FName QuestId);
	FName GetTrackedQuest() const { return TrackedQuest; }
	FText GetTrackedLine();

	const FText &GetLastNotice() const { return LastNotice; }

	bool StartQuestById(FName QuestId);

	// Q-377
	EMemoryDepth GetDepthForPlayer(const UMemoryData *Memory) const;

	void SetQuestsForStarts(const TArray<UHiddenQuestData *> &Quests);

private:
	UFUNCTION()
	void HandleMemoryRecorded(UMemoryData *Memory, EMemorySource Source);

	TArray<UHiddenQuestData *> GetAllQuests();

	void Finish(const UHiddenQuestData &Quest);

	bool CountStepMet(const UHiddenQuestData &Quest);

	void CheckFriendsQuests(const FMemoryEvent &Event, const TArray<UHiddenQuestData *> &Quests, const TSet<FName> &Team);

	void ReportToHost() const;

	// Q-378
	void GiveStepRewards(const UHiddenQuestData &Quest, const FHiddenQuestStep &Step, UCurseSubsystem *Curses);

	// Q-378
	int32 RegainCurses(UCurseSubsystem &Curses, const FWoRConditionContext &Context, const TArray<UHiddenQuestData *> &Quests);

	TMap<FName, FHiddenQuestProgress> Progress;

	FName TrackedQuest;

	// Q-397
	int32 NextFoundOrder = 1;

	// Q-377
	TSet<FName> JustStarted;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHiddenQuestData>> AllQuests;
	bool bGatheredQuests = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHiddenQuestData>> QuestsForStarts;

	/** B-388: every quest asset seen (started here, or gathered), by id, so the journal can show a started quest's title
	 *  and goal; a quest restored from the save is found through GetAllQuests. */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UHiddenQuestData>> KnownQuests;

	const UHiddenQuestData *FindKnownQuest(FName QuestId) const;

	void ShowNotice(const FText &Notice);

	FText LastNotice;
};
