// Q-391, D-024, D-258, D-260, D-268

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Equipment/Crystals/FBrokenCrystalPayload.h"
#include "InputCoreTypes.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "UI/Combat/PieMenuButtonData.h"
#include "BattleCommandMenuWidget.generated.h"

class AActor;
class UBorder;
class UButton;
class UImage;
class UTextBlock;
class UCombatCommandMenuSubsystem;
class UCommonInputSubsystem;
class UBattleCommandMenuWidget;
class UCrystalManager;
enum class ECommonInputType : uint8;

/** Routes one row button's click (UButton::OnClicked has no parameters) to its menu with the row's index. */
UCLASS()
class WORLD_OF_REFRACTION_API UBattleMenuRowRelay : public UObject
{
	GENERATED_BODY()

public:
	int32 RowIndex = INDEX_NONE;
	int32 ChipLine = INDEX_NONE;
	TWeakObjectPtr<UBattleCommandMenuWidget> Menu;

	UFUNCTION()
	void HandleClicked();

	/** A hovered row highlights its target (the camera follows, B-400). */
	UFUNCTION()
	void HandleHovered();
};

// D-258
struct FBattleMenuHint
{
	FText Key;
	FKey KeyId;
	FText Label;
	int32 RowIndex = INDEX_NONE;
	bool bEnabled = true;
};

/** The command menu's corner hints, bottom right, right-aligned: on the main menu every button but Attack, Skills and Items (Switch weapon, Change ring, the steps, End Turn, Flee, Defend); past it, Back. (D-258) */
UCLASS()
class WORLD_OF_REFRACTION_API UBattleMenuHintsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 MAX_HINTS = 10;

	void SetHints(UBattleCommandMenuWidget *Menu, const TArray<FBattleMenuHint> &InHints);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	void PushToWidgets();

	TArray<FBattleMenuHint> Hints;
	TWeakObjectPtr<UBattleCommandMenuWidget> Owner;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> Buttons;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> KeyCaps;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> KeyTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> LabelTexts;

	UPROPERTY()
	TArray<TObjectPtr<UBattleMenuRowRelay>> Relays;
};

UCLASS()
class WORLD_OF_REFRACTION_API UBattleCommandMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 MAX_ROWS = 16;

	UBattleMenuHintsWidget *GetHintsWidget();

	// D-260
	void RefreshActionsLine();

	// D-258
	static bool IsCornerHint(EPieMenuCategory Category, bool bAtMainMenu);

	void Initialise();

	void Teardown();

	void PressRow(int32 RowIndex);

	void HoverRow(int32 RowIndex);

	AActor *GetRowTarget(int32 RowIndex) const;

	// D-269
	int32 GetLitRow() const;
	// D-281, D-270
	void MoveLitRow(int32 Direction);
	// D-281; S-70: in a plain list, flips the page
	void MoveAcross(int32 Direction);

	// S-70: every list shows three rows a page; Up / Down cross pages, Left / Right and the wheel flip them, wrapping
	static constexpr int32 ROWS_PER_PAGE = 3;
	void FlipPage(int32 Direction);
	int32 GetPage() const { return Page; }
	int32 GetPageCount() const;
	/** The rows shown on the current page, in order. */
	TArray<int32> GetPageRows() const;
	/** "1/3" on the frame's title line; empty when the list fits one page. */
	FText GetPageMark() const;
	/** Tests: show these rows as the menu would, without a fight. */
	void ShowRowsForTest(const TArray<FPieMenuButtonData> &Buttons) { HandleMenuReady(Buttons); }
	/** Dim empty slots filling a short last page to three rows. */
	int32 GetEmptySlotCount() const;
	// S-70 (D-302): the equipment tabs under the title, LB / RB; empty below two
	const TArray<FText> &GetTabs() const { return EquipmentTabs; }
	int32 GetActiveTab() const { return ActiveTab; }
	// D-281, Q-644
	bool PressLitRow();
	int32 GetLitChipLine() const { return LitChipLine; }

	// D-268
	void PressChip(int32 Line, int32 Index);
	UButton *GetChipButton(int32 Line, int32 Index) const;

	bool ShowRefusalForKey(EPieMenuCategory Key);
	const FText &GetRefusal() const { return Refusal; }

	// D-268
	const FTargetPanelView &GetPanel() const { return Panel; }

	FString GetCommandMenuString() const;

	bool IsShowing() const { return bShowing; }
	// D-260
	const FText &GetTitle() const { return Title; }
	const TArray<FText> &GetRowLabels() const { return RowLabels; }
	// D-260
	const FText &GetActionsLine() const { return ActionsLine; }

	const FLinearColor &GetSelectorFill() const { return SelectorFill; }
	const FLinearColor &GetSelectorOutline() const { return SelectorOutline; }
	FLinearColor GetActTabFill() const;
	FLinearColor GetActTabTextColour() const;
	FLinearColor GetDurabilityTabFill() const;
	static void MakeSelectorColours(const FLinearColor &Accent, FLinearColor &OutFill, FLinearColor &OutOutline);
	static void GetSelectorColoursFor(const AActor *Fighter, FLinearColor &OutFill, FLinearColor &OutOutline);
	static float GetRelativeLuminance(const FLinearColor &Colour);
	const TArray<FBattleMenuHint> &GetHints() const { return Hints; }

	const TArray<FText> &GetDurabilityLines() const { return DurabilityLines; }
	bool IsDurabilityBesideActTab() const;
	bool DoesTitleWrap() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseWheel(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent) override;

private:
	// S-70
	int32 Page = 0;
	/** The rows the list draws (not corner hints, not picked on the field), in order. */
	TArray<int32> GetListRows() const;
	int32 GetPageOfRow(int32 RowIndex) const;
	bool IsOnShownPage(int32 RowIndex) const;
	void SyncPageToLitRow();
	TArray<FText> EquipmentTabs;
	int32 ActiveTab = 0;
	static constexpr int32 MAX_TABS = 6;

	UPROPERTY()
	TObjectPtr<UTextBlock> PageText;

	UPROPERTY()
	TObjectPtr<UWidget> TabRow;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> TabTexts;

	UPROPERTY()
	TObjectPtr<UTextBlock> TabKeysText;

	UPROPERTY()
	TArray<TObjectPtr<UWidget>> EmptySlots;

	UFUNCTION()
	void HandleMenuReady(const TArray<FPieMenuButtonData> &Buttons);

	UFUNCTION()
	void HandleMenuClosed();

	UFUNCTION()
	void HandleCrystalDurabilityChanged(AActor *Actor, UObject *Holder, int32 NewDurability, int32 MaxDurability);

	UFUNCTION()
	void HandleCrystalBroken(AActor *Actor, UObject *Holder, FBrokenCrystalPayload Payload);

	void RefreshDurability();

	void RefreshKeys();

	UFUNCTION()
	void HandleTargetHighlighted(AActor *Actor, AActor *Target, int32 TargetCount);

	void HandleInputMethodChanged(ECommonInputType InputType);

	void PushToWidgets();

	bool IsNavigableRow(int32 RowIndex) const;
	// D-270
	bool IsPickedOnField(int32 RowIndex) const;

	TArray<FPieMenuButtonData> Rows;
	int32 LitRow = INDEX_NONE;
	TMap<FString, int32> LitRowByTitle;
	TArray<FText> RowLabels;
	TArray<FKey> RowKeys;
	TArray<FBattleMenuHint> Hints;
	FText Title;
	FText ActionsLine;
	FLinearColor SelectorFill = FLinearColor::Transparent;
	FLinearColor SelectorOutline = FLinearColor::Transparent;
	void RefreshSelectorColours();
	bool bAtMainMenu = false;
	bool bShowing = false;
	bool bBound = false;

	TWeakObjectPtr<UCombatCommandMenuSubsystem> BoundMenu;
	TWeakObjectPtr<UCrystalManager> BoundCrystals;
	TWeakObjectPtr<UCommonInputSubsystem> BoundInput;
	FDelegateHandle InputChangedHandle;
	TArray<FText> DurabilityLines;
	// D-268
	FTargetPanelView Panel;
	FText Refusal;
	bool ShowRefusal(const FPieMenuButtonData &Row);
	static constexpr int32 MAX_CHIPS = 6;
	static constexpr int32 CHIP_LINES = 3;
	// D-281
	int32 LitChipLine = INDEX_NONE;
	const TArray<FText> &GetChipChoices(int32 Line) const;
	int32 GetChipActive(int32 Line) const;
	TArray<int32> GetShownChipLines() const;

	UPROPERTY()
	TObjectPtr<UTextBlock> SummaryText;

	/** One line of chips per ETargetPanelChoice; CHIP_LINES x MAX_CHIPS buttons, line by line. */
	UPROPERTY()
	TArray<TObjectPtr<UWidget>> ChipLines;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> ChipButtons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> ChipTexts;

	UPROPERTY()
	TArray<TObjectPtr<UBattleMenuRowRelay>> ChipRelays;

	UPROPERTY()
	TObjectPtr<UBattleMenuHintsWidget> HintsWidget;

	UPROPERTY()
	TObjectPtr<UTextBlock> TabText;

	UPROPERTY()
	TObjectPtr<UWidget> HeaderBlock;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY()
	TObjectPtr<UTextBlock> DurabilityText;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> RowButtons;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> RowKeyCaps;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> RowKeyTexts;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> RowIcons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> RowTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> RowReasonTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> RowQuantityTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> RowCostTexts;

	UPROPERTY()
	TArray<TObjectPtr<UBattleMenuRowRelay>> RowRelays;
};
