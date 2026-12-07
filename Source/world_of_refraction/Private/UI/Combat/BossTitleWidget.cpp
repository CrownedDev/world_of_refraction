#include "UI/Combat/BossTitleWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "UI/Menus/MenuScreenStyle.h"

namespace BossTitleStyle
{
	// TODO: tune in PIE
	constexpr int32 FONT_SIZE = 56;
	constexpr float BOTTOM_PADDING = 160.0f;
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
		Screen->SetHorizontalAlignment(HAlign_Center);
		Screen->SetVerticalAlignment(VAlign_Bottom);
		Screen->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BossTitleStyle::BOTTOM_PADDING));
		Screen->SetVisibility(ESlateVisibility::HitTestInvisible);
		WidgetTree->RootWidget = Screen;
		NameText = WoRMenuStyle::MakeText(WidgetTree, BossTitleStyle::FONT_SIZE, WoRMenuStyle::TextColor, /*bBold=*/true);
		NameText->SetText(BossName);
		Screen->SetContent(NameText);
	}
	return Super::RebuildWidget();
}
