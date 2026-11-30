// D-091, Q-224

#pragma once

#include "CoreMinimal.h"
#include "EEncounterRank.generated.h"

/** Append-only: authored on encounters. */
UENUM(BlueprintType)
enum class EEncounterRank : uint8
{
    Normal UMETA(DisplayName = "Normal"),
    MiniBoss UMETA(DisplayName = "Mini-boss"),
    Boss UMETA(DisplayName = "Boss"),
    Elite UMETA(DisplayName = "Elite")
};

inline int32 EncounterRankSeverity(EEncounterRank Rank)
{
    switch (Rank)
    {
    case EEncounterRank::Elite:    return 1;
    case EEncounterRank::MiniBoss: return 2;
    case EEncounterRank::Boss:     return 3;
    case EEncounterRank::Normal:
    default:                       return 0;
    }
}

inline EEncounterRank HarderEncounterRank(EEncounterRank A, EEncounterRank B)
{
    return EncounterRankSeverity(B) > EncounterRankSeverity(A) ? B : A;
}
