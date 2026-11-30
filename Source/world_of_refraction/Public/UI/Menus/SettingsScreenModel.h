// D-190, D-181, D-063

#pragma once

#include "CoreMinimal.h"

class UWorld;

enum class ESettingsPage : uint8
{
	Gameplay,
	Camera,
	Display,
	Audio,
	Controls,
	Accessibility
};

enum class ESettingId : uint8
{
	BattleControls,
	TurnView,
	EndTurnButton,
	CornerHints,
	BossCinematics,
	AIFinishesTurn,
	TutorialTips,
	TextSize,
	FightCameraMovement,
	ScreenShake,
	HoldToConfirm,
	ElementLetters,
	Subtitles,
	IntelKey,
	TurnOrderLayout,
	TurnsShown,
	// D-063
	FixedKey
};

struct FSettingsChoice
{
	FText Name;
	FText What;
	bool bDefault = false;
};

struct FSettingsRow
{
	ESettingId Id = ESettingId::TurnView;
	FText Label;
	FText Value;
	FText Explanation;
	FText Refusal;
	TArray<FSettingsChoice> Choices;
	int32 Current = INDEX_NONE;
	bool bSwitch = false;

	bool CanChange() const { return Refusal.IsEmpty(); }
	int32 GetDefaultChoice() const { return Choices.IndexOfByPredicate([](const FSettingsChoice &Choice) { return Choice.bDefault; }); }
};

struct FSettingsKeyRow
{
	FText Section;
	FText Action;
	FText Keyboard;
	FText Gamepad;

	bool IsHeading() const { return Action.IsEmpty(); }
};

namespace WoRSettingsScreen
{
	inline constexpr int32 PAGE_COUNT = 6;

	WORLD_OF_REFRACTION_API FText GetPageName(ESettingsPage Page);

	WORLD_OF_REFRACTION_API TArray<FSettingsRow> BuildRows(const UWorld *World, ESettingsPage Page);

	WORLD_OF_REFRACTION_API int32 GetMostRows(const UWorld *World);

	WORLD_OF_REFRACTION_API FText GetPageNote(ESettingsPage Page);

	WORLD_OF_REFRACTION_API TArray<FSettingsKeyRow> BuildKeyRows();

	WORLD_OF_REFRACTION_API TArray<FText> GetKeySections();

	WORLD_OF_REFRACTION_API TArray<FSettingsRow> BuildKeyPage(int32 Section);

	WORLD_OF_REFRACTION_API bool ChangeSetting(UWorld *World, ESettingId Id, int32 Direction);

	WORLD_OF_REFRACTION_API bool SetSettingChoice(UWorld *World, ESettingId Id, int32 Choice);

	WORLD_OF_REFRACTION_API void SaveChanges(UWorld *World);

	WORLD_OF_REFRACTION_API FString GetSettingsString(const UWorld *World);
}
