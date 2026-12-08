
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
	// D-260
	// TODO: tune in PIE against refine_final/11 and 12 (placeholder until the CommonUI screens, D-024).
	constexpr float FrameWidth = BattleCardStyle::CardWidth + 2.0f * BattleCardStyle::CardPadding;
	constexpr float FramePadding = 6.0f;
	constexpr float FrameOutline = 1.0f;
	constexpr float RowGap = 3.0f;
	constexpr float RowPaddingX = 8.0f;
	constexpr float RowPaddingY = 5.0f;
	constexpr float CornerRadius = 6.0f;
	constexpr float KeyCapSize = 22.0f;
	constexpr float KeyCapOutline = 1.5f;
	constexpr float IconSize = 24.0f;
	constexpr float InnerGap = 8.0f;
	constexpr float MaxListHeight = 600.0f;
	constexpr float HintGap = 6.0f;
	constexpr float PanelLineGap = 6.0f;
	constexpr float ChipPaddingY = 2.5f;
	constexpr float ChipLineIndent = 4.0f;
	constexpr float HintPlatePadding = 8.0f;
	constexpr int32 TabFontSize = 20;
	constexpr int32 HeaderFontSize = 13;
	constexpr int32 RowFontSize = 17;
	constexpr int32 KeyFontSize = 12;
	constexpr int32 SmallFontSize = 11;
	constexpr int32 HintFontSize = 15;
	const FLinearColor TabColor = FLinearColor::FromSRGBColor(FColor(30, 24, 46));
	const FLinearColor DurabilityColor(0.85f, 0.85f, 0.7f);
	// shortcut: the face-button colours repeat WoRKeyHintText.cpp's (private there), share them when the menus' caps do.
	const FLinearColor FaceAColor = FLinearColor::FromSRGBColor(FColor(108, 203, 95));
	const FLinearColor FaceBColor = FLinearColor::FromSRGBColor(FColor(235, 87, 87));
	const FLinearColor FaceXColor = FLinearColor::FromSRGBColor(FColor(91, 141, 239));
	const FLinearColor FaceYColor = FLinearColor::FromSRGBColor(FColor(242, 201, 76));
	constexpr float MaxSelectorFillLuminance = 0.08f;
	constexpr float MinSelectorOutlineLuminance = 0.05f;
	// TODO: tune in PIE
	constexpr float GreyedKeyCapOpacity = 0.45f;
}

namespace BattleCommandMenuBuild
{
	using namespace BattleCommandMenuStyle;

	FVector4 CutCorner() { return FVector4(CornerRadius, 0.0f, 0.0f, 0.0f); }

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
		if (Key == EKeys::Gamepad_DPad_Up) return LOCTEXT("DPadUp", "D-pad up");
		if (Key == EKeys::BackSpace) return LOCTEXT("Backspace", "Backspace");
		return Key.GetDisplayName(/*bLongDisplayName=*/false);
	}

	FLinearColor KeyTextColor(const FKey &Key)
	{
		if (Key == EKeys::Gamepad_FaceButton_Bottom) return FaceAColor;
		if (Key == EKeys::Gamepad_FaceButton_Right) return FaceBColor;
		if (Key == EKeys::Gamepad_FaceButton_Left) return FaceXColor;
		if (Key == EKeys::Gamepad_FaceButton_Top) return FaceYColor;
		return WoRMenuStyle::TextColor;
	}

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

	bool IsFooterRow(EPieMenuCategory Category)
	{
		return Category == EPieMenuCategory::CycleLevel || Category == EPieMenuCategory::CycleSource ||
			   Category == EPieMenuCategory::SectionHeader;
	}

	FText RowName(const FPieMenuButtonData &Row)
	{
		return Row.Category == EPieMenuCategory::CycleLevel ? FText::Format(LOCTEXT("InfusionRow", "Infusion: {0}"), Row.DisplayName)
															: Row.DisplayName;
	}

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
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Text;
	}
}

void UBattleMenuRowRelay::HandleClicked()
{
	if (UBattleCommandMenuWidget *Owner = Menu.Get())
	{
		if (ChipLine != INDEX_NONE)
		{
			Owner->PressChip(ChipLine, RowIndex);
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
		ClearFlags(RF_Transactional);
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
		Button->SetVisibility(ESlateVisibility::Visible);
	}
}

void UBattleCommandMenuWidget::Initialise()
{
	if (bBound)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleCommandMenu] Initialise called twice; ignoring"));
		return;
	}
	ClearFlags(RF_Transactional);

	UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this);
	if (!Menu)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleCommandMenu] No command menu subsystem: the menu stays empty"));
		return;
	}
	BoundMenu = Menu;
	Menu->OnCommandMenuReady.AddDynamic(this, &UBattleCommandMenuWidget::HandleMenuReady);
	Menu->OnCommandMenuClosed.AddDynamic(this, &UBattleCommandMenuWidget::HandleMenuClosed);
	Menu->OnTargetHighlighted.AddDynamic(this, &UBattleCommandMenuWidget::HandleTargetHighlighted);
	if (UCommonInputSubsystem *Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		BoundInput = Input;
		InputChangedHandle = Input->OnInputMethodChangedNative.AddUObject(this, &UBattleCommandMenuWidget::HandleInputMethodChanged);
	}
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
		// D-260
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
		UHorizontalBox *Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Tabs"));
		Tabs->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WoRMenuStyle::AddToRow(Tabs, Tab, FMargin(0.0f, 0.0f, RowGap, 0.0f))->SetVerticalAlignment(VAlign_Fill);
		UBorder *DurabilityTab = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DurabilityTab"));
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

		UVerticalBox *Header = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Header"));
		UHorizontalBox *TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		TitleText = MakeText(WidgetTree, HeaderFontSize, WoRMenuStyle::DimColor, /*bBold=*/true);
		TitleText->SetAutoWrapText(true);
		WoRMenuStyle::AddToRow(TitleRow, TitleText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		// S-70: the page mark at the title line's right end
		PageText = MakeText(WidgetTree, HeaderFontSize, WoRMenuStyle::DimColor, /*bBold=*/true);
		WoRMenuStyle::AddToRow(TitleRow, PageText, FMargin(InnerGap, 0.0f, 0.0f, 0.0f));
		WoRMenuStyle::AddToColumn(Header, TitleRow, FMargin(RowPaddingX, RowPaddingY * 0.5f));
		// S-70 (D-302): the equipment tabs under the title, then their keys
		UHorizontalBox *TabLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 Index = 0; Index < MAX_TABS; ++Index)
		{
			UTextBlock *TabWord = MakeText(WidgetTree, HeaderFontSize, WoRMenuStyle::DimColor, /*bBold=*/true);
			WoRMenuStyle::AddToRow(TabLine, TabWord, FMargin(0.0f, 0.0f, InnerGap, 0.0f));
			TabTexts.Add(TabWord);
		}
		TabKeysText = MakeText(WidgetTree, SmallFontSize, WoRMenuStyle::DimColor);
		WoRMenuStyle::AddToRow(TabLine, TabKeysText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TabKeysText->SetJustification(ETextJustify::Right);
		WoRMenuStyle::AddToColumn(Header, TabLine, FMargin(RowPaddingX, 0.0f, RowPaddingX, RowPaddingY * 0.5f));
		TabRow = TabLine;
		UBorder *Rule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Rule->SetBrushColor(WoRMenuStyle::TrackColor);
		USizeBox *RuleHeight = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		RuleHeight->SetHeightOverride(FrameOutline);
		RuleHeight->AddChild(Rule);
		WoRMenuStyle::AddToColumn(Header, RuleHeight, FMargin(0.0f, 0.0f, 0.0f, RowGap * 2.0f));
		Header->SetVisibility(ESlateVisibility::HitTestInvisible);
		WoRMenuStyle::AddToColumn(Body, Header);
		HeaderBlock = Header;

		// D-268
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
		Scroll->SetScrollBarVisibility(ESlateVisibility::Visible);
		USizeBox *ListHeight = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ListHeight->SetMaxDesiredHeight(MaxListHeight);
		ListHeight->AddChild(Scroll);
		WoRMenuStyle::AddToColumn(Body, ListHeight);

		for (int32 Index = 0; Index < MAX_ROWS; ++Index)
		{
			UButton *Button = WidgetTree->ConstructWidget<UBattleHUDButton>(UBattleHUDButton::StaticClass());
			Button->SetStyle(BattleCommandMenuBuild::RowStyle(false, false));
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

			UBorder *Cap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Cap->SetHorizontalAlignment(HAlign_Center);
			Cap->SetVerticalAlignment(VAlign_Center);
			Cap->SetPadding(FMargin(0.0f));
			Cap->SetVisibility(ESlateVisibility::HitTestInvisible);
			UTextBlock *KeyText = MakeText(WidgetTree, KeyFontSize, WoRMenuStyle::TextColor, /*bBold=*/true);
			Cap->SetContent(KeyText);
			USizeBox *CapSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			CapSize->SetHeightOverride(KeyCapSize);
			CapSize->SetMinDesiredWidth(KeyCapSize);
			CapSize->AddChild(Cap);
			WoRMenuStyle::AddToRow(Line, CapSize, FMargin(0.0f, 0.0f, InnerGap, 0.0f));

			UImage *Icon = WoRMenuStyle::MakeIcon(WidgetTree, IconSize);
			WoRMenuStyle::AddToRow(Line, Icon, FMargin(0.0f, 0.0f, InnerGap, 0.0f));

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
			Button->OnHovered.AddDynamic(Relay, &UBattleMenuRowRelay::HandleHovered);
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
		// S-70: a short last page keeps three rows, the missing ones as dim empty slots
		// shortcut: a dim solid outline stands in for the mockup's dashed one; a dashed brush when the CommonUI screen comes (D-024)
		static const FSlateRoundedBoxBrush EmptySlotBrush(FLinearColor::Transparent, CornerRadius, WoRMenuStyle::TrackColor, FrameOutline);
		for (int32 Index = 0; Index < ROWS_PER_PAGE - 1; ++Index)
		{
			UBorder *Empty = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Empty->SetBrush(EmptySlotBrush);
			Empty->SetVisibility(ESlateVisibility::HitTestInvisible);
			USizeBox *EmptyHeight = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			EmptyHeight->SetHeightOverride(KeyCapSize + 2.0f * RowPaddingY);
			EmptyHeight->AddChild(Empty);
			if (UScrollBoxSlot *EmptySlot = Cast<UScrollBoxSlot>(Scroll->AddChild(EmptyHeight)))
			{
				EmptySlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, RowGap));
				EmptySlot->SetHorizontalAlignment(HAlign_Fill);
			}
			EmptySlots.Add(EmptyHeight);
		}
	}
	return Super::RebuildWidget();
}

void UBattleCommandMenuWidget::HandleMenuReady(const TArray<FPieMenuButtonData> &Buttons)
{
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	bAtMainMenu = Menu && Menu->IsAtMainMenu();
	Refusal = FText::GetEmpty();
	const bool bPanelWasShown = Panel.bShown;
	const ETargetPanelLine WasOpen = Panel.Open;
	Panel = Menu ? Menu->GetTargetPanel() : FTargetPanelView();
	// D-281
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
	const FText NewTitle = Menu ? Menu->GetViewTitle() : FText::GetEmpty();
	const TArray<FText> NewTabs = Menu ? Menu->GetViewTabs() : TArray<FText>();
	const int32 NewTab = NewTabs.IsEmpty() ? 0 : Menu->GetActiveTab();
	const bool bNewView = !NewTitle.EqualTo(Title) || Buttons.Num() != Rows.Num() || !bShowing || NewTab != ActiveTab;
	if (bNewView)
	{
		const auto ViewKey = [](const FText &ViewTitle, int32 RowCount, int32 Tab)
		{ return FString::Printf(TEXT("%s#%d#%d"), *ViewTitle.ToString(), FMath::Min(RowCount, MAX_ROWS), Tab); };
		const int32 Leaving = bShowing ? GetLitRow() : INDEX_NONE;
		if (Leaving != INDEX_NONE && !GetRowTarget(Leaving))
		{
			LitRowByTitle.Add(ViewKey(Title, Rows.Num(), ActiveTab), Leaving);
		}
		const int32 *Left = LitRowByTitle.Find(ViewKey(NewTitle, Buttons.Num(), NewTab));
		LitRow = Left ? *Left : INDEX_NONE;
		Page = 0;  // S-70
	}
	EquipmentTabs = NewTabs;
	ActiveTab = NewTab;
	Rows = Buttons;
	if (Rows.Num() > MAX_ROWS)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[BattleCommandMenu] %d buttons but %d rows: the rest are not shown"), Rows.Num(), MAX_ROWS);
		Rows.SetNum(MAX_ROWS);
	}
	RefreshKeys();
	RefreshSelectorColours();
	// D-260
	Title = Menu ? Menu->GetViewTitle() : FText::GetEmpty();
	RefreshDurability();
	bShowing = true;
	SyncPageToLitRow();
	// S-70: an unlit list lights the first row it can on the page shown, else the first anywhere
	for (const int32 Index : GetLitRow() == INDEX_NONE ? GetPageRows() : TArray<int32>())
	{
		if (IsNavigableRow(Index))
		{
			LitRow = Index;
			break;
		}
	}
	// A refresh keeps a flipped-to page of greyed rows shown, unlit
	for (int32 Index = 0; bNewView && GetLitRow() == INDEX_NONE && Index < Rows.Num(); ++Index)
	{
		if (IsNavigableRow(Index))
		{
			LitRow = Index;
			break;
		}
	}
	SyncPageToLitRow();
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
	EquipmentTabs.Reset();
	ActiveTab = 0;
	bShowing = false;
	PushToWidgets();
}

bool UBattleCommandMenuWidget::IsCornerHint(EPieMenuCategory Category, bool bAtMainMenu)
{
	if (bAtMainMenu)
	{
		return Category != EPieMenuCategory::Attack && Category != EPieMenuCategory::Skills && Category != EPieMenuCategory::Items;
	}
	// D-268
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
		const bool bMainRow = bAtMainMenu && (Row.Category == EPieMenuCategory::Attack || Row.Category == EPieMenuCategory::Skills ||
											  Row.Category == EPieMenuCategory::Items);
		Categories.Add(Row.Category);
		Enabled.Add((Row.bEnabled || bMainRow) && Row.Category != EPieMenuCategory::SectionHeader);
	}
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	const TArray<int32> KeyForRow = BattleHUDView::AssignMenuKeys(Categories, Enabled, bAtMainMenu,
																  Menu && Menu->IsPositionPickerOpen());
	const TArray<FCombatMenuKey> &Keys = ACombatPlayerController::GetMenuKeys();
	const bool bGamepad = WoRKeyHints::IsGamepad(this);  // D-258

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
		const FText Reason = Row.bEnabled ? FText::GetEmpty() : Row.Description;
		const FText Named = Reason.IsEmpty() ? Name : FText::Format(LOCTEXT("RowWithReason", "{0}  ({1})"), Name, Reason);
		RowKeys.Add(Shown);
		RowLabels.Add(KeyName.IsEmpty() ? Named : FText::Format(LOCTEXT("RowWithKey", "[{0}] {1}"), KeyName, Named));
		// D-268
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
	// D-260, D-259
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	const AActor *Acting = Menu ? Menu->GetCurrentActor() : nullptr;
	const UCharacterDataComponent *Data = Acting ? Acting->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	int32 StoneEveryTurns = 0;
	FCrystalId Stone;
	if (Data && Data->GetActionStoneInHand(Stone))
	{
		StoneEveryTurns = CrystalEffectTable::GetActionStoneGain(Stone.Tier).EveryTurns;
	}
	ActionsLine = Data ? ActionPipsText::MakeActTabLine(Data->CurrentActions, Data->GetMaxActions(), Data->ActionStoneTurnsCounted, StoneEveryTurns)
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
		const int32 TargetRow = Target ? Rows.IndexOfByPredicate([Target](const FPieMenuButtonData &Row)
															   { return Row.Category == EPieMenuCategory::Target && Row.Targets.IsEmpty() && Row.DataReference == Target; })
									   : INDEX_NONE;
		if (TargetRow != INDEX_NONE)
		{
			LitRow = TargetRow;
		}
		PushToWidgets();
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
	return 0.2126f * Colour.R + 0.7152f * Colour.G + 0.0722f * Colour.B;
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
	// D-270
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
	if (IsNavigableRow(LitRow) && IsOnShownPage(LitRow))  // S-70: a row on another page isn't lit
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
	// D-281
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
				ToChip = (ToChip + ChipLinesShown.Num()) % ChipLinesShown.Num();
			}
			bToChips = ChipLinesShown.IsValidIndex(ToChip);
			if (!bToChips)
			{
				LitChipLine = INDEX_NONE;
				LitRow = bFieldPick ? LitRow : (Step > 0 ? FirstRow : LastRow);
				if (!bFieldPick)
				{
					SyncPageToLitRow();
					HoverRow(LitRow);
				}
			}
		}
		else if (bFieldPick || (Step > 0 && Lit == LastRow) || (Step < 0 && Lit == FirstRow))
		{
			ToChip = Step > 0 ? 0 : ChipLinesShown.Num() - 1;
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
		Menu->CycleHighlightedTarget(Step);  // D-270
		return;
	}
	const int32 From = GetLitRow();
	// S-70: with nothing lit (a page of greyed rows), start from the page shown; Up / Down then cross into the next page
	const TArray<int32> Shown = GetPageRows();
	int32 Index = From != INDEX_NONE ? From : Shown.IsEmpty() ? (Step > 0 ? Count - 1 : 0) : (Step > 0 ? Shown[0] - 1 : Shown.Last() + 1);
	for (int32 Tried = 0; Tried < Count; ++Tried)
	{
		Index = (Index + Step + Count) % Count;
		if (IsNavigableRow(Index))
		{
			LitRow = Index;
			Refusal = FText::GetEmpty();
			SyncPageToLitRow();
			HoverRow(Index);
			PushToWidgets();
			return;
		}
	}
}

TArray<int32> UBattleCommandMenuWidget::GetListRows() const
{
	TArray<int32> List;
	for (int32 Index = 0; bShowing && Index < Rows.Num(); ++Index)
	{
		if (!IsCornerHint(Rows[Index].Category, bAtMainMenu) && !IsPickedOnField(Index))
		{
			List.Add(Index);
		}
	}
	return List;
}

int32 UBattleCommandMenuWidget::GetPageOfRow(int32 RowIndex) const
{
	const int32 At = GetListRows().IndexOfByKey(RowIndex);
	return At == INDEX_NONE ? INDEX_NONE : At / ROWS_PER_PAGE;
}

bool UBattleCommandMenuWidget::IsOnShownPage(int32 RowIndex) const
{
	const int32 RowPage = GetPageOfRow(RowIndex);
	return RowPage == INDEX_NONE || RowPage == Page;
}

int32 UBattleCommandMenuWidget::GetPageCount() const
{
	return FMath::DivideAndRoundUp(GetListRows().Num(), ROWS_PER_PAGE);
}

TArray<int32> UBattleCommandMenuWidget::GetPageRows() const
{
	const TArray<int32> List = GetListRows();
	TArray<int32> Shown;
	for (int32 At = Page * ROWS_PER_PAGE; At < List.Num() && Shown.Num() < ROWS_PER_PAGE; ++At)
	{
		Shown.Add(List[At]);
	}
	return Shown;
}

FText UBattleCommandMenuWidget::GetPageMark() const
{
	const int32 Pages = GetPageCount();
	return Pages > 1 ? FText::Format(LOCTEXT("PageMark", "{0}/{1}"), FText::AsNumber(Page + 1), FText::AsNumber(Pages)) : FText::GetEmpty();
}

int32 UBattleCommandMenuWidget::GetEmptySlotCount() const
{
	return bShowing && GetPageCount() > 1 ? ROWS_PER_PAGE - GetPageRows().Num() : 0;
}

void UBattleCommandMenuWidget::SyncPageToLitRow()
{
	const int32 LitPage = GetPageOfRow(LitRow);
	Page = FMath::Clamp(LitPage != INDEX_NONE ? LitPage : Page, 0, FMath::Max(0, GetPageCount() - 1));
}

void UBattleCommandMenuWidget::FlipPage(int32 Direction)
{
	const int32 Pages = GetPageCount();
	if (!bShowing || Pages <= 1 || Direction == 0)
	{
		return;
	}
	Page = (Page + (Direction > 0 ? 1 : -1) + Pages) % Pages;
	LitChipLine = INDEX_NONE;
	Refusal = FText::GetEmpty();
	LitRow = INDEX_NONE;  // a page of greyed rows lights none, and stays shown
	for (const int32 Index : GetPageRows())
	{
		if (IsNavigableRow(Index))
		{
			LitRow = Index;
			HoverRow(Index);
			break;
		}
	}
	PushToWidgets();
}

FReply UBattleCommandMenuWidget::NativeOnMouseWheel(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	// S-70: the wheel flips pages, up to the previous one
	const UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	const bool bPickingOnField = Menu && Menu->IsSingleTargetPickerOpen();
	if (bShowing && !bPickingOnField && GetPageCount() > 1 && InMouseEvent.GetWheelDelta() != 0.0f)
	{
		FlipPage(InMouseEvent.GetWheelDelta() > 0.0f ? -1 : 1);
		return FReply::Handled();
	}
	return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
}

bool UBattleCommandMenuWidget::PressLitRow()
{
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get(); bShowing && Menu && Menu->IsSingleTargetPickerOpen())
	{
		return Menu->ConfirmHighlightedTarget();  // D-270
	}
	if (bShowing && LitChipLine != INDEX_NONE)
	{
		// Q-644
		LitChipLine = INDEX_NONE;
		PushToWidgets();
		return true;
	}
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get(); bShowing && Menu && Menu->ConfirmHighlightedTarget())
	{
		return true;  // S-130: a group pick (Self / All) confirms on the pad's A too
	}
	const int32 Lit = bShowing ? GetLitRow() : INDEX_NONE;
	if (Lit == INDEX_NONE)
	{
		return false;
	}
	PressRow(Lit);  // D-267
	return true;
}

void UBattleCommandMenuWidget::MoveAcross(int32 Direction)
{
	UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	if (!bShowing || Direction == 0)
	{
		return;
	}
	const int32 Step = Direction > 0 ? 1 : -1;
	if (!Menu)
	{
		FlipPage(Step);  // S-70: a list without the fight's menu behind it (tests)
		return;
	}
	if (GetShownChipLines().Contains(LitChipLine))
	{
		const int32 To = CommandMenuRules::CycleIndex(GetChipActive(LitChipLine), Step, GetChipChoices(LitChipLine).Num());
		Refusal = FText::GetEmpty();
		if (To != INDEX_NONE && To != GetChipActive(LitChipLine))
		{
			Menu->PickTargetPanelChoice(static_cast<ETargetPanelChoice>(LitChipLine), To);
		}
		return;
	}
	if (Menu->IsSingleTargetPickerOpen())
	{
		Menu->CycleHighlightedTarget(Step);
		return;
	}
	FlipPage(Step);  // S-70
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
	HandleCrystalDurabilityChanged(Actor, Holder, 0, 0);
}

void UBattleCommandMenuWidget::PressRow(int32 RowIndex)
{
	if (!Rows.IsValidIndex(RowIndex))
	{
		return;
	}
	const FPieMenuButtonData Pressed = Rows[RowIndex];
	if (!Pressed.bEnabled || Pressed.Category == EPieMenuCategory::SectionHeader)
	{
		ShowRefusal(Pressed);
		return;
	}
	Refusal = FText::GetEmpty();
	if (IsNavigableRow(RowIndex))
	{
		LitRow = RowIndex;
		SyncPageToLitRow();  // S-70: a row key works off its page too
	}
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get())
	{
		Menu->HandleSelection(Pressed);
	}
}

bool UBattleCommandMenuWidget::ShowRefusal(const FPieMenuButtonData &Row)
{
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
		LitChipLine = Line;
		Menu->PickTargetPanelChoice(static_cast<ETargetPanelChoice>(Line), Index);
	}
}

void UBattleCommandMenuWidget::HoverRow(int32 RowIndex)
{
	if (LitChipLine != INDEX_NONE && IsNavigableRow(RowIndex))
	{
		LitChipLine = INDEX_NONE;
		PushToWidgets();
	}
	AActor *Target = GetRowTarget(RowIndex);
	UCombatCommandMenuSubsystem *Menu = BoundMenu.Get();
	if (Target && Menu && Rows[RowIndex].bEnabled)
	{
		Menu->HighlightTarget(Target);
	}
}

AActor *UBattleCommandMenuWidget::GetRowTarget(int32 RowIndex) const
{
	if (!Rows.IsValidIndex(RowIndex))
	{
		return nullptr;
	}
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
		TabText->SetColorAndOpacity(FSlateColor(WoRMenuStyle::TextColor));
		if (UBorder *Tab = Cast<UBorder>(TabText->GetParent()))
		{
			Tab->SetBrush(FSlateRoundedBoxBrush(SelectorFill, BattleCommandMenuBuild::CutCorner(), SelectorOutline, FrameOutline));
		}
	}
	// S-70: the page mark ends the title line; the tabs sit under it
	const FText PageMark = bShowing ? GetPageMark() : FText::GetEmpty();
	const bool bTabs = bShowing && EquipmentTabs.Num() > 1;
	if (TitleText)
	{
		TitleText->SetText(Title);
	}
	if (PageText)
	{
		PageText->SetText(PageMark);
		WoRMenuStyle::SetShown(PageText, !PageMark.IsEmpty());
	}
	if (HeaderBlock)
	{
		const bool bHeader = !Title.IsEmpty() || !PageMark.IsEmpty() || bTabs;
		HeaderBlock->SetVisibility(bHeader ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (TabRow)
	{
		WoRMenuStyle::SetShown(TabRow, bTabs);
	}
	for (int32 Index = 0; Index < TabTexts.Num(); ++Index)
	{
		UTextBlock *Word = TabTexts[Index];
		WoRMenuStyle::SetShown(Word, bTabs && EquipmentTabs.IsValidIndex(Index));
		if (Word && EquipmentTabs.IsValidIndex(Index))
		{
			const bool bActive = Index == ActiveTab;
			Word->SetText(Index == 0 ? EquipmentTabs[Index] : FText::Format(LOCTEXT("TabAfterBar", "|  {0}"), EquipmentTabs[Index]));
			Word->SetColorAndOpacity(FSlateColor(bActive ? WoRMenuStyle::TextColor : WoRMenuStyle::OffColor));
		}
	}
	if (TabKeysText && bTabs)
	{
		const bool bPad = WoRKeyHints::IsGamepad(this);
		TabKeysText->SetText(FText::Format(LOCTEXT("TabKeys", "{0} / {1}"),
										   BattleCommandMenuBuild::ShortKeyName(ACombatPlayerController::GetMenuNavKey(EBattleMenuNav::TabPrev, bPad)),
										   BattleCommandMenuBuild::ShortKeyName(ACombatPlayerController::GetMenuNavKey(EBattleMenuNav::TabNext, bPad))));
	}
	const int32 EmptyCount = GetEmptySlotCount();
	for (int32 Index = 0; Index < EmptySlots.Num(); ++Index)
	{
		WoRMenuStyle::SetShown(EmptySlots[Index], Index < EmptyCount);
	}
	// D-268
	const bool bPanel = bShowing && Panel.bShown;
	if (SummaryText)
	{
		const bool bRefusal = bShowing && !Refusal.IsEmpty();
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
			Button->SetVisibility(Choices.IsValidIndex(Index) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			if (Choices.IsValidIndex(Index))
			{
				// D-281
				const bool bChosen = Index == GetChipActive(Line);
				const bool bLitLine = Line == LitChipLine;
				Button->SetStyle(BattleCommandMenuBuild::RowStyle(bChosen, false, bLitLine ? SelectorFill : WoRMenuStyle::PlateColor, SelectorOutline));
				Word->SetText(Choices[Index]);
			}
		}
	}
	if (DurabilityText)
	{
		DurabilityText->SetText(FText::Join(LOCTEXT("DurabilitySeparatorNow", "  "), DurabilityLines));
		WoRMenuStyle::SetShown(DurabilityText->GetParent(), bShowing && !DurabilityLines.IsEmpty());
	}
	const int32 Lit = GetLitRow();
	const TArray<int32> PageRows = GetPageRows();
	// S-75: on a page with any icon (Items), a row with none keeps the slot so every name lines up
	const bool bPageHasIcon = PageRows.ContainsByPredicate([this](int32 Row) { return Rows.IsValidIndex(Row) && Rows[Row].Icon; });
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
		if (!bShowing || !PageRows.Contains(Index))  // S-70: the page's rows only (corner hints and field picks are never list rows)
		{
			Button->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const FPieMenuButtonData &Row = Rows[Index];
		const bool bFooter = BattleCommandMenuBuild::IsFooterRow(Row.Category);
		const bool bHighlighted = Index == Lit && LitChipLine == INDEX_NONE;
		Button->SetStyle(BattleCommandMenuBuild::RowStyle(bHighlighted, bFooter, SelectorFill, SelectorOutline));

		const FKey Key = RowKeys.IsValidIndex(Index) ? RowKeys[Index] : FKey();
		WoRMenuStyle::SetShown(Cap->GetParent(), Key.IsValid());
		if (Key.IsValid())
		{
			Cap->SetBrush(BattleCommandMenuBuild::KeyCapBrush(Key));
			KeyText->SetText(BattleCommandMenuBuild::ShortKeyName(Key));
			KeyText->SetColorAndOpacity(FSlateColor(Row.bEnabled ? BattleCommandMenuBuild::KeyTextColor(Key) : WoRMenuStyle::OffColor));
		}
		Cap->SetRenderOpacity(Row.bEnabled ? 1.0f : GreyedKeyCapOpacity);

		Icon->SetVisibility(Row.Icon ? ESlateVisibility::HitTestInvisible
							: (bPageHasIcon && !bFooter) ? ESlateVisibility::Hidden : ESlateVisibility::Collapsed);
		if (Row.Icon)
		{
			Icon->SetBrushFromTexture(Row.Icon);
		}

		Label->SetText(BattleCommandMenuBuild::RowName(Row));
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = bFooter ? HeaderFontSize : RowFontSize;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(!Row.bEnabled ? WoRMenuStyle::OffColor : bFooter ? WoRMenuStyle::DimColor : WoRMenuStyle::TextColor));

		// D-260
		const bool bShowReason = !Row.bEnabled && !bFooter && !Row.Description.IsEmpty();
		Reason->SetText(bShowReason ? Row.Description : FText::GetEmpty());
		Reason->SetVisibility(bShowReason ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

		Quantity->SetText(FText::Format(LOCTEXT("ItemCount", "x{0}"), FText::AsNumber(Row.Quantity)));
		Quantity->SetVisibility(Row.Quantity > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

		// D-260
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

FString UBattleCommandMenuWidget::GetCommandMenuString() const
{
	FString Out = FString::Printf(TEXT("[BattleCommandMenu] bound=%s showing=%s main=%s rows=%d tab=\"%s\" header=\"%s\" durability: %s"),
								  bBound ? TEXT("yes") : TEXT("no"), bShowing ? TEXT("yes") : TEXT("no"), bAtMainMenu ? TEXT("yes") : TEXT("no"),
								  Rows.Num(), *ActionsLine.ToString(), *Title.ToString(),
								  DurabilityLines.IsEmpty() ? TEXT("none")
															: *FText::Join(FText::FromString(TEXT(", ")), DurabilityLines).ToString());
	Out += FString::Printf(TEXT(" lit=%d selector=%s page=%d/%d"), GetLitRow(), *SelectorFill.ToFColor(true).ToHex(), Page + 1, FMath::Max(1, GetPageCount()));
	if (EquipmentTabs.Num() > 1)
	{
		Out += FString::Printf(TEXT(" tabs=%s (on %d)"), *FText::Join(FText::FromString(TEXT(" | ")), EquipmentTabs).ToString(), ActiveTab + 1);
	}
	if (!Refusal.IsEmpty())
	{
		Out += FString::Printf(TEXT(" refusal=\"%s\""), *Refusal.ToString());
	}
	if (Panel.bShown)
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
