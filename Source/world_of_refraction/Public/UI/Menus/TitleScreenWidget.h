// D-202, D-060, D-229

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "UI/Menus/TitleScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "TitleScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UProgressBar;
class UTextBlock;
class UWidget;

enum class ETitlePanel : uint8
{
	None,
	// D-060
	SaveReset,
	NewGameConfirm,
	DeleteConfirm
};

UCLASS()
class WORLD_OF_REFRACTION_API UTitleScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UTitleScreenWidget(const FObjectInitializer &ObjectInitializer);

	static UTitleScreenWidget *Open(APlayerController *PC);
	// D-229
	static UTitleScreenWidget *OpenToJoin(APlayerController *PC);
	bool IsJoining() const { return bJoining; }
	// OBSOLETE (B-537): the menu level opens the title itself; once it is GameDefaultMap this opens nothing.
	static void OpenAtLaunch(APlayerController *PC);
	// OBSOLETE (B-535): OpenAtLaunch opens once a session anyway.
	static void MarkLeftThisLaunch();

	void MoveSelection(int32 Delta);
	void MoveSide(int32 Delta);
	void SelectRow(int32 Index);
	void Confirm();
	void RequestDelete();
	void ChooseAnswer(bool bYes);
	// OBSOLETE (B-546): the confirm is a yes / no; retire after PIE.
	void UpdateHold(float DeltaSeconds);

	ETitlePanel GetPanel() const { return Panel; }
	bool IsYesLit() const { return bPanelYes; }
	const TArray<FTitleScreenRow> &GetRows() const { return Rows; }
	int32 GetSelectedRow() const { return SelectedRow; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual void NativeOnFocusLost(const FFocusEvent &InFocusEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	void BuildTree();
	void Refresh();
	void ShowPanel(ETitlePanel InPanel);
	void Leave();
	// OBSOLETE (B-546): nothing starts the hold now; retire after PIE.
	void StartHold();
	void StopHold();
	void StartOver();
	void DeleteCharacter();
	void JoinAs(const FTitleScreenRow &Row);
	int32 GetSlotCount() const;
	UBorder *GetRowBox(int32 Index) const;
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;
	int32 FindAnswerUnder(const FPointerEvent &MouseEvent) const;
	bool IsYesNoPanel() const { return Panel == ETitlePanel::NewGameConfirm || Panel == ETitlePanel::DeleteConfirm; }

	TArray<FTitleScreenRow> Rows;
	FTitleSaveSummary Save;
	// D-229
	TArray<FTitleSaveSummary> SlotSaves;
	bool bSlotsRead = false;
	bool bJoining = false;
	int32 SelectedRow = 0;
	ETitlePanel Panel = ETitlePanel::None;
	bool bPanelYes = false;
	FText Status;
	float HeldSeconds = 0.0f;
	FTSTicker::FDelegateHandle HoldTicker;

	/** The slots' boxes. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> RowBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowLines;
	/** Settings, Credits and Quit along the bottom. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ButtonBoxes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ButtonLabels;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintsText;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> PanelLayer;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelBody;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> VersionLines;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OldVersionText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NeededVersionText;
	/** OBSOLETE (B-546): never shown now; retire with the hold. */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> HoldLines;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HoldBar;
	/** A yes / no panel's answers. */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> AnswerLines;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> YesBox;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> NoBox;
};
