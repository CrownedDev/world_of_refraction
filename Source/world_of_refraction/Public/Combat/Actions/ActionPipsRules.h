// ActionPipsRules.h
// B-170a (ActionPips.md §2, Q-170): the numbers of banked actions. A character's Max Actions is a base
// plus one per whole block of action points (a composed, additive stat: gear, evolutions, buffs add up),
// with the leftover shown as progress ("Max 3 (+75/100)"). Reflex sets the per-turn regain, 1 + one per whole
// REGAIN_STEP of Reflex value (B-170i), which never fills the bank past Max. Pure maths, no actor: the character component
// reads its sources and asks these functions. B-170c adds the action cost (ACTION_COST_DEFAULT, the cost check).
// Debug: UActionPipsDebug (wor.Actions.Print).
// B-645 (D-282 final, Crown 2026-11-30): the Body pillar level sets Max Actions' capacity and Reflex points fill it
// (MaxActionsForBodyAndReflex); the three Reflex bands below are OBSOLETE.
// B-645 (D-282, Crown 2026-11-29): Max Actions comes from Reflex only, in three bands (MaxActionsForReflexValue); the
// regain is +1 a turn (ACTIONS_REGAIN_PER_TURN), plus effects and the Action Stone; a fight starts at full Max. Each
// action belongs to a category (EWoRActionCategory) with its per-turn limit (CanUseCategory). The action-point Max and
// the Reflex regain below are OBSOLETE, kept until PIE.

#pragma once

#include "CoreMinimal.h"

/** B-645 (D-282): what an action counts as for the per-turn limits. Skill: Attack, Ability, Spell, arming a Ritual.
 *  Utility: an item (a stone's combat use too), Position (a row move), Flee. Defend: its own, once a turn. Free: weapon
 *  switch, End Turn, an infusion pick, a ritual's own fire turn. */
enum class EWoRActionCategory : uint8
{
	Free,
	Skill,
	Utility,
	Defend
};

/** B-645 (D-282): what the holder used this turn, for the per-turn limits (per-fight, on the character component). */
struct FWoRTurnActionUse
{
	int32 Skills = 0;
	int32 Utility = 0;
	bool bDefended = false;
	bool bMoved = false;
};

namespace ActionPipsConstants
{
	/** OBSOLETE (B-645, D-282): Max Actions no longer reads action points. Max Actions with no action points (Q-170). */
	constexpr int32 MAX_ACTIONS_BASE = 2; // TODO: tune
	/** OBSOLETE (B-645, D-282), see above. Action points per extra Max Action (Q-170). */
	constexpr int32 ACTION_POINTS_PER_ACTION = 100; // TODO: tune
	/** B-645 (D-282 final, Crown 2026-11-30): Max Actions' capacity by Body pillar level 0..7; the first unlock is at
	 *  Body 2. */
	constexpr int32 MAX_ACTIONS_CAPACITY_BY_BODY[] = {1, 1, 2, 3, 4, 5, 6, 6};
	/** B-645 (D-282 final, Q-645): total Reflex points (gear points at their tier worth) at which Max rises by one, up to
	 *  the Body capacity: 5 gives 2, 12 gives 3, 20 gives 4, 30 gives 5, 42 gives 6. */
	constexpr int32 REFLEX_FILL_THRESHOLDS[] = {5, 12, 20, 30, 42}; // TODO: tune
	/** Max Actions before any Reflex threshold. */
	constexpr int32 MAX_ACTIONS_BEFORE_REFLEX = 1;
	/** OBSOLETE (B-645 final, D-282): the Reflex bands; kept until PIE. MAX_ACTIONS_LOW stays the specs' two-action Max. */
	constexpr int32 MAX_ACTIONS_LOW = 2;
	constexpr int32 MAX_ACTIONS_MEDIUM = 4;
	constexpr int32 MAX_ACTIONS_HIGH = 6;
	/** B-645 (Q-645): the Reflex value (in REGAIN_STEPs) where the medium and the high band start: below one step is low,
	 *  one step medium, two steps high (the old regain's 2 and 3 breakpoints, so a build keeps its place). */
	constexpr float REFLEX_STEPS_FOR_MEDIUM = 1.0f; // TODO: tune
	constexpr float REFLEX_STEPS_FOR_HIGH = 2.0f; // TODO: tune
	/** The hard cap on Max Actions, buffs included (Q-170j; B-645: the high band). Bonus actions above Max are capped
	 *  separately. */
	constexpr int32 MAX_ACTIONS_CAP = 6;
	/** Q-170j (Crown): bonus actions above Max (an S-tier Emerald, a Gain Action) stop this far past Max, so a bank
	 *  never passes 5 + 4 = 9 (three large skills). */
	constexpr int32 MAX_BONUS_ACTIONS = 4;
	/** Q-170j (Crown): a skill's action cost is 1 (small), 2 (medium) or 3 (large). */
	constexpr int32 ACTION_COST_MIN = 1;
	constexpr int32 ACTION_COST_MAX = 3;
	/** B-645 (D-282, Crown): at most this many Skill actions a turn (was 3, Q-170j). */
	constexpr int32 SKILLS_PER_TURN_MAX = 2;
	/** B-645 (D-282, Crown): at most this many Utility actions a turn. */
	constexpr int32 UTILITY_PER_TURN_MAX = 2;
	/** B-645 (D-282, Crown): Defend costs 1, once a turn; Position (a row move) costs 1, once a turn. */
	constexpr int32 DEFEND_COST = 1;
	constexpr int32 POSITION_COST = 1;
	/** B-645 (D-282, Crown): an item costs 1, an S-tier item 2. */
	constexpr int32 ITEM_COST = 1;
	constexpr int32 ITEM_COST_S_TIER = 2;
	/** B-645 (D-282, Crown): the regain at each of the holder's own turn starts; effects and the Action Stone add more. */
	constexpr int32 ACTIONS_REGAIN_PER_TURN = 1;

	/** OBSOLETE (B-645): the Reflex regain's base, kept until PIE. Actions regained below the first threshold (Q-170). */
	constexpr int32 ACTIONS_REGAIN_BASE = 1; // TODO: tune
	/** OBSOLETE (B-645, D-282: a fight starts at full Max). D-274's fight-start bank. */
	constexpr int32 ACTIONS_AT_FIGHT_START = 1;
	/** B-170i (Crown, 2026-11-12): Reflex points per +1 regain, times the character's natural Body multiplier.
	 *  15 = about a sixth of the 93-point stat budget: a light Reflex build (~15 points) regains 2, a focused one
	 *  (~30) regains 3. */
	constexpr float REGAIN_STEP = 15.0f; // TODO: tune

	/** OBSOLETE (B-170i): the old regain thresholds, not read since the Reflex value / step formula; kept until
	 *  PIE. The regain at or above each Reflex threshold. */
	constexpr int32 ACTIONS_REGAIN_AT_THRESHOLD_2 = 2; // TODO: tune
	constexpr int32 ACTIONS_REGAIN_AT_THRESHOLD_3 = 3; // TODO: tune
	/** OBSOLETE (B-170i), see above. Reflex's share of its window range (0..1) for a regain of 2, and of 3
	 *  (Crown, Q-170; 7bc136f4). */
	constexpr float ACTIONS_REGAIN_REFLEX_THRESHOLD_2 = 0.5f; // TODO: tune
	constexpr float ACTIONS_REGAIN_REFLEX_THRESHOLD_3 = 0.8f; // TODO: tune

	/** B-170c (Q-170b): what a skill, spell or item costs unless its asset says otherwise. */
	constexpr int32 ACTION_COST_DEFAULT = 1; // TODO: tune

	/** B-170d (Q-170d2): Max Actions never drops below this, whatever Max Actions Debuffs hold, so a default-cost
	 *  action always stays usable. */
	constexpr int32 MAX_ACTIONS_FLOOR = 1; // TODO: tune
	/** B-170d: a waiting action change timed "next turn" lands at the holder's next turn start. */
	constexpr int32 ACTION_CHANGE_NEXT_TURN = 1;
}

/** B-170d (ActionPips.md §1 step 2, §3.4): a gain or loss of actions waiting for one of the holder's later turn starts
 *  (Lose Action next turn, Wind's break, a delayed Emerald gain). Per-fight, kept on the character component. */
struct FWoRWaitingActionChange
{
	/** +N gains, -N loses. */
	int32 Change = 0;
	/** Holder turn starts still to come before it lands; it lands at the start that brings this to 0. */
	int32 TurnsLeft = ActionPipsConstants::ACTION_CHANGE_NEXT_TURN;
	/** A gain that may pass Max Actions (Q-170g: effect gains and Emerald's do). */
	bool bMayPassMax = true;

	FString ToString() const
	{
		return FString::Printf(TEXT("%+d %s"), Change,
							   TurnsLeft <= ActionPipsConstants::ACTION_CHANGE_NEXT_TURN ? TEXT("next turn")
																						 : *FString::Printf(TEXT("in %d turns"), TurnsLeft));
	}
};

/** B-170a (Q-170a): action points are additive (+25 and +50 make +75), unlike the multiplied Pattern P
 *  sub-stats in FWoRStatLayers, so they compose as a sum, never below 0. */
struct FWoRActionPointLayers
{
	/** The equipped gear's action points. */
	int32 Gear = 0;
	/** The slotted evolutions' action points. */
	int32 Evolution = 0;
	/** Timed buffs and debuffs on action points. */
	int32 Transient = 0;
	/** Added by wor.Actions.AddPoints, for PIE checks before any asset authors action points. */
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
	/** B-645 (D-282 final): Max Actions' capacity for a Body pillar level (clamped to 0..7). */
	inline int32 MaxActionsCapacityForBody(int32 BodyLevel)
	{
		const int32 Last = UE_ARRAY_COUNT(ActionPipsConstants::MAX_ACTIONS_CAPACITY_BY_BODY) - 1;
		return ActionPipsConstants::MAX_ACTIONS_CAPACITY_BY_BODY[FMath::Clamp(BodyLevel, 0, Last)];
	}

	/** B-645 (D-282 final): how many REFLEX_FILL_THRESHOLDS the Reflex points reach. */
	inline int32 ReflexThresholdsReached(int32 ReflexPoints)
	{
		int32 Reached = 0;
		for (const int32 Threshold : ActionPipsConstants::REFLEX_FILL_THRESHOLDS)
		{
			Reached += ReflexPoints >= Threshold ? 1 : 0;
		}
		return Reached;
	}

	/** B-645 (D-282 final): the next Reflex threshold above ReflexPoints, or INDEX_NONE past the last. */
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

	/** B-645 (D-282 final, Crown 2026-11-30): THE source of Max Actions (before Max Actions buffs): the Body capacity,
	 *  filled by 1 + the Reflex thresholds reached; Reflex past the capacity does nothing. */
	inline int32 MaxActionsForBodyAndReflex(int32 BodyLevel, int32 ReflexPoints)
	{
		return FMath::Min(MaxActionsCapacityForBody(BodyLevel),
						  ActionPipsConstants::MAX_ACTIONS_BEFORE_REFLEX + ReflexThresholdsReached(ReflexPoints));
	}

	/** OBSOLETE (B-645 final, D-282): the Reflex bands, replaced by MaxActionsForBodyAndReflex; kept until PIE.
	 *  B-645 (D-282, Q-645): Max Actions from the Reflex value (UCharacterDataComponent::GetRegainReflexValue) over its
	 *  step (GetRegainReflexStep): low MAX_ACTIONS_LOW, medium MAX_ACTIONS_MEDIUM, high MAX_ACTIONS_HIGH. A step of 0
	 *  or less reads low. */
	inline int32 MaxActionsForReflexValue(float ReflexValue, float Step)
	{
		if (Step <= KINDA_SMALL_NUMBER)
		{
			return ActionPipsConstants::MAX_ACTIONS_LOW;
		}
		// The tolerance keeps an exact multiple reached through a Body boost on its band (as the old regain did).
		const float Steps = FMath::Max(0.0f, ReflexValue) / Step + KINDA_SMALL_NUMBER;
		if (Steps >= ActionPipsConstants::REFLEX_STEPS_FOR_HIGH)
		{
			return ActionPipsConstants::MAX_ACTIONS_HIGH;
		}
		return Steps >= ActionPipsConstants::REFLEX_STEPS_FOR_MEDIUM ? ActionPipsConstants::MAX_ACTIONS_MEDIUM
																	 : ActionPipsConstants::MAX_ACTIONS_LOW;
	}

	/** B-645 (D-282): what an S-tier item costs over any other (ITEM_COST / ITEM_COST_S_TIER). */
	inline int32 ItemCostForTier(bool bSTier)
	{
		return bSTier ? ActionPipsConstants::ITEM_COST_S_TIER : ActionPipsConstants::ITEM_COST;
	}

	/** B-645 (D-282): whether one more action of Category fits this turn's limits. */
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

	/** B-645 (D-282): a Position (row move) fits: once a turn, and within the Utility limit. */
	inline bool CanUsePosition(const FWoRTurnActionUse &Use)
	{
		return !Use.bMoved && CanUseCategory(EWoRActionCategory::Utility, Use);
	}

	/** B-645 (D-282): Flee only at a full bank (at or above Max), and it spends all of it. */
	inline bool CanFlee(int32 CurrentActions, int32 MaxActions)
	{
		return CurrentActions > 0 && CurrentActions >= MaxActions;
	}

	/** B-645 (D-282): the turn may go on while actions are left and some category still fits. */
	inline bool CanActMore(int32 CurrentActions, const FWoRTurnActionUse &Use)
	{
		return CurrentActions > 0 &&
			   (CanUseCategory(EWoRActionCategory::Skill, Use) || CanUseCategory(EWoRActionCategory::Utility, Use) ||
				CanUseCategory(EWoRActionCategory::Defend, Use));
	}

	/** OBSOLETE (B-645, D-282): Max Actions no longer reads action points; kept until PIE.
	 *  MAX_ACTIONS_BASE + one per whole ACTION_POINTS_PER_ACTION, at most MAX_ACTIONS_CAP. */
	inline int32 MaxActionsForPoints(int32 ActionPoints)
	{
		const int32 WholeActions = FMath::Max(0, ActionPoints) / ActionPipsConstants::ACTION_POINTS_PER_ACTION;
		return FMath::Min(ActionPipsConstants::MAX_ACTIONS_BASE + WholeActions, ActionPipsConstants::MAX_ACTIONS_CAP);
	}

	/** The points toward the next Max Action (175 -> 75). */
	inline int32 ActionPointProgress(int32 ActionPoints)
	{
		return FMath::Max(0, ActionPoints) % ActionPipsConstants::ACTION_POINTS_PER_ACTION;
	}

	/** B-170d: Max Actions with the holder's Max Actions Buff / Debuff (whole actions, net), kept within
	 *  MAX_ACTIONS_FLOOR..MAX_ACTIONS_CAP. */
	inline int32 MaxActionsWithChange(int32 MaxFromPoints, int32 MaxChange)
	{
		return FMath::Clamp(MaxFromPoints + MaxChange, ActionPipsConstants::MAX_ACTIONS_FLOOR, ActionPipsConstants::MAX_ACTIONS_CAP);
	}

	/** "Max 3 (+75/100)", the stat screen's line (Q-170); a debug string, the player-facing FText comes with B-170e. */
	inline FString MaxActionsString(int32 ActionPoints)
	{
		return FString::Printf(TEXT("Max %d (+%d/%d)"), MaxActionsForPoints(ActionPoints), ActionPointProgress(ActionPoints),
							   ActionPipsConstants::ACTION_POINTS_PER_ACTION);
	}

	/** OBSOLETE (B-645, D-282: the regain is ACTIONS_REGAIN_PER_TURN; Reflex sets Max): kept until PIE.
	 *  B-170i (Crown, 2026-11-12): the regain is 1 + one per whole Step of Reflex value (UCharacterDataComponent::
	 *  GetRegainReflexValue / GetRegainReflexStep), at most MAX_ACTIONS_CAP; a Step of 0 or less gives the base. */
	inline int32 RegainForReflexValue(float ReflexValue, float Step)
	{
		if (Step <= KINDA_SMALL_NUMBER)
		{
			return ActionPipsConstants::ACTIONS_REGAIN_BASE;
		}
		// The tolerance keeps an exact multiple reached through a Body boost (15 x 1.1 over 15 x 1.0...) on its step.
		const int32 Steps = FMath::FloorToInt(FMath::Max(0.0f, ReflexValue) / Step + KINDA_SMALL_NUMBER);
		return FMath::Clamp(ActionPipsConstants::ACTIONS_REGAIN_BASE + Steps, ActionPipsConstants::ACTIONS_REGAIN_BASE,
							ActionPipsConstants::MAX_ACTIONS_CAP);
	}

	/** The Reflex value the next +1 regain needs (one Step past the current regain's). */
	inline float NextRegainReflexValue(int32 Regain, float Step)
	{
		return FMath::Max(0.0f, Step) * (Regain - ActionPipsConstants::ACTIONS_REGAIN_BASE + 1);
	}

	/** "Regain 2 (Reflex 18.0 / 30.0)", the progress toward the next regain (Crown); "Regain 5" at MAX_ACTIONS_CAP.
	 *  A debug string; the player-facing FText goes with the battle HUD (B-170e). */
	inline FString RegainString(float ReflexValue, float Step)
	{
		const int32 Regain = RegainForReflexValue(ReflexValue, Step);
		if (Regain >= ActionPipsConstants::MAX_ACTIONS_CAP)
		{
			return FString::Printf(TEXT("Regain %d"), Regain);
		}
		return FString::Printf(TEXT("Regain %d (Reflex %.1f / %.1f)"), Regain, ReflexValue, NextRegainReflexValue(Regain, Step));
	}

	/** OBSOLETE (B-170i): not read since RegainForReflexValue; kept until PIE.
	 *  Reflex sets the regain (Q-170, Q-170h): 1, 2 at threshold 2, 3 at threshold 3 (ReflexShare 0..1). */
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

	/** The bank after a turn's regain: it never fills past Max, and adds nothing at or above it (a bonus over Max
	 *  is spent that turn or lost at its end, BankAtTurnEnd). */
	inline int32 BankAfterRegain(int32 Current, int32 Regain, int32 MaxActions)
	{
		return Current >= MaxActions ? Current : FMath::Min(Current + FMath::Max(0, Regain), MaxActions);
	}

	/** The bank after a gain of Amount: past Max only when the gain may pass it (Emerald, a Gain Action
	 *  effect, Q-170f / Q-170g), and then only until the holder's turn ends (BankAtTurnEnd, Q-170f2); otherwise
	 *  it stops at Max and never trims actions already over it. */
	inline int32 BankAfterGain(int32 Current, int32 Amount, int32 MaxActions, bool bMayPassMax)
	{
		const int32 Raised = Current + FMath::Max(0, Amount);
		// Q-170j (Crown): a gain past Max stops MAX_BONUS_ACTIONS above it; neither cap trims a bank already over it.
		const int32 Ceiling = bMayPassMax ? MaxActions + ActionPipsConstants::MAX_BONUS_ACTIONS : MaxActions;
		return FMath::Max(Current, FMath::Min(Raised, Ceiling));
	}

	/** Q-170j (Crown): a skill, spell or item's action cost, kept within ACTION_COST_MIN..ACTION_COST_MAX. */
	inline int32 ClampActionCost(int32 ActionCost)
	{
		return FMath::Clamp(ActionCost, ActionPipsConstants::ACTION_COST_MIN, ActionPipsConstants::ACTION_COST_MAX);
	}

	/** Q-170j (Crown): the turn may go on after SkillsUsed actions that cost actions (SKILLS_PER_TURN_MAX). */
	inline bool HasSkillsLeftThisTurn(int32 SkillsUsed)
	{
		return SkillsUsed < ActionPipsConstants::SKILLS_PER_TURN_MAX;
	}

	/** The bank when the holder's turn ends: bonus actions above Max are lost, banked actions up to Max carry over
	 *  (Q-170f2, Crown 2026-11-12: use-it-or-lose-it, as D&D's bonus action; Octopath's Boost Points never pass
	 *  their cap). */
	inline int32 BankAtTurnEnd(int32 Current, int32 MaxActions)
	{
		return FMath::Min(Current, FMath::Max(0, MaxActions));
	}

	/** B-645 (D-282, Crown 2026-11-29): every fighter, party and enemy, starts a fight with a full bank (Max); the
	 *  regain starts on its second turn (replaces D-274's 1). */
	inline int32 ActionsAtFightStart(int32 MaxActions)
	{
		return FMath::Max(0, MaxActions);
	}

	/** B-170c (Q-170b): a cost above Max Actions can never be paid, so the skill is unusable (greyed). */
	inline bool IsCostAboveMax(int32 ActionCost, int32 MaxActions)
	{
		return ActionCost > MaxActions;
	}

	/** B-170c: the bank pays the cost now (a cost of 0 always can). */
	inline bool CanAfford(int32 ActionCost, int32 CurrentActions)
	{
		return FMath::Max(0, ActionCost) <= CurrentActions;
	}
}
