// D-115, D-024
// OBSOLETE (B-339, D-131): wor.UI.Inventory (UInventoryWidget) does this as one of its verbs; delete after Crown's PIE.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DuplicateGearWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UDuplicateGearWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UDuplicateGearWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetDuplicateString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	void Resolve(bool bConvertToGold);

	UFUNCTION()
	void HandleNextClicked();

	UFUNCTION()
	void HandleGoldClicked();

	UFUNCTION()
	void HandleDismantleClicked();

	UFUNCTION()
	void HandleCloseClicked();

	int32 SelectedIndex = 0;

	FText StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> PairText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	UPROPERTY()
	TObjectPtr<UButton> GoldButton;

	UPROPERTY()
	TObjectPtr<UButton> DismantleButton;
};
