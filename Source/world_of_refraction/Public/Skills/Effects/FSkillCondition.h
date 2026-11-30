
#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"
#include "Skills/Effects/ESkillTrigger.h"
#include "Skills/Effects/ECondCombine.h"
#include "Skills/Effects/ECondSubject.h"
#include "FSkillCondition.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSkillCondition
{
    GENERATED_BODY()

    /** When this condition is satisfied. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    ESkillTrigger Trigger = ESkillTrigger::Always;

    /** HP or Energy % threshold (0..100) for threshold triggers. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger",
              meta = (EditCondition = "bUsesThreshold",
                      EditConditionHides, ClampMin = "0.0", ClampMax = "100.0"))
    float Threshold = 30.0f;

    /** How this condition combines with the previous entry in the group (AND / OR). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    ECondCombine Combine = ECondCombine::And;

    /** Which actor(s) this condition evaluates against (owner / owner-team / target /
     *  target-team). Team scopes fire if ANY member meets the condition. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    ECondSubject Subject = ECondSubject::Self;

    /** Auto-synced (later cluster) — true when Trigger uses a threshold value.
     *  Drives EditCondition gating for Threshold. Do not edit manually. */
    UPROPERTY()
    bool bUsesThreshold = false;
};

inline bool IsOwnerSide(ECondSubject S) { return S == ECondSubject::Self || S == ECondSubject::SelfTeam; }

inline bool IsTargetSide(ECondSubject S) { return S == ECondSubject::Target || S == ECondSubject::TargetTeam; }

inline bool EvaluateConditionGroup(
    const TArray<FSkillCondition> &Conditions,
    TFunctionRef<bool(const FSkillCondition &)> Participates,
    TFunctionRef<bool(const FSkillCondition &)> IsMet)
{
    bool bAllAndMet = true;
    bool bAnyOr = false;
    bool bAnyOrMet = false;
    for (const FSkillCondition &C : Conditions)
    {
        if (!Participates(C))
        {
            continue;
        }
        const bool bMet = IsMet(C);
        if (C.Combine == ECondCombine::And)
        {
            bAllAndMet = bAllAndMet && bMet;
        }
        else
        {
            bAnyOr = true;
            bAnyOrMet = bAnyOrMet || bMet;
        }
    }
    return bAllAndMet && (!bAnyOr || bAnyOrMet);
}
