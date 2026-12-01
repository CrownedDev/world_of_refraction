// D-288: the Void Market's page. Placeholder until the CommonUI screen (D-024).

#pragma once

#include "CoreMinimal.h"
#include "UI/WoRActivatableWidget.h"
#include "VoidMarketWidget.generated.h"

class APlayerController;
class UBorder;
class UCurrencyComponent;
class UScrollBox;
class UTextBlock;
class UVoidMarketSubsystem;
class UWoRYesNoBox;

UCLASS()
class WORLD_OF_REFRACTION_API UVoidMarketWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UVoidMarketWidget(const FObjectInitializer &ObjectInitializer);

	static UVoidMarketWidget *Open(APlayerController *PC);

	/** One line per upgrade: its name and line, then its cost, "Bought", or why it can't be bought. */
	static TArray<FText> GetRowLines(const UVoidMarketSubsystem &Market, const UCurrencyComponent *Wallet);

	void MoveRow(int32 Delta);
	/** Asks in the Yes / No box (No lit) before the lit upgrade is bought. */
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
	void Buy(FName Id);
	UCurrencyComponent *GetWallet() const;

	int32 Row = 0;
	FText Message;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GoldText;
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
