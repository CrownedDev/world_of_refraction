
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Skills/Effects/FSkillEffect.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "EffectDefinition.generated.h"

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UEffectDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    /** Display name for UI / shop / authoring reference. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect Definition")
    FText DisplayName;

    /** The authored effect bundle (new-shape FSkillEffects: Conditions[] + Payloads[] + flags each). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect Definition")
    TArray<FSkillEffect> Effects;

    /** Shop price (used by the later shop phase; harmless to author now). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect Definition", meta = (ClampMin = "0"))
    int32 Price = 0;

    /** Details-panel button: logs every bundled effect's Conditions[]/Payloads[] dump so
     *  the asset can be inspected without launching PIE. */
    UFUNCTION(CallInEditor, Category = "Debug")
    void LogEffect() const;

    /** Details-panel button: logs the player-facing text generated from this bundle (B-045):
     *  the tree, then the short form. */
    UFUNCTION(CallInEditor, Category = "Debug")
    void LogEffectText() const;

#if WITH_EDITOR
    virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent &PropertyChangedEvent) override;

    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};
