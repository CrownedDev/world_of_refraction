// D-184, D-181

#pragma once

#include "CoreMinimal.h"
#include "UI/Hub/FormsScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "FormsScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UProgressBar;
class UScrollBox;
class UTextBlock;
class UWidget;

UCLASS()
class WORLD_OF_REFRACTION_API UFormsScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UFormsScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UFormsScreenWidget *Open(APlayerController *PC);

	void MoveSelection(int32 Delta);
	void SelectRow(int32 Index);
	void PressWear();
	void PressBaseBody();
	// D-238
	void MoveMember(int32 Delta);

	const FFormsScreenPage &GetPage() const { return Page; }
	int32 GetSelectedRow() const { return SelectedRow; }
	const FText &GetMessage() const { return Message; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	struct FRowWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> Tag;
		TWeakObjectPtr<UTextBlock> Line;
		TWeakObjectPtr<UWidget> Meter;
		TWeakObjectPtr<UProgressBar> Bar;
		TWeakObjectPtr<UTextBlock> Percent;
	};

	void BuildTree();
	FRowWidgets BuildRow();
	void RefreshData();
	void RefreshSelection();
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;

	FFormsScreenPage Page;
	int32 SelectedRow = 0;
	int32 MemberIndex = 0;
	FText Message;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WearingText;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> RowList;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelPercent;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelStatus;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PiecesHeading;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PiecesText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;

	TArray<FRowWidgets> RowWidgets;
};
