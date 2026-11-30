// BattleCommandMenuWidget.h
// PLACEHOLDER UI (B-391, Q-391): the new battle HUD's command menu, plain C++ (no .uasset). A view of
// UCombatCommandMenuSubsystem, which keeps every rule: this widget lists the buttons the subsystem broadcasts
// (OnCommandMenuReady) with each one's key ("[1 / A] Attack", ACombatPlayerController::GetMenuKeys), and a click
// calls HandleSelection. The keys themselves are bound by the controller (B-093, B-391). CommonUI replaces it (D-024).
//
// Added straight to the viewport by UCombatHUD (wor.UI.NewHUD 1). A fixed pool of rows is built once in
// RebuildWidget; each broadcast only rewrites texts and shows / hides rows (TransBuffer rule). No Tick.
// B-391c: a durability header above the rows, as the old UDurabilityHeaderWidget: the acting character's ring ("AD")
// and weapon crystal ("WD") durability (BattleHUDView::ReadDurability), refreshed on each menu open and on
// UCrystalManager's durability and break events for that character.
//
// B-436g (D-258, D-260; refine_final/11_menu_frame.png, 12_menu_frame_submenus.png): one frame as wide as the full party
// card, stacked just above it by UBattleHUDWidget (SetCommandMenu). An "Act ●●○" tab on its top edge at every depth (the
// pips left the card; GetActionsLine), a header past the main menu (UCombatCommandMenuSubsystem::GetViewTitle), then big
// rows: the key of the device in use, an icon, the name, an item's "x2", the cost as pips (not on the main menu), and a
// greyed row's reason under its name. The main menu's rows are Attack, Skills and Items; its other buttons and Back
// elsewhere are clickable corner hints (UBattleMenuHintsWidget, bottom right). No "Your turn" title (D-260).
// B-592 (D-268, refine_v4): a target step's panel is small, the heading and a dim summary ("Hammer · Lightning · Lv I");
// X / 2 opens the weapon chips, Y / 3 the element and level chips (UCombatCommandMenuSubsystem::GetTargetPanel). The
// infusion and panel buttons are corner hints there (the infusion keys' only while the infusion line is open).

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Equipment/Crystals/FBrokenCrystalPayload.h" // UFUNCTION handler parameter type
#include "InputCoreTypes.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h" // FTargetPanelView (B-592)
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
	/** B-592: a target panel chip's line (ETargetPanelChoice); RowIndex is then the chip's index. INDEX_NONE: a row. */
	int32 ChipLine = INDEX_NONE;
	TWeakObjectPtr<UBattleCommandMenuWidget> Menu;

	UFUNCTION()
	void HandleClicked();

	/** B-400b: a hovered row highlights its target (the camera follows, B-400). */
	UFUNCTION()
	void HandleHovered();
};

/** B-436g (D-258): one corner hint, "R1  Defend": its key for the device in use (empty: none), its word, and the menu row
 *  a click presses. */
struct FBattleMenuHint
{
	FText Key;
	FKey KeyId; // drawn as the rows' cap (QA: the hints' keys must read as well as the rows')
	FText Label;
	int32 RowIndex = INDEX_NONE;
	bool bEnabled = true;
};

/** B-436g (D-258): the command menu's corner hints, bottom right, right-aligned: on the main menu every button but
 *  Attack, Skills and Items (Switch weapon, Change ring, the steps, End Turn, Flee, Defend); past it, Back. A click
 *  presses the menu's row. Its own widget so the HUD can put it in the other corner; made by the menu
 *  (UBattleCommandMenuWidget::GetHintsWidget), a fixed pool built once. */
UCLASS()
class WORLD_OF_REFRACTION_API UBattleMenuHintsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 MAX_HINTS = 10;

	/** Show these hints (none: collapsed). Kept, so a push before the widget is built shows once it is. */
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
	/** Rows built once: the largest view (the main menu, up to 13 buttons) plus room. */
	static constexpr int32 MAX_ROWS = 16;

	/** B-436g: the corner hints, made once on the first call (the HUD places it). */
	UBattleMenuHintsWidget *GetHintsWidget();

	/** B-436g (D-260): re-read the Act tab from the acting character (UBattleHUDWidget calls it on its pool events). */
	void RefreshActionsLine();

	/** B-436g (D-258): whether a row of this view is a corner hint, not a frame row: on the main menu anything but
	 *  Attack, Skills and Items; past it, Back, and B-592's target panel buttons (Weapon, Infusion, its Source and
	 *  Level keys). */
	static bool IsCornerHint(EPieMenuCategory Category, bool bAtMainMenu);

	/** Bind to the command menu subsystem; shows the menu at once if it is already open (turn 1 fires inside
	 *  InitializeCombat, before the HUD exists). Once per widget. */
	void Initialise();

	/** Unbind. Safe to call twice; NativeDestruct calls it too. */
	void Teardown();

	/** Press the row as a click would: its button goes to the subsystem's HandleSelection. Ignores a header, a
	 *  disabled row and an index past the shown rows. */
	void PressRow(int32 RowIndex);

	/** B-400b: the mouse is over the row. A per-actor target row in an open single-target picker highlights that
	 *  target (UCombatCommandMenuSubsystem::HighlightTarget), as hover or focus on the old pie menu's buttons does
	 *  (B-400); any other row does nothing. The rows aren't focusable (menu keys, B-391), so hover is the only hook. */
	void HoverRow(int32 RowIndex);

	/** B-400b (debug, specs): the actor a per-actor target row picks; null for any other row. */
	AActor *GetRowTarget(int32 RowIndex) const;

	/** B-582c (D-269): the lit row: the one W / S last moved to, else the highlighted target's row; INDEX_NONE only
	 *  when no row can be lit. A list opens on the row it was left on (Back), else its first. It draws violet. */
	int32 GetLitRow() const;
	/** B-582c: W (Direction < 0) / S (> 0): light the previous / next frame row (not a header, a greyed row or a corner
	 *  hint), wrapping. A target row also highlights its target, as hover. B-644 (D-281): the panel's shown chip lines
	 *  are rows of the same grid, above the rows (in a single-target pick, above the field's target): W / S move through
	 *  them; with no chip line shown a single-target pick's W / S mark the next target, as before (D-270). */
	void MoveLitRow(int32 Direction);
	/** B-644 (D-281): A (Direction < 0) / D (> 0): on a lit chip line the previous / next chip, wrapping, picked at once
	 *  (the weapon, element or level); on the field's target row, the previous / next target. */
	void MoveAcross(int32 Direction);
	/** B-582c: forward (E since D-281, was D): press the lit row as a click (a target row picks its target; in a
	 *  single-target pick, the marked target, whichever line is lit). Elsewhere, on a lit chip line, it steps down to
	 *  the rows (B-644, Q-644). False: nothing lit. */
	bool PressLitRow();
	/** B-644: the lit chip line (ETargetPanelChoice), INDEX_NONE when a frame row or the field is lit. */
	int32 GetLitChipLine() const { return LitChipLine; }

	/** B-592 (D-268): a click on a target panel chip (Line: ETargetPanelChoice). */
	void PressChip(int32 Line, int32 Index);
	/** B-644 (specs): a chip's button as built; null unbuilt or out of range. */
	UButton *GetChipButton(int32 Line, int32 Index) const;

	/** B-598b (Crown): a menu key the subsystem refused (UCombatCommandMenuSubsystem::PressMenuKey false). If it names a
	 *  greyed row here (Flee in a boss fight), that row's reason shows quietly in the panel's second line; no pop-up.
	 *  False: no greyed row takes this key. */
	bool ShowRefusalForKey(EPieMenuCategory Key);
	/** B-598b: the greyed command's reason now in the second line; empty when none. Cleared by the next move, press or
	 *  menu change. Debug, specs. */
	const FText &GetRefusal() const { return Refusal; }

	/** B-592 (D-268): the target panel as last shown (UCombatCommandMenuSubsystem::GetTargetPanel). Debug, specs. */
	const FTargetPanelView &GetPanel() const { return Panel; }

	/** Debug (wor.UI.Print): showing or not, the tab, the header, every row as shown and the corner hints. */
	FString GetCommandMenuString() const;

	bool IsShowing() const { return bShowing; }
	/** B-436g (D-260): the header ("Skills > Abilities", "Attack > choose a target"); empty on the main menu. */
	const FText &GetTitle() const { return Title; }
	/** Every row, frame row or corner hint, with its key for the device in use: "[G] Defend", "Attack". Debug, specs. */
	const TArray<FText> &GetRowLabels() const { return RowLabels; }
	/** B-436g (D-260): the tab; B-651: the actions only, "Act 1/1" (ActionPipsText::MakeActTabLine). */
	const FText &GetActionsLine() const { return ActionsLine; }

	/** B-582c (Crown, 2026-11-23): the lit row's and lit chip's fill and outline, in the acting character's colour
	 *  (ClassColors: a Caster's element, a Resonator's silver, a Generic's brown); the violet focus with no character. */
	const FLinearColor &GetSelectorFill() const { return SelectorFill; }
	const FLinearColor &GetSelectorOutline() const { return SelectorOutline; }
	/** B-582c: the Act tag's plate and text colours as drawn (debug, specs); transparent before the widget is built. */
	FLinearColor GetActTabFill() const;
	FLinearColor GetActTabTextColour() const;
	/** B-644b (specs): the durability tab's plate as drawn: the Act box's black panel; transparent before the widget is built. */
	FLinearColor GetDurabilityTabFill() const;
	/** B-582c: Accent darkened until white text on it reads well (about the old violet's contrast), and an outline that
	 *  shows on the dark panel (the pale crystal outline for a near-black colour such as Darkness). */
	static void MakeSelectorColours(const FLinearColor &Accent, FLinearColor &OutFill, FLinearColor &OutOutline);
	/** B-582c: Fighter's selector colours (its class / element colour through MakeSelectorColours); violet / cyan
	 *  without character data. The menu's lit row and Act tag, and the acting party card's frame. */
	static void GetSelectorColoursFor(const AActor *Fighter, FLinearColor &OutFill, FLinearColor &OutOutline);
	/** WCAG relative luminance of a linear colour (debug, specs: contrast checks). */
	static float GetRelativeLuminance(const FLinearColor &Colour);
	/** B-436g: the corner hints of this view, in row order. */
	const TArray<FBattleMenuHint> &GetHints() const { return Hints; }

	/** B-391c: the durability header's lines for the acting character ("AD 3 / 5", "WD 2 / 4"); empty for none. */
	const TArray<FText> &GetDurabilityLines() const { return DurabilityLines; }
	/** B-627 (specs): the durability sits in its own tab, in the same row as the Act tab. */
	bool IsDurabilityBesideActTab() const;
	/** B-627 (specs): a long title wraps inside the frame rather than running past it. */
	bool DoesTitleWrap() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleMenuReady(const TArray<FPieMenuButtonData> &Buttons);

	UFUNCTION()
	void HandleMenuClosed();

	UFUNCTION()
	void HandleCrystalDurabilityChanged(AActor *Actor, UObject *Holder, int32 NewDurability, int32 MaxDurability);

	UFUNCTION()
	void HandleCrystalBroken(AActor *Actor, UObject *Holder, FBrokenCrystalPayload Payload);

	/** B-391c: re-read the header for the menu's current actor (empty when none). */
	void RefreshDurability();

	/** B-436g: each row's key for the device in use, RowLabels and the corner hints, from Rows. */
	void RefreshKeys();

	UFUNCTION()
	void HandleTargetHighlighted(AActor *Actor, AActor *Target, int32 TargetCount);

	/** B-436g: the last input moved between keyboard and gamepad: the keys shown follow it. */
	void HandleInputMethodChanged(ECommonInputType InputType);

	void PushToWidgets();

	/** B-582c: a row W / S can light. */
	bool IsNavigableRow(int32 RowIndex) const;
	/** B-582c (D-270): a target name row (or its section header) in a single-target pick: not drawn; W / S / the pointer
	 *  mark the target on the field instead. wor.UI.Print tags it "field". */
	bool IsPickedOnField(int32 RowIndex) const;

	TArray<FPieMenuButtonData> Rows;
	/** B-582c: the row W / S or a target highlight last lit; kept through a rebuild of the same view (an infusion pick). */
	int32 LitRow = INDEX_NONE;
	/** B-582c QA: each list's lit row when it was left, by title and row count, so Back re-lights the row you came from. Target rows
	 *  aren't kept (the picker opens on its own target, B-582). Cleared when the menu closes (a new turn starts fresh). */
	TMap<FString, int32> LitRowByTitle;
	TArray<FText> RowLabels;
	/** B-436g: each row's key for the device in use (invalid: none). */
	TArray<FKey> RowKeys;
	TArray<FBattleMenuHint> Hints;
	FText Title;
	FText ActionsLine;
	/** B-582c: the selector colours for the acting character, set per menu open (a turn change re-opens the menu). */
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
	/** B-592 (D-268): the target step's panel, re-read on every broadcast. */
	FTargetPanelView Panel;
	/** B-598b: the greyed command's reason shown in SummaryText's line (ShowRefusal). */
	FText Refusal;
	/** B-598b: Row is a greyed corner hint with a reason: show it in the second line. False otherwise. */
	bool ShowRefusal(const FPieMenuButtonData &Row);
	/** B-592: chips per panel line (the most infusion sources a fighter can have, plus room). */
	static constexpr int32 MAX_CHIPS = 6;
	static constexpr int32 CHIP_LINES = 3; // ETargetPanelChoice: Weapon, Element, Level
	/** B-644 (D-281): the chip line W / S lit (ETargetPanelChoice); INDEX_NONE: a frame row or the field. */
	int32 LitChipLine = INDEX_NONE;
	/** B-644: Line's chips and its chosen one in Panel. */
	const TArray<FText> &GetChipChoices(int32 Line) const;
	int32 GetChipActive(int32 Line) const;
	/** B-644: the chip lines Panel shows, top to bottom. */
	TArray<int32> GetShownChipLines() const;

	UPROPERTY()
	TObjectPtr<UTextBlock> SummaryText;

	/** B-592: one line of chips per ETargetPanelChoice; CHIP_LINES x MAX_CHIPS buttons, line by line. */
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
