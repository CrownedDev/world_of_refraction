#include "UI/Combat/BossTitleWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "UI/Menus/MenuScreenStyle.h"

namespace BossTitleStyle
{
	// TODO: tune in PIE
	constexpr int32 FONT_SIZE = 56;
	// S-92: the lower third's left side, clear of the boss the entrance push centres (Souls-style lower-screen title)
	constexpr float LEFT_PADDING = 96.0f;
	constexpr float BOTTOM_PADDING = 220.0f;
}

void UBossTitleWidget::SetBossName(const FText &Name)
{
	BossName = Name;
	if (NameText)
	{
		NameText->SetText(BossName);
	}
}

FText UBossTitleWidget::GetBossName() const
{
	return BossName;
}

TSharedRef<SWidget> UBossTitleWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
		Screen->SetBrushColor(FLinearColor::Transparent);
		Screen->SetHorizontalAlignment(HAlign_Left);
		Screen->SetVerticalAlignment(VAlign_Bottom);
		Screen->SetPadding(FMargin(BossTitleStyle::LEFT_PADDING, 0.0f, 0.0f, BossTitleStyle::BOTTOM_PADDING));
		Screen->SetVisibility(ESlateVisibility::HitTestInvisible);
		WidgetTree->RootWidget = Screen;
		NameText = WoRMenuStyle::MakeText(WidgetTree, BossTitleStyle::FONT_SIZE, WoRMenuStyle::TextColor, /*bBold=*/true);
		NameText->SetText(BossName);
		Screen->SetContent(NameText);
	}
	return Super::RebuildWidget();
}
