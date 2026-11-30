
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "UI/WoRActivatableWidget.h"
#include "CreditsScreenWidget.generated.h"

class APlayerController;
class UScrollBox;
class UWidget;

UCLASS()
class WORLD_OF_REFRACTION_API UCreditsScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UCreditsScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UCreditsScreenWidget *Open(APlayerController *PC);

	void UpdateScroll(float DeltaSeconds);
	void SetFaster(bool bInFaster) { bFaster = bInFaster; }
	bool IsFaster() const { return bFaster; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual void NativeOnFocusLost(const FFocusEvent &InFocusEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void BuildTree();
	void StopScroll();

	float ScrollOffset = 0.0f;
	bool bFaster = false;
	FTSTicker::FDelegateHandle ScrollTicker;

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> Scroll;
};
