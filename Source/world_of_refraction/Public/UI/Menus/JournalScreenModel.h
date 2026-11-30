// D-181, D-196, D-198, D-199, D-171, Q-397b, Q-463, Q-630

#pragma once

#include "CoreMinimal.h"
#include "Memory/HiddenQuestData.h"

class UGameInstance;
class UStoryLinesData;

enum class EJournalPage : uint8
{
	Quests,
	Memories,
	Lore,
	Conversations
};

enum class EJournalQuestFilter : uint8
{
	All,
	Main,
	Side,
	Secret
};

enum class EJournalTalkFilter : uint8
{
	Ready,
	Played
};

struct FJournalState
{
	// Q-397b
	TSet<FName> ShownSecrets;
	FName TalkId;
	int32 TalkLines = 0;
};

struct FJournalStep
{
	FText Text;
	bool bDone = false;
};

struct FJournalFact
{
	FText Label;
	FText Value;
	bool bLit = false;
};

struct FJournalRow
{
	FName Id;
	FText Title;
	FText Subtitle;
	FText Tag;
	bool bNew = false;

	bool bQuest = false;
	EQuestKind Kind = EQuestKind::Main;
	bool bDone = false;
	bool bTracked = false;
	TArray<FJournalFact> Facts;

	FText Kicker;
	TArray<FJournalStep> Steps;
	FText Body;
	FText Note;

	FText SelectVerb;
	// D-198
	FText ToggleVerb;

	bool IsSecret() const { return !ToggleVerb.IsEmpty(); }
};

struct FJournalView
{
	TArray<FText> Filters;
	TArray<FJournalRow> Rows;
	FText ListNote;
	FText CountLine;
};

namespace WoRJournalScreen
{
	inline constexpr int32 PAGE_COUNT = 4;

	WORLD_OF_REFRACTION_API FText GetPageName(EJournalPage Page);

	WORLD_OF_REFRACTION_API FJournalView BuildView(UGameInstance *GameInstance, EJournalPage Page, int32 Filter, const FJournalState &State,
												   const TArray<UStoryLinesData *> &Story);

	// D-198
	WORLD_OF_REFRACTION_API bool ToggleSecret(const FJournalRow &Row, FJournalState &State);

	// D-198
	WORLD_OF_REFRACTION_API bool HideAllSecrets(FJournalState &State);

	WORLD_OF_REFRACTION_API bool PlayNextLine(UGameInstance *GameInstance, const FJournalRow &Row, FJournalState &State,
											  const TArray<UStoryLinesData *> &Story);

	WORLD_OF_REFRACTION_API bool ToggleTrack(UGameInstance *GameInstance, const FJournalRow &Row);

	WORLD_OF_REFRACTION_API bool MarkOpened(UGameInstance *GameInstance, const FJournalRow &Row);

	WORLD_OF_REFRACTION_API FString GetJournalString(UGameInstance *GameInstance, const TArray<UStoryLinesData *> &Story);
}
