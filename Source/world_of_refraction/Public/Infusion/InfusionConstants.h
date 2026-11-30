// InfusionConstants.h
// Constants for the infusion system

#pragma once

#include "CoreMinimal.h"

namespace InfusionConstants
{

	// D-271

	constexpr float CHARGE_FOCUS_L1 = 1.15f;

	constexpr float CHARGE_FOCUS_L2 = 1.30f;

	constexpr float CHARGE_OFFFOCUS_L1 = 1.10f;

	constexpr float CHARGE_OFFFOCUS_L2 = 1.20f;

	constexpr float CHARGE_BALANCED_L1 = 1.125f;

	constexpr float CHARGE_BALANCED_L2 = 1.25f;

	constexpr int32 MAX_INFUSION_LEVEL = 2;

	constexpr float LEVEL_1_CHARGE_TIME = 0.5f;

	constexpr float LEVEL_2_CHARGE_TIME = 1.5f;

	// ED-32

	constexpr float EVOLUTION_L1_SELF_STATUS_BUILD = 15.0f;

	constexpr float EVOLUTION_L2_SELF_STATUS_BUILD = 25.0f;

	constexpr float IOLITE_L2_STAT_BUFF = 0.05f;

	constexpr float SPELL_L1_SIZE_MULT = 1.50f;

	constexpr float SPELL_L2_SIZE_MULT = 2.00f;

	// OBSOLETE (B-334, D-126; delete in the D-124 sweep): the x1.5 / x2.0 charge tax.
	// obsolete UActionExecutor::GetSpellInfusionCostMultiplier / GetAbilityChargeCostMultiplier.

	constexpr float L1_ENERGY_MULT = 1.5f;

	constexpr float L2_ENERGY_MULT = 2.0f;

	constexpr float SPELL_L1_ENERGY_MULT = 1.5f;

	constexpr float SPELL_L2_ENERGY_MULT = 2.0f;

	// D-126, Q-334

	constexpr float UNCHARGED_COST_MULTIPLIER = 1.0f;

	constexpr int32 HP_COST_MIN_LEVEL = 2;

	// D-271
	// TODO: Crown tune (placeholder).
	constexpr float HP_BACKLASH_MULTIPLIER = 0.15f;

	// D-271
	// TODO: Crown tune (placeholder).
	constexpr float ICE_INFUSION_COST_MULTIPLIER = 1.25f;

	inline float ChargeLevelCostMultiplier(int32 Level)
	{
		return Level <= 0 ? UNCHARGED_COST_MULTIPLIER : static_cast<float>(FMath::Min(Level, MAX_INFUSION_LEVEL));
	}

	// D-126
	inline bool LevelPaysHP(int32 Level)
	{
		return Level >= HP_COST_MIN_LEVEL;
	}

	// D-174, ED-51

	constexpr float SAME_ELEMENT_BUILDUP_PER_EXTRA_SOURCE = 0.25f; // TODO: tune

	constexpr float SAME_ELEMENT_BUILDUP_BONUS_CAP = 0.50f; // TODO: tune

	inline float SameElementBuildupMultiplier(int32 SourceCount)
	{
		const int32 ExtraSources = FMath::Max(0, SourceCount - 1);
		return 1.0f + FMath::Min(ExtraSources * SAME_ELEMENT_BUILDUP_PER_EXTRA_SOURCE, SAME_ELEMENT_BUILDUP_BONUS_CAP);
	}
}
