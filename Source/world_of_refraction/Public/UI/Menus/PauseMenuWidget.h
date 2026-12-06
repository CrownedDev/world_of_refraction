// D-181, Q-439, D-176

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/PauseMenuModel.h"
#include "UI/WoRActivatableWidget.h"
#include "PauseMenuWidget.generated.h"

class APlayerController;
class UBorder;
class UProgressBar;
class UTextBlock;
class UWidget;

UCLASS()
class WORLD_OF_REFRACTION_API UPauseMenuWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UPauseMenuWidget(const FObjectInitializer &ObjectInitializer);

	static UPauseMenuWidget *Open(APlayerController *PC);

	void MoveSelection(int32 Delta);
	void SelectIndex(int32 Index);
	void PressSelected();
	void ReleaseSelected();
	void PressBack() { HandleBackAction(); }

	int32 GetSelectedIndex() const { return SelectedIndex; }
	bool IsConfirmingQuit() const { return bConfirmingQuit; }
	bool IsHoldingQuit() const { return QuitHoldTimer.IsValid(); }
	const TArray<FPauseMenuPage> &GetPages() const { return Pages; }
	const FPauseMenuRunSummary &GetRunSummary() const { return Summary; }
	FText GetNoteHeading() const;
	FText GetNoteText() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual bool NativeOnHandleBackAction() override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent &InFocusEvent) override;

private:
	struct FMemberRow
	{
		TWeakObjectPtr<UWidget> Root;
		TWeakObjectPtr<class UImage> Badge;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> ClassName;
		TWeakObjectPtr<UTextBlock> Mind;
		TWeakObjectPtr<UTextBlock> Body;
		TWeakObjectPtr<UTextBlock> Spirit;
	};

	void BuildTree();
	UWidget *BuildPagesColumn();
	UWidget *BuildRunColumn();
	FMemberRow BuildMemberRow(class UVerticalBox *Into);
	void RefreshData();
	void RefreshSelection();
	void OpenPage(const FPauseMenuPage &Page);
	void OpenPlaceholder(EPauseMenuPage Page);
	void BeginQuitHold();
	bool IsHoldToConfirmOn() const;
	void StopQuitHold();
	void TickQuitHold();
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;

	TArray<FPauseMenuPage> Pages;
	FPauseMenuRunSummary Summary;
	bool bInRun = false;
	int32 SelectedIndex = 0;
	bool bConfirmingQuit = false;
	FTimerHandle QuitHoldTimer;
	double QuitHoldStartSeconds = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleText;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> PageRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PageLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PageSubLines;
	/** The run block: "This run", the place, the four rows and the line under them (hidden outside a run). */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> RunBlock;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RunPlace;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FightsWonValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RunGoldValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GoldEarnedValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ItemsFoundValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TimeValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelHeading;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelBody;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelRefusal;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HoldHint;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HoldBar;

	TArray<FMemberRow> MemberRows;
};
