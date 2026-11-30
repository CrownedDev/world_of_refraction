// StanceData.h
// Stance data asset - idle pose customization

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Animation/AnimMontage.h"
#include "Engine/Texture2D.h"

#include "StanceData.generated.h"

#if WITH_EDITOR
class FDataValidationContext;
#endif

/**
 * Stance Data Asset
 * Defines idle pose for characters (unarmed) and weapons (armed)
 */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UStanceData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FString StanceName = TEXT("Unnamed Stance");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
    FString Description = TEXT("");

    /** Idle animation montage (legacy - for manual playback) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
    UAnimMontage *IdleAnimMontage = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
    UTexture2D *Icon = nullptr;

    UFUNCTION(BlueprintPure, Category = "Stance")
    FString GetDisplayName() const { return StanceName; }

    UFUNCTION(BlueprintPure, Category = "Stance")
    bool HasAnimation() const { return IdleAnimMontage != nullptr; }

    /** Logs UStanceDataDebug::GetStanceStatsString. */
    UFUNCTION(CallInEditor, Category = "Debug")
    void PrintStanceData();

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};