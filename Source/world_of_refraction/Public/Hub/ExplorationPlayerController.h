// OBSOLETE (B-158, D-076 = A): one hub controller.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Player/InputPriorities.h"
#include "ExplorationPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class ACombatCharacter;
struct FInputActionValue;

UCLASS()
class WORLD_OF_REFRACTION_API AExplorationPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    /** Interact with the nearest in-range interactable. Also callable from BP / console. */
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void InteractWithNearest();

    /** Debug: what E would hit right now, with distances. */
    UFUNCTION(BlueprintCallable, Category = "Interaction|Debug")
    FString GetInteractionStateString() const;

protected:
    virtual void OnPossess(APawn *InPawn) override;
    virtual void SetupInputComponent() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Leave empty to use DefaultInteractAction. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> InteractAction;

    /** IA_Interact, set in Config/DefaultGame.ini; loaded when InteractAction is empty. */
    UPROPERTY(Config, EditDefaultsOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> DefaultInteractAction;

    /** Optional: added at ExplorationMappingPriority in BeginPlay. Leave null if the
     *  pawn/BP already adds the context that maps IA_Interact. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> ExplorationMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    int32 ExplorationMappingPriority = WoRInputPriority::EXPLORATION;

    /** Leader pawn class for the lazily created Trial Party. Null = the
     *  possessed pawn's class, then PartySessionSubsystem's DefaultSoloPawnClass. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Party")
    TSoftClassPtr<ACombatCharacter> LocalPartyPawnClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Party")
    bool bEnsureLocalPartyOnPossess = true;

private:
    void HandleInteractPressed(const FInputActionValue &Value);
};
