
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrialDoor.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UTrialData;

UCLASS()
class WORLD_OF_REFRACTION_API ATrialDoor : public AActor
{
    GENERATED_BODY()

public:
    ATrialDoor();

    /** The trial this door leads to. NULL = this is a "Return to Hub" door
     *  (routes to UTrialRunSubsystem::ExitTrial — see file header). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trial")
    TObjectPtr<UTrialData> Trial;

    /** Routes the pawn in range to UTrialRunSubsystem: EnterTrial(Trial), or
     *  ExitTrial when Trial is null. The hub/trial controller's IA_Interact
     *  event calls this on the FindNearestInRange result. */
    UFUNCTION(BlueprintCallable, Category = "Trial")
    void Interact();

    /** True while a player pawn stands inside the interaction trigger. */
    UFUNCTION(BlueprintPure, Category = "Trial")
    bool IsPawnInRange() const { return PawnInRange.IsValid(); }

    /** The nearest trial door whose trigger overlaps Pawn, or null.
     *  One-node BP wiring for the controller's E-event. */
    UFUNCTION(BlueprintCallable, Category = "Trial")
    static ATrialDoor *FindNearestInRange(APawn *Pawn);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Placeholder door slab (engine cube, scaled in-level) — also the root. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> DoorMesh;

    /** Pawn-only overlap box; its extent IS the interaction range. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UBoxComponent> InteractionTrigger;

private:
    UFUNCTION()
    void OnTriggerBeginOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor,
                               UPrimitiveComponent *OtherComp, int32 OtherBodyIndex,
                               bool bFromSweep, const FHitResult &SweepResult);

    UFUNCTION()
    void OnTriggerEndOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor,
                             UPrimitiveComponent *OtherComp, int32 OtherBodyIndex);

    FString GetHintText() const;

    TWeakObjectPtr<APawn> PawnInRange;
};
