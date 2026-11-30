// MemoryJournalSubsystem.h
// B-190 (RunStructure §5, Q-190), B-194 (Q-194): the memories collected across runs, the lore read,
// the V lines heard and the conversations played: what the hub journal shows and V's lines and
// conversations unlock from (StoryLinesData). A memory stays once collected, even when the
// run that found it fails. Debug: wor.Memory.Print.
//
// TODO(B-090): saved with the profile; for now it lasts while the game runs.

#pragma once

#include "CoreMinimal.h"
#include "Save/WoRSaveTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MemoryJournalSubsystem.generated.h"

class UMemoryData;

/** B-209 (D-100): where a memory came from. Append-only. */
UENUM(BlueprintType)
enum class EMemorySource : uint8
{
	Fragment UMETA(DisplayName = "Map fragment"),
	Boss UMETA(DisplayName = "Boss or mini-boss beaten"),
	Reaction UMETA(DisplayName = "Reaction trigger"),
	MapSpot UMETA(DisplayName = "Special spot on the map"),
	BoundGear UMETA(DisplayName = "Bound gear"),
	/** B-209 (D-100 part 2): a fight won met a memory's unlock conditions. */
	FightWon UMETA(DisplayName = "Fight won"),
	/** B-377: a hidden quest's last step was done (its end memory). */
	HiddenQuest UMETA(DisplayName = "Hidden quest")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMemoryRecorded, UMemoryData *, Memory, EMemorySource, Source);

/** B-463c: what a lore object is, shown in the journal (UIScreens #6). Append-only (saved as its byte). */
UENUM(BlueprintType)
enum class ELoreKind : uint8
{
	Inscription,
	Note,
	Overheard,
	ItemDescription UMETA(DisplayName = "Item description")
};

/** A lore object read on a trial map (B-194). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FJournalLoreEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Journal")
	FName LoreId;

	UPROPERTY(BlueprintReadOnly, Category = "Journal")
	FText Title;

	UPROPERTY(BlueprintReadOnly, Category = "Journal")
	FText Body;

	/** B-463c: where it was read ("Ember Trial, Present"; the hub's name outside a run). */
	UPROPERTY(BlueprintReadOnly, Category = "Journal")
	FText Place;

	UPROPERTY(BlueprintReadOnly, Category = "Journal")
	ELoreKind Kind = ELoreKind::Inscription;
};

UCLASS()
class WORLD_OF_REFRACTION_API UMemoryJournalSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** B-377: after RecordMemory adds a memory (once per memory). */
	UPROPERTY(BlueprintAssignable, Category = "Journal")
	FOnMemoryRecorded OnMemoryRecorded;

	bool RecordMemory(UMemoryData *Memory, EMemorySource Source);

	FText GetPlace(const UMemoryData *Memory) const;

	bool IsNew(FName EntryId) const { return NewEntries.Contains(EntryId); }
	bool MarkOpened(FName EntryId) { return NewEntries.Remove(EntryId) > 0; }

	static FText GetCurrentPlace(const UGameInstance *GameInstance);

	TOptional<EMemorySource> GetSource(const UMemoryData *Memory) const;

	bool HasMemory(const UMemoryData *Memory) const { return Memories.Contains(Memory); }

	const TArray<TObjectPtr<UMemoryData>> &GetMemories() const { return Memories; }

	bool HasMemoryId(FName MemoryId) const;

	bool RecordLore(FName LoreId, const FText &Title, const FText &Body, ELoreKind Kind = ELoreKind::Inscription);

	const TArray<FJournalLoreEntry> &GetLore() const { return Lore; }

	void MarkVLineHeard(FName LineId) { HeardVLines.Add(LineId); }
	bool HasHeardVLine(FName LineId) const { return HeardVLines.Contains(LineId); }

	void MarkConversationPlayed(FName ConversationId) { PlayedConversations.AddUnique(ConversationId); }
	bool HasPlayedConversation(FName ConversationId) const { return PlayedConversations.Contains(ConversationId); }
	const TArray<FName> &GetPlayedConversations() const { return PlayedConversations; }

	// D-059
	FSavedJournal Capture() const;
	void Restore(const FSavedJournal &Saved);

	FString GetJournalString() const;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMemoryData>> Memories;

	TArray<EMemorySource> Sources;
	TArray<FText> Places;
	// shortcut: one set for both kinds of id, so a lore id equal to a memory id shares its NEW; split it if ids ever collide.
	TSet<FName> NewEntries;

	UPROPERTY(Transient)
	TArray<FJournalLoreEntry> Lore;

	TSet<FName> HeardVLines;
	TArray<FName> PlayedConversations;
};
