// Q-111, Q-391b, Q-391c

#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatPresentationComponent.h"

enum class EDefenseType : uint8;
enum class EDefenseAttemptResult : uint8;

enum class EDamageNumberTier : uint8
{
	Weak,
	Neutral,
	Resisted,
	Immune,
	Heal,
	Negated
};

struct FDamageNumberStyle
{
	FText Text;
	EDamageNumberTier Tier = EDamageNumberTier::Neutral;
	FLinearColor Colour = FLinearColor::White;
	FLinearColor OutlineColour = FLinearColor::Black;
	int32 OutlineSize = 0;
	int32 FontSize = 0;
	float Scale = 1.0f;
	float Brightness = 1.0f;
	bool bGlow = false;
	/** S-123: rides above its fighter as it moves (a turn cue), instead of staying where it was shown (a hit's number). */
	bool bFollowsTarget = false;
};

namespace DamageNumberView
{
	// TODO: tune in PIE (placeholder until the CommonUI HUD, D-024).
	constexpr float NEUTRAL_BAND = 0.05f;
	constexpr float IMMUNE_MULTIPLIER = 0.0f;
	constexpr float SCALE_PER_MULTIPLIER = 1.0f;
	constexpr float MIN_SCALE = 0.65f;
	constexpr float MAX_SCALE = 1.6f;
	constexpr float IMMUNE_SCALE = 0.6f;
	constexpr float HEAL_SCALE = 0.85f;
	constexpr float CRIT_SCALE_BONUS = 0.25f;
	constexpr float BRIGHTNESS_PER_MULTIPLIER = 1.0f;
	constexpr float MIN_BRIGHTNESS = 0.5f;
	constexpr float MAX_BRIGHTNESS = 1.5f;
	constexpr int32 BASE_FONT_SIZE = 28;
	constexpr int32 OUTLINE_SIZE = 2;
	constexpr int32 GLOW_OUTLINE_SIZE = 4;
	constexpr float GLOW_ALPHA = 0.8f;

	inline const FLinearColor HEAL_COLOUR(0.25f, 0.85f, 0.3f);
	inline const FLinearColor IMMUNE_COLOUR(0.35f, 0.35f, 0.35f);
	inline const FLinearColor OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 0.85f);
	inline const FLinearColor DIM_COLOUR(0.3f, 0.3f, 0.3f);

	constexpr float LIFETIME_SECONDS = 1.5f;
	constexpr float RISE_DISTANCE = 60.0f;
	constexpr float FADE_START_FRACTION = 0.6f;
	constexpr float STACK_SPACING = 44.0f;  // S-118b: a 28-pt row and a gap (30 let a row touch the next); TODO: tune
	constexpr float STEP_SECONDS = 1.0f / 30.0f;
	constexpr int32 MAX_NUMBERS = 16;

	WORLD_OF_REFRACTION_API EDamageNumberTier ClassifyHit(const FCombatHitShown &Hit);

	// Q-111
	WORLD_OF_REFRACTION_API FLinearColor GetDamageTypeColour(EWoRDamageType DamageType);

	WORLD_OF_REFRACTION_API float GetScale(float ElementMultiplier);

	WORLD_OF_REFRACTION_API float GetBrightness(float ElementMultiplier);

	WORLD_OF_REFRACTION_API FDamageNumberStyle MakeStyle(const FCombatHitShown &Hit, bool bElementLetters = false);

	WORLD_OF_REFRACTION_API bool ShouldShow(const FCombatHitShown &Hit);

	// Q-391c

	// Q-391c
	constexpr bool SHOW_NEGATED_CUE = true;
	constexpr float NEGATED_SCALE = 0.75f; // a word, smaller than a number (TODO: tune)

	WORLD_OF_REFRACTION_API bool IsNegatedHit(const FCombatHitShown &Hit, bool bTargetBrokenDarkness);

	WORLD_OF_REFRACTION_API FText GetNegatedLabel();

	WORLD_OF_REFRACTION_API FDamageNumberStyle MakeNegatedStyle(const FCombatHitShown &Hit, bool bElementLetters = false);

	// S-10: "Dodged" / "Guarded" / "Perfect Guard" over an enemy that stopped a hit; empty text for no defence
	WORLD_OF_REFRACTION_API FDamageNumberStyle MakeDefendedStyle(EDefenseType DefenseType, bool bPerfect);

	// S-118: a party member's result for each hit (misses too), beside that hit's number
	WORLD_OF_REFRACTION_API FDamageNumberStyle MakeAttemptStyle(EDefenseAttemptResult Result);

	// S-88: "Gathering <skill>" over a fighter that armed an attack landing on a later turn (its Execution turn)
	inline const FLinearColor GATHERING_COLOUR(1.0f, 0.55f, 0.15f);
	WORLD_OF_REFRACTION_API FDamageNumberStyle MakeGatheringStyle(const FText &SkillName);

	// S-121: "Again" over a fighter whose turn follows its own (a first-strike opening round, a bonus turn), in the current turn's violet
	inline const FLinearColor AGAIN_COLOUR(0.72f, 0.55f, 1.0f);  // BattleHUDView::CURRENT_TURN_HEX_COLOUR (the spec checks they match)
	WORLD_OF_REFRACTION_API FDamageNumberStyle MakeAgainStyle();

	// S-149b: an effect's name over the fighter it lands on (a heal over time shows no number until it ticks)
	inline const FLinearColor EFFECT_BUFF_COLOUR(0.45f, 0.8f, 1.0f);    // TODO: tune
	inline const FLinearColor EFFECT_DEBUFF_COLOUR(0.95f, 0.4f, 0.6f);  // TODO: tune
	WORLD_OF_REFRACTION_API FDamageNumberStyle MakeEffectAppliedStyle(const FText &EffectName, bool bBuff);

	// D-190
	WORLD_OF_REFRACTION_API FText AddElementLetter(const FText &Text, const FCombatHitShown &Hit);

	WORLD_OF_REFRACTION_API float GetRiseOffset(float AgeSeconds);

	WORLD_OF_REFRACTION_API float GetOpacity(float AgeSeconds);

	/** S-145: how far a new floating text pushes the older ones up: STACK_SPACING per BASE_FONT_SIZE points, never less, so a big
	 *  number does not cover the word above it ("30" over "Guarded"). */
	WORLD_OF_REFRACTION_API float GetRowHeight(int32 FontSize);

	// Obsolete since S-118b (the newest starts at row 0 and pushes the rest up, UBattleHUDWidget::ShowFloatingText): remove after PIE
	WORLD_OF_REFRACTION_API int32 NextStackIndex(const TArray<int32> &LiveStackIndices);

	WORLD_OF_REFRACTION_API FString DescribeStyle(const FCombatHitShown &Hit, const FDamageNumberStyle &Style);
}
