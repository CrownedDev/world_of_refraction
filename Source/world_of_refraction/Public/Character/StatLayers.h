// StatLayers.h
// B-042p (StatMathsRedesign.md §2.1, Pattern P): the four layers of a composed sub-stat, so the
// getter and the GAS source effect build the same number. The stat-derived base is capped alone,
// then gear, stone and buffs multiply it, bounded by the stat's compose clamp (B-042q).
// Debug: FWoRStatLayers::ToString.

#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatConstants.h"
#include "Combat/Actions/ActionStatModifiers.h"

struct FWoRStatLayers
{
	float StatBase = 1.0f;
	float GearFactor = 1.0f;
	float StoneFactor = 1.0f;
	float TransientFactor = 1.0f;
	float Min = CombatConstants::STAT_MODIFIER_MIN;
	float Max = CombatConstants::STAT_MODIFIER_MAX;

	static FWoRStatLayers ForStat(ESubStat Stat)
	{
		FWoRStatLayers Layers;
		switch (Stat)
		{
		case ESubStat::Defense:
			Layers.Max = CombatConstants::DEFENSE_REDUCTION_CEILING;
			break;
		case ESubStat::CritDamage:
			Layers.Min = CombatConstants::CRIT_DMG_BASE;
			Layers.Max = CombatConstants::CRIT_DAMAGE_GEAR_CEILING;
			break;
		case ESubStat::Luck:
			Layers.Max = CombatConstants::LUCK_GEAR_CEILING;
			break;
		case ESubStat::Efficiency:
			Layers.Max = CombatConstants::EFFICIENCY_GEAR_CEILING;
			break;
		case ESubStat::Reflex:
			Layers.Min = TNumericLimits<float>::Lowest();
			Layers.Max = TNumericLimits<float>::Max();
			break;
		default:
			break;
		}
		return Layers;
	}

	static FWoRStatLayers ForPillar(float WorldBase)
	{
		FWoRStatLayers Layers;
		Layers.StatBase = WorldBase;
		Layers.Min = FMath::Min(WorldBase * CombatConstants::STAT_MODIFIER_MIN, WorldBase * CombatConstants::STAT_MODIFIER_MAX);
		Layers.Max = FMath::Max(WorldBase * CombatConstants::STAT_MODIFIER_MIN, WorldBase * CombatConstants::STAT_MODIFIER_MAX);
		return Layers;
	}

	static FWoRStatLayers ForTurnSpeed(float CachedBase)
	{
		FWoRStatLayers Layers;
		Layers.StatBase = CachedBase;
		Layers.Min = CombatConstants::TURN_SPEED_FLOOR;
		Layers.Max = TNumericLimits<float>::Max();
		return Layers;
	}

	float Compose() const
	{
		return Clamp(StatBase * (GearFactor * StoneFactor * TransientFactor));
	}

	float Clamp(float Composed) const
	{
		return FMath::Clamp(Composed, Min, Max);
	}

	FString ToString() const
	{
		const FString Bounds = Max == TNumericLimits<float>::Max() ? FString(TEXT("unbounded"))
																	: FString::Printf(TEXT("[%.2f, %.2f]"), Min, Max);
		return FString::Printf(TEXT("base %.4f x gear %.4f x stone %.4f x transient %.4f = %.4f %s"), StatBase, GearFactor,
							   StoneFactor, TransientFactor, Compose(), *Bounds);
	}
};

struct FWoRPoolLayers
{
	float StatPortion = 0.0f;
	float GearAmount = 0.0f;
	float PercentFactor = 1.0f;

	int32 Compose() const
	{
		return FMath::RoundToInt((StatPortion + GearAmount) * PercentFactor);
	}

	FString ToString() const
	{
		return FString::Printf(TEXT("(stat %.4f + gear %.4f) x percent %.4f = %d"), StatPortion, GearAmount, PercentFactor, Compose());
	}
};
