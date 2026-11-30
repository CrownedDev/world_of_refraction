
#pragma once

#include "CoreMinimal.h"
#include "FPillarWeights.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FPillarWeights
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weights", meta = (ClampMin = "0.0"))
    float Mind = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weights", meta = (ClampMin = "0.0"))
    float Body = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weights", meta = (ClampMin = "0.0"))
    float Spirit = 1.0f;

    float Total() const { return Mind + Body + Spirit; }

    bool IsEmpty() const { return Total() <= 0.0f; }
};
