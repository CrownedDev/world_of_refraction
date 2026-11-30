
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SkillCastDebug.generated.h"

class USkillDataBase;

/** Debug utilities for CastArray (SkillDataBase.h). */
UCLASS()
class WORLD_OF_REFRACTION_API USkillCastDebug : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** Print the Cast array to screen + log, one line per entry. */
    UFUNCTION(BlueprintCallable, Category = "Debug|Cast")
    static void PrintCastArray(const USkillDataBase *Skill, float Duration = 15.0f);

    /** Formatted Cast array, one line per entry:
     *  "[N] <Delivery> '<Label>' Size=<f> VisualScale=<f> Speed=<f> Trail=<asset> Count=<n>" */
    UFUNCTION(BlueprintPure, Category = "Debug|Cast")
    static FString GetCastArrayString(const USkillDataBase *Skill);

    /** The skill's interrupt points, "Interrupt points: hit 2, hit 4, cast [1]" (or "none"): the hit entries (DamageSplit, 1-based hit number) and cast entries (CastArray index) marked bInterruptable. (D-161) */
    UFUNCTION(BlueprintPure, Category = "Debug|Cast")
    static FString GetInterruptPointsString(const USkillDataBase *Skill);
};
