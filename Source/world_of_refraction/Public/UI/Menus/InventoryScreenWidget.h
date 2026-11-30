// D-181, D-177, D-195, Q-461

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/InventoryScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "InventoryScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UImage;
class UScrollBox;
class UTextBlock;
class UUniformGridPanel;
class UWidget;

enum class EInventoryScreenFocus : uint8
{
	Grid,
	Filters,
	Verbs,
	Receivers
};

UCLASS()
class WORLD_OF_REFRACTION_API UInventoryScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UInventoryScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UInventoryScreenWidget *Open(APlayerController *PC);

	void MoveTile(int32 DeltaColumn, int32 DeltaRow);
	void MoveFilter(int32 Delta);
	void SelectFilter(int32 Index);
	void CycleSort();
	void SelectTile(int32 Index, bool bScrollIntoView = true);
	void MoveTab(int32 Delta);
	void MoveMember(int32 Delta);
	void MoveChoice(int32 Delta);
	void Confirm();
	void ToggleWholeStack();
	void PressBack() { HandleBackAction(); }

	EInventoryScreenTab GetTab() const { return Tab; }
	EInventoryScreenFilter GetFilter() const { return Filter; }
	EInventoryScreenSort GetSort() const { return Sort; }
	int32 GetMemberIndex() const { return MemberIndex; }
	int32 GetSelectedTile() const { return SelectedTile; }
	EInventoryScreenFocus GetFocus() const { return Focus; }
	int32 GetChoice() const { return Choice; }
	bool IsWholeStack() const { return bWholeStack; }
	const FInventoryScreenPage &GetPage() const { return Page; }
	const TArray<FInventoryScreenVerb> &GetVerbs() const { return Verbs; }
	const TArray<FInventoryScreenReceiver> &GetReceivers() const { return Receivers; }
	const FText &GetStatus() const { return Status; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	struct FTileWidgets
	{
		TWeakObjectPtr<UWidget> Root;
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Mark;
		TWeakObjectPtr<UTextBlock> Worn;
		TWeakObjectPtr<UTextBlock> Count;
		TWeakObjectPtr<UImage> Icon;
		TWeakObjectPtr<UImage> IconCentre;
		TWeakObjectPtr<UImage> TierBadge;
	};

	struct FChoiceWidgets
	{
		TWeakObjectPtr<UWidget> Root;
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Label;
		TWeakObjectPtr<UTextBlock> Note;
		TWeakObjectPtr<UTextBlock> Reason;
	};

	void BuildTree();
	FTileWidgets BuildTile(int32 Index);
	FChoiceWidgets BuildChoice(class UVerticalBox *Column);
	void RefreshData();
	void RefreshSelection(bool bScrollIntoView = true);
	void OpenLoadoutScreen();
	void RunVerb(EInventoryVerb Verb, const FInventoryScreenReceiver *Receiver);
	FName MemberKey() const;
	const FInventoryScreenTile *FocusedTile() const;
	bool IsChoosing() const { return Focus == EInventoryScreenFocus::Verbs || Focus == EInventoryScreenFocus::Receivers; }
	int32 ChoiceCount() const;
	int32 FindTileUnder(const FPointerEvent &MouseEvent) const;
	int32 FindChoiceUnder(const FPointerEvent &MouseEvent) const;

	TArray<FLoadoutScreenMember> Members;
	FInventoryScreenPage Page;
	TArray<FInventoryScreenVerb> Verbs;
	TArray<FInventoryScreenReceiver> Receivers;
	TArray<EInventoryScreenFilter> Filters;
	EInventoryScreenTab Tab = EInventoryScreenTab::Gear;
	EInventoryScreenFilter Filter = EInventoryScreenFilter::All;
	EInventoryScreenSort Sort = EInventoryScreenSort::Kind;
	EInventoryScreenFocus Focus = EInventoryScreenFocus::Grid;
	int32 MemberIndex = 0;
	int32 SelectedTile = 0;
	int32 Choice = 0;
	bool bWholeStack = false;
	FText Status;
	bool bStatusIsRefusal = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> MemberTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MemberTabLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> PageTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PageTabLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> FilterTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> FilterTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> FilterRow;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PlaceText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SortText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeadingText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EmptyText;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> TileScroll;
	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> TileGrid;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailKindLine;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> DetailLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> DetailValues;
	// A detail line's icon, in its label's place.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> DetailLineIcons;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailNote;
	// The focused thing's icon before its name, its tier badge after it, and its effect's icon beside the note.
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailIcon;
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailTierBadge;
	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailEffectIcon;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> DetailNoteRow;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ChoiceHeading;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WholeStackText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	TArray<FTileWidgets> TileWidgets;
	TArray<FChoiceWidgets> ChoiceWidgets;
};
