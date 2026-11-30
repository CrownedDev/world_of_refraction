// D-181, Q-635

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/CharacterSheetModel.h"
#include "UI/WoRActivatableWidget.h"
#include "CharacterSheetWidget.generated.h"

class APlayerController;
class UBorder;
class UImage;
class UProgressBar;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWidget;

UCLASS()
class WORLD_OF_REFRACTION_API UCharacterSheetWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UCharacterSheetWidget(const FObjectInitializer &ObjectInitializer);

	static UCharacterSheetWidget *Open(APlayerController *PC, int32 InMemberIndex = 0);

	void MoveMember(int32 Delta);
	void MoveInColumn(int32 Delta);
	void SelectGroup(int32 Group);
	void SelectEntry(int32 Entry);
	void PressSelect();
	void PressBack();
	void PressOpenLoadout();

	int32 GetMemberIndex() const { return MemberIndex; }
	const FCharacterSheetPage &GetPage() const { return Page; }
	const TArray<FCharacterSheetGroup> &GetGroups() const { return Groups; }
	int32 GetGroupIndex() const { return GroupIndex; }
	int32 GetEntryIndex() const { return EntryIndex; }
	bool IsOnEntries() const { return bOnEntries; }
	const FCharacterSheetStat *GetLitEntry() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	// D-233
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent &InMouseEvent) override;

private:
	struct FGroupWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> Blurb;
		TWeakObjectPtr<UTextBlock> Count;
	};

	struct FEntryWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Label;
		TWeakObjectPtr<UTextBlock> Value;
		TWeakObjectPtr<UProgressBar> Bar;
		TWeakObjectPtr<UTextBlock> Text;
	};

	struct FSourceWidgets
	{
		TWeakObjectPtr<UWidget> Row;
		TWeakObjectPtr<UTextBlock> Label;
		TWeakObjectPtr<UTextBlock> Value;
	};

	enum class EHoverKind : uint8
	{
		None,
		Tab,
		Group,
		Entry
	};

	void BuildTree();
	UWidget *BuildLeft();
	UWidget *BuildMiddle();
	UWidget *BuildRight();
	void Refresh();
	void RefreshSelection();
	void RefreshDetails();
	void PaintMemberTabs();
	void SetHover(EHoverKind Kind, int32 Index);
	int32 FindUnder(const FPointerEvent &MouseEvent, EHoverKind Kind) const;

	TArray<FPauseMenuMember> Members;
	FCharacterSheetPage Page;
	TArray<FCharacterSheetGroup> Groups;
	int32 MemberIndex = 0;
	int32 GroupIndex = 0;
	int32 EntryIndex = 0;
	bool bOnEntries = false;
	EHoverKind HoverKind = EHoverKind::None;
	int32 HoverIndex = INDEX_NONE;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> MemberTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MemberTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RefusalText;
	UPROPERTY(Transient)
	TObjectPtr<UImage> ElementBadge;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ClassLineText;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HPBar;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HPValue;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> EPBar;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EPValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ActionsValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GroupTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GroupCount;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GroupSubtitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoEntriesText;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> EntryScroll;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailDescription;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> SourcesBlock;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TotalValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintsText;

	TArray<FGroupWidgets> GroupWidgets;
	TArray<FEntryWidgets> EntryWidgets;
	TArray<FSourceWidgets> SourceWidgets;
};
