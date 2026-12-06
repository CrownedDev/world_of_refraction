// TODO: the Hidris art pass replaces the flat colours and fonts (UI_Theme.md).

#pragma once

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "UI/Menus/MenuChipRow.h"
#include "UI/WoRKeyHintText.h"
#include "Layout/ArrangedWidget.h"
#include "Widgets/SWidget.h"

namespace WoRMenuStyle
{
	constexpr float ScreenPadding = 72.0f;
	constexpr float LineGap = 9.0f;
	constexpr float SectionGap = 18.0f;
	constexpr float WordGap = 9.0f;
	constexpr float TabPaddingX = 21.0f;
	constexpr float TabPaddingY = 9.0f;
	constexpr float TabGap = 9.0f;
	constexpr float BarWithValueHeight = 30.0f;
	constexpr float ChipRowPanelPaddingX = 12.0f;
	constexpr float ChipRowPanelPaddingY = 9.0f;

	constexpr int32 TitleFontSize = 38;
	constexpr int32 SubtitleFontSize = 20;
	constexpr int32 RowFontSize = 22;
	constexpr int32 NameFontSize = 29;
	constexpr int32 LineFontSize = 19;
	constexpr int32 SmallFontSize = 17;

	inline const FLinearColor ScreenColor = FLinearColor::FromSRGBColor(FColor(16, 18, 25, 240));
	// TODO: the nebula and the hexagon vortex replace the flat colour (D-202, B-467b).
	inline const FLinearColor FrontBackdropColor = FLinearColor::FromSRGBColor(FColor(11, 7, 20));
	inline const FLinearColor PanelColor = FLinearColor::FromSRGBColor(FColor(20, 22, 28));
	inline const FLinearColor PlateColor = FLinearColor::FromSRGBColor(FColor(46, 46, 46));
	inline const FLinearColor TrackColor = FLinearColor::FromSRGBColor(FColor(42, 45, 53));
	// D-201
	inline const FLinearColor FocusColor = FLinearColor::FromSRGBColor(FColor(0x5B, 0x3A, 0x99));
	inline const FLinearColor CyanColor = FLinearColor::FromSRGBColor(FColor(0xCD, 0xB8, 0xFF));
	inline const FLinearColor HoverColor = FLinearColor::FromSRGBColor(FColor(70, 62, 96));
	inline const FLinearColor TextColor = FLinearColor::FromSRGBColor(FColor(238, 241, 245));
	inline const FLinearColor DimColor = FLinearColor::FromSRGBColor(FColor(169, 175, 184));
	inline const FLinearColor OffColor = FLinearColor::FromSRGBColor(FColor(107, 112, 120));
	// D-194
	// TODO: take the exact shades from UI_Theme.md once the UI Designer sets them (the battle HUD uses the same).
	inline const FLinearColor HPColor = FLinearColor::FromSRGBColor(FColor(168, 36, 60));
	inline const FLinearColor LowHPColor = FLinearColor::FromSRGBColor(FColor(255, 143, 180));
	inline const FLinearColor EPColor = FLinearColor::FromSRGBColor(FColor(38, 110, 168));
	// D-197
	inline const FLinearColor LowHPBarColor = FLinearColor::FromSRGBColor(FColor(204, 52, 52));
	inline const FLinearColor WarnColor = FLinearColor::FromSRGBColor(FColor(242, 162, 58));
	inline const FLinearColor GoodColor = FLinearColor::FromSRGBColor(FColor(110, 200, 110));
	// Q-641
	inline const FLinearColor BadColor = FLinearColor::FromSRGBColor(FColor(230, 92, 92));

	inline const FName BoldTypeface(TEXT("Bold"));

	inline bool IsUpKey(const FKey &Key)
	{
		return Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up;
	}
	inline bool IsDownKey(const FKey &Key)
	{
		return Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down;
	}
	inline bool IsConfirmKey(const FKey &Key)
	{
		return Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom;
	}
	inline bool IsBackKey(const FKey &Key)
	{
		return Key == EKeys::Escape || Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right;
	}
	inline bool IsLeftKey(const FKey &Key)
	{
		return Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
	}
	inline bool IsRightKey(const FKey &Key)
	{
		return Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
	}
	inline bool IsToggleKey(const FKey &Key) { return Key == EKeys::X || Key == EKeys::Gamepad_FaceButton_Left; }
	inline bool IsSecondActionKey(const FKey &Key) { return Key == EKeys::R || Key == EKeys::Gamepad_FaceButton_Top; }
	inline bool IsHelpKey(const FKey &Key) { return Key == EKeys::H || Key == EKeys::Gamepad_Special_Left; }
	inline bool IsTabPrevKey(const FKey &Key) { return Key == EKeys::Q || Key == EKeys::Gamepad_LeftShoulder; }
	inline bool IsTabNextKey(const FKey &Key) { return Key == EKeys::E || Key == EKeys::Gamepad_RightShoulder; }
	inline bool IsSubTabPrevKey(const FKey &Key) { return Key == EKeys::Z || Key == EKeys::Gamepad_LeftTrigger; }
	inline bool IsSubTabNextKey(const FKey &Key) { return Key == EKeys::C || Key == EKeys::Gamepad_RightTrigger; }

	inline UTextBlock *MakeText(UWidgetTree *Tree, int32 FontSize, const FLinearColor &Color, bool bBold = false,
								TSubclassOf<UTextBlock> TextClass = UTextBlock::StaticClass())
	{
		UTextBlock *Text = Tree->ConstructWidget<UTextBlock>(TextClass);
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FontSize;
		if (bBold)
		{
			Font.TypefaceFontName = BoldTypeface;
		}
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		return Text;
	}

	inline UTextBlock *MakeHintText(UWidgetTree *Tree, int32 FontSize, const FLinearColor &Color, bool bBold = false)
	{
		return MakeText(Tree, FontSize, Color, bBold, UWoRKeyHintText::StaticClass());
	}

	inline UTextBlock *MakeHintBar(UWidgetTree *Tree, int32 FontSize = LineFontSize, const FLinearColor &Color = DimColor, bool bBar = true)
	{
		UTextBlock *Bar = MakeHintText(Tree, FontSize, Color);
		CastChecked<UWoRKeyHintText>(Bar)->SetKeyCaps(true, bBar);
		return Bar;
	}

	inline UTextBlock *MakeWrappedText(UWidgetTree *Tree, int32 FontSize, const FLinearColor &Color, bool bBold = false)
	{
		UTextBlock *Text = MakeText(Tree, FontSize, Color, bBold);
		Text->SetAutoWrapText(true);
		return Text;
	}

	inline UProgressBar *MakeBar(UWidgetTree *Tree, const FLinearColor &FillColor)
	{
		UProgressBar *Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		FProgressBarStyle Style = Bar->GetWidgetStyle();
		Style.BackgroundImage = FSlateColorBrush(TrackColor);
		Style.FillImage = FSlateColorBrush(FLinearColor::White);
		Bar->SetWidgetStyle(Style);
		Bar->SetFillColorAndOpacity(FillColor);
		return Bar;
	}

	inline USizeBox *MakeSized(UWidgetTree *Tree, float Width, float Height, UWidget *Content)
	{
		USizeBox *Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		if (Height > 0.0f)
		{
			Box->SetHeightOverride(Height);
		}
		Box->AddChild(Content);
		return Box;
	}

	inline UHorizontalBoxSlot *AddToRow(UHorizontalBox *Row, UWidget *Child, const FMargin &Padding = FMargin(0.0f),
										EVerticalAlignment VAlign = VAlign_Center)
	{
		UHorizontalBoxSlot *BoxSlot = Row->AddChildToHorizontalBox(Child);
		BoxSlot->SetPadding(Padding);
		BoxSlot->SetVerticalAlignment(VAlign);
		return BoxSlot;
	}

	inline UVerticalBoxSlot *AddToColumn(UVerticalBox *Column, UWidget *Child, const FMargin &Padding = FMargin(0.0f))
	{
		UVerticalBoxSlot *BoxSlot = Column->AddChildToVerticalBox(Child);
		BoxSlot->SetPadding(Padding);
		return BoxSlot;
	}

	// D-185, D-197, D-194
	inline UWidget *MakeBarWithValue(UWidgetTree *Tree, const FLinearColor &FillColor, UProgressBar *&OutBar, UTextBlock *&OutValue)
	{
		OutBar = MakeBar(Tree, FillColor);
		OutValue = MakeText(Tree, SmallFontSize, FLinearColor::White, true);
		UOverlay *BarWithValue = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		BarWithValue->AddChildToOverlay(OutBar)->SetHorizontalAlignment(HAlign_Fill);
		UOverlaySlot *ValueSlot = BarWithValue->AddChildToOverlay(OutValue);
		ValueSlot->SetHorizontalAlignment(HAlign_Center);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		return BarWithValue;
	}

	inline UBorder *MakeTab(UWidgetTree *Tree, UTextBlock *&OutLabel)
	{
		UBorder *Tab = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Tab->SetBrushColor(PlateColor);
		Tab->SetPadding(FMargin(TabPaddingX, TabPaddingY));
		OutLabel = MakeText(Tree, RowFontSize, DimColor, true);
		Tab->SetContent(OutLabel);
		return Tab;
	}

	inline UTextBlock *MakeKeyLabel(UWidgetTree *Tree, const FText &Pattern)
	{
		UTextBlock *Text = MakeHintBar(Tree, SmallFontSize, CyanColor, /*bBar=*/false);
		WoRKeyHints::SetHint(Text, Pattern);
		return Text;
	}

	inline void SetShown(UWidget *Widget, bool bShown)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
	}

	// S-19: a placeholder page of plain buttons worked like the other pages: Up / Down lights a shown button, Confirm presses it.
	inline bool IsButtonShown(const UButton *Button)
	{
		return Button && Button->GetVisibility() != ESlateVisibility::Collapsed && Button->GetVisibility() != ESlateVisibility::Hidden;
	}

	/** The page's buttons in the order they are shown. */
	inline TArray<UButton *> GatherButtons(UWidgetTree *Tree)
	{
		TArray<UButton *> Buttons;
		if (Tree)
		{
			Tree->ForEachWidget([&Buttons](UWidget *Widget)
			{
				if (UButton *Button = Cast<UButton>(Widget))
				{
					Buttons.Add(Button);
				}
			});
		}
		return Buttons;
	}

	/** Moves Lit off a hidden button (to the first shown), tints the lit one and gives it Slate's focus.
	 *  S-25: CommonUI turns pad A into a click on the focused widget (FCommonAnalogCursor), so focus must be the lit row. */
	inline void PaintButtonList(TConstArrayView<UButton *> Buttons, int32 &Lit)
	{
		if (!Buttons.IsValidIndex(Lit) || !IsButtonShown(Buttons[Lit]))
		{
			Lit = Buttons.IndexOfByPredicate([](const UButton *Button) { return IsButtonShown(Button); });
		}
		for (int32 Index = 0; Index < Buttons.Num(); ++Index)
		{
			Buttons[Index]->SetBackgroundColor(Index == Lit ? FocusColor : FLinearColor::White);
		}
		if (Buttons.IsValidIndex(Lit) && Buttons[Lit]->GetCachedWidget().IsValid() && Buttons[Lit]->GetOwningPlayer() && !Buttons[Lit]->HasAnyUserFocus())
		{
			Buttons[Lit]->SetFocus();
		}
	}

	/** Returns true when the key was used. Confirm calls the lit button's OnClicked, as a click does. */
	inline bool HandleButtonListKey(TConstArrayView<UButton *> Buttons, int32 &Lit, const FKey &Key, bool bRepeat)
	{
		const int32 Count = Buttons.Num();
		if (Count == 0)
		{
			return false;
		}
		if (IsUpKey(Key) || IsDownKey(Key))
		{
			const int32 Direction = IsDownKey(Key) ? 1 : -1;
			for (int32 Step = 1; Step <= Count; ++Step)
			{
				const int32 Next = ((Lit + Direction * Step) % Count + Count) % Count;
				if (IsButtonShown(Buttons[Next]))
				{
					Lit = Next;
					break;
				}
			}
			PaintButtonList(Buttons, Lit);
			return true;
		}
		if (IsConfirmKey(Key))
		{
			PaintButtonList(Buttons, Lit);
			if (!bRepeat && Buttons.IsValidIndex(Lit))
			{
				Buttons[Lit]->OnClicked.Broadcast();
			}
			return true;
		}
		return false;
	}

	constexpr float RowPlatePaddingX = 21.0f;
	constexpr float RowPlatePaddingY = 12.0f;

	/** S-29: a menu row drawn as a flat plate; PaintRowPlates tints it (violet lit, plate grey otherwise). */
	inline UButton *MakeRowPlate(UWidgetTree *Tree, UWidget *Content)
	{
		UButton *Button = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle Style = Button->GetStyle();
		const FSlateColorBrush Flat(FLinearColor::White);
		Style.SetNormal(Flat);
		Style.SetHovered(Flat);
		Style.SetPressed(Flat);
		Style.SetNormalPadding(FMargin(RowPlatePaddingX, RowPlatePaddingY));
		Style.SetPressedPadding(FMargin(RowPlatePaddingX, RowPlatePaddingY));
		Button->SetStyle(Style);
		if (UButtonSlot *ContentSlot = Cast<UButtonSlot>(Button->AddChild(Content)))
		{
			ContentSlot->SetHorizontalAlignment(HAlign_Fill);
			ContentSlot->SetVerticalAlignment(VAlign_Center);
		}
		return Button;
	}

	inline void PaintRowPlates(TConstArrayView<UButton *> Buttons, int32 &Lit)
	{
		PaintButtonList(Buttons, Lit);
		for (int32 Index = 0; Index < Buttons.Num(); ++Index)
		{
			Buttons[Index]->SetBackgroundColor(Index == Lit ? FocusColor : PlateColor);
		}
	}

	// S-31d: UImage::SetDesiredSizeOverride is dropped while the Slate image doesn't exist yet (Image.cpp), so MakeIcon's size
	// fell back to the brush's 32; a size that must hold goes on the brush itself, which SetBrushFromTexture keeps
	inline void SetIconBrushSize(UImage *Icon, float Size)
	{
		if (!Icon)
		{
			return;
		}
		FSlateBrush Brush = Icon->GetBrush();
		Brush.ImageSize = FVector2D(Size, Size);
		Icon->SetBrush(Brush);
	}

	inline UImage *MakeIcon(UWidgetTree *Tree, float Size)
	{
		UImage *Icon = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		SetIconBrushSize(Icon, Size);  // S-72 (Crown: "fix all icons"): every icon draws at the size its code asks for
		SetShown(Icon, false);
		return Icon;
	}

	inline bool SetIcon(UImage *Icon, UTexture2D *Texture, bool bKeepSpace = false)
	{
		if (!Icon)
		{
			return false;
		}
		if (!Texture)
		{
			Icon->SetVisibility(bKeepSpace ? ESlateVisibility::Hidden : ESlateVisibility::Collapsed);
			return false;
		}
		Icon->SetBrushFromTexture(Texture);
		Icon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		return true;
	}

	// D-229
	// TODO: tune in PIE (Crown's look check)
	constexpr float AdapterCentreScale = 0.55f;

	// D-229
	inline UOverlay *MakeIconStack(UWidgetTree *Tree, UImage *Frame, float Size, UImage *&OutCentre)
	{
		UOverlay *Stack = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		OutCentre = MakeIcon(Tree, Size * AdapterCentreScale);
		for (UImage *Layer : {Frame, OutCentre})
		{
			UOverlaySlot *LayerSlot = Stack->AddChildToOverlay(Layer);
			LayerSlot->SetHorizontalAlignment(HAlign_Center);
			LayerSlot->SetVerticalAlignment(VAlign_Center);
		}
		return Stack;
	}

	constexpr float TileCornerSize = 24.0f;
	constexpr float TileLockBodyWidth = 16.0f;
	constexpr float TileLockBodyHeight = 11.0f;
	constexpr float TileLockShackleWidth = 8.0f;
	constexpr float TileLockShackleHeight = 6.0f;

	inline UWidget *MakeTileCorner(UWidgetTree *Tree)
	{
		UBorder *Corner = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Corner->SetBrushColor(FocusColor);
		return MakeSized(Tree, TileCornerSize, TileCornerSize, Corner);
	}

	inline UWidget *MakeTileLock(UWidgetTree *Tree)
	{
		UVerticalBox *Lock = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const auto AddBlock = [Tree, Lock](float Width, float Height)
		{
			UBorder *Block = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Block->SetBrushColor(DimColor);
			AddToColumn(Lock, MakeSized(Tree, Width, Height, Block))->SetHorizontalAlignment(HAlign_Center);
		};
		AddBlock(TileLockShackleWidth, TileLockShackleHeight);
		AddBlock(TileLockBodyWidth, TileLockBodyHeight);
		return Lock;
	}

	inline UHorizontalBox *MakeChipRow(UWidgetTree *Tree, int32 Count, const FText &PrevKeyPattern, const FText &NextKeyPattern, FChipRow &OutRow)
	{
		UHorizontalBox *Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(Row, MakeKeyLabel(Tree, PrevKeyPattern), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			UTextBlock *Label = nullptr;
			UBorder *Chip = MakeTab(Tree, Label);
			UTextBlock *Note = MakeText(Tree, SmallFontSize, OffColor);
			AddToRow(Row, Chip, FMargin(0.0f, 0.0f, TabGap, 0.0f));
			AddToRow(Row, Note, FMargin(0.0f, 0.0f, TabGap, 0.0f), VAlign_Top);
			OutRow.Chips.Add(Chip);
			OutRow.Labels.Add(Label);
			OutRow.Notes.Add(Note);
		}
		AddToRow(Row, MakeKeyLabel(Tree, NextKeyPattern), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
		return Row;
	}

	inline UBorder *MakeChipRowPanel(UWidgetTree *Tree, int32 Count, const FText &PrevKeyPattern, const FText &NextKeyPattern, FChipRow &OutRow)
	{
		UBorder *Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(PanelColor);
		Panel->SetPadding(FMargin(ChipRowPanelPaddingX, ChipRowPanelPaddingY));
		Panel->SetContent(MakeChipRow(Tree, Count, PrevKeyPattern, NextKeyPattern, OutRow));
		return Panel;
	}

	inline void SetChips(const FChipRow &Row, TConstArrayView<FChipState> States, int32 Current, int32 Hovered = INDEX_NONE)
	{
		for (int32 Index = 0; Index < Row.Chips.Num(); ++Index)
		{
			UBorder *Chip = Row.Chips[Index].Get();
			UTextBlock *Label = Row.Labels[Index].Get();
			UTextBlock *Note = Row.Notes[Index].Get();
			const bool bShown = States.IsValidIndex(Index);
			SetShown(Chip, bShown);
			SetShown(Note, bShown && !States[Index].Note.IsEmpty());
			if (!bShown || !Chip || !Label || !Note)
			{
				continue;
			}
			const FChipState &State = States[Index];
			const bool bCurrent = Index == Current && !State.bGreyed;
			Chip->SetBrushColor(bCurrent ? FocusColor : Index == Hovered && !State.bGreyed ? HoverColor : PlateColor);
			Label->SetText(State.Name);
			Label->SetColorAndOpacity(FSlateColor(State.bGreyed ? OffColor : bCurrent ? TextColor : DimColor));
			Note->SetText(State.Note);
		}
	}

	inline FString GetChipRowString(const FChipRow &Row)
	{
		FString Out;
		for (int32 Index = 0; Index < Row.Chips.Num(); ++Index)
		{
			const UBorder *Chip = Row.Chips[Index].Get();
			const UTextBlock *Label = Row.Labels[Index].Get();
			const UTextBlock *Note = Row.Notes[Index].Get();
			if (!Chip || !Label || Chip->GetVisibility() == ESlateVisibility::Collapsed)
			{
				continue;
			}
			const FString Name = Label->GetText().ToString();
			Out += Out.IsEmpty() ? TEXT("") : TEXT(" ");
			Out += Chip->GetBrushColor() == FocusColor ? FString::Printf(TEXT("[%s]"), *Name) : Name;
			if (Note && Note->GetVisibility() != ESlateVisibility::Collapsed)
			{
				Out += FString::Printf(TEXT(" (%s)"), *Note->GetText().ToString());
			}
		}
		return Out;
	}

	inline int32 FindChipUnder(const FChipRow &Row, const FVector2D &ScreenPosition)
	{
		for (int32 Index = 0; Index < Row.Chips.Num(); ++Index)
		{
			const UBorder *Chip = Row.Chips[Index].Get();
			if (Chip && Chip->IsVisible() && Chip->GetCachedGeometry().IsUnderLocation(ScreenPosition))
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	inline int32 FindScrolledRowUnder(const UScrollBox *Scroll, int32 Count, TFunctionRef<const UWidget *(int32)> GetRow, const FVector2D &ScreenPosition)
	{
		const TSharedPtr<SWidget> ScrollWidget = Scroll ? Scroll->GetCachedWidget() : nullptr;
		if (!ScrollWidget || !Scroll->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return INDEX_NONE;
		}
		TMap<const SWidget *, int32> RowIndex;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const UWidget *Row = GetRow(Index);
			if (const TSharedPtr<SWidget> RowWidget = Row ? Row->GetCachedWidget() : nullptr)
			{
				RowIndex.Add(RowWidget.Get(), Index);
			}
		}
		int32 Found = INDEX_NONE;
		int32 Placed = 0;
		TArray<FArrangedWidget> Level{FArrangedWidget(ScrollWidget.ToSharedRef(), Scroll->GetCachedGeometry())};
		while (!Level.IsEmpty() && Placed < RowIndex.Num())
		{
			TArray<FArrangedWidget> Next;
			for (const FArrangedWidget &Parent : Level)
			{
				FArrangedChildren Children(EVisibility::Visible);
				Parent.Widget->ArrangeChildren(Parent.Geometry, Children);
				for (int32 Child = 0; Child < Children.Num(); ++Child)
				{
					const FArrangedWidget &Arranged = Children[Child];
					if (const int32 *Index = RowIndex.Find(&Arranged.Widget.Get()))
					{
						++Placed;
						if (Arranged.Geometry.IsUnderLocation(ScreenPosition) && (Found == INDEX_NONE || *Index < Found))
						{
							Found = *Index;
						}
						continue;
					}
					Next.Add(Arranged);
				}
			}
			Level = MoveTemp(Next);
		}
		return Found;
	}
}
