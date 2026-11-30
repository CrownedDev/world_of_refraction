// D-016, D-024
// OBSOLETE (B-339, D-131): wor.UI.Inventory (UInventoryWidget) does this as one of its verbs; delete after Crown's PIE.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DismantleWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UDismantleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UDismantleWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetDismantleString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	struct FDismantleChoice
	{
		FGuid PersistentID;
		FText Label;
		bool bRing = false;
	};

	TArray<FDismantleChoice> GatherChoices() const;

	void DismantleSelected();

	UFUNCTION()
	void HandleNextClicked();

	UFUNCTION()
	void HandleDismantleClicked();

	UFUNCTION()
	void HandleConfirmClicked();

	UFUNCTION()
	void HandleCancelClicked();

	UFUNCTION()
	void HandleCloseClicked();

	int32 SelectedIndex = 0;

	bool bConfirming = false;

	FText StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ItemText;

	UPROPERTY()
	TObjectPtr<UTextBlock> WarningText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	UPROPERTY()
	TObjectPtr<UButton> DismantleButton;

	UPROPERTY()
	TObjectPtr<UButton> ConfirmButton;

	UPROPERTY()
	TObjectPtr<UButton> CancelButton;
};
