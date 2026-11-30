// D-261, Q-586, Q-391

#pragma once

#include "CoreMinimal.h"
#include "Combat/Resistance/EWoRDamageType.h"
#include "Skills/Effects/ActiveSkillEffect.h"

class AActor;
class UCharacterDataComponent;
class UTrialRunSubsystem;
class UWorld;
struct FBattleHUDCard;

enum class EBattleIntelTone : uint8
{
	Plain,
	Better,
	Worse,
	Unknown,
};

struct FBattleIntelRow
{
	FText Label;
	FText Before;
	FText Now;
	FText Turns;
	EBattleIntelTone Tone = EBattleIntelTone::Plain;
};

struct FBattleIntelPage
{
	TWeakObjectPtr<AActor> Actor;
	bool bEnemy = false;
	// D-261
	bool bYou = false;
	FText Tab;
	FText Heading;
	FText Subline;
	// D-259
	FText ActionsLine;
	/** B-645 (D-282 final): where Max comes from, "Actions 2/4 (Reflex 14/20 to the next)"; drawn under ActionsLine. */
	FText ActionsSourceLine;
	float HPFraction = 0.0f;
	FText HPLine;  // Q-391
	bool bShowEP = false;
	float EPFraction = 0.0f;
	FText EPLine;
	float BuildupFraction = 0.0f;
	FText BuildupLine;
	TArray<FBattleIntelRow> Pillars;
	TArray<FBattleIntelRow> Stats;
	TArray<FBattleIntelRow> Effects;
	TArray<FBattleIntelRow> WeakTo;
	TArray<FBattleIntelRow> Resists;
};

namespace BattleIntelView
{
	WORLD_OF_REFRACTION_API FBattleIntelRow MakeStatRow(const FText &Label, float Before, float Now, bool bPercent);

	WORLD_OF_REFRACTION_API TArray<FBattleIntelRow> BuildStats(AActor *Actor);

	WORLD_OF_REFRACTION_API TArray<FBattleIntelRow> BuildPillars(const UCharacterDataComponent &Character);

	WORLD_OF_REFRACTION_API FBattleIntelRow DescribeEffect(AActor *Holder, const FActiveSkillEffect &Effect);

	WORLD_OF_REFRACTION_API FName GetEnemyTypeKey(const AActor *Enemy);

	// Q-586
	WORLD_OF_REFRACTION_API void BuildElementLines(AActor *Enemy, TFunctionRef<bool(EWoRDamageType)> IsLearned,
												   TArray<FBattleIntelRow> &OutWeakTo, TArray<FBattleIntelRow> &OutResists);

	// D-261
	WORLD_OF_REFRACTION_API bool IsYou(const AActor *Actor);

	WORLD_OF_REFRACTION_API FBattleIntelPage BuildPage(const FBattleHUDCard &Card, const TArray<FActiveSkillEffect> &Effects,
													   const UTrialRunSubsystem *Run);

	WORLD_OF_REFRACTION_API FString GetPageString(const FBattleIntelPage &Page);
}
