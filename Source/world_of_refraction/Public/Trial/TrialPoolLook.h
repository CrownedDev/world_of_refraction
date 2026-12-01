// D-225, D-187

#pragma once

#include "CoreMinimal.h"

class UWorld;

enum class EItemTier : uint8;

struct FEnemyKitCard
{
	FText Name;
	FText ClassLine;
	TArray<FText> Pieces;
	TArray<FText> Skills;
};

struct FTrialDropView
{
	FText ItemName;
	EItemTier Tier;
	// D-231
	bool bPrebuilt = false;
	bool bIsPiece = true;
	// ER-65h: a found skill is kept only if slotted
	bool bIsSkill = false;
};

enum class EDuplicateChoice : uint8
{
	Replace,
	Add,
	Convert
};

struct FDuplicateDropView
{
	FTrialDropView Drop;
	EItemTier HeldTier;
	int32 EssenceValue = 0;
};

namespace WoRTrialPoolLook
{
	inline constexpr EDuplicateChoice DUPLICATE_CHOICES[] = {EDuplicateChoice::Replace, EDuplicateChoice::Add, EDuplicateChoice::Convert};
	// Q-565
	inline constexpr EDuplicateChoice DUPLICATE_BACK_CHOICE = EDuplicateChoice::Add;

	WORLD_OF_REFRACTION_API FText GetDroppedLine(const FTrialDropView &Drop);
	// S-11 (ER-65h): told wherever a skill is found in a run
	WORLD_OF_REFRACTION_API FText GetSlotToKeepNote();
	// S-11: Line (a full sentence) plus the note while a run is active (a skill bought or taught in the hub is kept anyway)
	WORLD_OF_REFRACTION_API FText WithSlotToKeepNote(const UWorld *World, const FText &Line);
	WORLD_OF_REFRACTION_API FText GetDuplicateQuestion(const FDuplicateDropView &View);
	WORLD_OF_REFRACTION_API FText GetDuplicateChoiceText(EDuplicateChoice Choice, const FDuplicateDropView &View);

	WORLD_OF_REFRACTION_API FEnemyKitCard MakeKitCardExample();
	WORLD_OF_REFRACTION_API FTrialDropView MakeDropExample();
	WORLD_OF_REFRACTION_API FDuplicateDropView MakeDuplicateExample();

	WORLD_OF_REFRACTION_API FString GetKitCardString(const FEnemyKitCard &Card);
}
