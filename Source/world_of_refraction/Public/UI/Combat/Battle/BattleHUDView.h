
#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "UI/Combat/PieMenuButtonData.h"

class AActor;
class UTexture;
struct FActiveSkillEffect;
struct FBattleEffectBadge;

struct FBattleGearNames
{
	FString LoadoutName;
	FString WeaponName;
	FString RingName;
};

struct FBattleDurability
{
	bool bHasRing = false;
	int32 RingCurrent = 0;
	int32 RingMax = 0;
	bool bHasWeapon = false;
	int32 WeaponCurrent = 0;
	int32 WeaponMax = 0;
};

struct FBattleTurnSlot
{
	TWeakObjectPtr<AActor> Actor;
	int32 TurnNumber = 0;
	bool bCurrent = false;
	bool bBonus = false;
	// S-88
	bool bExecution = false;
};

struct FBattleUpcomingTurn
{
	AActor *Actor = nullptr;
	bool bBonus = false;
	// S-88: an armed attack lands on this turn
	bool bExecution = false;
};

// D-264
struct FBattleTurnHex
{
	TWeakObjectPtr<AActor> Actor;
	// Q-590
	TWeakObjectPtr<UTexture> Portrait;
	FLinearColor Border = FLinearColor::White;
	float Size = 0.0f;
	bool bCurrent = false;
	bool bParty = false;
};

namespace BattleHUDView
{
	// OBSOLETE (B-590, D-264): the turns shown come from the Turns shown setting (GetTurnsShown); delete after PIE.
	constexpr int32 UPCOMING_TURNS_SHOWN = 6;

	// D-264

	constexpr int32 MIN_TURNS_SHOWN = 1;
	constexpr int32 MAX_TURNS_SHOWN = 6;
	constexpr int32 DEFAULT_TURNS_SHOWN = 6;

	// D-264
	// TODO: tune in PIE.
	constexpr float CURRENT_TURN_HEX_SIZE = 84.0f;
	constexpr float NEXT_TURN_HEX_SIZE = 60.0f;
	constexpr float TURN_HEX_GAP = 6.0f;
	constexpr float CURRENT_TURN_HEX_BORDER = 4.0f;
	constexpr float NEXT_TURN_HEX_BORDER = 3.0f;
	inline const FLinearColor CURRENT_TURN_HEX_COLOUR(0.72f, 0.55f, 1.0f);
	inline const FLinearColor PARTY_TURN_HEX_COLOUR(0.3f, 0.85f, 0.95f);
	inline const FLinearColor ENEMY_TURN_HEX_COLOUR(0.92f, 0.3f, 0.5f);
	// S-88: the turn an armed attack lands, the colour of its "Gathering" word
	inline const FLinearColor EXECUTION_TURN_HEX_COLOUR(1.0f, 0.55f, 0.15f);
	inline const FLinearColor TURN_HEX_PLACEHOLDER_COLOUR(0.14f, 0.15f, 0.2f, 0.9f);

	WORLD_OF_REFRACTION_API int32 ReadTurnsShown(int32 Saved);

	WORLD_OF_REFRACTION_API TArray<FBattleTurnHex> MakeTurnHexes(const TArray<FBattleTurnSlot> &Strip, int32 TurnsShown,
																 TFunctionRef<bool(const AActor *)> IsParty,
																 TFunctionRef<UTexture *(const AActor *)> FindPortrait);

	WORLD_OF_REFRACTION_API TArray<FVector2f> GetTurnHexCorners(float Size);

	WORLD_OF_REFRACTION_API TArray<FBattleTurnSlot> MakeTurnStrip(AActor *Current, bool bCurrentBonus, int32 TurnNumber,
																   const TArray<FBattleUpcomingTurn> &Upcoming, int32 MaxUpcoming);

	WORLD_OF_REFRACTION_API TArray<FBattleTurnSlot> ReadTurnStrip(const UObject *Context, int32 TurnNumber, int32 MaxUpcoming);

	WORLD_OF_REFRACTION_API int32 ReadTurnNumber(const UObject *Context);

	WORLD_OF_REFRACTION_API FText FormatPool(const FText &Label, int32 Current, int32 Max);

	WORLD_OF_REFRACTION_API float PoolFraction(int32 Current, int32 Max);

	WORLD_OF_REFRACTION_API FText GetHPLabel();
	WORLD_OF_REFRACTION_API FText GetEPLabel();

	WORLD_OF_REFRACTION_API bool IsOverloaded(int32 Current, int32 Max);

	WORLD_OF_REFRACTION_API FText FormatAbsorbLine(int32 Current, int32 Max);

	WORLD_OF_REFRACTION_API FLinearColor GetOverloadColour(int32 Current, int32 Max);

	WORLD_OF_REFRACTION_API FText GetCombatantName(const AActor *Actor);

	constexpr float LOW_HP_FRACTION = 0.3f;
	// TODO: tune LOW_HP_FRACTION and the three pulse values below in PIE.
	constexpr double LOW_HP_PULSE_PERIOD_SECONDS = 1.0;
	constexpr float LOW_HP_PULSE_MIN_OPACITY = 0.45f;
	constexpr float LOW_HP_PULSE_STEP_SECONDS = 0.05f;

	WORLD_OF_REFRACTION_API bool IsLowHP(bool bAlive, float HPFraction);

	WORLD_OF_REFRACTION_API float GetLowHPPulseOpacity(double Seconds);

	// D-062
	WORLD_OF_REFRACTION_API FText MakeStatusChip(const FActiveSkillEffect &Effect);

	WORLD_OF_REFRACTION_API FText JoinStatusChips(const TArray<FActiveSkillEffect> &Effects);

	/** S-24: the card's effect badges, in the order held, at most BattleCardStyle::MaxEffectBadges. */
	WORLD_OF_REFRACTION_API TArray<FBattleEffectBadge> MakeEffectBadges(const TArray<FActiveSkillEffect> &Effects);

	/** S-24: an effect kind's fallback chip: the first letter of each word of its name, at most three ("Damage Down": "DD"). */
	WORLD_OF_REFRACTION_API FText GetEffectShortLabel(ESkillEffectType Type);

	/** S-24 debug: every effect kind with no icon in the active icon table, by name. */
	WORLD_OF_REFRACTION_API TArray<FString> GetEffectKindsWithoutIcon();

	WORLD_OF_REFRACTION_API FText DescribeStatus(const FActiveSkillEffect &Effect);

	WORLD_OF_REFRACTION_API FText WithKeyHint(const FText &Label, const FKey &Keyboard, const FKey &Gamepad);

	// D-258c
	WORLD_OF_REFRACTION_API TArray<int32> AssignMenuKeys(const TArray<EPieMenuCategory> &Categories, const TArray<bool> &Enabled,
														  bool bAtMainMenu, bool bPositionPicker = false);

	// Q-111

	// Q-111
	// TODO: tune in PIE (placeholder until the CommonUI HUD, D-024).
	constexpr float CRACK_START_FRACTION = 0.5f;
	constexpr int32 CRACK_COUNT = 4;

	WORLD_OF_REFRACTION_API float BuildupFraction(float Current, float Max);

	WORLD_OF_REFRACTION_API TArray<float> GetCrackPositions();

	WORLD_OF_REFRACTION_API int32 CountCracksShown(float Fraction);

	// OBSOLETE (B-585, D-257): the bar has no word; delete after Crown's checkpoint 6.
	WORLD_OF_REFRACTION_API FText GetStatusLabel();

	// D-257
	WORLD_OF_REFRACTION_API FText FormatBuildupLine(float Current, float Max);

	WORLD_OF_REFRACTION_API FLinearColor GetBuildupColour(ESpellElement PendingElement, bool bSourceInBrokenDarkness);

	WORLD_OF_REFRACTION_API FBattleGearNames ReadGearNames(const AActor *Actor);

	WORLD_OF_REFRACTION_API FText FormatGearLine(const FBattleGearNames &Gear);

	WORLD_OF_REFRACTION_API FBattleDurability ReadDurability(const AActor *Actor);

	// D-107
	WORLD_OF_REFRACTION_API TArray<FText> MakeDurabilityLines(const FBattleDurability &Durability);
}
