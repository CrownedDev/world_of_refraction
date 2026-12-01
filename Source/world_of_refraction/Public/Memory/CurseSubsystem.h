// D-100, Q-378

#pragma once

#include "CoreMinimal.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Memory/MemoryData.h"
#include "Memory/CurseData.h"
#include "Save/WoRSaveTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CurseSubsystem.generated.h"

struct FMemoryEvent;

UCLASS()
class WORLD_OF_REFRACTION_API UCurseSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	// Q-378
	bool AddCurse(FName CurseId);
	bool RemoveCurse(FName CurseId);
	// Q-378
	bool ClearCurse(FName CurseId);
	// D-169
	bool PayToClearCurse(FName CurseId, class UCurrencyComponent *Wallet, FText &OutRefusal);
	FText GetClearRefusal(FName CurseId, const class UCurrencyComponent *Wallet) const;
	const class UCurseData *FindCurseAsset(FName CurseId) const;
	bool HasCurse(FName CurseId) const { return HeldCurses.Contains(CurseId); }
	const TSet<FName> &GetHeldCurses() const { return HeldCurses; }
	bool WasLifted(FName CurseId) const { return LiftedCurses.Contains(CurseId) && !HeldCurses.Contains(CurseId); }

	int32 ApplyRewards(const TArray<FMemoryReward> &Rewards);
	int32 ApplyRewards(const UMemoryData &Memory) { return ApplyRewards(Memory.Rewards); }

	// Q-378
	int32 RegainFrom(const TArray<FMemoryReward> &Rewards);
	bool CouldRegain(const TArray<FMemoryReward> &Rewards) const;

	// Q-378
	// TODO(co-op): a friend's own curses come back on their machine; the host checks only its own (as B-378's key).
	int32 CheckRegain(const FMemoryEvent &Event, const TArray<UMemoryData *> &Candidates);

	void BeginEvent() { LiftedThisEvent.Reset(); }

	/** D-296.1: a battle won in a run counts down Battles brands; a boss won also ends the UntilNextBoss ones. */
	void OnBattleWon(bool bBoss);
	/** D-296.1: a run's end counts down Runs brands. */
	void OnRunEnded();
	/** Battles or runs left on a held counted brand (its asset's count until one passes). */
	int32 GetCountLeft(FName CurseId) const;
	FText GetLastsText(FName CurseId) const;

	// D-059
	FSavedCurses Capture() const;
	void Restore(const FSavedCurses &Saved);

	FString GetCursesString() const;

	FEquipmentStatBonus GetStatPenalty() const;
	FResistanceBonus GetResistancePenalty() const;

	bool IsCursedHere(const class UCharacterData *Character) const;

	void SetCurseAssets(const TArray<class UCurseData *> &Curses);

private:
	UFUNCTION()
	void HandleMemoryRecorded(UMemoryData *Memory, EMemorySource Source);

	TSet<FName> HeldCurses;
	TMap<FName, int32> CountsLeft;
	void CountDown(EBrandDuration Kind);

	TArray<const class UCurseData *> GetHeldCurseAssets() const;
	bool EnsureCurseAssetsGathered() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UCurseData>> CurseAssets;
	bool bGatheredCurses = false;

	void RebuildPenalty() const;
	mutable FEquipmentStatBonus CachedStatPenalty;
	mutable FResistanceBonus CachedResistancePenalty;
	mutable bool bPenaltyDirty = true;
	// Q-378
	TSet<FName> LiftedCurses;
	TSet<FName> LiftedThisEvent;
};
