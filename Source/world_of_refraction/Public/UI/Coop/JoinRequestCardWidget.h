// D-150, D-200

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/WorldSubsystem.h"
#include "UI/Coop/JoinRequestModel.h"
#include "JoinRequestCardWidget.generated.h"

class APlayerController;
class UBorder;
class UInputAction;
class UInputMappingContext;
class URunStateComponent;
class UTextBlock;
class UVerticalBox;

UCLASS()
class WORLD_OF_REFRACTION_API UJoinRequestCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UJoinRequestCardWidget(const FObjectInitializer &ObjectInitializer);

	void Refresh(const FJoinRequestCard &InCard, bool bInFocused);

	void MoveSelection(int32 Delta);
	void PressGive();
	void PressRefuse();

	const FJoinRequestCard &GetCard() const { return Card; }
	int32 GetSelectedSeat() const { return SeatRow; }
	const FText &GetMessage() const { return Message; }

	TFunction<void()> OnLetGo;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	// D-233
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	int32 FindSeatUnder(const FPointerEvent &MouseEvent) const;

	struct FSeatWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> Status;
	};

	void RefreshSelection();
	void ShowMessage(const FText &InMessage);

	FJoinRequestCard Card;
	bool bFocused = false;
	int32 SeatRow = 0;
	FText Message;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Panel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WithText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReplaceText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoteText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	TArray<FSeatWidgets> SeatWidgets;
};

/** Shows the join request card on the host while a request waits; the hold-to-answer key comes and goes with it. */
UCLASS()
class WORLD_OF_REFRACTION_API UJoinRequestCardPresenter : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld &InWorld) override;
	virtual void Deinitialize() override;

	UJoinRequestCardWidget *GetCard() const { return Card.Get(); }
	bool IsFocused() const { return bFocused; }

	void Sync();
	void Focus();
	void LetGo();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void Hide();
	bool ReleaseKeys();
	void AddHoldKey(APlayerController *PC);
	void RemoveHoldKey();

	TWeakObjectPtr<UJoinRequestCardWidget> Card;
	TWeakObjectPtr<URunStateComponent> Run;
	TWeakObjectPtr<APlayerController> KeyOwner;
	TWeakObjectPtr<class UEnhancedInputComponent> KeyInput;
	FDelegateHandle RequestsChangedHandle;
	uint32 HoldBindingHandle = 0;
	bool bFocused = false;
	TWeakObjectPtr<APlayerController> CursorShownFor;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AnswerAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> AnswerContext;
};
