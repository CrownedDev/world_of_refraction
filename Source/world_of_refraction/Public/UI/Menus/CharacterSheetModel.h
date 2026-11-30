// D-181, CL-39, D-168, Q-442

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"
#include "UI/Menus/PauseMenuModel.h"

class AActor;
class UCharacterData;
class UCharacterDataComponent;
struct FPartyMember;
class UWorld;

struct FCharacterSheetSource
{
	FText Label;
	FText Value;
};

struct FCharacterSheetStat
{
	FText Label;
	FText Value;
	float Fill = 0.0f;
	FText Description;
	TArray<FCharacterSheetSource> Sources;
	bool bWeak = false;
	float Number = 0.0f;
	bool bMultiplier = false;
};

// Q-641
struct FCharacterSheetChange
{
	FText Label;
	FText Text;
	bool bBetter = false;
};

struct FCharacterSheetPillar
{
	FText Name;
	int32 Level = 0;
	int32 MaxLevel = 0;
	TArray<FCharacterSheetStat> Stats;
	FText Blurb;
	FText Subtitle;
};

struct FCharacterSheetResistance
{
	FText Label;
	float Fraction = 0.0f;
	ESpellElement Element = ESpellElement::None;
	float Cap = 1.0f;
};

struct FCharacterSheetCurse
{
	FText Title;
	FText Description;
};

struct FCharacterSheetPage
{
	FPauseMenuMember Who;
	int32 MaxActions = 0;
	int32 ActionPointProgress = 0;
	int32 PointsPerAction = 0;
	int32 ActionRegain = 0;
	/** B-645 (D-282 final): "Actions 2/4 (Reflex 14/20 to the next)", the Body capacity and the Reflex fill. */
	FText ActionsSourceLine;
	TArray<FCharacterSheetPillar> Pillars;
	TArray<FCharacterSheetResistance> Resistances;
	int32 ScopeLineCount = 0;
	TArray<FCharacterSheetCurse> Curses;
	FText Refusal;
};

struct FCharacterSheetGroup
{
	FText Name;
	FText Count;
	FText Blurb;
	FText Subtitle;
	TArray<FCharacterSheetStat> Entries;
};

namespace WoRCharacterSheet
{
	inline constexpr int32 SCOPE_LINE_COUNT = 3;
	inline constexpr int32 ELEMENT_LINE_COUNT = 9;
	inline constexpr int32 RESISTANCE_LINE_COUNT = SCOPE_LINE_COUNT + ELEMENT_LINE_COUNT;
	inline constexpr int32 GROUP_COUNT = 5;
	inline constexpr int32 MAX_GROUP_ENTRIES = RESISTANCE_LINE_COUNT;

	WORLD_OF_REFRACTION_API FText FormatMultiplier(float Multiplier);

	WORLD_OF_REFRACTION_API FText FormatPercent(float Fraction, bool bSigned);

	// CL-39
	WORLD_OF_REFRACTION_API TArray<FCharacterSheetPillar> BuildPillars(const UCharacterDataComponent &Character);

	// D-168
	WORLD_OF_REFRACTION_API TArray<FCharacterSheetResistance> BuildResistances(AActor *Character, int32 &OutScopeLineCount);

	// Q-641
	WORLD_OF_REFRACTION_API TArray<FCharacterSheetChange> CompareSheets(const TArray<FCharacterSheetPillar> &BeforePillars, const TArray<FCharacterSheetPillar> &AfterPillars,
																		const TArray<FCharacterSheetResistance> &BeforeLines, const TArray<FCharacterSheetResistance> &AfterLines);

	// Q-641
	WORLD_OF_REFRACTION_API TArray<FCharacterSheetChange> BuildInnateChanges(const UCharacterData &Data);

	WORLD_OF_REFRACTION_API FCharacterSheetPage BuildPage(UWorld *World, int32 MemberIndex);

	WORLD_OF_REFRACTION_API const FPartyMember *FindPartyMember(UWorld *World, int32 MemberIndex);

	WORLD_OF_REFRACTION_API TArray<FCharacterSheetGroup> BuildGroups(const FCharacterSheetPage &Page);

	WORLD_OF_REFRACTION_API int32 FindMemberIndex(UWorld *World, int32 PartySlot);

	WORLD_OF_REFRACTION_API FString GetCharacterSheetString(UWorld *World);
}
