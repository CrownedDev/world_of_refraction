// D-233, D-228

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/NewGameScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "NewGameScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UEditableTextBox;
class UTextBlock;
class UWidget;

enum class ENewGameFocus : uint8
{
	Name,
	Body,
	Class,
	Element,
	Begin
};

UCLASS()
class WORLD_OF_REFRACTION_API UNewGameScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UNewGameScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UNewGameScreenWidget *Open(APlayerController *PC);
	// shortcut: the character is not written to the guest's own slots (Q-561); make it on the title first to keep it.
	static UNewGameScreenWidget *OpenToJoin(APlayerController *PC);
	bool IsJoining() const { return bJoining; }

	void MoveUp();
	void MoveDown();
	void MoveSide(int32 Delta);
	void Confirm();
	// D-233
	void ClickPart(ENewGameFocus Part, int32 Index);

	void SetName(const FString &Name);

	const FNewGamePick &GetPick() const { return Pick; }
	ENewGameFocus GetFocus() const { return Focus; }
	int32 GetPickCursor() const { return PickCursor; }
	const FText &GetStatus() const { return Status; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void BuildTree();
	void Refresh();
	int32 GetClassIndex() const;
	void MovePickCursor(int32 Index);
	void ResetPickCursor();
	void StartTypingName();
	UFUNCTION()
	void HandleNameChanged(const FText &Text);
	UFUNCTION()
	void HandleNameCommitted(const FText &Text, ETextCommit::Type CommitMethod);
	bool FindPartUnder(const FVector2D &ScreenPosition, ENewGameFocus &OutPart, int32 &OutIndex) const;

	FNewGamePick Pick;
	bool bJoining = false;
	ENewGameFocus Focus = ENewGameFocus::Class;
	int32 PickCursor = 0;
	FText Status;
	// D-233
	ENewGameFocus HoveredPart = ENewGameFocus::Body;
	int32 HoveredIndex = INDEX_NONE;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> BodyCards;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ClassCards;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ClassKinds;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ClassLines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ElementChips;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ElementNames;
	/** Each chip's element mark (hidden for a weapon). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ElementMarks;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameLabel;
	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> NameBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BodyLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ClassLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ElementLabel;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> BeginCard;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BeginText;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> PanelMark;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelAbout;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelElementLine;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> ElementArea;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelFootnote;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;
};
