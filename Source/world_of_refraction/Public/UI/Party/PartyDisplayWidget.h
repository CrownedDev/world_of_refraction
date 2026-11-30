
#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "PartyDisplayWidget.generated.h"

class UCharacterPanelWidget;
class UPanelWidget;
class UParty;
class UPartySessionSubsystem;

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UPartyDisplayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Re-read the local party and repaint every panel. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	void RefreshFromParty();

	/** Number of panels actually built (0 until NativeConstruct, or when
	 *  PanelClass / CardContainer are unconfigured). */
	UFUNCTION(BlueprintPure, Category = "Party")
	int32 GetPanelCount() const { return Panels.Num(); }

	/** Panel at Index, or null out of range. */
	UFUNCTION(BlueprintPure, Category = "Party")
	UCharacterPanelWidget *GetPanel(int32 Index) const;

	/** Display name shown on panel Index at the last refresh; empty for
	 *  vacant slots. Cached here — the panel's data accessor is private. */
	UFUNCTION(BlueprintPure, Category = "Party")
	FString GetPanelName(int32 Index) const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** The panel WBP to instantiate (WBP_CharacterPanel or a roster-slimmed
	 *  subclass). Unset = the strip builds no panels and logs once — graceful,
	 *  not fatal. */
	UPROPERTY(EditDefaultsOnly, Category = "Party")
	TSubclassOf<UCharacterPanelWidget> PanelClass;

	/** Horizontal/vertical box (or any panel) the panels are added to. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Party|Widgets")
	TObjectPtr<UPanelWidget> CardContainer;

private:
	/** Built once, MAX_PARTY_MEMBERS entries, never recreated (TransBuffer). */
	UPROPERTY()
	TArray<TObjectPtr<UCharacterPanelWidget>> Panels;

	TArray<FString> LastPanelNames;

	void EnsurePanels();

	UFUNCTION()
	void HandlePartyChanged(UParty *Party);

	UPartySessionSubsystem *GetPartySession() const;
};
