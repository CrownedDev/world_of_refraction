// D-181, D-196, D-198, D-199, Q-397b, Q-630

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/JournalScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "JournalScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UHorizontalBox;
class UScrollBox;
class UStoryLinesData;
class UTextBlock;
class UVerticalBox;
class UWidget;

UCLASS()
class WORLD_OF_REFRACTION_API UJournalScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UJournalScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UJournalScreenWidget *Open(APlayerController *PC);

	void SetStory(const TArray<UStoryLinesData *> &InStory);

	void MovePage(int32 Delta);
	void MoveFilter(int32 Delta);
	void MoveSelection(int32 Delta);
	void SelectRow(int32 Index);
	void PressSelect();
	void PressToggle();
	void PressHideAll();
	void PressBack() { HandleBackAction(); }

	enum class EJournalButton : uint8
	{
		Select,
		Toggle,
		HideAll
	};

	struct FJournalButton
	{
		EJournalButton Kind = EJournalButton::Select;
		FText Label;
		FText Refusal;
	};

	TArray<FJournalButton> GetButtons() const;
	void PressButton(EJournalButton Button);

	EJournalPage GetPage() const { return Page; }
	int32 GetFilter() const { return Filter; }
	int32 GetSelectedRow() const { return SelectedRow; }
	const FJournalView &GetView() const { return View; }
	const FJournalRow *GetFocusedRow() const { return View.Rows.IsValidIndex(SelectedRow) ? &View.Rows[SelectedRow] : nullptr; }
	FText GetHints() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	struct FRowWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UBorder> KindStrip;
		TWeakObjectPtr<UTextBlock> Title;
		TWeakObjectPtr<UTextBlock> Subtitle;
		TWeakObjectPtr<UTextBlock> Tag;
		TWeakObjectPtr<UTextBlock> Tracked;
	};
	struct FFactWidgets
	{
		TWeakObjectPtr<UWidget> Line;
		TWeakObjectPtr<UTextBlock> Label;
		TWeakObjectPtr<UTextBlock> Value;
	};
	struct FButtonWidgets
	{
		TWeakObjectPtr<UBorder> Plate;
		TWeakObjectPtr<UTextBlock> Verb;
		TWeakObjectPtr<UTextBlock> Reason;
	};
	struct FStepWidgets
	{
		TWeakObjectPtr<UWidget> Line;
		TWeakObjectPtr<UTextBlock> Mark;
		TWeakObjectPtr<UTextBlock> Text;
	};

	void BuildTree();
	FRowWidgets BuildRow();
	FStepWidgets BuildStep();
	UBorder *MakePanel(UVerticalBox *&OutColumn) const;
	void AddFilterWord();
	void Refresh(bool bScrollIntoView = true);
	void RefreshReader();
	void RefreshDetails();
	int32 FindButtonUnder(const FPointerEvent &MouseEvent) const;
	int32 FindUnder(const TArray<TObjectPtr<UBorder>> &Boxes, const FPointerEvent &MouseEvent) const;
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;

	EJournalPage Page = EJournalPage::Quests;
	int32 Filter = 0;
	int32 SelectedRow = 0;
	FJournalState State;
	FJournalView View;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStoryLinesData>> Story;
	bool bStoryGiven = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> PageTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PageTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ListTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountText;
	/** The ‹ kind › plate (was the LT / RT sub-tab row). */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> FilterRow;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> FilterScroll;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> FilterTabBox;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> FilterTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> FilterTabLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> FilterUnderlines;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailsName;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> FactBox;
	TArray<FFactWidgets> FactWidgets;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ButtonBox;
	TArray<FButtonWidgets> ButtonWidgets;
	TArray<FJournalButton> ShownButtons;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> RowScroll;
	TArray<FRowWidgets> RowWidgets;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ListNote;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReaderTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReaderKicker;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> StepBox;
	TArray<FStepWidgets> StepWidgets;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> ReaderScroll;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReaderBody;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReaderNote;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;
};
