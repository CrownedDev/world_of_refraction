// D-202, D-060, D-229

#pragma once

#include "CoreMinimal.h"

class APlayerController;
class UCharacterFormSubsystem;
class UGameInstance;
struct FPlayerPicks;
struct FWoRSaveData;

enum class ETitleScreenRow : uint8
{
	Continue,
	NewGame,
	JoinFriend, // OBSOLETE (B-546, D-229): no longer listed; joining is from the game menu
	Settings,
	Credits,
	Quit
};

struct FTitleScreenRow
{
	ETitleScreenRow Id = ETitleScreenRow::NewGame;
	FText Label;
	FText Line;
	bool bButton = false;
	FText Refusal;
	int32 Slot = INDEX_NONE;

	bool CanUse() const { return Refusal.IsEmpty(); }
};

struct FTitleSaveSummary
{
	bool bHasSave = false;
	// D-172
	FText Place;
	// Q-408
	bool bLastRunLost = false;
	TArray<FText> PartyNames;
	double PlaySeconds = 0.0;
	// D-241
	FText LeaderName;
	// D-241
	FText LeaderSpirit;
	// D-102
	bool bHasRunLevels = false;
	int32 RunMind = 0;
	int32 RunBody = 0;
	int32 RunSpirit = 0;
	int32 Slot = INDEX_NONE;
};

namespace WoRTitleScreen
{
	WORLD_OF_REFRACTION_API bool ShouldOpenAtStart(bool bEnabled, bool bAutomationTesting, const FString &MapPackage, const FString &DefaultMapPackage);

	// D-229
	WORLD_OF_REFRACTION_API int32 GetMaxSlots();

	WORLD_OF_REFRACTION_API TArray<FTitleScreenRow> BuildRows(const FTitleSaveSummary &Save, int32 MaxSlots = INDEX_NONE);
	WORLD_OF_REFRACTION_API TArray<FTitleScreenRow> BuildSlotRows(const TArray<FTitleSaveSummary> &Slots, int32 MaxSlots = INDEX_NONE);

	// D-229
	WORLD_OF_REFRACTION_API TArray<FTitleScreenRow> BuildJoinRows(const TArray<FTitleSaveSummary> &Slots, int32 MaxSlots = INDEX_NONE);
	WORLD_OF_REFRACTION_API bool FindSavedPicks(const FWoRSaveData &Data, FPlayerPicks &OutPicks);
	WORLD_OF_REFRACTION_API bool ReadSlotPicks(const UGameInstance *GameInstance, int32 Slot, FPlayerPicks &OutPicks);
	// D-150
	WORLD_OF_REFRACTION_API bool SendJoin(APlayerController *PC, const FPlayerPicks &Picks, int32 Slot);

	// D-241
	WORLD_OF_REFRACTION_API FTitleSaveSummary Summarize(const FWoRSaveData &Data, bool bHasSave, double PlaySeconds, bool bRunSettled = false,
														const UCharacterFormSubsystem *Forms = nullptr);
	WORLD_OF_REFRACTION_API FTitleSaveSummary SummarizeSave(const UGameInstance *GameInstance);
	// D-229
	WORLD_OF_REFRACTION_API TArray<FTitleSaveSummary> SummarizeSlots(const UGameInstance *GameInstance);

	WORLD_OF_REFRACTION_API FText GetPlayTimeText(double PlaySeconds);

	WORLD_OF_REFRACTION_API FText GetNewGameWarning(const FTitleSaveSummary &Save);
	WORLD_OF_REFRACTION_API FText GetDeleteWarning(const FTitleSaveSummary &Save);
	WORLD_OF_REFRACTION_API FText GetRunLevelsText(const FTitleSaveSummary &Save);

	// D-060
	WORLD_OF_REFRACTION_API FText GetOldVersionText(int32 WipedFromVersion);
	WORLD_OF_REFRACTION_API FText GetNeededVersionText();

	WORLD_OF_REFRACTION_API FString GetTitleScreenString(const UGameInstance *GameInstance);
}
