
#include "Equipment/Durability/BreakCalculator.h"
#include "Skills/Definitions/SpellData.h"
#include "Equipment/Durability/DurabilityConstants.h"

float UBreakCalculator::CalculateWearPercentOfMax(
	EItemTier CrystalTier,
	EItemTier ActionTier,
	int32 InfusionLevel,
	bool bIsSpell)
{
	using namespace DurabilityConstants;

	float TotalPct = 0.0f;

	const int32 TierGap = TierHelpers::GetTierGap(CrystalTier, ActionTier);
	if (TierGap > 0)
	{
		TotalPct += TierGap * (bIsSpell ? SPELL_WEAR_PCT_PER_GAP : ABILITY_WEAR_PCT_PER_GAP);
	}

	return TotalPct + GetInfusionWearPercent(InfusionLevel, bIsSpell);
}

float UBreakCalculator::GetInfusionWearPercent(int32 InfusionLevel, bool bIsSpell)
{
	using namespace DurabilityConstants;
	if (InfusionLevel == 1)
	{
		return bIsSpell ? SPELL_L1_INFUSION_PCT : ABILITY_L1_INFUSION_PCT;
	}
	if (InfusionLevel >= 2)
	{
		return bIsSpell ? SPELL_L2_INFUSION_PCT : ABILITY_L2_INFUSION_PCT;
	}
	return 0.0f;
}

int32 UBreakCalculator::CalculateDurabilityWear(
	EItemTier CrystalTier,
	EItemTier ActionTier,
	int32 InfusionLevel,
	bool bIsSpell)
{
	const float TotalPct = CalculateWearPercentOfMax(CrystalTier, ActionTier, InfusionLevel, bIsSpell);
	const int32 MaxDur = DurabilityConstants::GetMaxDurabilityForTier(CrystalTier);
	return FMath::RoundToInt(TotalPct * static_cast<float>(MaxDur));
}

FDurabilityWearResult UBreakCalculator::CalculateDurabilityWearDetailed(
	EItemTier CrystalTier,
	EItemTier ActionTier,
	int32 InfusionLevel,
	bool bIsSpell)
{
	using namespace DurabilityConstants;

	FDurabilityWearResult Result;
	Result.TierGap = TierHelpers::GetTierGap(CrystalTier, ActionTier);

	const int32 MaxDur = GetMaxDurabilityForTier(CrystalTier);
	const float MaxDurF = static_cast<float>(MaxDur);

	float MismatchPct = 0.0f;
	if (Result.TierGap > 0)
	{
		MismatchPct = Result.TierGap * (bIsSpell ? SPELL_WEAR_PCT_PER_GAP : ABILITY_WEAR_PCT_PER_GAP);
	}

	const float InfusionPct = GetInfusionWearPercent(InfusionLevel, bIsSpell);

	Result.TotalWear = FMath::RoundToInt((MismatchPct + InfusionPct) * MaxDurF);
	Result.TierMismatchWear = FMath::RoundToInt(MismatchPct * MaxDurF);
	Result.InfusionWear = Result.TotalWear - Result.TierMismatchWear;

	return Result;
}

bool UBreakCalculator::WouldBreakCrystal(int32 CurrentDurability, int32 ProposedWear)
{
	return CurrentDurability > 0 && (CurrentDurability - ProposedWear) <= 0;
}

int32 UBreakCalculator::CalculateDurabilityWearWithSubstats(
	EItemTier CrystalTier,
	EItemTier ActionTier,
	int32 InfusionLevel,
	bool bIsSpell,
	float SpellDamageFrac,
	float StatusMultiplierFrac,
	float EfficiencyFrac,
	float ResistanceFrac)
{
	return CalculateDurabilityWearWithSubstatsDetailed(
		CrystalTier, ActionTier, InfusionLevel, bIsSpell,
		SpellDamageFrac, StatusMultiplierFrac,
		EfficiencyFrac, ResistanceFrac).FinalWear;
}

FDurabilityWearWithSubstatsResult UBreakCalculator::CalculateDurabilityWearWithSubstatsDetailed(
	EItemTier CrystalTier,
	EItemTier ActionTier,
	int32 InfusionLevel,
	bool bIsSpell,
	float SpellDamageFrac,
	float StatusMultiplierFrac,
	float EfficiencyFrac,
	float ResistanceFrac)
{
	return CalculateGapWearWithSubstatsDetailed(CrystalTier, CrystalTier, ActionTier, InfusionLevel, bIsSpell, SpellDamageFrac,
												StatusMultiplierFrac, EfficiencyFrac, ResistanceFrac);
}

int32 UBreakCalculator::CalculateGapDurabilityWear(EItemTier CrystalTier, EItemTier GapTier, EItemTier ActionTier,
												   int32 InfusionLevel, bool bIsSpell, float InfusionWearMultiplier)
{
	const float TotalPct = CalculateWearPercentOfMax(GapTier, ActionTier, InfusionLevel, bIsSpell) +
						   (InfusionWearMultiplier - 1.0f) * GetInfusionWearPercent(InfusionLevel, bIsSpell);
	return FMath::RoundToInt(TotalPct * static_cast<float>(DurabilityConstants::GetMaxDurabilityForTier(CrystalTier)));
}

FDurabilityWearWithSubstatsResult UBreakCalculator::CalculateGapWearWithSubstatsDetailed(
	EItemTier CrystalTier,
	EItemTier GapTier,
	EItemTier ActionTier,
	int32 InfusionLevel,
	bool bIsSpell,
	float SpellDamageFrac,
	float StatusMultiplierFrac,
	float EfficiencyFrac,
	float ResistanceFrac,
	float InfusionWearMultiplier)
{
	using namespace DurabilityConstants;

	FDurabilityWearWithSubstatsResult Result;
	Result.BaseWear = CalculateGapDurabilityWear(CrystalTier, GapTier, ActionTier, InfusionLevel, bIsSpell, InfusionWearMultiplier);
	Result.WearPercentOfMax = CalculateWearPercentOfMax(GapTier, ActionTier, InfusionLevel, bIsSpell) +
							  (InfusionWearMultiplier - 1.0f) * GetInfusionWearPercent(InfusionLevel, bIsSpell);
	Result.TierGap = TierHelpers::GetTierGap(GapTier, ActionTier);

	if (Result.BaseWear == 0)
	{
		Result.PowerFactor = 1.0f;
		Result.ControlFactor = 1.0f;
		if (Result.TierGap > 0)
		{
			Result.FinalWear = 1;
			Result.bMinFloored = true;
		}
		else
		{
			Result.FinalWear = 0;
		}
		return Result;
	}

	Result.PowerFactor = FMath::Clamp(
		1.0f + (SpellDamageFrac + StatusMultiplierFrac) * SUBSTAT_AMP,
		SUBSTAT_POWER_FACTOR_MIN,
		SUBSTAT_POWER_FACTOR_MAX);

	Result.ControlFactor = FMath::Clamp(
		1.0f + (EfficiencyFrac + ResistanceFrac) * SUBSTAT_AMP,
		SUBSTAT_CONTROL_FACTOR_MIN,
		SUBSTAT_CONTROL_FACTOR_MAX);

	const float BaseAsFloat = static_cast<float>(Result.BaseWear);
	const float Raw = BaseAsFloat * Result.PowerFactor / Result.ControlFactor;
	const float Floor = SUBSTAT_FLOOR_FRAC * BaseAsFloat;

	const float Bounded = FMath::Max(Floor, Raw);

	Result.FinalWear = FMath::RoundToInt(Bounded);

	if (Result.TierGap > 0 && Result.FinalWear < 1)
	{
		Result.FinalWear = 1;
		Result.bMinFloored = true;
	}

	return Result;
}
