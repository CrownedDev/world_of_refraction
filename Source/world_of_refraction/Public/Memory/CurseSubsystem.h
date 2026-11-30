// CurseSubsystem.h
// B-378 (MemoryCatalogue §3.8; SLF's curses, D-100): this player's curses. A memory whose rewards include a Curse gives
// it when it goes into this player's journal (UMemoryJournalSubsystem::OnMemoryRecorded, on any machine); a RemoveCurse
// reward lifts it. A curse lasts across runs until removed (saved, FSavedCurses). It is also a key: the CurseHeld
// condition reads it (FWoRConditionContext::HeldCurses). What it weakens in a fight is B-378b.
// Q-378 (changed by Crown, 2026-11-08): a hidden quest gives one too (a step's Rewards, or its end memory); the player
// can clear one (ClearCurse; the hub's button is B-378b); a cleared curse comes back when its giving memory's or
// quest step's conditions are met again (RegainFrom; CheckRegain for memories, UHiddenQuestSubsystem for steps).
// Debug: GetCursesString; wor.Curse.Print / wor.Curse.Clear.

#pragma once

#include "CoreMinimal.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Memory/MemoryData.h"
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
