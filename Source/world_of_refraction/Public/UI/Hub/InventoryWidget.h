// D-131
// obsolete); replaced in turn by the CommonUI screen (D-024).

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Inventory/InventoryVerbs.h"
#include "InventoryWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UInventoryWidget *Open(APlayerController *PC);

	void Refresh();

	// D-016
	void RunVerb(EInventoryVerb Verb);

	FString GetInventoryString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	TArray<TPair<FName, FText>> GatherMembers() const;
	FName MemberKey() const;
	FName ReceiverKey() const;

	UFUNCTION()
	void HandleNextMemberClicked();

	UFUNCTION()
	void HandleNextRowClicked();

	UFUNCTION()
	void HandleNextReceiverClicked();

	UFUNCTION()
	void HandleGiveClicked();

	UFUNCTION()
	void HandleStoreClicked();

	UFUNCTION()
	void HandleTakeClicked();

	UFUNCTION()
	void HandleDismantleClicked();

	UFUNCTION()
	void HandleConvertClicked();

	UFUNCTION()
	void HandleWholeStackClicked();

	UFUNCTION()
	void HandleCloseClicked();

	int32 MemberIndex = 0;
	int32 ReceiverIndex = 1;
	int32 RowIndex = 0;
	bool bWholeStack = false;

	// D-016
	bool bConfirming = false;
	EInventoryVerb PendingVerb = EInventoryVerb::Dismantle;
	FGuid PendingGearID;
	FText ConfirmText;

	void ClearPending();

	FText StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> MemberText;

	UPROPERTY()
	TObjectPtr<UTextBlock> RowText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ReceiverText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	/** One button per verb, in WoRInventoryVerbs::GetShownVerbs order (B-575c: Give only). */
	UPROPERTY()
	TArray<TObjectPtr<UButton>> VerbButtons;

	UPROPERTY()
	TObjectPtr<UButton> WholeStackButton;

	/** The whole-stack button's label, showing its state. */
	UPROPERTY()
	TObjectPtr<UTextBlock> WholeStackText;
};
