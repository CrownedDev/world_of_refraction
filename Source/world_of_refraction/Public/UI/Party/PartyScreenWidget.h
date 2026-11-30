// D-200, D-181, Q-628, Q-635

#pragma once

#include "CoreMinimal.h"
#include "UI/Party/PartyScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "PartyScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UScrollBox;
class UTextBlock;
class UVerticalBox;

UCLASS()
class WORLD_OF_REFRACTION_API UPartyScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UPartyScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UPartyScreenWidget *Open(APlayerController *PC);

	enum class EPartyButton : uint8
	{
		ViewProfile,
		MoveStart,
		OpenLoadout,
		Dismiss,
		Count
	};

	void MoveSelection(int32 Delta);
	void SelectRow(int32 Index);
	void PressToggleSeat();
	void PressViewProfile();
	void PressMoveOnGrid();
	void PressOpenLoadout();
	void PressDismiss();
	void PressButton(EPartyButton Button);

	const FPartyScreenPage &GetPage() const { return Page; }
	int32 GetSelectedRow() const { return SelectedRow; }
	bool IsDismissArmed() const { return bDismissArmed; }
	const FText &GetMessage() const { return Message; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	struct FSeatWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> ClassLine;
		TWeakObjectPtr<UTextBlock> PlayedBy;
		TWeakObjectPtr<UTextBlock> Seat;
		TWeakObjectPtr<UTextBlock> Pillars;
		TWeakObjectPtr<UTextBlock> Weapon;
		TWeakObjectPtr<UWidget> Vitals;
		TWeakObjectPtr<class UProgressBar> HPBar;
		TWeakObjectPtr<UTextBlock> HPValue;
		TWeakObjectPtr<class UProgressBar> EPBar;
		TWeakObjectPtr<UTextBlock> EPValue;
	};

	struct FEntryWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> TypeLine;
		TWeakObjectPtr<UTextBlock> Skills;
	};

	struct FButtonWidgets
	{
		TWeakObjectPtr<UBorder> Plate;
		TWeakObjectPtr<UTextBlock> Verb;
		TWeakObjectPtr<UTextBlock> Reason;
	};

	void BuildTree();
	UBorder *MakePanel(UVerticalBox *&OutColumn) const;
	FSeatWidgets BuildSeat();
	void BuildMiddle(UVerticalBox *Column);
	void BuildRight(UVerticalBox *Column);
	void BuildGrid(UVerticalBox *Column);
	void RefreshData();
	void RefreshSelection();
	void RefreshLoadout();
	void RefreshButtons();
	FText GetButtonRefusal(EPartyButton Button) const;
	void SetMessage(const FText &Text);
	void DisarmDismiss();
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;
	int32 FindButtonUnder(const FPointerEvent &MouseEvent) const;

	FPartyScreenPage Page;
	FPartyScreenLoadout Loadout;
	int32 SelectedRow = 0;
	FText Message;
	bool bDismissArmed = false;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountText;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> SeatList;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MiddleName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MiddleClass;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LoadoutTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LoadoutInUse;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> EntryList;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RightName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PlayedByValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StartsValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RightNote;

	TArray<FSeatWidgets> SeatWidgets;
	TArray<FEntryWidgets> EntryWidgets;
	FButtonWidgets Buttons[static_cast<int32>(EPartyButton::Count)];
	TArray<TWeakObjectPtr<UBorder>> GridCells;
	TArray<TWeakObjectPtr<UTextBlock>> GridLabels;
};
