
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Trial/TrialGate.h"
#include "TrialData.generated.h"

#if WITH_EDITOR
class FDataValidationContext;
#endif

class UWorld;
class UAreaWeatherData;

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UTrialData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText Name;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
    FText Description;

    /** The trial's element — drives the trial door's tint (T-A2) and, later,
     *  the Trial.<Element> availability-tag mapping. Generic = untyped trial. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trial")
    ESpellElement Element = ESpellElement::Generic;

    /** The map this trial plays in. Soft ref — resolved by
     *  UTrialRunSubsystem::EnterTrial via OpenLevelBySoftObjectPtr. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
    TSoftObjectPtr<UWorld> Level;

    /** The battle stage encounters in this trial swap to (Cluster T-C1) —
     *  resolved by UTrialRunSubsystem::EnterEncounter. Unset = encounters in
     *  this trial log and no-op rather than stranding the run. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
    TSoftObjectPtr<UWorld> EncounterLevel;

    /** The trial's own weather (Q-S3): its map and its battles start in it. Unset = the map keeps its sky and takes
     *  the element's look (TrialMapLook). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
    TSoftObjectPtr<UAreaWeatherData> Weather;

    /** What the door offers: each variation changes the boss and its story (RunStructure §3).
     *  Empty = the door asks for the difficulty only. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gate")
    TArray<FTrialVariation> Variations;

    // D-225

    /** The trial's pool: every weapon, adapter, skill, prebuilt find, apparel and evolution whose SourceTags hold this tag (TrialLoot::GatherPool), plus every element's crystals leaning to Element (TrialPool). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pool")
    FGameplayTag Pool;

    FString GetTrialDataString() const;

    UFUNCTION(CallInEditor, Category = "Debug")
    void PrintTrialData() const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};
