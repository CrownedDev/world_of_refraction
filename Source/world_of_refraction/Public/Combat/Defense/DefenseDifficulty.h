
#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatConstants.h"
#include "DefenseDifficulty.generated.h"

/** Difficulty tier for a single impact's defense window. */
UENUM(BlueprintType)
enum class EDefenseDifficulty : uint8
{
	Inherit UMETA(DisplayName = "Inherit (fall back)"),
	Easy UMETA(DisplayName = "Easy"),
	Medium UMETA(DisplayName = "Medium"),
	Hard UMETA(DisplayName = "Hard"),
	Impossible UMETA(DisplayName = "Impossible")
};

/** Per-defense-type difficulty for one impact: an independent tier for each of the three defense actions (a skill can make Parry hard but Block easy). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDefenseDifficultyTriple
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense Difficulty")
	EDefenseDifficulty Parry = EDefenseDifficulty::Inherit;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense Difficulty")
	EDefenseDifficulty Dodge = EDefenseDifficulty::Inherit;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense Difficulty")
	EDefenseDifficulty Block = EDefenseDifficulty::Inherit;
};

inline float DefenseDifficultyMultiplier(EDefenseDifficulty D)
{
	switch (D)
	{
	case EDefenseDifficulty::Easy:
		return CombatConstants::DEFENSE_DIFFICULTY_EASY;
	case EDefenseDifficulty::Medium:
		return CombatConstants::DEFENSE_DIFFICULTY_MEDIUM;
	case EDefenseDifficulty::Hard:
		return CombatConstants::DEFENSE_DIFFICULTY_HARD;
	case EDefenseDifficulty::Impossible:
		return CombatConstants::DEFENSE_DIFFICULTY_IMPOSSIBLE;
	case EDefenseDifficulty::Inherit:
	default:
		return CombatConstants::DEFENSE_DIFFICULTY_EASY;
	}
}

inline EDefenseDifficulty ResolveInheritedDifficulty(EDefenseDifficulty Impact, EDefenseDifficulty Default)
{
	if (Impact != EDefenseDifficulty::Inherit)
	{
		return Impact;
	}
	if (Default != EDefenseDifficulty::Inherit)
	{
		return Default;
	}
	return EDefenseDifficulty::Easy;
}
