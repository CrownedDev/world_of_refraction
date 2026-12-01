// D-289: the portal shop's page. Placeholder until the CommonUI screen (D-024).

#pragma once

#include "CoreMinimal.h"
#include "UI/WoRActivatableWidget.h"
#include "PortalShopWidget.generated.h"

class APlayerController;
class UBorder;
class UCurrencyComponent;
class UEquipmentDataBase;
class UScrollBox;
class UTextBlock;
class UWoRYesNoBox;
struct FPartyMember;

UCLASS()
class WORLD_OF_REFRACTION_API UPortalShopWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UPortalShopWidget(const FObjectInitializer &ObjectInitializer);

	static UPortalShopWidget *Open(APlayerController *PC);

	/** Rows: Mind, Body and Spirit points, then each starter-list piece. */
	void MoveRow(int32 Delta);
	/** Left / Right: whose run the buys are for. */
	void MoveMember(int32 Delta);
	/** Asks in the Yes / No box (No lit) before the lit row is bought. */
	void AskToBuy();

	int32 GetRow() const { return Row; }
	const FText &GetMessage() const { return Message; }
	UWoRYesNoBox *GetYesNoBox() const { return YesNoBox; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	void Refresh();
	void Buy(int32 BuyRow, int32 BuyMember);
	TArray<const FPartyMember *> GetMembers() const;
	UCurrencyComponent *GetWallet() const;

	int32 Row = 0;
	int32 Member = 0;
	FText Message;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UEquipmentDataBase>> Gear;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GoldText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MemberText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient)
	TObjectPtr<UWoRYesNoBox> YesNoBox;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> RowList;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> RowFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowTexts;
};
