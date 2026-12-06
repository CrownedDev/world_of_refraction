// D-181

#pragma once

#include "CoreMinimal.h"
#include "UI/WoRIcon.h"

class APlayerController;
class UCharacterData;
class UWorld;

enum class EPauseMenuPage : uint8
{
	Resume,
	Loadout,
	Inventory,
	// OBSOLETE (B-632, mockup menus/pause/v2: no row; delete after Crown's PIE pass): the Character sheet's page.
	Character,
	// OBSOLETE (B-632, as Character): the Body page (B-536); the hub Mirror still opens it.
	Forms,
	Party,
	Journal,
	Settings,
	Quit,
	// D-229
	Join
};

struct FPauseMenuPage
{
	EPauseMenuPage Page = EPauseMenuPage::Resume;
	FText Label;
	FText SubLine;
	FText Preview;
	FText Refusal;

	bool CanOpen() const { return Refusal.IsEmpty(); }
};

struct FPauseMenuChip
{
	FText Value;
	FText Label;
};

struct FPauseMenuHeader
{
	bool bInRun = false;
	FText Title;
	FText Subtitle;
	TArray<FPauseMenuChip> Chips;
};

struct FPauseMenuMember
{
	FText Name;
	// D-254
	FText ClassLine;
	FText ClassName;
	FWoRIcon ElementIcon;
	// D-241
	FText SheetLine;
	FText Tier;
	int32 HP = 0;
	int32 MaxHP = 0;
	int32 EP = 0;
	int32 MaxEP = 0;
	int32 Mind = 0;
	int32 Body = 0;
	int32 Spirit = 0;
};

struct FPauseMenuRunSummary
{
	bool bInRun = false;
	FText Place;
	int32 FightsWon = 0;
	// D-159: the wallet's run currency (Prisms)
	int32 RunGold = 0;
	// S-81: the hub Gold the run has earned so far, Extract's Earned column
	int32 GoldEarned = 0;
	int32 ItemsFound = 0;
	double Seconds = 0.0;
};

namespace WoRPauseMenu
{
	// D-176
	// TODO: tune
	inline constexpr float QUIT_HOLD_SECONDS = 2.0f;

	WORLD_OF_REFRACTION_API TArray<FPauseMenuPage> BuildPages(bool bInRun, bool bCanEndRun, const FText &TrackedLine = FText::GetEmpty(), bool bHasFrontEnd = false);
	WORLD_OF_REFRACTION_API TArray<FPauseMenuPage> BuildPages(bool bInRun, bool bCanEndRun, const FText &TrackedLine, bool bHasFrontEnd,
															  bool bCanJoin, bool bSeated);

	WORLD_OF_REFRACTION_API FText GetTrackedLine(const UWorld *World);

	// D-176
	WORLD_OF_REFRACTION_API FText GetQuitWarning(bool bInRun, bool bHasFrontEnd = false);

	// D-172
	WORLD_OF_REFRACTION_API FText GetExtractNote();

	WORLD_OF_REFRACTION_API bool IsInRun(const UWorld *World);

	WORLD_OF_REFRACTION_API FPauseMenuHeader BuildHeader(const UWorld *World);

	WORLD_OF_REFRACTION_API FPauseMenuRunSummary BuildRunSummary(const UWorld *World);

	WORLD_OF_REFRACTION_API FText FormatRunTime(double Seconds);

	WORLD_OF_REFRACTION_API TArray<FPauseMenuMember> BuildParty(const UWorld *World);

	// D-254
	WORLD_OF_REFRACTION_API FText GetClassLine(const UCharacterData *Data);

	/** S-28: the font size a text measured WidthAtFull wide at FullSize needs to fit ColumnWidth, never below FloorSize. */
	WORLD_OF_REFRACTION_API int32 FitFontSize(float WidthAtFull, float ColumnWidth, int32 FullSize, int32 FloorSize);

	// D-254, D-241
	WORLD_OF_REFRACTION_API FText GetSheetLine(const UCharacterData *Data, const FGuid &MemberId, const UWorld *World);

	WORLD_OF_REFRACTION_API void Quit(UWorld *World, APlayerController *PC);

	WORLD_OF_REFRACTION_API FString GetPauseMenuString(const UWorld *World);
}
