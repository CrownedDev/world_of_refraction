// Q-170, D-282
// OBSOLETE.
// OBSOLETE, kept until PIE.

#pragma once

#include "CoreMinimal.h"

// D-282
enum class EWoRActionCategory : uint8
{
	Free,
	Skill,
	Utility,
	Defend
};

// D-282
struct FWoRTurnActionUse
{
	int32 Skills = 0;
	int32 Utility = 0;
	bool bDefended = false;
	bool bMoved = false;
};

namespace ActionPipsConstants
{
	// Q-170
	// OBSOLETE (B-645, D-282): Max Actions no longer reads action points.
	constexpr int32 MAX_ACTIONS_BASE = 2; // TODO: tune
	// Q-170
	// OBSOLETE (B-645, D-282), see above.
	constexpr int32 ACTION_POINTS_PER_ACTION = 100; // TODO: tune
	// D-282
	constexpr int32 MAX_ACTIONS_CAPACITY_BY_BODY[] = {1, 1, 2, 3, 4, 5, 6, 6};
	// D-282, Q-645
	constexpr int32 REFLEX_FILL_THRESHOLDS[] = {5, 12, 20, 30, 42}; // TODO: tune
	constexpr int32 MAX_ACTIONS_BEFORE_REFLEX = 1;
	// OBSOLETE (B-645 final, D-282): the Reflex bands; kept until PIE.
	constexpr int32 MAX_ACTIONS_LOW = 2;
	constexpr int32 MAX_ACTIONS_MEDIUM = 4;
	constexpr int32 MAX_ACTIONS_HIGH = 6;
	// Q-645
	constexpr float REFLEX_STEPS_FOR_MEDIUM = 1.0f; // TODO: tune
	constexpr float REFLEX_STEPS_FOR_HIGH = 2.0f; // TODO: tune
	// Q-170j
	constexpr int32 MAX_ACTIONS_CAP = 6;
	// Q-170j
	constexpr int32 MAX_BONUS_ACTIONS = 4;
	// Q-170j
	constexpr int32 ACTION_COST_MIN = 1;
	constexpr int32 ACTION_COST_MAX = 3;
	// D-282, Q-170j
	constexpr int32 SKILLS_PER_TURN_MAX = 2;
	// D-282
	constexpr int32 UTILITY_PER_TURN_MAX = 2;
	// D-282
	constexpr int32 DEFEND_COST = 1;
	constexpr int32 POSITION_COST = 1;
	// D-282
	constexpr int32 ITEM_COST = 1;
	constexpr int32 ITEM_COST_S_TIER = 2;
	// D-282
	constexpr int32 ACTIONS_REGAIN_PER_TURN = 1;

	// Q-170
	// OBSOLETE (B-645): the Reflex regain's base, kept until PIE.
	constexpr int32 ACTIONS_REGAIN_BASE = 1; // TODO: tune
	// D-274
	// OBSOLETE (B-645, D-282: a fight starts at full Max).
	constexpr int32 ACTIONS_AT_FIGHT_START = 1;
	constexpr float REGAIN_STEP = 15.0f; // TODO: tune

	// OBSOLETE (B-170i): the old regain thresholds, not read since the Reflex value / step formula; kept until PIE.
	constexpr int32 ACTIONS_REGAIN_AT_THRESHOLD_2 = 2; // TODO: tune
	constexpr int32 ACTIONS_REGAIN_AT_THRESHOLD_3 = 3; // TODO: tune
	// Q-170
	// OBSOLETE (B-170i), see above.
	constexpr float ACTIONS_REGAIN_REFLEX_THRESHOLD_2 = 0.5f; // TODO: tune
	constexpr float ACTIONS_REGAIN_REFLEX_THRESHOLD_3 = 0.8f; // TODO: tune

	// Q-170b
	constexpr int32 ACTION_COST_DEFAULT = 1; // TODO: tune

	constexpr int32 MAX_ACTIONS_FLOOR = 1; // TODO: tune
	constexpr int32 ACTION_CHANGE_NEXT_TURN = 1;
}

struct FWoRWaitingActionChange
{
	int32 Change = 0;
	int32 TurnsLeft = ActionPipsConstants::ACTION_CHANGE_NEXT_TURN;
	// Q-170g
	bool bMayPassMax = true;

	FString ToString() const
	{
		return FString::Printf(TEXT("%+d %s"), Change,
							   TurnsLeft <= ActionPipsConstants::ACTION_CHANGE_NEXT_TURN ? TEXT("next turn")
																						 : *FString::Printf(TEXT("in %d turns"), TurnsLeft));
	}
};

// Q-170a
struct FWoRActionPointLayers
{
	int32 Gear = 0;
	int32 Evolution = 0;
	int32 Transient = 0;
	int32 Debug = 0;

	int32 Compose() const
	{
		return FMath::Max(0, Gear + Evolution + Transient + Debug);
	}

	FString ToString() const
	{
		return FString::Printf(TEXT("gear %d + evolution %d + transient %d + debug %d = %d"), Gear, Evolution, Transient, Debug,
							   Compose());
	}
};

namespace ActionPipsRules
{
	// D-282
	inline int32 MaxActionsCapacityForBody(int32 BodyLevel)
	{
		const int32 Last = UE_ARRAY_COUNT(ActionPipsConstants::MAX_ACTIONS_CAPACITY_BY_BODY) - 1;
		return ActionPipsConstants::MAX_ACTIONS_CAPACITY_BY_BODY[FMath::Clamp(BodyLevel, 0, Last)];
	}

	// D-282
	inline int32 ReflexThresholdsReached(int32 ReflexPoints)
	{
		int32 Reached = 0;
		for (const int32 Threshold : ActionPipsConstants::REFLEX_FILL_THRESHOLDS)
		{
			Reached += ReflexPoints >= Threshold ? 1 : 0;
		}
		return Reached;
	}

	// D-282
	inline int32 NextReflexThreshold(int32 ReflexPoints)
	{
		for (const int32 Threshold : ActionPipsConstants::REFLEX_FILL_THRESHOLDS)
		{
			if (ReflexPoints < Threshold)
			{
				return Threshold;
			}
		}
		return INDEX_NONE;
	}

	// D-282
	inline int32 MaxActionsForBodyAndReflex(int32 BodyLevel, int32 ReflexPoints)
	{
		return FMath::Min(MaxActionsCapacityForBody(BodyLevel),
						  ActionPipsConstants::MAX_ACTIONS_BEFORE_REFLEX + ReflexThresholdsReached(ReflexPoints));
	}

	// Q-645
	// OBSOLETE (B-645 final, D-282): the Reflex bands, replaced by MaxActionsForBodyAndReflex; kept until PIE.
	inline int32 MaxActionsForReflexValue(float ReflexValue, float Step)
	{
		if (Step <= KINDA_SMALL_NUMBER)
		{
			return ActionPipsConstants::MAX_ACTIONS_LOW;
		}
		const float Steps = FMath::Max(0.0f, ReflexValue) / Step + KINDA_SMALL_NUMBER;
		if (Steps >= ActionPipsConstants::REFLEX_STEPS_FOR_HIGH)
		{
			return ActionPipsConstants::MAX_ACTIONS_HIGH;
		}
		return Steps >= ActionPipsConstants::REFLEX_STEPS_FOR_MEDIUM ? ActionPipsConstants::MAX_ACTIONS_MEDIUM
																	 : ActionPipsConstants::MAX_ACTIONS_LOW;
	}

	// D-282
	inline int32 ItemCostForTier(bool bSTier)
	{
		return bSTier ? ActionPipsConstants::ITEM_COST_S_TIER : ActionPipsConstants::ITEM_COST;
	}

	// D-282
	inline bool CanUseCategory(EWoRActionCategory Category, const FWoRTurnActionUse &Use)
	{
		switch (Category)
		{
		case EWoRActionCategory::Skill:
			return Use.Skills < ActionPipsConstants::SKILLS_PER_TURN_MAX;
		case EWoRActionCategory::Utility:
			return Use.Utility < ActionPipsConstants::UTILITY_PER_TURN_MAX;
		case EWoRActionCategory::Defend:
			return !Use.bDefended;
		default:
			return true;
		}
	}

	// D-282
	inline bool CanUsePosition(const FWoRTurnActionUse &Use)
	{
		return !Use.bMoved && CanUseCategory(EWoRActionCategory::Utility, Use);
	}

	// D-282
	inline bool CanFlee(int32 CurrentActions, int32 MaxActions)
	{
		return CurrentActions > 0 && CurrentActions >= MaxActions;
	}

	// D-282
	inline bool CanActMore(int32 CurrentActions, const FWoRTurnActionUse &Use)
	{
		return CurrentActions > 0 &&
			   (CanUseCategory(EWoRActionCategory::Skill, Use) || CanUseCategory(EWoRActionCategory::Utility, Use) ||
				CanUseCategory(EWoRActionCategory::Defend, Use));
	}

	// OBSOLETE (B-645, D-282): Max Actions no longer reads action points; kept until PIE.
	inline int32 MaxActionsForPoints(int32 ActionPoints)
	{
		const int32 WholeActions = FMath::Max(0, ActionPoints) / ActionPipsConstants::ACTION_POINTS_PER_ACTION;
		return FMath::Min(ActionPipsConstants::MAX_ACTIONS_BASE + WholeActions, ActionPipsConstants::MAX_ACTIONS_CAP);
	}

	inline int32 ActionPointProgress(int32 ActionPoints)
	{
		return FMath::Max(0, ActionPoints) % ActionPipsConstants::ACTION_POINTS_PER_ACTION;
	}

	inline int32 MaxActionsWithChange(int32 MaxFromPoints, int32 MaxChange)
	{
		return FMath::Clamp(MaxFromPoints + MaxChange, ActionPipsConstants::MAX_ACTIONS_FLOOR, ActionPipsConstants::MAX_ACTIONS_CAP);
	}

	// Q-170
	inline FString MaxActionsString(int32 ActionPoints)
	{
		return FString::Printf(TEXT("Max %d (+%d/%d)"), MaxActionsForPoints(ActionPoints), ActionPointProgress(ActionPoints),
							   ActionPipsConstants::ACTION_POINTS_PER_ACTION);
	}

	// OBSOLETE (B-645, D-282: the regain is ACTIONS_REGAIN_PER_TURN; Reflex sets Max): kept until PIE.
	inline int32 RegainForReflexValue(float ReflexValue, float Step)
	{
		if (Step <= KINDA_SMALL_NUMBER)
		{
			return ActionPipsConstants::ACTIONS_REGAIN_BASE;
		}
		const int32 Steps = FMath::FloorToInt(FMath::Max(0.0f, ReflexValue) / Step + KINDA_SMALL_NUMBER);
		return FMath::Clamp(ActionPipsConstants::ACTIONS_REGAIN_BASE + Steps, ActionPipsConstants::ACTIONS_REGAIN_BASE,
							ActionPipsConstants::MAX_ACTIONS_CAP);
	}

	inline float NextRegainReflexValue(int32 Regain, float Step)
	{
		return FMath::Max(0.0f, Step) * (Regain - ActionPipsConstants::ACTIONS_REGAIN_BASE + 1);
	}

	inline FString RegainString(float ReflexValue, float Step)
	{
		const int32 Regain = RegainForReflexValue(ReflexValue, Step);
		if (Regain >= ActionPipsConstants::MAX_ACTIONS_CAP)
		{
			return FString::Printf(TEXT("Regain %d"), Regain);
		}
		return FString::Printf(TEXT("Regain %d (Reflex %.1f / %.1f)"), Regain, ReflexValue, NextRegainReflexValue(Regain, Step));
	}

	// Q-170, Q-170h
	// OBSOLETE (B-170i): not read since RegainForReflexValue; kept until PIE.
	inline int32 RegainForReflexShare(float ReflexShare)
	{
		if (ReflexShare >= ActionPipsConstants::ACTIONS_REGAIN_REFLEX_THRESHOLD_3)
		{
			return ActionPipsConstants::ACTIONS_REGAIN_AT_THRESHOLD_3;
		}
		if (ReflexShare >= ActionPipsConstants::ACTIONS_REGAIN_REFLEX_THRESHOLD_2)
		{
			return ActionPipsConstants::ACTIONS_REGAIN_AT_THRESHOLD_2;
		}
		return ActionPipsConstants::ACTIONS_REGAIN_BASE;
	}

	inline int32 BankAfterRegain(int32 Current, int32 Regain, int32 MaxActions)
	{
		return Current >= MaxActions ? Current : FMath::Min(Current + FMath::Max(0, Regain), MaxActions);
	}

	// Q-170f, Q-170g
	inline int32 BankAfterGain(int32 Current, int32 Amount, int32 MaxActions, bool bMayPassMax)
	{
		const int32 Raised = Current + FMath::Max(0, Amount);
		// Q-170j
		const int32 Ceiling = bMayPassMax ? MaxActions + ActionPipsConstants::MAX_BONUS_ACTIONS : MaxActions;
		return FMath::Max(Current, FMath::Min(Raised, Ceiling));
	}

	// Q-170j
	inline int32 ClampActionCost(int32 ActionCost)
	{
		return FMath::Clamp(ActionCost, ActionPipsConstants::ACTION_COST_MIN, ActionPipsConstants::ACTION_COST_MAX);
	}

	// Q-170j
	inline bool HasSkillsLeftThisTurn(int32 SkillsUsed)
	{
		return SkillsUsed < ActionPipsConstants::SKILLS_PER_TURN_MAX;
	}

	inline int32 BankAtTurnEnd(int32 Current, int32 MaxActions)
	{
		return FMath::Min(Current, FMath::Max(0, MaxActions));
	}

	// D-282, D-274
	inline int32 ActionsAtFightStart(int32 MaxActions)
	{
		return FMath::Max(0, MaxActions);
	}

	// Q-170b
	inline bool IsCostAboveMax(int32 ActionCost, int32 MaxActions)
	{
		return ActionCost > MaxActions;
	}

	inline bool CanAfford(int32 ActionCost, int32 CurrentActions)
	{
		return FMath::Max(0, ActionCost) <= CurrentActions;
	}
}
