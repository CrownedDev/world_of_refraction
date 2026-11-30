// D-200, D-181

#pragma once

#include "CoreMinimal.h"
#include "UI/Coop/InviteScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "InviteScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UPanelWidget;
class UScrollBox;
class UTextBlock;
class UVerticalBox;

UCLASS()
class WORLD_OF_REFRACTION_API UInviteScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UInviteScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UInviteScreenWidget *Open(APlayerController *PC);

	void MoveSelection(int32 Delta);
	void SwitchSide();
	void PressAction();

	const FInviteScreenPage &GetPage() const { return Page; }
	bool IsOnSeats() const { return bSeatsSide; }
	int32 GetSelectedRow() const { return bSeatsSide ? SeatRow : FriendRow; }
	bool IsSessionRow(int32 Index) const { return Index == Page.Seats.Num(); }
	const FText &GetMessage() const { return Message; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	// D-233
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	struct FRowWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> Value;
	};

	void BuildTree();
	FRowWidgets BuildRow(UPanelWidget *List, float Width);
	void RefreshData();
	void RefreshSelection(bool bScrollIntoView = true);
	void LightRow(bool bSeats, int32 Row);
	void HandleFriendsRead();
	bool FindRowUnder(const FPointerEvent &MouseEvent, bool &bOutSeats, int32 &OutRow) const;

	FInviteScreenPage Page;
	TSet<FString> Invited;
	bool bSeatsSide = false;
	int32 FriendRow = 0;
	int32 SeatRow = 0;
	FText Message;
	FDelegateHandle FriendsReadHandle;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleText;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> FriendList;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> SeatList;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FriendsNoteText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;

	TArray<FRowWidgets> FriendWidgets;
	TArray<FRowWidgets> SeatWidgets;
};
