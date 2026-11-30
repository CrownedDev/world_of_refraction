// D-191, D-192

#pragma once

#include "CoreMinimal.h"
#include "UI/Trial/GateScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "GateScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UHorizontalBox;
class UScrollBox;
class UTextBlock;
class UTrialData;
class UVerticalBox;

UCLASS()
class WORLD_OF_REFRACTION_API UGateScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UGateScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UGateScreenWidget *Open(APlayerController *PC, UTrialData *StartGate);

	void SetGates(const TArray<UTrialData *> &InGates, const UTrialData *StartGate);

	void MoveGate(int32 Delta);
	void MoveFocus(int32 Delta);
	void StepDifficulty(int32 Delta);
	void PressSelect();

	const FGateScreenPage &GetPage() const { return Page; }
	UTrialData *GetGate() const;
	int32 GetFocus() const { return Focus; }
	int32 GetDifficultyRow() const { return Page.Trials.Num(); }
	int32 GetEnterRow() const { return Page.Trials.Num() + 1; }
	int32 GetChosenTrial() const { return ChosenTrial; }
	ETrialDifficulty GetDifficulty() const { return Difficulty; }
	const FText &GetMessage() const { return Message; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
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
		TWeakObjectPtr<UTextBlock> Line;
		TWeakObjectPtr<UTextBlock> Mark;
	};

	void BuildTree();
	FRowWidgets BuildTrialRow();
	FRowWidgets BuildMemberRow(UVerticalBox *Column);
	void Refresh();
	void ResetChoice();
	int32 RowCount() const { return Page.Trials.Num() + 2; }
	int32 FindRowUnder(const FPointerEvent &MouseEvent, int32 &OutCard) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTrialData>> Gates;
	int32 GateIndex = 0;
	int32 ChosenTrial = INDEX_NONE;
	ETrialDifficulty Difficulty = TrialGate::DEFAULT_DIFFICULTY;
	int32 Focus = 0;
	FGateScreenPage Page;
	FText Message;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> GateTabBox;
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> TrialList;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyNoteText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RunNoteText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WipesText;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> EnterFrame;

	TArray<TWeakObjectPtr<UBorder>> GateTabs;
	TArray<TWeakObjectPtr<UTextBlock>> GateTabLabels;
	TArray<FRowWidgets> TrialRows;
	TArray<FRowWidgets> DifficultyCards;
	TArray<FRowWidgets> MemberRows;
};
