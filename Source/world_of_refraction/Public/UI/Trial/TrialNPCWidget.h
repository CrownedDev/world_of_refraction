// OBSOLETE (B-502, D-214): the services are rest points now (the seller's rows moved to the rest spot's Level up screen); this panel goes with ATrialNPC after Crown's PIE pass of B-502.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TrialNPCWidget.generated.h"

class APlayerController;
class ATrialNPC;
class UButton;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UTrialNPCWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UTrialNPCWidget *Open(APlayerController *PC, ATrialNPC *NPC);

	FString GetTrialNPCWidgetString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	void Refresh();
	void CloseMenu();

	UFUNCTION()
	void HandleExtractClicked();
	UFUNCTION()
	void HandleConfirmExtractClicked();
	UFUNCTION()
	void HandleCloseClicked();

	TWeakObjectPtr<ATrialNPC> NPC;

	bool bConfirmingExtract = false;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoteText;
	UPROPERTY(Transient)
	TObjectPtr<UButton> ExtractButton;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ConfirmText;
	UPROPERTY(Transient)
	TObjectPtr<UButton> ConfirmButton;
};
