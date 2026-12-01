// Q-378, D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CurseClearWidget.generated.h"

class UButton;
class UTextBlock;

// OBSOLETE (S-47, D-296.1): the page is replaced by the Spiritualist's Cleanse tab (WoRVendorScreen::BuildCursesPage); delete after Crown's PIE pass. CanClearHere stays (the tab uses it).
UCLASS()
class WORLD_OF_REFRACTION_API UCurseClearWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UCurseClearWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetCurseClearString() const;

	// Q-378
	static bool CanClearHere(const UObject *Context);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	TArray<FName> GatherHeld() const;

	UFUNCTION()
	void HandleNextClicked();

	UFUNCTION()
	void HandleClearClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY()
	TObjectPtr<UTextBlock> CurseText;

	UPROPERTY()
	TObjectPtr<UButton> ClearButton;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	int32 SelectedIndex = 0;
	FText Status;
};
