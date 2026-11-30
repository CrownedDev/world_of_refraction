
#pragma once

#include "CoreMinimal.h"
#include "UI/Coop/HostHandOverModel.h"
#include "UI/WoRActivatableWidget.h"
#include "HandOverConfirmWidget.generated.h"

class APlayerController;
class UTextBlock;

UCLASS()
class WORLD_OF_REFRACTION_API UHandOverConfirmWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UHandOverConfirmWidget(const FObjectInitializer &ObjectInitializer);

	static UHandOverConfirmWidget *Open(APlayerController *PC);

	void PressHandOver();

	const FHandOverConfirm &GetConfirm() const { return Confirm; }
	const FText &GetMessage() const { return Message; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	void Refresh();

	FHandOverConfirm Confirm;
	FText Message;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NextHostText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
};
