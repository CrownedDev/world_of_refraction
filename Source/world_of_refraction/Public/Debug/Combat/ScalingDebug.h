
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ScalingDebug.generated.h"

class AActor;
class USkillDataBase;

/** Debug utilities for the stat-scaling-tier system. */
UCLASS()
class WORLD_OF_REFRACTION_API UScalingDebug : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** Run UDamageCalculator::CalculateDamage for Skill as (Attacker vs Defender) with defense / resistance / crit neutralized, so the printed FinalDamage reflects ONLY the attacker-side scaling chain (Step 1 — where b2 inserts the tier term). */
    UFUNCTION(BlueprintCallable, Category = "Debug|Scaling")
    static void CompareScalingSnapshot(AActor *Attacker, AActor *Defender, const USkillDataBase *Skill);

    /** One-line FString form of the same snapshot (skill / base / mult / final) for inline inspection. */
    UFUNCTION(BlueprintCallable, Category = "Debug|Scaling")
    static FString GetScalingSnapshotString(AActor *Attacker, AActor *Defender, const USkillDataBase *Skill);
};
