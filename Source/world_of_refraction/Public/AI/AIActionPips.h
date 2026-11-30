// AIActionPips.h
// B-170f (ActionPips.md §3.6, Q-170f2): how the AI spends or banks its actions in an action-pips fight
// (every fight since B-170h2). The AI is asked once per action; after each pick it either spends (submits the
// pick) or banks (End Turn: the actions left stay for its next turn). Pure rules, no actor: UAIDecisionManager
// gathers the inputs and asks DecideSpendOrBank, so a spec checks every branch headless.
// Debug: FAISpendOrBankDecision::ToString(), printed in the AI's per-decision Verbose line and kept in
// UAIDecisionManager::GetLastSpendOrBankString().

#pragma once

#include "CoreMinimal.h"

namespace AIActionPipsConstants
{
	constexpr float AI_END_TURN_SCORE_FLOOR = 0.0f; // TODO: tune

	constexpr float AI_BANK_FOR_HELD_PICK_FACTOR = 0.5f; // TODO: tune

	constexpr float AI_EASY_END_TURN_EARLY_CHANCE = 0.3f; // TODO: tune

	constexpr float AI_ACTION_WORTH_IN_ACTIONS = 1.0f; // TODO: tune

	constexpr float AI_MAX_ACTION_WORTH_IN_ACTIONS = 0.5f; // TODO: tune
}

enum class EAISpendOrBank : uint8
{
	Spend,
	Bank
};

struct FAIPickNotes
{
	float Score = 0.0f;
	bool bScored = false;
	int32 HeldActionCost = 0;
	float HeldScore = 0.0f;
};

struct FAISpendOrBankInput
{
	int32 CurrentActions = 0;
	int32 MaxActions = 0;
	int32 PickActionCost = 0;
	float PickScore = 0.0f;
	bool bPickIsScored = false;
	bool bPickEndsTurn = false;
	int32 HeldActionCost = 0;
	float HeldScore = 0.0f;
	bool bEasy = false;
	bool bActedThisTurn = false;
	float EasyRoll = 1.0f;
};

struct FAISpendOrBankDecision
{
	EAISpendOrBank Choice = EAISpendOrBank::Spend;
	FString Reason;

	FString ToString() const
	{
		return FString::Printf(TEXT("%s (%s)"), Choice == EAISpendOrBank::Bank ? TEXT("bank") : TEXT("spend"), *Reason);
	}
};

namespace AIActionPips
{
	inline bool HasHeldPick(const FAISpendOrBankInput &In)
	{
		return In.HeldActionCost > In.CurrentActions && In.HeldActionCost <= In.MaxActions;
	}

	inline FAISpendOrBankDecision DecideSpendOrBank(const FAISpendOrBankInput &In)
	{
		using namespace AIActionPipsConstants;
		FAISpendOrBankDecision Out;
		if (In.bPickEndsTurn)
		{
			Out.Reason = FString::Printf(TEXT("Defend ends the turn, %d banked"), In.CurrentActions);
			return Out;
		}
		if (In.CurrentActions > In.MaxActions)
		{
			Out.Reason = FString::Printf(TEXT("%d bonus action(s) above Max %d are lost at turn end"), In.CurrentActions - In.MaxActions,
										 In.MaxActions);
			return Out;
		}
		if (In.bEasy)
		{
			if (In.bActedThisTurn && In.EasyRoll < AI_EASY_END_TURN_EARLY_CHANCE)
			{
				Out.Choice = EAISpendOrBank::Bank;
				Out.Reason = FString::Printf(TEXT("Easy stops early, %d banked"), In.CurrentActions);
				return Out;
			}
			Out.Reason = TEXT("Easy spends");
			return Out;
		}
		if (!In.bPickIsScored)
		{
			Out.Reason = TEXT("a pick by need (heal, cleanse or fallback)");
			return Out;
		}
		if (HasHeldPick(In) && In.HeldScore * AI_BANK_FOR_HELD_PICK_FACTOR > In.PickScore)
		{
			Out.Choice = EAISpendOrBank::Bank;
			Out.Reason = FString::Printf(TEXT("banks %d for a cost-%d pick (%.0f vs %.0f now)"), In.CurrentActions,
										 In.HeldActionCost, In.HeldScore, In.PickScore);
			return Out;
		}
		if (In.PickScore <= AI_END_TURN_SCORE_FLOOR && In.CurrentActions < In.MaxActions)
		{
			Out.Choice = EAISpendOrBank::Bank;
			Out.Reason = FString::Printf(TEXT("best pick worth %.0f, %d banked"), In.PickScore, In.CurrentActions);
			return Out;
		}
		Out.Reason = FString::Printf(TEXT("pick worth %.0f, cost %d of %d"), In.PickScore, In.PickActionCost, In.CurrentActions);
		return Out;
	}

	inline float ActionChangeWorth(int32 Actions, float ActionPerUnitThreat, bool bOnOwnSide, bool bGain, bool bMaxChange)
	{
		using namespace AIActionPipsConstants;
		const float Share = bMaxChange ? AI_MAX_ACTION_WORTH_IN_ACTIONS : AI_ACTION_WORTH_IN_ACTIONS;
		const float Worth = FMath::Max(0, Actions) * FMath::Max(0.0f, ActionPerUnitThreat) * Share;
		return bOnOwnSide == bGain ? Worth : -Worth;
	}
}
