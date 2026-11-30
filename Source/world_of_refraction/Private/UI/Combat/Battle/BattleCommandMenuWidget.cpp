// BattleCommandMenuWidget.cpp

#include "UI/Combat/Battle/BattleCommandMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionPipsText.h"
#include "Combat/CombatPlayerController.h"
#include "Combat/WoRFightSubsystem.h"
#include "CommonInputSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Crystals/CrystalManager.h"
#include "GameFramework/Actor.h"
#include "Infusion/ClassColors.h"
#include "UI/Combat/Battle/BattleHUDButton.h"
#include "UI/Combat/Battle/BattleHUDCard.h"
#include "UI/Combat/Battle/BattleHUDView.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/WoRKeyHintText.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "BattleCommandMenu"

namespace BattleCommandMenuStyle
{
	// TODO: tune in PIE against refine_final/11 and 12 (placeholder until the CommonUI screens, D-024). Slate units,
	// DPI-scaled. Colours are the menus' (WoRMenuStyle).
	/** D-260: the frame is exactly the full party card's width (BattleCardStyle, shared with the hub and trial). */
	constexpr float FrameWidth = BattleCardStyle::CardWidth + 2.0f * BattleCardStyle::CardPadding;
	constexpr float FramePadding = 6.0f;
	constexpr float FrameOutline = 1.0f;
	constexpr float RowGap = 3.0f;
	constexpr float RowPaddingX = 8.0f;
	constexpr float RowPaddingY = 5.0f;
	/** A cut corner drawn as a rounded one (the pictures cut the top-left corner of the tab and each row). */
	constexpr float CornerRadius = 6.0f;
	constexpr float KeyCapSize = 22.0f;
	constexpr float KeyCapOutline = 1.5f;
	constexpr float IconSize = 20.0f;
	constexpr float InnerGap = 8.0f;
	/** The rows scroll past this height, a scroll bar showing (a long item or target list). B-436g QA: 420 cut the 12th
	 *  item; 600 holds 16 one-line rows and still clears the top-left at 720p (the turn order is top right). */
	constexpr float MaxListHeight = 600.0f;
	constexpr float HintGap = 6.0f;
	// B-592 (refine_v4): the target panel's summary and chip lines.
	constexpr float PanelLineGap = 6.0f;
	constexpr float ChipPaddingY = 2.5f;
	constexpr float ChipLineIndent = 4.0f;
	/** B-436g QA: the corner hints sit on a dark plate in the frame's style, so they read on a bright floor. */
	constexpr float HintPlatePadding = 8.0f;
	constexpr int32 TabFontSize = 20; // B-436g QA: the drawing's tab is as tall as a row; 14 read small
	constexpr int32 HeaderFontSize = 13;
	constexpr int32 RowFontSize = 17;
	constexpr int32 KeyFontSize = 12;
	constexpr int32 SmallFontSize = 11;
	constexpr int32 HintFontSize = 15;
	const FLinearColor TabColor = FLinearColor::FromSRGBColor(FColor(30, 24, 46));
	const FLinearColor DurabilityColor(0.85f, 0.85f, 0.7f); // B-391c
	// shortcut: the face-button colours repeat WoRKeyHintText.cpp's (private there), share them when the menus' caps do.
	const FLinearColor FaceAColor = FLinearColor::FromSRGBColor(FColor(108, 203, 95));
	const FLinearColor FaceBColor = FLinearColor::FromSRGBColor(FColor(235, 87, 87));
	const FLinearColor FaceXColor = FLinearColor::FromSRGBColor(FColor(91, 141, 239));
	const FLinearColor FaceYColor = FLinearColor::FromSRGBColor(FColor(242, 201, 76));
	/** B-582c: the selector fill's luminance cap, about the old violet focus's (#5B3A99): white text on it reads ~8:1. */
	constexpr float MaxSelectorFillLuminance = 0.08f;
	/** B-582c: an accent darker than this vanishes as an outline on the dark panel (Darkness): the pale outline instead. */
	constexpr float MinSelectorOutlineLuminance = 0.05f;
	/** B-582c: a greyed main-menu row's key chip, dimmed with the row. TODO: tune in PIE */
	constexpr float GreyedKeyCapOpacity = 0.45f;
}

namespace BattleCommandMenuBuild
{
	using namespace BattleCommandMenuStyle;

	/** A rounded top-left corner, the rest square: the pictures' cut corner. */
	FVector4 CutCorner() { return FVector4(CornerRadius, 0.0f, 0.0f, 0.0f); }

	/** The short name the pictures use: A / B / X / Y, LB / RB, the D-pad and stick by name; a keyboard key as UE names it. */
	FText ShortKeyName(const FKey &Key)
	{
		if (Key == EKeys::Gamepad_FaceButton_Bottom) return INVTEXT("A");
		if (Key == EKeys::Gamepad_FaceButton_Right) return INVTEXT("B");
		if (Key == EKeys::Gamepad_FaceButton_Left) return INVTEXT("X");
		if (Key == EKeys::Gamepad_FaceButton_Top) return INVTEXT("Y");
		if (Key == EKeys::Gamepad_LeftShoulder) return INVTEXT("LB");
		if (Key == EKeys::Gamepad_RightShoulder) return INVTEXT("RB");
		if (Key == EKeys::Gamepad_LeftThumbstick) return INVTEXT("L3");
		if (Key == EKeys::Gamepad_DPad_Down) return LOCTEXT("DPadDown", "D-pad down");
		if (Key == EKeys::Gamepad_DPad_Right) return LOCTEXT("DPadRight", "D-pad right");
		if (Key == EKeys::Gamepad_DPad_Up) return LOCTEXT("DPadUp", "D-pad up"); // B-588: Position
		if (Key == EKeys::BackSpace) return LOCTEXT("Backspace", "Backspace"); // as the other menus' hints (WoRKeyHintText)
		return Key.GetDisplayName(/*bLongDisplayName=*/false);
	}

	/** A face button's letter in its colour; any other key in the text colour. */
	FLinearColor KeyTextColor(const FKey &Key)
	{
		if (Key == EKeys::Gamepad_FaceButton_Bottom) return FaceAColor;
		if (Key == EKeys::Gamepad_FaceButton_Right) return FaceBColor;
		if (Key == EKeys::Gamepad_FaceButton_Left) return FaceXColor;
		if (Key == EKeys::Gamepad_FaceButton_Top) return FaceYColor;
		return WoRMenuStyle::TextColor;
	}

	/** A face button: a ring in its colour (the pictures' A / X / Y); any other key: a framed cap. */
	const FSlateBrush &KeyCapBrush(const FKey &Key)
	{
		static const FSlateRoundedBoxBrush Framed(WoRMenuStyle::PanelColor, CornerRadius * 0.5f, WoRMenuStyle::DimColor, FrameOutline);
		static const FSlateRoundedBoxBrush RingA(FLinearColor::Transparent, KeyCapSize * 0.5f, FaceAColor, KeyCapOutline);
		static const FSlateRoundedBoxBrush RingB(FLinearColor::Transparent, KeyCapSize * 0.5f, FaceBColor, KeyCapOutline);
		static const FSlateRoundedBoxBrush RingX(FLinearColor::Transparent, KeyCapSize * 0.5f, FaceXColor, KeyCapOutline);
		static const FSlateRoundedBoxBrush RingY(FLinearColor::Transparent, KeyCapSize * 0.5f, FaceYColor, KeyCapOutline);
		if (Key == EKeys::Gamepad_FaceButton_Bottom) return RingA;
		if (Key == EKeys::Gamepad_FaceButton_Right) return RingB;
		if (Key == EKeys::Gamepad_FaceButton_Left) return RingX;
		if (Key == EKeys::Gamepad_FaceButton_Top) return RingY;
		return Framed;
	}

	/** A small row at the foot of the list, no plate: the infusion controls and a section header ("Allies"). */
	bool IsFooterRow(EPieMenuCategory Category)
	{
		return Category == EPieMenuCategory::CycleLevel || Category == EPieMenuCategory::CycleSource ||
			   Category == EPieMenuCategory::SectionHeader;
	}

	/** The row's words: the infusion level row says what it is (refine_final/12: "Infusion: Weapon crystal Lv 1"). */
	FText RowName(const FPieMenuButtonData &Row)
	{
		return Row.Category == EPieMenuCategory::CycleLevel ? FText::Format(LOCTEXT("InfusionRow", "Infusion: {0}"), Row.DisplayName)
															: Row.DisplayName;
	}

	/** The row's look: plate, the selector colour on hover and when lit (B-582c: the acting character's colour, Fill /
	 *  Outline; was violet); a footer row has none. */
	FButtonStyle RowStyle(bool bHighlighted, bool bFooter, const FLinearColor &Fill = WoRMenuStyle::FocusColor,
						  const FLinearColor &Outline = WoRMenuStyle::CyanColor)
	{
		static const FSlateRoundedBoxBrush Plate(WoRMenuStyle::PlateColor, CutCorner());
		static const FSlateRoundedBoxBrush Hover(WoRMenuStyle::HoverColor, CutCorner());
		static const FSlateNoResource None;
		const FSlateRoundedBoxBrush Focus(Fill, CutCorner(), Outline, FrameOutline);
		const FSlateBrush &Normal = bFooter ? static_cast<const FSlateBrush &>(None) : bHighlighted ? Focus : Plate;
		FButtonStyle Style;
		Style.SetNormal(Normal).SetHovered(bFooter ? Hover : Focus).SetPressed(Focus).SetDisabled(Normal);
		Style.SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
		return Style;
	}

	UTextBlock *MakeText(UWidgetTree *Tree, int32 Size, const FLinearColor &Color, bool bBold = false)
	{
		UTextBlock *Text = WoRMenuStyle::MakeText(Tree, Size, Color, bBold);
		Text->SetVisibility(ESlateVisibility::HitTestInvisible); // a click lands on the row's button
		return Text;
	}
}

void UBattleMenuRowRelay::HandleClicked()
{
	if (UBattleCommandMenuWidget *Owner = Menu.Get())
	{
		if (ChipLine != INDEX_NONE)
		{
			Owner->PressChip(ChipLine, RowIndex); // B-592
			return;
		}
		Owner->PressRow(RowIndex);
	}
}

void UBattleMenuRowRelay::HandleHovered()
{
	if (UBattleCommandMenuWidget *Owner = Menu.Get())
	{
		Owner->HoverRow(RowIndex);
	}
}

// ========================================
// B-436g: THE CORNER HINTS
// ========================================

void UBattleMenuHintsWidget::SetHints(UBattleCommandMenuWidget *Menu, const TArray<FBattleMenuHint> &InHints)
{
	Owner = Menu;
	Hints = InHints;
	PushToWidgets();
}

void UBattleMenuHintsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	PushToWidgets();
}

TSharedRef<SWidget> UBattleMenuHintsWidget::RebuildWidget()
{
	using namespace BattleCommandMenuStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		ClearFlags(RF_Transactional); // TransBuffer rule, as the menu
		// B-436g QA: a dark plate in the frame's style behind the hints, so they read on any floor.
		static const FSlateRoundedBoxBrush PlateBrush(WoRMenuStyle::PanelColor, BattleCommandMenuBuild::CutCorner(), WoRMenuStyle::OffColor, FrameOutline);
		UBorder *Plate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HintsPlate"));
		Plate->SetBrush(PlateBrush);
		Plate->SetPadding(FMargin(HintPlatePadding));
		Plate->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WidgetTree->RootWidget = Plate;
		UVerticalBox *Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Hints"));
		Column->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Plate->SetContent(Column);
		for (int32 Index = 0; Index < MAX_HINTS; ++Index)
		{
			UButton *Button = WidgetTree->ConstructWidget<UBattleHUDButton>(UBattleHUDButton::StaticClass());
			Button->SetStyle(BattleCommandMenuBuild::RowStyle(false, /*bFooter=*/true));
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			// The key as the rows draw it: a ring in a face button's colour, else a framed cap (PushToWidgets).
			UBorder *Cap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Cap->SetHorizontalAlignment(HAlign_Center);
			Cap->SetVerticalAlignment(VAlign_Center);
			Cap->SetPadding(FMargin(RowPaddingY, 0.0f));
			Cap->SetVisibility(ESlateVisibility::HitTestInvisible);
			UTextBlock *Key = BattleCommandMenuBuild::MakeText(WidgetTree, KeyFontSize, WoRMenuStyle::TextColor, /*bBold=*/true);
			Cap->SetContent(Key);
			USizeBox *CapSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			CapSize->SetHeightOverride(KeyCapSize);
			CapSize->SetMinDesiredWidth(KeyCapSize);
			CapSize->AddChild(Cap);
			UTextBlock *Label = BattleCommandMenuBuild::MakeText(WidgetTree, HintFontSize, WoRMenuStyle::TextColor, /*bBold=*/true);
			WoRMenuStyle::AddToRow(Line, CapSize, FMargin(0.0f, 0.0f, InnerGap, 0.0f));
			WoRMenuStyle::AddToRow(Line, Label);
			Button->AddChild(Line);
			WoRMenuStyle::AddToColumn(Column, Button, FMargin(0.0f, HintGap * 0.5f))->SetHorizontalAlignment(HAlign_Right);
			UBattleMenuRowRelay *Relay = NewObject<UBattleMenuRowRelay>(this);
			Button->OnClicked.AddDynamic(Relay, &UBattleMenuRowRelay::HandleClicked);
			Buttons.Add(Button);
			KeyCaps.Add(Cap);
			KeyTexts.Add(Key);
			LabelTexts.Add(Label);
			Relays.Add(Relay);
		}
	}
	return Super::RebuildWidget();
}

void UBattleMenuHintsWidget::PushToWidgets()
{
	SetVisibility(Hints.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		UButton *Button = Buttons[Index];
		if (!Button || !KeyCaps[Index] || !KeyTexts[Index] || !LabelTexts[Index] || !Relays[Index])
		{
			continue;
		}
		if (!Hints.IsValidIndex(Index))
		{
			Button->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const FBattleMenuHint &Hint = Hints[Index];
		Relays[Index]->Menu = Owner;
		Relays[Index]->RowIndex = Hint.RowIndex;
		KeyTexts[Index]->SetText(Hint.Key);
		KeyTexts[Index]->SetColorAndOpacity(FSlateColor(BattleCommandMenuBuild::KeyTextColor(Hint.KeyId)));
		KeyCaps[Index]->SetBrush(BattleCommandMenuBuild::KeyCapBrush(Hint.KeyId));
		WoRMenuStyle::SetShown(KeyCaps[Index]->GetParent(), !Hint.Key.IsEmpty());
		LabelTexts[Index]->SetText(Hint.Label);
		LabelTexts[Index]->SetColorAndOpacity(FSlateColor(Hint.bEnabled ? WoRMenuStyle::TextColor : WoRMenuStyle::OffColor));
		// B-598b: a greyed hint stays clickable, so a click says why in the panel's second line (PressRow); no tooltip.
		Button->SetVisibility(ESlateVisibility::Visible);
	}
}

// ========================================
// LIFECYCLE
// ========================================

void UBattleCommandMenuWidget::Initialise()
{
	if (bBound)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleCommandMenu] Initialise called twice; ignoring"));
		return;
	}
	ClearFlags(RF_Transactional); // TransBuffer rule, as the old menu

	UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this);
	if (!Menu)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleCommandMenu] No command menu subsystem: the menu stays empty"));
		return;
	}
	BoundMenu = Menu;
	Menu->OnCommandMenuReady.AddDynamic(this, &UBattleCommandMenuWidget::HandleMenuReady);
	Menu->OnCommandMenuClosed.AddDynamic(this, &UBattleCommandMenuWidget::HandleMenuClosed);
	Menu->OnTargetHighlighted.AddDynamic(this, &UBattleCommandMenuWidget::HandleTargetHighlighted); // B-436g: its row turns violet
	// B-436g: the keys shown follow the device in use (none headless: the keyboard's).
	if (UCommonInputSubsystem *Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		BoundInput = Input;
		InputChangedHandle = Input->OnInputMethodChangedNative.AddUObject(this, &UBattleCommandMenuWidget::HandleInputMethodChanged);
	}
	// B-391c: the durability header follows per-cast wear and breaks, as the old header (a run-wide service; the weak
	// pointer is only for the unbind).
	if (UGameInstance *GameInstance = GetGameInstance())
	{
		if (UCrystalManager *Crystals = GameInstance->GetSubsystem<UCrystalManager>())
		{
			BoundCrystals = Crystals;
			Crystals->OnCrystalDurabilityChanged.AddDynamic(this, &UBattleCommandMenuWidget::HandleCrystalDurabilityChanged);
			Crystals->OnCrystalBroken.AddDynamic(this, &UBattleCommandMenuWidget::HandleCrystalBroken);
		}
	}
	bBound = true;

	// Replay: the first player turn opens the menu inside InitializeCombat, before the HUD is built.
	if (Menu->IsOpen())
	{
		Menu->RefreshMenu();
	}
}

void UBattleCommandMenuWidget::Teardown()
{
	if (!bBound)
	{
		return;
	}
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get())
	{
		Menu->OnCommandMenuReady.RemoveDynamic(this, &UBattleCommandMenuWidget::HandleMenuReady);
		Menu->OnCommandMenuClosed.RemoveDynamic(this, &UBattleCommandMenuWidget::HandleMenuClosed);
		Menu->OnTargetHighlighted.RemoveDynamic(this, &UBattleCommandMenuWidget::HandleTargetHighlighted);
	}
	BoundMenu.Reset();
	if (UCommonInputSubsystem *Input = BoundInput.Get())
	{
		Input->OnInputMethodChangedNative.Remove(InputChangedHandle);
	}
	BoundInput.Reset();
	InputChangedHandle.Reset();
	if (UCrystalManager *Crystals = BoundCrystals.Get())
	{
		Crystals->OnCrystalDurabilityChanged.RemoveDynamic(this, &UBattleCommandMenuWidget::HandleCrystalDurabilityChanged);
		Crystals->OnCrystalBroken.RemoveDynamic(this, &UBattleCommandMenuWidget::HandleCrystalBroken);
	}
	BoundCrystals.Reset();
	bBound = false;
}

void UBattleCommandMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	PushToWidgets();
}

void UBattleCommandMenuWidget::NativeDestruct()
{
	Teardown();
	Super::NativeDestruct();
}

TSharedRef<SWidget> UBattleCommandMenuWidget::RebuildWidget()
{
	using namespace BattleCommandMenuStyle;
	using BattleCommandMenuBuild::MakeText;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		// B-436g (D-260): the Act tab on the frame's top edge, then the frame, exactly the full card's width.
		UVerticalBox *Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Menu"));
		Column->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WidgetTree->RootWidget = Column;

		static const FSlateRoundedBoxBrush TabBrush(TabColor, BattleCommandMenuBuild::CutCorner(), WoRMenuStyle::CyanColor, FrameOutline);
		UBorder *Tab = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ActTab"));
		Tab->SetBrush(TabBrush);
		Tab->SetPadding(FMargin(RowPaddingX * 1.5f, RowPaddingY));
		Tab->SetVisibility(ESlateVisibility::HitTestInvisible);
		TabText = MakeText(WidgetTree, TabFontSize, WoRMenuStyle::CyanColor, /*bBold=*/true);
		Tab->SetContent(TabText);
		// B-627 (Crown: "a seperate box next to act so it looks like a seond tab"): the durability in its own tab, Act's
		// height, smaller text; B-644b: on the Act box's black panel.
		UHorizontalBox *Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Tabs"));
		Tabs->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WoRMenuStyle::AddToRow(Tabs, Tab, FMargin(0.0f, 0.0f, RowGap, 0.0f))->SetVerticalAlignment(VAlign_Fill);
		UBorder *DurabilityTab = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DurabilityTab"));
		// B-644b (Crown: the tan plate looked wrong): the Act box's black panel and quiet outline, never the selector's colour.
		static const FSlateRoundedBoxBrush DurabilityBrush(WoRMenuStyle::PanelColor, BattleCommandMenuBuild::CutCorner(), WoRMenuStyle::OffColor, FrameOutline);
		DurabilityTab->SetBrush(DurabilityBrush);
		DurabilityTab->SetPadding(FMargin(RowPaddingX * 1.5f, RowPaddingY));
		DurabilityTab->SetVerticalAlignment(VAlign_Center);
		DurabilityTab->SetVisibility(ESlateVisibility::HitTestInvisible);
		DurabilityText = MakeText(WidgetTree, SmallFontSize, DurabilityColor);
		DurabilityTab->SetContent(DurabilityText);
		WoRMenuStyle::AddToRow(Tabs, DurabilityTab)->SetVerticalAlignment(VAlign_Fill);
		WoRMenuStyle::AddToColumn(Column, Tabs)->SetHorizontalAlignment(HAlign_Left);

		static const FSlateRoundedBoxBrush FrameBrush(WoRMenuStyle::PanelColor, 0.0f, WoRMenuStyle::OffColor, FrameOutline);
		UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
		Frame->SetBrush(FrameBrush);
		Frame->SetPadding(FMargin(FramePadding));
		Frame->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		UVerticalBox *Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Body"));
		Frame->SetContent(Body);
		WoRMenuStyle::AddToColumn(Column, WoRMenuStyle::MakeSized(WidgetTree, FrameWidth, 0.0f, Frame))->SetHorizontalAlignment(HAlign_Left);

		// The header past the main menu ("Skills > Abilities"), a rule under it.
		UVerticalBox *Header = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Header"));
		TitleText = MakeText(WidgetTree, HeaderFontSize, WoRMenuStyle::DimColor, /*bBold=*/true);
		TitleText->SetAutoWrapText(true); // B-627: a long name wraps inside the frame, never past it
		WoRMenuStyle::AddToColumn(Header, TitleText, FMargin(RowPaddingX, RowPaddingY * 0.5f));
		UBorder *Rule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Rule->SetBrushColor(WoRMenuStyle::TrackColor);
		USizeBox *RuleHeight = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		RuleHeight->SetHeightOverride(FrameOutline);
		RuleHeight->AddChild(Rule);
		WoRMenuStyle::AddToColumn(Header, RuleHeight, FMargin(0.0f, 0.0f, 0.0f, RowGap * 2.0f));
		Header->SetVisibility(ESlateVisibility::HitTestInvisible);
		WoRMenuStyle::AddToColumn(Body, Header);
		HeaderBlock = Header;

		// B-592 (D-268, refine_v4): the target panel, the summary line or one line of chips per open choice.
		SummaryText = MakeText(WidgetTree, HeaderFontSize, WoRMenuStyle::DimColor, /*bBold=*/true);
		WoRMenuStyle::AddToColumn(Body, SummaryText, FMargin(RowPaddingX, 0.0f, RowPaddingX, PanelLineGap));
		for (int32 Line = 0; Line < CHIP_LINES; ++Line)
		{
			UHorizontalBox *Chips = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Chips->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			for (int32 Index = 0; Index < MAX_CHIPS; ++Index)
			{
				UButton *Chip = WidgetTree->ConstructWidget<UBattleHUDButton>(UBattleHUDButton::StaticClass());
				Chip->SetStyle(BattleCommandMenuBuild::RowStyle(false, false));
				UTextBlock *Word = MakeText(WidgetTree, HeaderFontSize, WoRMenuStyle::TextColor, /*bBold=*/true);
				Chip->AddChild(Word);
				if (UButtonSlot *Inner = Cast<UButtonSlot>(Word->Slot))
				{
					Inner->SetPadding(FMargin(RowPaddingX, ChipPaddingY));
				}
				WoRMenuStyle::AddToRow(Chips, Chip, FMargin(0.0f, 0.0f, RowGap, 0.0f));
				UBattleMenuRowRelay *Relay = NewObject<UBattleMenuRowRelay>(this);
				Relay->Menu = this;
				Relay->ChipLine = Line;
				Relay->RowIndex = Index;
				Chip->OnClicked.AddDynamic(Relay, &UBattleMenuRowRelay::HandleClicked);
				ChipButtons.Add(Chip);
				ChipTexts.Add(Word);
				ChipRelays.Add(Relay);
			}
			WoRMenuStyle::AddToColumn(Body, Chips, FMargin(ChipLineIndent, 0.0f, 0.0f, PanelLineGap));
			ChipLines.Add(Chips);
		}

		UScrollBox *Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Rows"));
		Scroll->SetScrollBarVisibility(ESlateVisibility::Visible); // B-436g QA: a cut-off row must look scrollable
		USizeBox *ListHeight = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ListHeight->SetMaxDesiredHeight(MaxListHeight);
		ListHeight->AddChild(Scroll);
		WoRMenuStyle::AddToColumn(Body, ListHeight);

		for (int32 Index = 0; Index < MAX_ROWS; ++Index)
		{
			UButton *Button = WidgetTree->ConstructWidget<UBattleHUDButton>(UBattleHUDButton::StaticClass());
			Button->SetStyle(BattleCommandMenuBuild::RowStyle(false, false));
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

			// The key: a ring in a face button's colour, else a framed cap.
			UBorder *Cap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Cap->SetHorizontalAlignment(HAlign_Center);
			Cap->SetVerticalAlignment(VAlign_Center);
			Cap->SetPadding(FMargin(0.0f));
			Cap->SetVisibility(ESlateVisibility::HitTestInvisible);
			UTextBlock *KeyText = MakeText(WidgetTree, KeyFontSize, WoRMenuStyle::TextColor, /*bBold=*/true);
			Cap->SetContent(KeyText);
			USizeBox *CapSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			CapSize->SetHeightOverride(KeyCapSize);
			CapSize->SetMinDesiredWidth(KeyCapSize); // a ring is round; "Backspace" widens its cap
			CapSize->AddChild(Cap);
			WoRMenuStyle::AddToRow(Line, CapSize, FMargin(0.0f, 0.0f, InnerGap, 0.0f));

			UImage *Icon = WoRMenuStyle::MakeIcon(WidgetTree, IconSize);
			WoRMenuStyle::AddToRow(Line, Icon, FMargin(0.0f, 0.0f, InnerGap, 0.0f));

			// The name, wrapping rather than overflowing, and a greyed row's reason under it.
			UVerticalBox *Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Words->SetVisibility(ESlateVisibility::HitTestInvisible);
			UTextBlock *Label = MakeText(WidgetTree, RowFontSize, WoRMenuStyle::TextColor, /*bBold=*/true);
			Label->SetAutoWrapText(true);
			UTextBlock *Reason = MakeText(WidgetTree, SmallFontSize, WoRMenuStyle::WarnColor);
			Reason->SetAutoWrapText(true);
			WoRMenuStyle::AddToColumn(Words, Label);
			WoRMenuStyle::AddToColumn(Words, Reason);
			WoRMenuStyle::AddToRow(Line, Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

			UTextBlock *Quantity = MakeText(WidgetTree, HeaderFontSize, WoRMenuStyle::DimColor, /*bBold=*/true);
			WoRMenuStyle::AddToRow(Line, Quantity, FMargin(InnerGap, 0.0f, 0.0f, 0.0f));
			UTextBlock *Cost = MakeText(WidgetTree, HeaderFontSize, WoRMenuStyle::CyanColor);
			WoRMenuStyle::AddToRow(Line, Cost, FMargin(InnerGap, 0.0f, 0.0f, 0.0f));

			Button->AddChild(Line);
			if (UButtonSlot *Inner = Cast<UButtonSlot>(Line->Slot))
			{
				Inner->SetPadding(FMargin(RowPaddingX, RowPaddingY));
				Inner->SetHorizontalAlignment(HAlign_Fill);
			}
			if (UScrollBoxSlot *RowSlot = Cast<UScrollBoxSlot>(Scroll->AddChild(Button)))
			{
				RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, RowGap));
				RowSlot->SetHorizontalAlignment(HAlign_Fill);
			}
			UBattleMenuRowRelay *Relay = NewObject<UBattleMenuRowRelay>(this);
			Relay->RowIndex = Index;
			Relay->Menu = this;
			Button->OnClicked.AddDynamic(Relay, &UBattleMenuRowRelay::HandleClicked);
			Button->OnHovered.AddDynamic(Relay, &UBattleMenuRowRelay::HandleHovered); // B-400b
			RowButtons.Add(Button);
			RowKeyCaps.Add(Cap);
			RowKeyTexts.Add(KeyText);
			RowIcons.Add(Icon);
			RowTexts.Add(Label);
			RowReasonTexts.Add(Reason);
			RowQuantityTexts.Add(Quantity);
			RowCostTexts.Add(Cost);
			RowRelays.Add(Relay);
		}
	}
	return Super::RebuildWidget();
}

// ========================================
// STATE (plain data; runs unbuilt)
// ========================================

void UBattleCommandMenuWidget::HandleMenuReady(const TArray<FPieMenuButtonData> &Buttons)
{
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	bAtMainMenu = Menu && Menu->IsAtMainMenu();
	Refusal = FText::GetEmpty(); // B-598b: a new or refreshed view drops the last greyed command's reason
	const bool bPanelWasShown = Panel.bShown;
	const ETargetPanelLine WasOpen = Panel.Open;
	Panel = Menu ? Menu->GetTargetPanel() : FTargetPanelView(); // B-592: before RefreshKeys (the infusion hints follow it)
	// B-644 (D-281): a line that opens is lit at once, so A / D work on it; a pick on it keeps it lit.
	const TArray<int32> ChipLinesShown = GetShownChipLines();
	if (!Panel.bShown || !bPanelWasShown || Panel.Open != WasOpen)
	{
		LitChipLine = ChipLinesShown.IsEmpty() ? INDEX_NONE : ChipLinesShown[0];
	}
	else if (!ChipLinesShown.Contains(LitChipLine))
	{
		LitChipLine = INDEX_NONE;
	}
	if (Panel.Elements.Num() > MAX_CHIPS)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleCommandMenu] %d infusion sources but %d chips: the rest are not shown"), Panel.Elements.Num(), MAX_CHIPS);
	}
	// B-582c: the same view rebuilt (an infusion pick, the main menu refreshed) keeps its lit row. A new one takes the
	// row it was left on (QA: Back re-lights the row you came from), else its first (below).
	const FText NewTitle = Menu ? Menu->GetViewTitle() : FText::GetEmpty();
	if (!NewTitle.EqualTo(Title) || Buttons.Num() != Rows.Num() || !bShowing)
	{
		const auto ViewKey = [](const FText &ViewTitle, int32 RowCount)
		{ return FString::Printf(TEXT("%s#%d"), *ViewTitle.ToString(), FMath::Min(RowCount, MAX_ROWS)); };
		const int32 Leaving = bShowing ? GetLitRow() : INDEX_NONE;
		if (Leaving != INDEX_NONE && !GetRowTarget(Leaving))
		{
			LitRowByTitle.Add(ViewKey(Title, Rows.Num()), Leaving);
		}
		const int32 *Left = LitRowByTitle.Find(ViewKey(NewTitle, Buttons.Num()));
		LitRow = Left ? *Left : INDEX_NONE;
	}
	Rows = Buttons;
	if (Rows.Num() > MAX_ROWS)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleCommandMenu] %d buttons but %d rows: the rest are not shown"), Rows.Num(), MAX_ROWS);
		Rows.SetNum(MAX_ROWS);
	}
	RefreshKeys();
	RefreshSelectorColours();
	// D-260: no "Your turn" title; past the main menu the header says where you are.
	Title = Menu ? Menu->GetViewTitle() : FText::GetEmpty();
	RefreshDurability(); // B-391c: per menu open, as the old header
	bShowing = true;
	// B-582c QA: something is always lit, so D works at once (a new turn: the first row).
	for (int32 Index = 0; GetLitRow() == INDEX_NONE && Index < Rows.Num(); ++Index)
	{
		LitRow = IsNavigableRow(Index) ? Index : INDEX_NONE;
	}
	RefreshActionsLine();
	PushToWidgets();
}

void UBattleCommandMenuWidget::HandleMenuClosed()
{
	Rows.Reset();
	LitRow = INDEX_NONE;
	LitRowByTitle.Reset();
	RowLabels.Reset();
	RowKeys.Reset();
	Hints.Reset();
	Title = FText::GetEmpty();
	DurabilityLines.Reset();
	Panel = FTargetPanelView();
	LitChipLine = INDEX_NONE;
	Refusal = FText::GetEmpty();
	bShowing = false;
	PushToWidgets();
}

bool UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory Category, bool bAtMainMenu)
{
	if (bAtMainMenu)
	{
		return Category != EPieMenuCategory::Attack && Category != EPieMenuCategory::Skills && Category != EPieMenuCategory::Items;
	}
	// B-592 (D-268): the target panel's buttons and the infusion keys are hints; the chips show the choices.
	return Category == EPieMenuCategory::Back || Category == EPieMenuCategory::TargetPanelWeapon ||
		   Category == EPieMenuCategory::TargetPanelInfusion || Category == EPieMenuCategory::CycleLevel ||
		   Category == EPieMenuCategory::CycleSource;
}

void UBattleCommandMenuWidget::RefreshKeys()
{
	TArray<EPieMenuCategory> Categories;
	TArray<bool> Enabled;
	for (const FPieMenuButtonData &Row : Rows)
	{
		// B-582c (Crown): Attack, Skills and Items keep their key chip when greyed (greyed with the row), so 1 / 2 / 3 stay put.
		const bool bMainRow = bAtMainMenu && (Row.Category == EPieMenuCategory::Attack || Row.Category == EPieMenuCategory::Skills ||
											  Row.Category == EPieMenuCategory::Items);
		Categories.Add(Row.Category);
		Enabled.Add((Row.bEnabled || bMainRow) && Row.Category != EPieMenuCategory::SectionHeader);
	}
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	const TArray<int32> KeyForRow = BattleHUDView::AssignMenuKeys(Categories, Enabled, bAtMainMenu,
																  Menu && Menu->IsPositionPickerOpen()); // B-588
	const TArray<FCombatMenuKey> &Keys = ACombatPlayerController::GetMenuKeys();
	const bool bGamepad = WoRKeyHints::IsGamepad(this); // the device in use only (D-258)

	RowKeys.Reset();
	RowLabels.Reset();
	Hints.Reset();
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FPieMenuButtonData &Row = Rows[Index];
		const FCombatMenuKey *Key = Keys.IsValidIndex(KeyForRow[Index]) ? &Keys[KeyForRow[Index]] : nullptr;
		const FKey Shown = Key ? (bGamepad ? Key->Gamepad : Key->Keyboard) : FKey();
		const FText KeyName = Shown.IsValid() ? BattleCommandMenuBuild::ShortKeyName(Shown) : FText::GetEmpty();
		const FText Name = BattleCommandMenuBuild::RowName(Row);
		const FText Reason = Row.bEnabled ? FText::GetEmpty() : Row.Description; // only a greyed row says why
		const FText Named = Reason.IsEmpty() ? Name : FText::Format(LOCTEXT("RowWithReason", "{0}  ({1})"), Name, Reason);
		RowKeys.Add(Shown);
		RowLabels.Add(KeyName.IsEmpty() ? Named : FText::Format(LOCTEXT("RowWithKey", "[{0}] {1}"), KeyName, Named));
		// B-592 (D-268): the infusion keys' hints only while the infusion line is open (refine_v4/3, 5).
		const bool bInfusionKey = Row.Category == EPieMenuCategory::CycleLevel || Row.Category == EPieMenuCategory::CycleSource;
		if (IsCornerHint(Row.Category, bAtMainMenu) && (!bInfusionKey || Panel.Open == ETargetPanelLine::Infusion))
		{
			FBattleMenuHint &Hint = Hints.AddDefaulted_GetRef();
			Hint.Key = KeyName;
			Hint.KeyId = Shown;
			Hint.Label = Row.Category == EPieMenuCategory::CycleLevel	 ? LOCTEXT("HintLevel", "Level")
						 : Row.Category == EPieMenuCategory::CycleSource ? LOCTEXT("HintElement", "Element")
																		 : Name;
			Hint.RowIndex = Index;
			Hint.bEnabled = Row.bEnabled;
		}
	}
}

void UBattleCommandMenuWidget::RefreshActionsLine()
{
	// D-260: the pips live on the menu's tab now, for whoever the menu is open for (D-259's rules, MakeCardActionsLine).
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	const AActor *Acting = Menu ? Menu->GetCurrentActor() : nullptr;
	const UCharacterDataComponent *Data = Acting ? Acting->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	// B-645 (D-282): have / max, the Skills and Utility limits, and the Action Stone in hand's countdown.
	int32 StoneEveryTurns = 0;
	FCrystalId Stone;
	if (Data && Data->GetActionStoneInHand(Stone))
	{
		StoneEveryTurns = CrystalEffectTable::GetActionStoneGain(Stone.Tier).EveryTurns;
	}
	ActionsLine = Data ? ActionPipsText::MakeActTabLine(Data->CurrentActions, Data->GetMaxActions(), Data->GetTurnActionUse(),
														 Data->ActionStoneTurnsCounted, StoneEveryTurns)
					   : FText::GetEmpty();
	if (TabText)
	{
		TabText->SetText(ActionsLine);
		WoRMenuStyle::SetShown(TabText->GetParent(), !ActionsLine.IsEmpty());
	}
}

UBattleMenuHintsWidget *UBattleCommandMenuWidget::GetHintsWidget()
{
	if (!HintsWidget)
	{
		HintsWidget = CreateWidget<UBattleMenuHintsWidget>(this, UBattleMenuHintsWidget::StaticClass());
		if (HintsWidget)
		{
			HintsWidget->SetHints(this, bShowing ? Hints : TArray<FBattleMenuHint>());
		}
		else
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[BattleCommandMenu] Could not make the corner hints widget: Defend, Flee, End Turn and Back have no hints"));
		}
	}
	return HintsWidget;
}

void UBattleCommandMenuWidget::HandleTargetHighlighted(AActor *Actor, AActor *Target, int32 TargetCount)
{
	if (bShowing)
	{
		// B-582c: a new highlight (hover, W / S, the picker's default) lights its row.
		const int32 TargetRow = Target ? Rows.IndexOfByPredicate([Target](const FPieMenuButtonData &Row)
															   { return Row.Category == EPieMenuCategory::Target && Row.Targets.IsEmpty() && Row.DataReference == Target; })
									   : INDEX_NONE;
		if (TargetRow != INDEX_NONE)
		{
			LitRow = TargetRow;
		}
		PushToWidgets(); // the lit row turns violet
	}
}

bool UBattleCommandMenuWidget::IsDurabilityBesideActTab() const
{
	const UWidget *ActTab = TabText ? TabText->GetParent() : nullptr;
	const UWidget *DurabilityTab = DurabilityText ? DurabilityText->GetParent() : nullptr;
	return ActTab && DurabilityTab && ActTab != DurabilityTab && Cast<UHorizontalBox>(ActTab->GetParent()) &&
		   ActTab->GetParent() == DurabilityTab->GetParent();
}

bool UBattleCommandMenuWidget::DoesTitleWrap() const
{
	return TitleText && TitleText->GetAutoWrapText();
}

FLinearColor UBattleCommandMenuWidget::GetActTabFill() const
{
	const UBorder *Tab = TabText ? Cast<UBorder>(TabText->GetParent()) : nullptr;
	return Tab ? Tab->Background.TintColor.GetSpecifiedColor() : FLinearColor::Transparent;
}

FLinearColor UBattleCommandMenuWidget::GetDurabilityTabFill() const
{
	const UBorder *Tab = DurabilityText ? Cast<UBorder>(DurabilityText->GetParent()) : nullptr;
	return Tab ? Tab->Background.TintColor.GetSpecifiedColor() : FLinearColor::Transparent;
}

FLinearColor UBattleCommandMenuWidget::GetActTabTextColour() const
{
	return TabText ? TabText->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

float UBattleCommandMenuWidget::GetRelativeLuminance(const FLinearColor &Colour)
{
	return 0.2126f * Colour.R + 0.7152f * Colour.G + 0.0722f * Colour.B; // linear channels (WCAG 2)
}

void UBattleCommandMenuWidget::MakeSelectorColours(const FLinearColor &Accent, FLinearColor &OutFill, FLinearColor &OutOutline)
{
	using namespace BattleCommandMenuStyle;
	const float Luminance = GetRelativeLuminance(Accent);
	const float Scale = Luminance > MaxSelectorFillLuminance ? MaxSelectorFillLuminance / Luminance : 1.0f;
	OutFill = FLinearColor(Accent.R * Scale, Accent.G * Scale, Accent.B * Scale, 1.0f);
	OutOutline = Luminance < MinSelectorOutlineLuminance ? ElementColors::TextOutline : Accent.CopyWithNewOpacity(1.0f);
}

void UBattleCommandMenuWidget::RefreshSelectorColours()
{
	// B-582c (Crown, 2026-11-23): the selector is the acting character's colour; overrides UI_Theme §3's violet here only.
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	GetSelectorColoursFor(Menu ? Menu->GetCurrentActor() : nullptr, SelectorFill, SelectorOutline);
}

void UBattleCommandMenuWidget::GetSelectorColoursFor(const AActor *Fighter, FLinearColor &OutFill, FLinearColor &OutOutline)
{
	const UCharacterDataComponent *Data = Fighter ? Fighter->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (Data && Data->CharacterData)
	{
		MakeSelectorColours(ClassColors::GetColorForCharacter(Data->CharacterData), OutFill, OutOutline);
		return;
	}
	OutFill = WoRMenuStyle::FocusColor;
	OutOutline = WoRMenuStyle::CyanColor;
}

bool UBattleCommandMenuWidget::IsPickedOnField(int32 RowIndex) const
{
	// B-582c (D-270): a single-target pick happens on the field (the marker and the enemy's card name it): no name rows.
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	return bShowing && Rows.IsValidIndex(RowIndex) && Menu && Menu->IsSingleTargetPickerOpen() &&
		   (GetRowTarget(RowIndex) || Rows[RowIndex].Category == EPieMenuCategory::SectionHeader);
}

bool UBattleCommandMenuWidget::IsNavigableRow(int32 RowIndex) const
{
	return Rows.IsValidIndex(RowIndex) && Rows[RowIndex].bEnabled && Rows[RowIndex].Category != EPieMenuCategory::SectionHeader &&
		   !IsCornerHint(Rows[RowIndex].Category, bAtMainMenu);
}

int32 UBattleCommandMenuWidget::GetLitRow() const
{
	if (IsNavigableRow(LitRow))
	{
		return LitRow;
	}
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	const AActor *Highlighted = Menu ? Menu->GetHighlightedTarget() : nullptr;
	for (int32 Index = 0; Highlighted && Index < Rows.Num(); ++Index)
	{
		if (GetRowTarget(Index) == Highlighted)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void UBattleCommandMenuWidget::MoveLitRow(int32 Direction)
{
	const int32 Count = Rows.Num();
	if (!bShowing || Count == 0 || Direction == 0)
	{
		return;
	}
	const int32 Step = Direction > 0 ? 1 : -1;
	UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	const bool bFieldPick = Menu && Menu->IsSingleTargetPickerOpen();
	// B-644 (D-281): the shown chip lines sit above the rows in one grid, wrapping.
	const TArray<int32> ChipLinesShown = GetShownChipLines();
	if (!ChipLinesShown.IsEmpty())
	{
		int32 FirstRow = INDEX_NONE;
		int32 LastRow = INDEX_NONE;
		for (int32 Index = 0; !bFieldPick && Index < Count; ++Index)
		{
			if (IsNavigableRow(Index))
			{
				FirstRow = FirstRow == INDEX_NONE ? Index : FirstRow;
				LastRow = Index;
			}
		}
		const bool bHasRows = bFieldPick || FirstRow != INDEX_NONE;
		const int32 OnChips = ChipLinesShown.IndexOfByKey(LitChipLine);
		const int32 Lit = GetLitRow();
		bool bToChips = false;
		int32 ToChip = INDEX_NONE;
		if (OnChips != INDEX_NONE)
		{
			ToChip = OnChips + Step;
			if (!ChipLinesShown.IsValidIndex(ToChip) && !bHasRows)
			{
				ToChip = (ToChip + ChipLinesShown.Num()) % ChipLinesShown.Num(); // chips only: wrap among them
			}
			bToChips = ChipLinesShown.IsValidIndex(ToChip);
			if (!bToChips)
			{
				LitChipLine = INDEX_NONE; // past the chips: onto the rows, the first below or (W wrapping) the last
				LitRow = bFieldPick ? LitRow : (Step > 0 ? FirstRow : LastRow);
				if (!bFieldPick)
				{
					HoverRow(LitRow);
				}
			}
		}
		else if (bFieldPick || (Step > 0 && Lit == LastRow) || (Step < 0 && Lit == FirstRow))
		{
			ToChip = Step > 0 ? 0 : ChipLinesShown.Num() - 1; // off the rows' end, wrapping onto the chips
			bToChips = true;
		}
		if (bToChips || OnChips != INDEX_NONE)
		{
			if (bToChips)
			{
				LitChipLine = ChipLinesShown[ToChip];
			}
			Refusal = FText::GetEmpty();
			PushToWidgets();
			return;
		}
	}
	if (bFieldPick)
	{
		Menu->CycleHighlightedTarget(Step); // D-270: no target rows; the marker moves on the field, wrapping
		return;
	}
	const int32 From = GetLitRow();
	int32 Index = From != INDEX_NONE ? From : (Step > 0 ? Count - 1 : 0); // unlit: the first step lands on the first / last
	for (int32 Tried = 0; Tried < Count; ++Tried)
	{
		Index = (Index + Step + Count) % Count;
		if (IsNavigableRow(Index))
		{
			LitRow = Index;
			Refusal = FText::GetEmpty(); // B-598b: moving on selects another command
			HoverRow(Index); // a target row highlights its target: the marker and camera follow, as hover
			PushToWidgets();
			return;
		}
	}
}

bool UBattleCommandMenuWidget::PressLitRow()
{
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get(); bShowing && Menu && Menu->IsSingleTargetPickerOpen())
	{
		return Menu->ConfirmHighlightedTarget(); // D-270: the marked target, as Enter / Space
	}
	if (bShowing && LitChipLine != INDEX_NONE)
	{
		// B-644 review: the rows are drawn unlit then, so E steps down to them instead of pressing one unseen (Q-644).
		LitChipLine = INDEX_NONE;
		PushToWidgets();
		return true;
	}
	const int32 Lit = bShowing ? GetLitRow() : INDEX_NONE;
	if (Lit == INDEX_NONE)
	{
		return false;
	}
	PressRow(Lit); // a target row picks its target, as Enter / Space (D-267)
	return true;
}

void UBattleCommandMenuWidget::MoveAcross(int32 Direction)
{
	UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	if (!bShowing || !Menu || Direction == 0)
	{
		return;
	}
	const int32 Step = Direction > 0 ? 1 : -1;
	if (GetShownChipLines().Contains(LitChipLine))
	{
		const int32 To = CommandMenuRules::CycleIndex(GetChipActive(LitChipLine), Step, GetChipChoices(LitChipLine).Num());
		Refusal = FText::GetEmpty();
		if (To != INDEX_NONE && To != GetChipActive(LitChipLine))
		{
			Menu->PickTargetPanelChoice(static_cast<ETargetPanelChoice>(LitChipLine), To); // rebroadcasts: the line stays lit
		}
		return;
	}
	if (Menu->IsSingleTargetPickerOpen())
	{
		Menu->CycleHighlightedTarget(Step); // the field's target row
	}
}

const TArray<FText> &UBattleCommandMenuWidget::GetChipChoices(int32 Line) const
{
	static const TArray<FText> None;
	switch (static_cast<ETargetPanelChoice>(Line))
	{
	case ETargetPanelChoice::Weapon:
		return Panel.Weapons;
	case ETargetPanelChoice::Element:
		return Panel.Elements;
	case ETargetPanelChoice::Level:
		return Panel.Levels;
	}
	return None;
}

int32 UBattleCommandMenuWidget::GetChipActive(int32 Line) const
{
	switch (static_cast<ETargetPanelChoice>(Line))
	{
	case ETargetPanelChoice::Weapon:
		return Panel.ActiveWeapon;
	case ETargetPanelChoice::Element:
		return Panel.ActiveElement;
	case ETargetPanelChoice::Level:
		return Panel.ActiveLevel;
	}
	return INDEX_NONE;
}

TArray<int32> UBattleCommandMenuWidget::GetShownChipLines() const
{
	TArray<int32> Lines;
	for (int32 Line = 0; Panel.bShown && Line < CHIP_LINES; ++Line)
	{
		if (!GetChipChoices(Line).IsEmpty())
		{
			Lines.Add(Line);
		}
	}
	return Lines;
}

UButton *UBattleCommandMenuWidget::GetChipButton(int32 Line, int32 Index) const
{
	const int32 Chip = Line * MAX_CHIPS + Index;
	return Index >= 0 && Index < MAX_CHIPS && ChipButtons.IsValidIndex(Chip) ? ChipButtons[Chip].Get() : nullptr;
}

void UBattleCommandMenuWidget::HandleInputMethodChanged(ECommonInputType InputType)
{
	if (bShowing)
	{
		RefreshKeys();
		PushToWidgets();
	}
}

void UBattleCommandMenuWidget::RefreshDurability()
{
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	DurabilityLines = BattleHUDView::MakeDurabilityLines(BattleHUDView::ReadDurability(Menu ? Menu->GetCurrentActor() : nullptr));
}

void UBattleCommandMenuWidget::HandleCrystalDurabilityChanged(AActor *Actor, UObject *Holder, int32 NewDurability, int32 MaxDurability)
{
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	if (!bShowing || !Menu || Actor != Menu->GetCurrentActor())
	{
		return;
	}
	RefreshDurability();
	PushToWidgets();
}

void UBattleCommandMenuWidget::HandleCrystalBroken(AActor *Actor, UObject *Holder, FBrokenCrystalPayload Payload)
{
	// A break can switch the active ring (the manager switches first, then broadcasts), so re-read everything.
	HandleCrystalDurabilityChanged(Actor, Holder, 0, 0);
}

void UBattleCommandMenuWidget::PressRow(int32 RowIndex)
{
	if (!Rows.IsValidIndex(RowIndex))
	{
		return;
	}
	const FPieMenuButtonData Pressed = Rows[RowIndex]; // HandleSelection can rebroadcast and replace Rows
	if (!Pressed.bEnabled || Pressed.Category == EPieMenuCategory::SectionHeader)
	{
		ShowRefusal(Pressed);
		return;
	}
	Refusal = FText::GetEmpty();
	if (IsNavigableRow(RowIndex))
	{
		LitRow = RowIndex; // B-582c QA: a click or D leaves this list on this row, for Back
	}
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get())
	{
		Menu->HandleSelection(Pressed);
	}
}

bool UBattleCommandMenuWidget::ShowRefusal(const FPieMenuButtonData &Row)
{
	// A greyed frame row already says why under its name (PushToWidgets); only a corner hint needs the line.
	if (!bShowing || Row.bEnabled || Row.Description.IsEmpty() || !IsCornerHint(Row.Category, bAtMainMenu))
	{
		return false;
	}
	Refusal = Row.Description;
	PushToWidgets();
	return true;
}

bool UBattleCommandMenuWidget::ShowRefusalForKey(EPieMenuCategory Key)
{
	// Mirrors PressMenuKey's lookup: in a target step 2 / X and 3 / Y press the panel's lines; the category keys
	// press main-menu buttons only. The Position picker's greyed rows are frame rows (their reason is under them), so
	// ShowRefusal turns them down, as any other non-hint match.
	const EPieMenuCategory PanelButton = bAtMainMenu ? EPieMenuCategory::None : CommandMenuRules::TargetPanelButtonForKey(Key);
	const EPieMenuCategory Presses = PanelButton == EPieMenuCategory::None ? Key : PanelButton;
	if (!bAtMainMenu && PanelButton == EPieMenuCategory::None && CommandMenuRules::IsMainMenuKey(Key))
	{
		return false;
	}
	const FPieMenuButtonData *Greyed = Rows.FindByPredicate([Presses](const FPieMenuButtonData &Row)
															{ return !Row.bEnabled && CommandMenuRules::KeyPressesButton(Presses, Row.Category); });
	return Greyed && ShowRefusal(*Greyed);
}

void UBattleCommandMenuWidget::PressChip(int32 Line, int32 Index)
{
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get(); Menu && Line >= 0 && Line < CHIP_LINES)
	{
		LitChipLine = Line; // B-644 review: a click lights its line, so A / D carry on from it
		Menu->PickTargetPanelChoice(static_cast<ETargetPanelChoice>(Line), Index);
	}
}

void UBattleCommandMenuWidget::HoverRow(int32 RowIndex)
{
	if (LitChipLine != INDEX_NONE && IsNavigableRow(RowIndex))
	{
		LitChipLine = INDEX_NONE; // B-644 review: the pointer on a row takes the light off the chips
		PushToWidgets();
	}
	AActor *Target = GetRowTarget(RowIndex);
	UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	if (Target && Menu && Rows[RowIndex].bEnabled)
	{
		Menu->HighlightTarget(Target); // ignored unless its open picker offers this target
	}
}

AActor *UBattleCommandMenuWidget::GetRowTarget(int32 RowIndex) const
{
	if (!Rows.IsValidIndex(RowIndex))
	{
		return nullptr;
	}
	// A per-actor target button; a group confirm carries Targets instead (as UCombatCommandButtonWidget, B-400).
	const FPieMenuButtonData &Row = Rows[RowIndex];
	return Row.Category == EPieMenuCategory::Target && Row.Targets.IsEmpty() ? Cast<AActor>(Row.DataReference) : nullptr;
}

void UBattleCommandMenuWidget::PushToWidgets()
{
	using namespace BattleCommandMenuStyle;
	SetVisibility(bShowing ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (TabText)
	{
		TabText->SetText(ActionsLine);
		WoRMenuStyle::SetShown(TabText->GetParent(), !ActionsLine.IsEmpty());
		// B-582c (Crown): the Act tag is the selector's colour too, white text and dots (the empty dot is an outline).
		TabText->SetColorAndOpacity(FSlateColor(WoRMenuStyle::TextColor));
		if (UBorder *Tab = Cast<UBorder>(TabText->GetParent()))
		{
			Tab->SetBrush(FSlateRoundedBoxBrush(SelectorFill, BattleCommandMenuBuild::CutCorner(), SelectorOutline, FrameOutline));
		}
	}
	if (TitleText)
	{
		TitleText->SetText(Title);
	}
	if (HeaderBlock)
	{
		HeaderBlock->SetVisibility(Title.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	// B-592 (D-268): the small panel's summary, else the open line's chips (the chosen one violet).
	const bool bPanel = bShowing && Panel.bShown;
	if (SummaryText)
	{
		// B-598b: a greyed command's reason takes the same quiet line ("Can't flee a boss"), on the main menu too.
		const bool bRefusal = bShowing && !Refusal.IsEmpty();
		// B-644: with the infusion line open, the lit element's sources ("Water: Adapter + Weapon crystal").
		const FText PanelLine = Panel.Open == ETargetPanelLine::None		 ? Panel.Summary
								: Panel.Open == ETargetPanelLine::Infusion ? Panel.ElementSources
																		   : FText::GetEmpty();
		SummaryText->SetText(bRefusal ? Refusal : PanelLine);
		WoRMenuStyle::SetShown(SummaryText, bRefusal || (bPanel && !PanelLine.IsEmpty()));
	}
	for (int32 Line = 0; Line < CHIP_LINES && Line < ChipLines.Num(); ++Line)
	{
		const TArray<FText> &Choices = GetChipChoices(Line);
		WoRMenuStyle::SetShown(ChipLines[Line], bPanel && !Choices.IsEmpty());
		for (int32 Index = 0; Index < MAX_CHIPS; ++Index)
		{
			const int32 Chip = Line * MAX_CHIPS + Index;
			UButton *Button = ChipButtons.IsValidIndex(Chip) ? ChipButtons[Chip].Get() : nullptr;
			UTextBlock *Word = ChipTexts.IsValidIndex(Chip) ? ChipTexts[Chip].Get() : nullptr;
			if (!Button || !Word)
			{
				continue;
			}
			// B-644 (Crown: the chips couldn't be clicked): Visible, as the rows; SetShown's SelfHitTestInvisible let no click land.
			Button->SetVisibility(Choices.IsValidIndex(Index) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			if (Choices.IsValidIndex(Index))
			{
				// B-644 (D-281): the lit line's chosen chip is filled; another line's chosen chip keeps only the outline.
				const bool bChosen = Index == GetChipActive(Line);
				const bool bLitLine = Line == LitChipLine;
				Button->SetStyle(BattleCommandMenuBuild::RowStyle(bChosen, false, bLitLine ? SelectorFill : WoRMenuStyle::PlateColor, SelectorOutline));
				Word->SetText(Choices[Index]);
			}
		}
	}
	if (DurabilityText)
	{
		DurabilityText->SetText(FText::Join(LOCTEXT("DurabilitySeparatorNow", "  "), DurabilityLines)); // B-644: "AD 100  WD 100"
		WoRMenuStyle::SetShown(DurabilityText->GetParent(), bShowing && !DurabilityLines.IsEmpty()); // B-644b: its black plate is set once, at build
	}
	const int32 Lit = GetLitRow(); // B-582c: W / S's row, else the highlighted target's
	for (int32 Index = 0; Index < RowButtons.Num(); ++Index)
	{
		UButton *Button = RowButtons[Index];
		UTextBlock *Label = RowTexts.IsValidIndex(Index) ? RowTexts[Index].Get() : nullptr;
		UBorder *Cap = RowKeyCaps.IsValidIndex(Index) ? RowKeyCaps[Index].Get() : nullptr;
		UTextBlock *KeyText = RowKeyTexts.IsValidIndex(Index) ? RowKeyTexts[Index].Get() : nullptr;
		UImage *Icon = RowIcons.IsValidIndex(Index) ? RowIcons[Index].Get() : nullptr;
		UTextBlock *Reason = RowReasonTexts.IsValidIndex(Index) ? RowReasonTexts[Index].Get() : nullptr;
		UTextBlock *Quantity = RowQuantityTexts.IsValidIndex(Index) ? RowQuantityTexts[Index].Get() : nullptr;
		UTextBlock *Cost = RowCostTexts.IsValidIndex(Index) ? RowCostTexts[Index].Get() : nullptr;
		if (!Button || !Label || !Cap || !KeyText || !Icon || !Reason || !Quantity || !Cost)
		{
			continue;
		}
		if (!bShowing || !Rows.IsValidIndex(Index) || IsCornerHint(Rows[Index].Category, bAtMainMenu) || IsPickedOnField(Index))
		{
			Button->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const FPieMenuButtonData &Row = Rows[Index];
		const bool bFooter = BattleCommandMenuBuild::IsFooterRow(Row.Category);
		const bool bHighlighted = Index == Lit && LitChipLine == INDEX_NONE; // B-644: one lit row in the grid
		Button->SetStyle(BattleCommandMenuBuild::RowStyle(bHighlighted, bFooter, SelectorFill, SelectorOutline));

		const FKey Key = RowKeys.IsValidIndex(Index) ? RowKeys[Index] : FKey();
		WoRMenuStyle::SetShown(Cap->GetParent(), Key.IsValid());
		if (Key.IsValid())
		{
			Cap->SetBrush(BattleCommandMenuBuild::KeyCapBrush(Key));
			KeyText->SetText(BattleCommandMenuBuild::ShortKeyName(Key));
			KeyText->SetColorAndOpacity(FSlateColor(Row.bEnabled ? BattleCommandMenuBuild::KeyTextColor(Key) : WoRMenuStyle::OffColor));
		}
		Cap->SetRenderOpacity(Row.bEnabled ? 1.0f : GreyedKeyCapOpacity); // a greyed row's chip greys with it

		Icon->SetVisibility(Row.Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Row.Icon)
		{
			Icon->SetBrushFromTexture(Row.Icon);
		}

		Label->SetText(BattleCommandMenuBuild::RowName(Row));
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = bFooter ? HeaderFontSize : RowFontSize;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(!Row.bEnabled ? WoRMenuStyle::OffColor : bFooter ? WoRMenuStyle::DimColor : WoRMenuStyle::TextColor));

		// D-260: a greyed row says why under its name ("Needs 3 actions."); nothing else shows a description.
		const bool bShowReason = !Row.bEnabled && !bFooter && !Row.Description.IsEmpty();
		Reason->SetText(bShowReason ? Row.Description : FText::GetEmpty());
		Reason->SetVisibility(bShowReason ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

		Quantity->SetText(FText::Format(LOCTEXT("ItemCount", "x{0}"), FText::AsNumber(Row.Quantity)));
		Quantity->SetVisibility(Row.Quantity > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

		// D-260: the cost as pips at the right (a number past ActionPipsText::MAX_PIPS_SHOWN); none on the main menu.
		const bool bShowCost = !bAtMainMenu && Row.ActionCost > 0;
		const FText Pips = ActionPipsText::MakePips(Row.ActionCost, Row.ActionCost);
		Cost->SetText(Pips.IsEmpty() ? FText::AsNumber(Row.ActionCost) : Pips);
		Cost->SetColorAndOpacity(FSlateColor(Row.bEnabled ? WoRMenuStyle::CyanColor : WoRMenuStyle::OffColor));
		Cost->SetVisibility(bShowCost ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

		Button->SetIsEnabled(Row.Category != EPieMenuCategory::SectionHeader && Row.bEnabled);
		Button->SetVisibility(ESlateVisibility::Visible);
	}
	if (HintsWidget)
	{
		HintsWidget->SetHints(this, bShowing ? Hints : TArray<FBattleMenuHint>());
	}
}

// ========================================
// DEBUG
// ========================================

FString UBattleCommandMenuWidget::GetCommandMenuString() const
{
	FString Out = FString::Printf(TEXT("[BattleCommandMenu] bound=%s showing=%s main=%s rows=%d tab=\"%s\" header=\"%s\" durability: %s"),
								  bBound ? TEXT("yes") : TEXT("no"), bShowing ? TEXT("yes") : TEXT("no"), bAtMainMenu ? TEXT("yes") : TEXT("no"),
								  Rows.Num(), *ActionsLine.ToString(), *Title.ToString(),
								  DurabilityLines.IsEmpty() ? TEXT("none")
															: *FText::Join(FText::FromString(TEXT(", ")), DurabilityLines).ToString());
	Out += FString::Printf(TEXT(" lit=%d selector=%s"), GetLitRow(), *SelectorFill.ToFColor(true).ToHex()); // B-582c
	if (!Refusal.IsEmpty())
	{
		Out += FString::Printf(TEXT(" refusal=\"%s\""), *Refusal.ToString()); // B-598b
	}
	if (Panel.bShown) // B-592
	{
		const FText Comma = FText::FromString(TEXT(", "));
		Out += FString::Printf(TEXT("\n  panel line=%d summary=\"%s\" weapons=[%s]@%d elements=[%s]@%d levels=[%s]@%d sources=\"%s\" lit chips=%d"),
							   static_cast<int32>(Panel.Open), *Panel.Summary.ToString(), *FText::Join(Comma, Panel.Weapons).ToString(), Panel.ActiveWeapon,
							   *FText::Join(Comma, Panel.Elements).ToString(), Panel.ActiveElement, *FText::Join(Comma, Panel.Levels).ToString(),
							   Panel.ActiveLevel, *Panel.ElementSources.ToString(), LitChipLine);
	}
	for (int32 Index = 0; Index < RowLabels.Num(); ++Index)
	{
		const bool bHint = Rows.IsValidIndex(Index) && IsCornerHint(Rows[Index].Category, bAtMainMenu);
		const FString Extra = !Rows.IsValidIndex(Index) ? FString()
							  : FString::Printf(TEXT("%s%s%s"), Rows[Index].Quantity > 0 ? *FString::Printf(TEXT(" x%d"), Rows[Index].Quantity) : TEXT(""),
												!bAtMainMenu && Rows[Index].ActionCost > 0 ? *FString::Printf(TEXT(" cost %d"), Rows[Index].ActionCost) : TEXT(""),
												Rows[Index].bEnabled ? TEXT("") : TEXT(" (greyed)"));
		Out += FString::Printf(TEXT("\n  [%d]%s %s%s"), Index, bHint ? TEXT(" hint") : IsPickedOnField(Index) ? TEXT(" field") : TEXT(""),
							   *RowLabels[Index].ToString(), *Extra);
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE
