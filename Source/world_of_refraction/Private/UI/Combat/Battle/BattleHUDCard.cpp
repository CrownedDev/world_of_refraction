// D-257

#include "UI/Combat/Battle/BattleHUDCard.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "UI/WoRIconTable.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/Combat/Battle/BattleHUDView.h"

#define LOCTEXT_NAMESPACE "BattleHUD"

namespace
{
	void SetTextSafe(UTextBlock *Text, const FText &Value)
	{
		if (Text)
		{
			Text->SetText(Value);
		}
	}

	UProgressBar *MakeBar(UWidgetTree *Tree, const FLinearColor &Fill)
	{
		UProgressBar *Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		Bar->SetFillColorAndOpacity(Fill);
		FProgressBarStyle Style = Bar->GetWidgetStyle();
		Style.BackgroundImage.TintColor = FSlateColor(BattleCardStyle::EmptyBarColor);
		Bar->SetWidgetStyle(Style);
		return Bar;
	}

	UTextBlock *AddBarNumber(UWidgetTree *Tree, UOverlay *Layers)
	{
		using namespace BattleCardStyle;

		UTextBlock *Number = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = Number->GetFont();
		Font.Size = BarFontSize;
		Font.OutlineSettings.OutlineSize = BarTextOutlineSize;
		Font.OutlineSettings.OutlineColor = BarTextOutlineColor;
		Number->SetFont(Font);
		Number->SetColorAndOpacity(FSlateColor(TextColor));
		if (UOverlaySlot *TextSlot = Layers->AddChildToOverlay(Number))
		{
			TextSlot->SetHorizontalAlignment(HAlign_Center);
			TextSlot->SetVerticalAlignment(VAlign_Center);
		}
		return Number;
	}

	USizeBox *BuildNumberBar(UWidgetTree *Tree, UVerticalBox *Rows, const FLinearColor &Fill, TObjectPtr<UProgressBar> &OutBar,
							 TObjectPtr<UTextBlock> &OutText)
	{
		using namespace BattleCardStyle;

		USizeBox *BarSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarSize->SetHeightOverride(NumberBarHeight);
		UOverlay *Layers = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		BarSize->AddChild(Layers);
		OutBar = MakeBar(Tree, Fill);
		if (UOverlaySlot *BarSlot = Layers->AddChildToOverlay(OutBar))
		{
			BarSlot->SetHorizontalAlignment(HAlign_Fill);
			BarSlot->SetVerticalAlignment(VAlign_Fill);
		}
		OutText = AddBarNumber(Tree, Layers);
		if (UVerticalBoxSlot *RowSlot = Rows->AddChildToVerticalBox(BarSize))
		{
			RowSlot->SetPadding(FMargin(RowPadding));
		}
		return BarSize;
	}

	// S-24
	void BuildBadgeRow(UWidgetTree *Tree, FBattleHUDCard &Card, UVerticalBox *Rows)
	{
		using namespace BattleCardStyle;

		Card.BadgeRow = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Card.BadgeRow->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot *RowSlot = Rows->AddChildToVerticalBox(Card.BadgeRow))
		{
			RowSlot->SetPadding(FMargin(RowPadding));
			RowSlot->SetHorizontalAlignment(HAlign_Center);
		}
		for (int32 Index = 0; Index < MaxEffectBadges; ++Index)
		{
			UBorder *Plate = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Plate->SetPadding(FMargin(BattleCardStyle::EffectBadgePadding));
			USizeBox *Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Size->SetWidthOverride(EffectBadgeSize);
			Size->SetHeightOverride(EffectBadgeSize);
			Plate->SetContent(Size);
			UOverlay *Layers = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			Size->AddChild(Layers);

			UImage *Icon = Tree->ConstructWidget<UImage>(UImage::StaticClass());
			if (UOverlaySlot *IconSlot = Layers->AddChildToOverlay(Icon))
			{
				IconSlot->SetHorizontalAlignment(HAlign_Fill);
				IconSlot->SetVerticalAlignment(VAlign_Fill);
			}
			const auto AddLabel = [Tree, Layers](EHorizontalAlignment HAlign, EVerticalAlignment VAlign)
			{
				UTextBlock *Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				FSlateFontInfo Font = Label->GetFont();
				Font.Size = EffectBadgeFontSize;
				Font.OutlineSettings.OutlineSize = BarTextOutlineSize;
				Font.OutlineSettings.OutlineColor = BarTextOutlineColor;
				Label->SetFont(Font);
				Label->SetColorAndOpacity(FSlateColor(TextColor));
				if (UOverlaySlot *LabelSlot = Layers->AddChildToOverlay(Label))
				{
					LabelSlot->SetHorizontalAlignment(HAlign);
					LabelSlot->SetVerticalAlignment(VAlign);
				}
				return Label;
			};
			UTextBlock *Short = AddLabel(HAlign_Center, VAlign_Center);
			UTextBlock *Count = AddLabel(HAlign_Right, VAlign_Bottom);

			if (UHorizontalBoxSlot *PlateSlot = Card.BadgeRow->AddChildToHorizontalBox(Plate))
			{
				PlateSlot->SetPadding(FMargin(EffectBadgeGap, 0.0f));
			}
			Card.BadgePlates.Add(Plate);
			Card.BadgeIcons.Add(Icon);
			Card.BadgeLabels.Add(Short);
			Card.BadgeCounts.Add(Count);
		}
	}

	void PushBadges(const FBattleHUDCard &Card)
	{
		using namespace BattleCardStyle;

		if (!Card.BadgeRow)
		{
			return;
		}
		Card.BadgeRow->SetVisibility(Card.Badges.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		for (int32 Index = 0; Index < Card.BadgePlates.Num(); ++Index)
		{
			const bool bShown = Card.Badges.IsValidIndex(Index);
			Card.BadgePlates[Index]->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			if (!bShown)
			{
				continue;
			}
			const FBattleEffectBadge &Badge = Card.Badges[Index];
			Card.BadgePlates[Index]->SetBrush(FSlateColorBrush(Badge.bBuff ? BuffBadgeColor : DebuffBadgeColor));
			UTexture2D *Texture = WoRIcons::GetEffectKind(Badge.Type, Badge.Element);
			Card.BadgeIcons[Index]->SetBrushFromTexture(Texture);
			Card.BadgeIcons[Index]->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			Card.BadgeLabels[Index]->SetText(Texture ? FText::GetEmpty() : Badge.ShortLabel);
			Card.BadgeCounts[Index]->SetText(Badge.Count);
		}
	}

	void BuildHPGhost(UWidgetTree *Tree, FBattleHUDCard &Card)
	{
		UOverlay *Layers = Card.HPBar ? Cast<UOverlay>(Card.HPBar->GetParent()) : nullptr;
		if (!Layers)
		{
			return;
		}
		Card.HPGhostRow = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Card.HPGhostRow->SetVisibility(ESlateVisibility::Collapsed);
		Card.HPGhost = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		UWidget *const Parts[] = {Tree->ConstructWidget<USpacer>(USpacer::StaticClass()), Card.HPGhost.Get(),
								  Tree->ConstructWidget<USpacer>(USpacer::StaticClass())};
		for (UWidget *Part : Parts)
		{
			if (UHorizontalBoxSlot *PartSlot = Card.HPGhostRow->AddChildToHorizontalBox(Part))
			{
				PartSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				PartSlot->SetVerticalAlignment(VAlign_Fill);
			}
		}
		if (UOverlaySlot *RowSlot = Cast<UOverlaySlot>(Layers->InsertChildAt(1, Card.HPGhostRow)))
		{
			RowSlot->SetHorizontalAlignment(HAlign_Fill);
			RowSlot->SetVerticalAlignment(VAlign_Fill);
		}
	}

	void PushHPGhost(const FBattleHUDCard &Card)
	{
		using namespace BattleCardStyle;

		if (!Card.HPGhostRow || !Card.HPGhost)
		{
			return;
		}
		const float Fill = FMath::Clamp(Card.HPFraction, 0.0f, 1.0f);
		const float Ghost = FMath::Clamp(Card.HPGhostFraction, 0.0f, Fill);
		Card.HPGhostRow->SetVisibility(Ghost > 0.0f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		const float Weights[] = {Fill - Ghost, Ghost, 1.0f - Fill};
		for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Weights)); ++Index)
		{
			const UWidget *Part = Card.HPGhostRow->GetChildAt(Index);
			if (UHorizontalBoxSlot *PartSlot = Part ? Cast<UHorizontalBoxSlot>(Part->Slot) : nullptr)
			{
				FSlateChildSize Size(ESlateSizeRule::Fill);
				Size.Value = Weights[Index];
				PartSlot->SetSize(Size);
			}
		}
		Card.HPGhost->SetBrushColor(Card.bHPGhostKills ? HPGhostKillColor : HPGhostColor);
	}

	// D-257
	void BuildBuildupBar(UWidgetTree *Tree, FBattleHUDCard &Card, UVerticalBox *Rows, bool bNumber)
	{
		using namespace BattleCardStyle;

		USizeBox *BarSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarSize->SetHeightOverride(bNumber ? NumberBarHeight : BarHeight);
		UOverlay *BarLayers = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		BarSize->AddChild(BarLayers);

		Card.BuildupBar = MakeBar(Tree, Card.BuildupColour);
		if (UOverlaySlot *BarSlot = BarLayers->AddChildToOverlay(Card.BuildupBar))
		{
			BarSlot->SetHorizontalAlignment(HAlign_Fill);
			BarSlot->SetVerticalAlignment(VAlign_Fill);
		}
		UHorizontalBox *CrackRow = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		CrackRow->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UOverlaySlot *CrackRowSlot = BarLayers->AddChildToOverlay(CrackRow))
		{
			CrackRowSlot->SetHorizontalAlignment(HAlign_Fill);
			CrackRowSlot->SetVerticalAlignment(VAlign_Fill);
		}

		const auto AddGap = [Tree, CrackRow](float Weight)
		{
			USpacer *Gap = Tree->ConstructWidget<USpacer>(USpacer::StaticClass());
			if (UHorizontalBoxSlot *GapSlot = CrackRow->AddChildToHorizontalBox(Gap))
			{
				FSlateChildSize GapSize(ESlateSizeRule::Fill);
				GapSize.Value = Weight;
				GapSlot->SetSize(GapSize);
			}
		};
		float PreviousPosition = 0.0f;
		for (const float Position : BattleHUDView::GetCrackPositions())
		{
			AddGap(Position - PreviousPosition);
			USizeBox *MarkSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			MarkSize->SetWidthOverride(CrackWidth);
			UBorder *Mark = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Mark->SetBrushColor(CrackColor);
			MarkSize->AddChild(Mark);
			MarkSize->SetVisibility(ESlateVisibility::Hidden);
			if (UHorizontalBoxSlot *MarkSlot = CrackRow->AddChildToHorizontalBox(MarkSize))
			{
				MarkSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
				MarkSlot->SetVerticalAlignment(VAlign_Fill);
			}
			Card.CrackMarks.Add(MarkSize);
			PreviousPosition = Position;
		}
		AddGap(1.0f - PreviousPosition);
		if (bNumber)
		{
			Card.BuildupText = AddBarNumber(Tree, BarLayers);
		}

		if (UVerticalBoxSlot *BuildupSlot = Rows->AddChildToVerticalBox(BarSize))
		{
			BuildupSlot->SetPadding(FMargin(RowPadding));
		}
	}
}

FBattleCardParts BattleHUDCard::GetParts(EBattleCardLevel Level, bool bParty)
{
	FBattleCardParts Parts;
	Parts.bHPBar = Level != EBattleCardLevel::Hub;
	Parts.bBuildupBar = Level == EBattleCardLevel::Battle;  // D-216, SB-18
	Parts.bHPLine = Parts.bEPLine = Level != EBattleCardLevel::Hub && bParty;
	Parts.bBuildupLine = Level == EBattleCardLevel::Battle && bParty;
	Parts.bActions = false; // B-436g (D-260): the pips moved to the command menu's tab; OBSOLETE with ActionsText, kept until PIE (docs/PIE/Sweep.md)
	Parts.bStatus = Level == EBattleCardLevel::Battle;  // S-24 (Crown 2026-12-01): effect badges on every fight card; D-261's names stay in Intel
	Parts.bTier = false;
	Parts.bFixedWidth = Level != EBattleCardLevel::Hub;
	return Parts;
}

UTextBlock *BattleHUDCard::AddText(UWidgetTree *Tree, UVerticalBox *Box, int32 FontSize)
{
	UTextBlock *Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = FontSize;
	Text->SetFont(Font);
	Text->SetColorAndOpacity(FSlateColor(BattleCardStyle::TextColor));
	Text->SetAutoWrapText(true);
	if (UVerticalBoxSlot *BoxSlot = Box->AddChildToVerticalBox(Text))
	{
		BoxSlot->SetPadding(FMargin(BattleCardStyle::RowPadding));
	}
	return Text;
}

UBorder *BattleHUDCard::Build(UWidgetTree *Tree, FBattleHUDCard &Card, EBattleCardLevel Level)
{
	using namespace BattleCardStyle;

	const FBattleCardParts Parts = GetParts(Level, Card.bParty);
	Card.Frame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Card.Frame->SetBrush(FSlateColorBrush(CardColor));
	Card.Frame->SetPadding(FMargin(CardPadding));
	Card.Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
	USizeBox *Width = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	if (Parts.bFixedWidth)
	{
		Width->SetWidthOverride(CardWidth);
	}
	Card.WidthBox = Width;
	Card.Frame->SetContent(Width);
	UVerticalBox *Rows = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Width->AddChild(Rows);

	// S-24 (Crown, 2026-12-01: "Names should be on one line"): never wrapped or cut; a name wider than the card shrinks to fit.
	UScaleBox *NameFit = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	NameFit->SetStretch(EStretch::ScaleToFit);
	NameFit->SetStretchDirection(EStretchDirection::DownOnly);
	if (UVerticalBoxSlot *FitSlot = Rows->AddChildToVerticalBox(NameFit))
	{
		FitSlot->SetPadding(FMargin(RowPadding));
		FitSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	Card.NameText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo NameFont = Card.NameText->GetFont();
	NameFont.Size = NameFontSize;
	Card.NameText->SetFont(NameFont);
	Card.NameText->SetColorAndOpacity(FSlateColor(TextColor));
	Card.NameText->SetAutoWrapText(false);
	Card.NameText->SetJustification(ETextJustify::Center);
	NameFit->AddChild(Card.NameText);
	Card.DetailText = AddText(Tree, Rows, LineFontSize);  // D-229

	// Q-391
	if (Parts.bHPBar && Parts.bHPLine)
	{
		BuildNumberBar(Tree, Rows, PartyHPColor, Card.HPBar, Card.HPText);
		BuildHPGhost(Tree, Card);
	}
	else if (Parts.bHPBar)
	{
		USizeBox *BarSize = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarSize->SetHeightOverride(BarHeight);
		Card.HPBar = MakeBar(Tree, Card.bParty ? PartyHPColor : EnemyHPColor);
		BarSize->AddChild(Card.HPBar);
		if (UVerticalBoxSlot *BarSlot = Rows->AddChildToVerticalBox(BarSize))
		{
			BarSlot->SetPadding(FMargin(RowPadding));
		}
	}
	if (Parts.bEPLine)
	{
		Card.EPRow = BuildNumberBar(Tree, Rows, EPBarColor, Card.EPBar, Card.EPText);
		Card.EPRow->SetVisibility(Card.bShowEP ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Parts.bBuildupBar)
	{
		BuildBuildupBar(Tree, Card, Rows, Parts.bBuildupLine);
	}
	if (Parts.bActions)
	{
		Card.ActionsText = AddText(Tree, Rows, LineFontSize);
		Card.ActionsText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (Parts.bStatus)
	{
		BuildBadgeRow(Tree, Card, Rows);
	}
	if (Parts.bTier)
	{
		Card.TierText = AddText(Tree, Rows, LineFontSize);
		Card.TierText->SetJustification(ETextJustify::Center);
	}
	return Card.Frame;
}

void BattleHUDCard::Push(const FBattleHUDCard &Card)
{
	using namespace BattleCardStyle;

	SetTextSafe(Card.NameText, Card.Name);
	if (Card.Frame)
	{
		if (Card.bTargeted && Card.bParty)
		{
			Card.Frame->SetBrush(FSlateRoundedBoxBrush(CardColor, 0.0f, TargetedOutline, ActingFrameWidth));
		}
		else if (Card.bActing && Card.bParty)
		{
			Card.Frame->SetBrush(FSlateRoundedBoxBrush(CardColor, 0.0f, Card.ActingOutline, ActingFrameWidth));
		}
		else
		{
			Card.Frame->SetBrush(FSlateColorBrush(CardColor));
		}
	}
	SetTextSafe(Card.DetailText, Card.DetailLine);
	if (Card.DetailText)
	{
		Card.DetailText->SetVisibility(Card.DetailLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (Card.HPBar)
	{
		Card.HPBar->SetPercent(Card.HPFraction);
		if (Card.bParty)
		{
			Card.HPBar->SetFillColorAndOpacity(Card.bLowHP ? LowHPColor : PartyHPColor);
		}
	}
	if (!Card.bLowHP)
	{
		SetHPPulse(Card, 1.0f);
	}
	SetTextSafe(Card.HPText, Card.HPLine);
	PushHPGhost(Card);
	if (Card.EPBar)
	{
		Card.EPBar->SetPercent(Card.EPFraction);
	}
	SetTextSafe(Card.EPText, Card.EPLine);
	if (Card.EPText)
	{
		Card.EPText->SetColorAndOpacity(FSlateColor(Card.EPColour));
	}
	SetTextSafe(Card.ActionsText, Card.ActionsLine);
	PushBadges(Card);
	SetTextSafe(Card.TierText, Card.TierLine);
	if (Card.Frame)
	{
		Card.Frame->SetRenderOpacity(Card.bAlive ? 1.0f : DownedCardOpacity);
	}
	if (Card.BuildupBar)
	{
		Card.BuildupBar->SetPercent(Card.BuildupFraction);
		Card.BuildupBar->SetFillColorAndOpacity(Card.BuildupColour);
	}
	for (int32 Index = 0; Index < Card.CrackMarks.Num(); ++Index)
	{
		if (UWidget *Mark = Card.CrackMarks[Index])
		{
			Mark->SetVisibility(Index < Card.CracksShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		}
	}
	SetTextSafe(Card.BuildupText, Card.BuildupLine);
}

void BattleHUDCard::SetCompact(const FBattleHUDCard &Card, bool bCompact)
{
	using namespace BattleCardStyle;

	const auto ShowIf = [](UWidget *Widget, bool bShow)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	};
	if (Card.WidthBox)
	{
		Card.WidthBox->SetWidthOverride(bCompact ? CompactCardWidth : CardWidth);
	}
	ShowIf(Card.DetailText, !bCompact && !Card.DetailLine.IsEmpty());
	ShowIf(Card.EPRow, !bCompact && Card.bShowEP);
	ShowIf(Card.ActionsText, !bCompact);
}

void BattleHUDCard::SetHPPulse(const FBattleHUDCard &Card, float Opacity)
{
	if (Card.HPBar)
	{
		Card.HPBar->SetRenderOpacity(Card.bLowHP ? Opacity : 1.0f);
	}
	if (Card.HPGhost)
	{
		Card.HPGhost->SetRenderOpacity(Card.HPGhostFraction > 0.0f ? Opacity : 1.0f);
	}
}

#undef LOCTEXT_NAMESPACE
