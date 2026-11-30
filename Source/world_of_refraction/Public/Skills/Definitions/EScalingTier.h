
#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Combat/CombatConstants.h"
#include "Combat/Tuning/CombatTuning.h"
#include "EScalingTier.generated.h"

/** Souls-style stat-scaling grade: how STEEPLY a stat scales a skill's damage (S steepest -> F shallowest). */
UENUM(BlueprintType)
enum class EScalingTier : uint8
{
    S = 0  UMETA(DisplayName = "S"),
    A = 1  UMETA(DisplayName = "A"),
    B = 2  UMETA(DisplayName = "B"),
    C = 3  UMETA(DisplayName = "C"),
    D = 4  UMETA(DisplayName = "D"),
    E = 5  UMETA(DisplayName = "E"),
    F = 6  UMETA(DisplayName = "F")
};

inline float CodeScalingTierCoefficient(EScalingTier Tier)
{
    switch (Tier)
    {
        case EScalingTier::S: return 1.0f;
        case EScalingTier::A: return 0.8f;
        case EScalingTier::B: return 0.65f;
        case EScalingTier::C: return 0.5f;
        case EScalingTier::D: return 0.35f;
        case EScalingTier::E: return 0.2f;
        case EScalingTier::F: return 0.05f;
        default:              return 0.0f;
    }
}

inline float GetScalingTierCoefficient(EScalingTier Tier)
{
    return WoRTuning::GetLadderValue(ECombatLadder::ScalingGrade, static_cast<int32>(Tier), CodeScalingTierCoefficient(Tier));
}

inline FString GetScalingTierString(EScalingTier Tier)
{
    switch (Tier)
    {
        case EScalingTier::S: return TEXT("S");
        case EScalingTier::A: return TEXT("A");
        case EScalingTier::B: return TEXT("B");
        case EScalingTier::C: return TEXT("C");
        case EScalingTier::D: return TEXT("D");
        case EScalingTier::E: return TEXT("E");
        case EScalingTier::F: return TEXT("F");
        default:              return TEXT("?");
    }
}

inline float StatFraction(float Stat)
{
    return FMath::Max(0.0f, Stat - 1.0f);
}

inline float GetScalingFraction(ESubStat Stat, float EffectiveValue)
{
    switch (Stat)
    {
        case ESubStat::RawDamage:
        case ESubStat::SpellDamage:
        case ESubStat::StatusMultiplier:
        case ESubStat::SpellSpeed:
        case ESubStat::ActionSpeed:
            return StatFraction(EffectiveValue);

        // Q-224b
        case ESubStat::CritDamage:
            return FMath::Max(0.0f, (EffectiveValue - CombatConstants::CRIT_DMG_BASE) *
                                        (CombatConstants::CRIT_DAMAGE_STAT_CAP - 1.0f) /
                                        (CombatConstants::CRIT_DAMAGE_STAT_CAP - CombatConstants::CRIT_DMG_BASE));

        case ESubStat::Defense:
        case ESubStat::Resistance:
            return FMath::Max(0.0f, EffectiveValue / CombatConstants::UNIVERSAL_STAT_CAP);

        case ESubStat::Luck:
            return FMath::Max(0.0f, EffectiveValue);

        case ESubStat::Efficiency:
            return FMath::Max(0.0f, 1.0f - EffectiveValue);

        case ESubStat::TurnSpeed:
            return FMath::Max(0.0f,
                (EffectiveValue - CombatConstants::TURN_SPEED_BASE) /
                (CombatConstants::TURN_SPEED_CAP - CombatConstants::TURN_SPEED_BASE));
        case ESubStat::Reflex:
            return FMath::Max(0.0f, EffectiveValue / CombatConstants::WINDOW_CAP_SECONDS);

        case ESubStat::None:
        default:
            return 0.0f;
    }
}

/** One stat-scaling grade on a skill: "this skill scales with <Stat> at <Tier> steepness." A skill's full scaling is the additive sum over a TArray<FStatScaling>. */
USTRUCT(BlueprintType)
struct FStatScaling
{
    GENERATED_BODY()

    /** Which stat drives this scaling contribution. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaling")
    ESubStat Stat = ESubStat::None;

    /** How steeply that stat scales (S steepest -> F shallowest). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaling")
    EScalingTier Tier = EScalingTier::C;
};
