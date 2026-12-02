// D-225, Q-565

#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialPoolLook.h"
#include "UI/WoRActivatableWidget.h"
#include "DuplicateDropWidget.generated.h"

class APlayerController;
class UBorder;
class UTextBlock;

// OBSOLETE (S-35, D-293.7): the duplicate prompt is retired; every drop goes to the inventory, where a run's copy converts to Essence
// (EInventoryVerb::ConvertToEssence). Nothing queues it now; deleted after Crown's PIE pass.
UCLASS()
class WORLD_OF_REFRACTION_API UDuplicateDropWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UDuplicateDropWidget(const FObjectInitializer &ObjectInitializer);

	static UDuplicateDropWidget *Open(APlayerController *PC, const FDuplicateDropView &View, TFunction<void(EDuplicateChoice)> OnChosen = nullptr);

	void SetView(const FDuplicateDropView &InView, TFunction<void(EDuplicateChoice)> InOnChosen = nullptr);
	int32 GetSelectedChoice() const { return SelectedChoice; }
	void MoveSelection(int32 Delta);
	// Q-565
	void Choose(EDuplicateChoice Choice);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual bool NativeOnHandleBackAction() override;
	// Q-565
	virtual void NativeOnDeactivated() override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void Refresh();
	int32 FindChoiceUnder(const FPointerEvent &MouseEvent) const;

	FDuplicateDropView View;
	TFunction<void(EDuplicateChoice)> OnChosen;
	int32 SelectedChoice = 0;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QuestionText;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ChoiceRows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ChoiceLabels;
};
