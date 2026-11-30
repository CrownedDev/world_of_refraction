// D-225, D-187

#pragma once

#include "CoreMinimal.h"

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
	WORLD_OF_REFRACTION_API FText GetDuplicateQuestion(const FDuplicateDropView &View);
	WORLD_OF_REFRACTION_API FText GetDuplicateChoiceText(EDuplicateChoice Choice, const FDuplicateDropView &View);

	WORLD_OF_REFRACTION_API FEnemyKitCard MakeKitCardExample();
	WORLD_OF_REFRACTION_API FTrialDropView MakeDropExample();
	WORLD_OF_REFRACTION_API FDuplicateDropView MakeDuplicateExample();

	WORLD_OF_REFRACTION_API FString GetKitCardString(const FEnemyKitCard &Card);
}
