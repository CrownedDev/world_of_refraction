
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Components/SlateWrapperTypes.h"
#include "CombatHUD.generated.h"

class AActor;
class APlayerController;
class UUserWidget;
class UCharacterPanelWidget;
class UTurnOrderStripWidget;
class UCombatCommandMenuWidget;
class UDefensePromptWidget;
class UBattleHUDWidget;
class UBattleCommandMenuWidget;

UCLASS(Config = Game)
class WORLD_OF_REFRACTION_API UCombatHUD : public UObject
{
    GENERATED_BODY()

public:
    void Build(APlayerController *PC, const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty);

    void Teardown();

    bool IsBuilt() const { return bBuilt; }

    void SetHiddenForCinematic(bool bHidden);

    bool IsHiddenForCinematic() const { return bHiddenForCinematic; }
    bool IsUsingNewHUD() const { return bUsingNewHUD; }

    static bool WantsNewHUD();

    UBattleHUDWidget *GetBattleHUD() const { return BattleHUD; }

    FString GetHUDStateString() const;

    UPROPERTY(Config, EditAnywhere, Category = "Combat HUD")
    TSoftClassPtr<UCharacterPanelWidget> CharacterPanelClass;

    /** Optional: tried when CharacterPanelClass fails to load / isn't a UCharacterPanelWidget.
     *  Empty since B-205: the second WBP_CharacterPanel (review §9.5) is no longer in the project.
     *  TODO: remove after Crown's PIE pass if nothing needs it. */
    UPROPERTY(Config, EditAnywhere, Category = "Combat HUD")
    TSoftClassPtr<UCharacterPanelWidget> FallbackCharacterPanelClass;

    UPROPERTY(Config, EditAnywhere, Category = "Combat HUD")
    TSoftClassPtr<UTurnOrderStripWidget> TurnOrderStripClass;

    UPROPERTY(Config, EditAnywhere, Category = "Combat HUD")
    TSoftClassPtr<UCombatCommandMenuWidget> CommandMenuClass;

    /** Optional WBP skin; null = the native UDefensePromptWidget builds its own text. */
    UPROPERTY(Config, EditAnywhere, Category = "Combat HUD")
    TSoftClassPtr<UDefensePromptWidget> DefensePromptClass;

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UCharacterPanelWidget>> Panels;

    UPROPERTY(Transient)
    TObjectPtr<UTurnOrderStripWidget> TurnOrderStrip;

    UPROPERTY(Transient)
    TObjectPtr<UCombatCommandMenuWidget> CommandMenu;

    UPROPERTY(Transient)
    TObjectPtr<UDefensePromptWidget> DefensePrompt;

    /** The new battle HUD (wor.UI.NewHUD 1); null when the old widgets are built. */
    UPROPERTY(Transient)
    TObjectPtr<UBattleHUDWidget> BattleHUD;

    UPROPERTY(Transient)
    TObjectPtr<UBattleCommandMenuWidget> BattleMenu;

    bool bBuilt = false;
    bool bUsingNewHUD = false;

    void BuildNewHUD(APlayerController *PC, const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty);

    void BuildOldHUD(APlayerController *PC, const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty);

    bool bHiddenForCinematic = false;
    TMap<TWeakObjectPtr<UUserWidget>, ESlateVisibility> VisibilityBeforeCinematic;

    TArray<UUserWidget *> GetAllWidgets() const;

    UClass *ResolvePanelClass() const;

    void BuildPartyPanels(APlayerController *PC, UClass *PanelClass, const TArray<AActor *> &Party, bool bIsLocalParty);

    static void PlaceInViewport(UUserWidget *Widget, const FVector2D &Anchor, const FVector2D &Offset);
};
