// D-190, D-181, Q-631

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/SettingsScreenModel.h"
#include "UI/WoRActivatableWidget.h"
#include "SettingsScreenWidget.generated.h"

class APlayerController;
class UBorder;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWidget;

UCLASS()
class WORLD_OF_REFRACTION_API USettingsScreenWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	USettingsScreenWidget(const FObjectInitializer &ObjectInitializer);

	static USettingsScreenWidget *Open(APlayerController *PC);

	void MovePage(int32 Delta);
	void MoveSelection(int32 Delta);
	void SelectRow(int32 Index);
	void ChangeSelected(int32 Direction);
	void MoveKind(int32 Delta);
	void PickChoice(int32 Choice);
	void PressDefault();
	void PressBack() { HandleBackAction(); }

	ESettingsPage GetPage() const { return Page; }
	int32 GetKind() const { return Kind; }
	int32 GetSelectedRow() const { return SelectedRow; }
	const TArray<FSettingsRow> &GetRows() const { return Rows; }
	bool HasUnsavedChanges() const { return bChanged; }
	FText GetHints() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	struct FRowWidgets
	{
		TWeakObjectPtr<UBorder> Frame;
		TWeakObjectPtr<UTextBlock> Label;
		TWeakObjectPtr<UTextBlock> Value;
		TWeakObjectPtr<UBorder> SwitchTrack;
	};
	struct FChoiceWidgets
	{
		TWeakObjectPtr<UBorder> Card;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> DefaultTag;
		TWeakObjectPtr<UTextBlock> What;
	};
	struct FKeyCapWidgets
	{
		TWeakObjectPtr<UTextBlock> Key;
		TWeakObjectPtr<UTextBlock> Device;
	};

	void BuildTree();
	FRowWidgets BuildRow();
	FChoiceWidgets BuildChoice();
	UBorder *MakePanel(UVerticalBox *&OutColumn) const;
	void Refresh(bool bScrollIntoView = true);
	void RefreshPreview();
	void RefreshDetails();
	int32 FindUnder(const TArray<TObjectPtr<UBorder>> &Boxes, const FPointerEvent &MouseEvent) const;
	int32 FindRowUnder(const FPointerEvent &MouseEvent) const;
	int32 FindChoiceUnder(const FPointerEvent &MouseEvent) const;

	ESettingsPage Page = ESettingsPage::Gameplay;
	int32 Kind = 0;
	TArray<FSettingsRow> Rows;
	int32 SelectedRow = 0;
	bool bChanged = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> PageTabs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PageTabLabels;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ListTitle;
	/** Controls' ‹ kind › plate. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> KindPlate;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> KindWords;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> KindLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> KindUnderlines;
	/** B-590 QA: the page's rows, scrolled to keep the selected one in view. */
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> RowList;
	TArray<FRowWidgets> RowWidgets;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ListNote;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PreviewName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PreviewLine;
	/** A key's caps on Controls (keyboard, controller). */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> KeyPicture;
	TArray<FKeyCapWidgets> KeyCaps;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PreviewBlurb;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailsSub;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ChoiceBox;
	TArray<FChoiceWidgets> ChoiceWidgets;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailsNote;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;
};
