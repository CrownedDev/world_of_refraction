// D-179

#pragma once

#include "CoreMinimal.h"
#include "Party/RecruitCard.h"
#include "UI/WoRActivatableWidget.h"
#include "RecruitCardWidget.generated.h"

class APlayerController;
class UBorder;
class UPartyInteractionComponent;
class UTextBlock;
class UVerticalBox;

UCLASS()
class WORLD_OF_REFRACTION_API URecruitCardWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	URecruitCardWidget(const FObjectInitializer &ObjectInitializer);

	static URecruitCardWidget *Open(APlayerController *PC, UPartyInteractionComponent *Recruit);

	void SetRecruit(UPartyInteractionComponent *Recruit);

	int32 GetChoiceCount() const;
	int32 GetSelectedChoice() const { return SelectedChoice; }
	void MoveSelection(int32 Delta);
	void PressInvite();
	void PressBack() { HandleBackAction(); }

	const FRecruitCard &GetCard() const { return Card; }
	const FText &GetMessage() const { return Message; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	// D-233
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void Refresh();
	int32 FindChoiceUnder(const FPointerEvent &MouseEvent) const;
	FText GetChoiceText(int32 Choice) const;

	TWeakObjectPtr<UPartyInteractionComponent> Recruit;
	FRecruitCard Card;
	int32 SelectedChoice = 0;
	FText Message;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ClassText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RuleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PlayedByText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ChoiceRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ChoiceLabels;
};
