
#include "UI/Menus/VendorScreenWidget.h"

#include "Components/Border.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBoxSlot.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "Rendering/SlateRenderer.h"
#include "HAL/IConsoleManager.h"
#include "Infusion/ElementColors.h"
#include "Inventory/InventoryConstants.h"
#include "Merchant/MerchantData.h"
#include "Party/Party.h"
#include "Player/WoRHubController.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Trial/TrialPoolLook.h"
#include "UI/Menus/LoadoutV2GridModel.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/Menus/YesNoBox.h"
#include "UI/WoRIconTable.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRVendorScreenWidget"

namespace VendorScreenStyle
{
	using namespace WoRMenuStyle;
	constexpr float LeftWidth = 600.0f;
	constexpr float MiddleWidth = 618.0f;
	constexpr float RightWidth = 504.0f;
	constexpr float PanelGap = 27.0f;
	constexpr float PanelPadding = 24.0f;
	constexpr float RowPaddingX = 15.0f;
	constexpr float RowPaddingY = 7.0f;
	constexpr float RowPadding = 15.0f;
	constexpr float ElementMarkWidth = 9.0f;
	constexpr float TierWidth = 60.0f;
	constexpr float RowIconSize = 28.0f;
	constexpr float AddButtonWidth = 42.0f;
	constexpr float CartListMaxHeight = 190.0f; // TODO: tune in PIE (about six lines at 1080p)
	constexpr float TierBadgeSize = 28.0f;
	constexpr float CountWidth = 75.0f;
	constexpr float PipSize = 12.0f;
	constexpr float PipGap = 4.0f;
	int32 GetMaxServiceTabs()
	{
		int32 Most = 0;
		for (const EMerchantType Vendor : TEnumRange<EMerchantType>())
		{
			Most = FMath::Max(Most, WoRVendorScreen::GetTabs(Vendor).Num());
		}
		return Most;
	}
	const TCHAR *const ChipGap = TEXT("        ");
	constexpr int32 GridColumns = WoRLoadoutV2Grid::COLUMNS;
	constexpr float TileSize = 93.0f;
	constexpr float TilePadding = 4.0f;
	constexpr float TileIconSize = 60.0f;
	// S-31b, S-31c: the portal shop's picture fills its box in the middle panel (mockup); TODO: tune in PIE
	constexpr float DetailPictureSize = 200.0f;
	constexpr float DetailPictureFrameHeight = 240.0f;
	constexpr int32 DetailStatRowCount = 8;  // S-31c: the most labelled details a piece has (v2 stats, Speed, Cells)
	constexpr float TileMarkInset = 6.0f;
	constexpr float TileLockRoom = WoRMenuStyle::TileLockBodyWidth + TileMarkInset;  // S-61: a locked tile's name stops left of the lock
	constexpr float FilterIconSize = 36.0f;
	constexpr float FilterPadding = 9.0f;
	constexpr float LockedTileOpacity = 0.35f;

	FLinearColor MarkColor(ESpellElement Element)
	{
		if (Element == ESpellElement::None)
		{
			return OffColor;
		}
		// D-106
		return ElementColors::NeedsTextOutline(Element) ? ElementColors::TextOutline : ElementColors::GetColorForElement(Element);
	}

	constexpr int32 TileWordMinFontSize = 12;
	constexpr float TileWordOverhangRoom = 4.0f;  // a first or last letter draws a little past its measured width

	/** S-64: a word wider than the name box (Health beside a lock) can't wrap, so the name shrinks until its widest word fits. */
	void FitTileWord(UTextBlock *Word, float BoxWidth)
	{
		const FSlateRenderer *Renderer = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetRenderer() : nullptr;
		FSlateFontInfo Font = Word->GetFont();
		Font.Size = SmallFontSize;
		if (Renderer)
		{
			const TSharedRef<FSlateFontMeasure> Measure = Renderer->GetFontMeasureService();
			TArray<FString> Words;
			Word->GetText().ToString().ParseIntoArrayWS(Words);
			const auto WidestWord = [&]()
			{
				float Widest = 0.0f;
				for (const FString &Each : Words)
				{
					Widest = FMath::Max(Widest, static_cast<float>(Measure->Measure(Each, Font).X));
				}
				return Widest;
			};
			while (Font.Size > TileWordMinFontSize && WidestWord() > BoxWidth - TileWordOverhangRoom)
			{
				--Font.Size;
			}
		}
		Word->SetFont(Font);
	}
}

UVendorScreenWidget::UVendorScreenWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

FText UVendorScreenWidget::GetLineAboveStock() const
{
	return EmptyText && EmptyText->GetVisibility() != ESlateVisibility::Collapsed ? EmptyText->GetText() : FText::GetEmpty();
}

FText UVendorScreenWidget::GetStockEmptyLine() const
{
	return StockEmptyText && StockEmptyText->GetVisibility() != ESlateVisibility::Collapsed ? StockEmptyText->GetText() : FText::GetEmpty();
}

FText UVendorScreenWidget::GetRuleLine() const
{
	return RuleText && RuleText->GetVisibility() != ESlateVisibility::Collapsed ? RuleText->GetText() : FText::GetEmpty();
}

FVector2D UVendorScreenWidget::GetDetailPictureBrushSize() const
{
	return DetailPicture ? FVector2D(DetailPicture->GetBrush().ImageSize) : FVector2D::ZeroVector;
}

float UVendorScreenWidget::GetDetailPictureSize()
{
	return VendorScreenStyle::DetailPictureSize;
}

UVendorScreenWidget *UVendorScreenWidget::Open(APlayerController *PC, EMerchantType InVendor, const UMerchantData *InMerchant)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[VendorScreen] No AWoRHubController with a root layout - is RootLayoutClass set?"));
		return nullptr;
	}
	if (WoRVendorScreen::GetTabs(InVendor).IsEmpty())
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[VendorScreen] The %s has no shop screen (D-193)"), *WoRGameNames::GetMerchantTypeName(InVendor).ToString());
		return nullptr;
	}
	UVendorScreenWidget *Screen = Cast<UVendorScreenWidget>(Root->PushToMenu(UVendorScreenWidget::StaticClass()));
	if (Screen)
	{
		Screen->SetVendor(InVendor, InMerchant, PC->GetPawn());
	}
	return Screen;
}

TSharedRef<SWidget> UVendorScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UVendorScreenWidget::BuildTree()
{
	using namespace VendorScreenStyle;

	UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
	Screen->SetBrushColor(ScreenColor);
	Screen->SetPadding(FMargin(ScreenPadding));
	WidgetTree->RootWidget = Screen;
	UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Screen->SetContent(Main);

	UHorizontalBox *Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UVerticalBox *Heading = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TitleText = MakeText(WidgetTree, TitleFontSize, TextColor, true);
	VendorLineText = MakeText(WidgetTree, SubtitleFontSize, DimColor);
	AddToColumn(Heading, TitleText);
	AddToColumn(Heading, VendorLineText);
	AddToRow(Header, Heading)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ChipsText = MakeText(WidgetTree, RowFontSize, TextColor, true);
	AddToRow(Header, ChipsText);
	AddToColumn(Main, Header);

	UHorizontalBox *ServiceRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(ServiceRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabPrev", "{TabPrev}")), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
	for (int32 Index = 0, Count = GetMaxServiceTabs(); Index < Count; ++Index)
	{
		UTextBlock *Label = nullptr;
		ServiceTabs.Add(MakeTab(WidgetTree, Label));
		ServiceTabLabels.Add(Label);
		AddToRow(ServiceRow, ServiceTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
	}
	AddToRow(ServiceRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabNext", "{TabNext}")), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
	AddToColumn(Main, ServiceRow, FMargin(0.0f, LineGap, 0.0f, 0.0f));

	UHorizontalBox *MemberRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(MemberRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeySubTabPrev", "{SubTabPrev}")), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
	for (int32 Index = 0; Index < PartyConstants::MAX_PARTY_MEMBERS; ++Index)
	{
		UTextBlock *Label = nullptr;
		MemberTabs.Add(MakeTab(WidgetTree, Label));
		MemberTabLabels.Add(Label);
		AddToRow(MemberRow, MemberTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
	}
	AddToRow(MemberRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeySubTabNext", "{SubTabNext}")), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
	AddToColumn(Main, MemberRow, FMargin(0.0f, LineGap, 0.0f, 0.0f));
	MemberTabRow = MemberRow;

	UHorizontalBox *Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToColumn(Main, Body, FMargin(0.0f, SectionGap, 0.0f, SectionGap))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UVerticalBox *Left = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	EmptyText = MakeWrappedText(WidgetTree, LineFontSize, DimColor);
	AddToColumn(Left, EmptyText, FMargin(0.0f, 0.0f, 0.0f, LineGap));
	RowScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	RowScroll->SetScrollBarVisibility(ESlateVisibility::Visible);
	AddToColumn(Left, RowScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UBorder *GridFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	GridFrame->SetBrushColor(PanelColor);
	GridFrame->SetPadding(FMargin(PanelPadding));
	UVerticalBox *GridColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	GridFrame->SetContent(GridColumn);
	UHorizontalBox *GridHeader = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	GridTitleText = MakeText(WidgetTree, RowFontSize, TextColor, true);
	GridCountText = MakeText(WidgetTree, LineFontSize, DimColor);
	AddToRow(GridHeader, GridTitleText, FMargin(0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	AddToRow(GridHeader, GridCountText, FMargin(0.0f), VAlign_Center);
	AddToColumn(GridColumn, GridHeader, FMargin(0.0f, 0.0f, 0.0f, LineGap));
	FilterRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToColumn(GridColumn, FilterRow, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	// S-71: an empty chip's line sits in the panel, where the tiles would be, so the panel doesn't move
	StockEmptyText = MakeWrappedText(WidgetTree, LineFontSize, DimColor);
	AddToColumn(GridColumn, StockEmptyText);
	GridScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	GridScroll->SetScrollBarVisibility(ESlateVisibility::Visible);
	GridPanel = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
	GridPanel->SetSlotPadding(FMargin(TilePadding));
	// S-31d: the grid keeps its tiles' width; stretched, a short row split the panel between its columns and left gaps
	if (UScrollBoxSlot *GridSlot = Cast<UScrollBoxSlot>(GridScroll->AddChild(GridPanel)))
	{
		GridSlot->SetHorizontalAlignment(HAlign_Left);
	}
	AddToColumn(GridColumn, GridScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UHorizontalBox *Legend = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UHorizontalBox *CartKey = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock *CartKeyText = MakeText(WidgetTree, SmallFontSize, DimColor);
	CartKeyText->SetText(LOCTEXT("LegendCart", "in the cart"));
	AddToRow(CartKey, MakeTileCorner(WidgetTree), FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Center);
	AddToRow(CartKey, CartKeyText, FMargin(0.0f, 0.0f, SectionGap, 0.0f), VAlign_Center);
	AddToRow(Legend, CartKey);
	LegendCart = CartKey;
	UTextBlock *LockKeyText = MakeText(WidgetTree, SmallFontSize, DimColor);
	LockKeyText->SetText(LOCTEXT("LegendLock", "locked: why is in the details"));
	AddToRow(Legend, MakeTileLock(WidgetTree), FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Center);
	AddToRow(Legend, LockKeyText, FMargin(0.0f), VAlign_Center);
	AddToColumn(GridColumn, Legend, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
	GridColumnWidget = GridFrame;
	AddToColumn(Left, GridFrame)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	AddToRow(Body, MakeSized(WidgetTree, LeftWidth, 0.0f, Left), FMargin(0.0f), VAlign_Fill);

	UBorder *Middle = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Middle->SetBrushColor(PanelColor);
	Middle->SetPadding(FMargin(PanelPadding));
	UVerticalBox *MiddleColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Middle->SetContent(MiddleColumn);
	DetailTitle = MakeWrappedText(WidgetTree, NameFontSize, TextColor, true);
	DetailTitleBadge = MakeIcon(WidgetTree, TierBadgeSize);
	UHorizontalBox *TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	// S-31d: auto-wrap in an auto slot wrapped a two-word name; it wraps at the panel's width less the badge, which stays beside it
	DetailTitle->SetAutoWrapText(false);
	DetailTitle->SetWrapTextAt(MiddleWidth - 2.0f * PanelPadding - TierBadgeSize - WordGap);
	AddToRow(TitleRow, DetailTitle, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Center);
	AddToRow(TitleRow, DetailTitleBadge, FMargin(0.0f), VAlign_Center);
	AddToColumn(MiddleColumn, TitleRow, FMargin(0.0f, 0.0f, 0.0f, LineGap));
	DetailKind = MakeWrappedText(WidgetTree, LineFontSize, DimColor);
	AddToColumn(MiddleColumn, DetailKind, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	UBorder *PictureFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	PictureFrame->SetBrushColor(PlateColor);
	PictureFrame->SetHorizontalAlignment(HAlign_Center);
	PictureFrame->SetVerticalAlignment(VAlign_Center);
	DetailPicture = MakeIcon(WidgetTree, DetailPictureSize);
	UImage *PictureCentre = nullptr;
	PictureFrame->SetContent(MakeIconStack(WidgetTree, DetailPicture, DetailPictureSize, PictureCentre));
	SetIconBrushSize(DetailPicture, DetailPictureSize);  // S-31d: the size override alone is lost (SetIconBrushSize)
	SetIconBrushSize(PictureCentre, DetailPictureSize * AdapterCentreScale);
	DetailPictureCentre = PictureCentre;
	USizeBox *PictureBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PictureBox->SetHeightOverride(DetailPictureFrameHeight);  // the panel's width, a fixed height
	PictureBox->AddChild(PictureFrame);
	DetailPictureFrame = PictureBox;
	AddToColumn(MiddleColumn, DetailPictureFrame, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	SetShown(DetailPictureFrame, false);
	for (int32 Index = 0; Index < DetailStatRowCount; ++Index)
	{
		UHorizontalBox *StatRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock *Label = MakeText(WidgetTree, LineFontSize, DimColor);
		UTextBlock *Value = MakeText(WidgetTree, LineFontSize, TextColor, true);
		AddToRow(StatRow, Label, FMargin(0.0f, 0.0f, WordGap, 0.0f))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToRow(StatRow, Value, FMargin(0.0f));
		AddToColumn(MiddleColumn, StatRow, FMargin(0.0f, 0.0f, 0.0f, Index + 1 < DetailStatRowCount ? 0.0f : SectionGap));
		SetShown(StatRow, false);
		DetailStatRows.Add(StatRow);
		DetailStatLabels.Add(Label);
		DetailStatValues.Add(Value);
	}
	DetailLines = MakeWrappedText(WidgetTree, LineFontSize, DimColor);
	AddToColumn(MiddleColumn, DetailLines, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	DetailEffectIcon = MakeIcon(WidgetTree, TierBadgeSize);
	DetailEffectText = MakeWrappedText(WidgetTree, LineFontSize, DimColor);
	UHorizontalBox *EffectRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(EffectRow, DetailEffectIcon, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Top);
	AddToRow(EffectRow, DetailEffectText, FMargin(0.0f), VAlign_Top)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	DetailEffectRow = EffectRow;
	AddToColumn(MiddleColumn, EffectRow, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	SetShown(DetailEffectRow, false);
	RuleText = MakeWrappedText(WidgetTree, LineFontSize, DimColor);
	AddToColumn(MiddleColumn, RuleText);
	AddToRow(Body, MakeSized(WidgetTree, MiddleWidth, 0.0f, Middle), FMargin(PanelGap, 0.0f, 0.0f, 0.0f), VAlign_Fill);

	UBorder *Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrushColor(PanelColor);
	Panel->SetPadding(FMargin(PanelPadding));
	UVerticalBox *PanelColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(PanelColumn);
	UTextBlock *DetailsHeading = MakeText(WidgetTree, RowFontSize, TextColor, true);
	DetailsHeading->SetText(LOCTEXT("DetailsHeading", "Details"));
	AddToColumn(PanelColumn, DetailsHeading, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	PayLabel = MakeText(WidgetTree, LineFontSize, DimColor);
	AddToColumn(PanelColumn, PayLabel);
	DetailPay = MakeWrappedText(WidgetTree, RowFontSize, TextColor, true);
	AddToColumn(PanelColumn, DetailPay, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	DetailChanges = MakeWrappedText(WidgetTree, LineFontSize, TextColor);
	AddToColumn(PanelColumn, DetailChanges, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	DetailShort = MakeWrappedText(WidgetTree, LineFontSize, WarnColor);
	AddToColumn(PanelColumn, DetailShort, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	SetShown(DetailShort, false);
	BuyForButton = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	BuyForButton->SetBrushColor(PlateColor);
	BuyForButton->SetPadding(FMargin(RowPadding));
	BuyForText = MakeHintText(WidgetTree, LineFontSize, TextColor);
	BuyForButton->SetContent(BuyForText);
	AddToColumn(PanelColumn, BuyForButton, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	AddToColumn(PanelColumn, GetOrMakeYesNoBox(), FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	WholeStackText = MakeHintText(WidgetTree, LineFontSize, CyanColor);
	AddToColumn(PanelColumn, WholeStackText, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	StatusText = MakeWrappedText(WidgetTree, LineFontSize, GoodColor);
	AddToColumn(PanelColumn, StatusText);
	DetailPanel = MakeSized(WidgetTree, RightWidth, 0.0f, Panel);

	UBorder *CartFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	CartFrame->SetBrushColor(PanelColor);
	CartFrame->SetPadding(FMargin(PanelPadding));
	UVerticalBox *CartColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	CartFrame->SetContent(CartColumn);
	UTextBlock *CartHeading = MakeText(WidgetTree, RowFontSize, DimColor, true);
	CartHeading->SetText(LOCTEXT("CartHeading", "Cart"));
	AddToColumn(CartColumn, CartHeading, FMargin(0.0f, 0.0f, 0.0f, LineGap));
	CartLinesText = MakeWrappedText(WidgetTree, LineFontSize, TextColor);
	UScrollBox *CartScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	CartScroll->SetScrollBarVisibility(ESlateVisibility::Visible);
	CartScroll->AddChild(CartLinesText);
	USizeBox *CartListBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	CartListBox->SetMaxDesiredHeight(CartListMaxHeight);
	CartListBox->SetContent(CartScroll);
	AddToColumn(CartColumn, CartListBox, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	CartTotalText = MakeWrappedText(WidgetTree, LineFontSize, TextColor, true);
	AddToColumn(CartColumn, CartTotalText, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	PurchaseButton = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	PurchaseButton->SetPadding(FMargin(RowPadding));
	PurchaseButton->SetHorizontalAlignment(HAlign_Center);
	PurchaseText = MakeHintText(WidgetTree, RowFontSize, TextColor, true);
	WoRKeyHints::SetHint(PurchaseText, LOCTEXT("Purchase", "{Toggle}  Buy"));
	PurchaseButton->SetContent(PurchaseText);
	AddToColumn(CartColumn, PurchaseButton);
	CartPanel = MakeSized(WidgetTree, RightWidth, 0.0f, CartFrame);

	UVerticalBox *Side = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	DetailScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	DetailScroll->SetScrollBarVisibility(ESlateVisibility::Visible);
	DetailScroll->AddChild(DetailPanel);
	AddToColumn(Side, DetailScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	AddToColumn(Side, CartPanel, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
	AddToRow(Body, Side, FMargin(PanelGap, 0.0f, 0.0f, 0.0f), VAlign_Fill);

	HintsText = MakeHintBar(WidgetTree);
	AddToColumn(Main, HintsText)->SetHorizontalAlignment(HAlign_Right);
}

UVendorScreenWidget::FRowWidgets UVendorScreenWidget::BuildRow()
{
	using namespace VendorScreenStyle;

	FRowWidgets Widgets;
	UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetPadding(FMargin(RowPaddingX, RowPaddingY));
	UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Frame->SetContent(Line);

	UBorder *ElementMark = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	AddToRow(Line, MakeSized(WidgetTree, ElementMarkWidth, 0.0f, ElementMark), FMargin(0.0f, 0.0f, RowPaddingX, 0.0f), VAlign_Fill);
	UImage *Icon = MakeIcon(WidgetTree, RowIconSize);
	AddToRow(Line, Icon, FMargin(0.0f, 0.0f, RowPaddingX, 0.0f), VAlign_Center);
	UVerticalBox *Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox *NameLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock *Name = MakeText(WidgetTree, RowFontSize, TextColor, true);
	UTextBlock *Sub = MakeText(WidgetTree, SmallFontSize, DimColor);
	Sub->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);  // S-52: a long line ran under the tier badge
	AddToRow(NameLine, Name, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Center);
	AddToRow(NameLine, Sub, FMargin(0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	AddToColumn(Words, NameLine);
	UHorizontalBox *PipRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 Index = 0; Index < InventoryConstants::ITEM_SLOTS_MAX; ++Index)
	{
		UBorder *Pip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		AddToRow(PipRow, MakeSized(WidgetTree, PipSize, PipSize, Pip), FMargin(0.0f, 0.0f, PipGap, 0.0f));
		Widgets.Pips.Add(Pip);
	}
	AddToColumn(Words, PipRow, FMargin(0.0f, LineGap, 0.0f, 0.0f));
	Widgets.PipRow = PipRow;
	// S-52b: the words stop a gap before the tier badge's column and never draw into it
	Words->SetClipping(EWidgetClipping::ClipToBounds);
	AddToRow(Line, Words, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UTextBlock *Tier = MakeText(WidgetTree, LineFontSize, DimColor, true);
	UImage *TierBadge = MakeIcon(WidgetTree, TierBadgeSize);
	UHorizontalBox *TierCell = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(TierCell, TierBadge);
	AddToRow(TierCell, Tier);
	AddToRow(Line, MakeSized(WidgetTree, TierWidth, 0.0f, TierCell), FMargin(0.0f), VAlign_Center);
	UTextBlock *Count = MakeText(WidgetTree, LineFontSize, CyanColor, true);
	AddToRow(Line, MakeSized(WidgetTree, CountWidth, 0.0f, Count), FMargin(0.0f, 0.0f, RowPaddingX, 0.0f), VAlign_Center);
	UBorder *AddButton = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	AddButton->SetBrushColor(PlateColor);
	AddButton->SetHorizontalAlignment(HAlign_Center);
	UTextBlock *Plus = MakeText(WidgetTree, RowFontSize, TextColor, true);
	Plus->SetText(LOCTEXT("RowAdd", "+"));
	AddButton->SetContent(Plus);
	AddToRow(Line, MakeSized(WidgetTree, AddButtonWidth, 0.0f, AddButton), FMargin(0.0f), VAlign_Center);

	if (UScrollBoxSlot *RowSlot = Cast<UScrollBoxSlot>(RowScroll->AddChild(Frame)))
	{
		RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, LineGap));
	}
	Widgets.Frame = Frame;
	Widgets.ElementMark = ElementMark;
	Widgets.Name = Name;
	Widgets.Sub = Sub;
	Widgets.Tier = Tier;
	Widgets.Count = Count;
	Widgets.Icon = Icon;
	Widgets.TierBadge = TierBadge;
	Widgets.AddButton = AddButton;
	return Widgets;
}

UVendorScreenWidget::FTileWidgets UVendorScreenWidget::BuildTile(int32 Index)
{
	using namespace VendorScreenStyle;

	FTileWidgets Widgets;
	UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	UOverlay *Layers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Frame->SetContent(MakeSized(WidgetTree, TileSize, TileSize, Layers));
	const auto AddLayer = [Layers](UWidget *Layer, EHorizontalAlignment HAlign, EVerticalAlignment VAlign, float Inset)
	{
		UOverlaySlot *LayerSlot = Layers->AddChildToOverlay(Layer);
		LayerSlot->SetHorizontalAlignment(HAlign);
		LayerSlot->SetVerticalAlignment(VAlign);
		LayerSlot->SetPadding(FMargin(Inset));
	};
	UImage *Icon = MakeIcon(WidgetTree, TileIconSize);
	UImage *Centre = nullptr;
	AddLayer(MakeIconStack(WidgetTree, Icon, TileIconSize, Centre), HAlign_Center, VAlign_Center, 0.0f);
	UTextBlock *Word = MakeText(WidgetTree, SmallFontSize, DimColor);
	Word->SetAutoWrapText(true);
	Word->SetJustification(ETextJustify::Center);
	// S-57: a long name (Damage Stone) stops above the tier badge and the count instead of running under them
	USizeBox *WordBox = MakeSized(WidgetTree, TileSize - 2.0f * TileMarkInset, TileSize - 2.0f * TileMarkInset - TierBadgeSize, Word);
	WordBox->SetClipping(EWidgetClipping::ClipToBounds);
	if (USizeBoxSlot *WordSlot = Cast<USizeBoxSlot>(Word->Slot))
	{
		WordSlot->SetVerticalAlignment(VAlign_Center);  // a short name stays centred in the space above the marks
	}
	AddLayer(WordBox, HAlign_Center, VAlign_Top, TileMarkInset);
	UImage *TierBadge = MakeIcon(WidgetTree, TierBadgeSize);
	AddLayer(TierBadge, HAlign_Left, VAlign_Bottom, TileMarkInset);
	UTextBlock *TierText = MakeText(WidgetTree, SmallFontSize, DimColor, true);
	AddLayer(TierText, HAlign_Left, VAlign_Bottom, TileMarkInset);
	UTextBlock *Count = MakeText(WidgetTree, SmallFontSize, TextColor, true);
	AddLayer(Count, HAlign_Right, VAlign_Bottom, TileMarkInset);
	UWidget *InCart = MakeTileCorner(WidgetTree);
	AddLayer(InCart, HAlign_Right, VAlign_Top, 0.0f);
	UWidget *Lock = MakeTileLock(WidgetTree);
	AddLayer(Lock, HAlign_Right, VAlign_Top, TileMarkInset);
	GridPanel->AddChildToUniformGrid(Frame, Index / GridColumns, Index % GridColumns);

	Widgets.Frame = Frame;
	Widgets.Icon = Icon;
	Widgets.IconCentre = Centre;
	Widgets.Word = Word;
	Widgets.TierBadge = TierBadge;
	Widgets.TierText = TierText;
	Widgets.Count = Count;
	Widgets.InCart = InCart;
	Widgets.Lock = Lock;
	return Widgets;
}

void UVendorScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	ResetState();
}

void UVendorScreenWidget::SetVendor(EMerchantType InVendor, const UMerchantData *InMerchant, AActor *InPayer)
{
	Vendor = InVendor;
	Merchant = InMerchant ? InMerchant : WoRVendorScreen::FindMerchant(GetWorld(), InVendor);
	Payer = InPayer ? InPayer : GetOwningPlayerPawn();
	ResetState();
	UE_LOG(LogWoRUI, Log, TEXT("[VendorScreen] Showing the %s (%d member(s))"), *WoRGameNames::GetMerchantTypeName(Vendor).ToString(), Members.Num());
}

void UVendorScreenWidget::ResetState()
{
	Tabs = WoRVendorScreen::GetTabs(Vendor);
	TabIndex = FMath::Max(0, Tabs.IndexOfByPredicate([](EVendorScreenTab Tab) { return WoRVendorScreen::IsBuilt(Tab); }));
	MemberIndex = 0;
	SelectedRow = 0;
	bConfirming = false;
	bConfirmingAll = false;
	bWholeStack = false;
	MergeTargets.Reset();
	UpgradeTargets.Reset();
	Cart.Reset();
	Filters.Reset();
	bOnFilters = false;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection();
}

bool UVendorScreenWidget::NativeOnHandleBackAction()
{
	if (IsOnFilters() && !bConfirming && !bConfirmingAll)
	{
		MoveInGrid(0, 1);
		return true;
	}
	if (!bConfirming && !bConfirmingAll)
	{
		return Super::NativeOnHandleBackAction();
	}
	if (YesNoBox && YesNoBox->IsOpen())
	{
		YesNoBox->Choose(false);
		return true;
	}
	bConfirming = false;
	bConfirmingAll = false;
	RefreshSelection();
	return true;
}

UWidget *UVendorScreenWidget::NativeGetDesiredFocusTarget() const
{
	return const_cast<UVendorScreenWidget *>(this);
}

FName UVendorScreenWidget::MemberKey() const
{
	return Members.IsValidIndex(MemberIndex) ? Members[MemberIndex].Key : NAME_None;
}

const FVendorScreenRow *UVendorScreenWidget::FocusedRow() const
{
	// S-31c: on a filter with nothing in it, nothing is focused (the old tile isn't on show)
	if (IsTileGrid() && !ShownRows.Contains(SelectedRow))
	{
		return nullptr;
	}
	return Page.Rows.IsValidIndex(SelectedRow) ? &Page.Rows[SelectedRow] : nullptr;
}

void UVendorScreenWidget::RefreshData()
{
	using namespace VendorScreenStyle;

	UWorld *World = GetWorld();
	Members = WoRLoadoutScreen::BuildMembers(World);
	MemberIndex = Members.Num() > 0 ? FMath::Clamp(MemberIndex, 0, Members.Num() - 1) : 0;
	const bool bBuy = IsBuy();
	const bool bMerge = GetTab() == EVendorScreenTab::Merge;
	switch (GetTab())
	{
	case EVendorScreenTab::Buy:
		Page = WoRVendorScreen::BuildBuyPage(World, Merchant.Get(), Payer.Get(), MemberKey(), Cart);
		break;
	case EVendorScreenTab::ItemSlots:
		Page = WoRVendorScreen::BuildItemSlotsPage(World, Payer.Get());
		break;
	case EVendorScreenTab::Repair:
		Page = WoRVendorScreen::BuildRepairPage(World, Payer.Get());
		break;
	case EVendorScreenTab::Curses:
		Page = WoRVendorScreen::BuildCursesPage(World, Payer.Get());
		break;
	case EVendorScreenTab::Release:
		Page = WoRVendorScreen::BuildReleasePage(World, Payer.Get());
		break;
	case EVendorScreenTab::PortalBuy:
		Page = WoRVendorScreen::BuildPortalShopPage(World, Payer.Get());
		break;
	case EVendorScreenTab::Merge:
		Page = WoRVendorScreen::BuildMergePage(World, MemberKey(), MergeTargets);
		break;
	case EVendorScreenTab::Upgrade:
		Page = WoRVendorScreen::BuildUpgradePage(World, MemberKey(), UpgradeTargets);
		break;
	default:
		Page = WoRVendorScreen::BuildPage(World, Vendor, GetTab(), MemberKey());
		break;
	}
	SelectedRow = Page.Rows.Num() > 0 ? FMath::Clamp(SelectedRow, 0, Page.Rows.Num() - 1) : 0;
	const FVendorGridFilter Picked = Filters.IsValidIndex(FilterIndex) ? Filters[FilterIndex] : FVendorGridFilter();
	Filters = IsTileGrid() ? WoRVendorScreen::GetGridFilters(Page.Rows, GetTab()) : TArray<FVendorGridFilter>();
	FilterIndex = FMath::Max(0, Filters.IndexOfByKey(Picked));
	bOnFilters = bOnFilters && Filters.Num() > 1;
	UpdateShownRows();

	if (!TitleText || !RowScroll)
	{
		return;
	}
	RefreshCart();
	SetShown(MemberTabRow, HasMemberTabs());
	TitleText->SetText(WoRGameNames::GetMerchantTypeName(Vendor));
	VendorLineText->SetText(WoRVendorScreen::GetVendorLine(Vendor));
	TArray<FText> Chips;
	for (const FPauseMenuChip &Chip : WoRVendorScreen::BuildChips(World, Vendor))
	{
		Chips.Add(FText::Format(LOCTEXT("Chip", "{0} {1}"), Chip.Value, Chip.Label));
	}
	ChipsText->SetText(FText::Join(FText::FromString(ChipGap), Chips));

	for (int32 Index = 0; Index < ServiceTabs.Num(); ++Index)
	{
		const bool bShown = Tabs.IsValidIndex(Index);
		SetShown(ServiceTabs[Index], bShown);
		if (bShown)
		{
			const bool bLit = Index == TabIndex;
			ServiceTabLabels[Index]->SetText(WoRVendorScreen::GetTabName(Tabs[Index]));
			ServiceTabs[Index]->SetBrushColor(bLit ? FocusColor : PlateColor);
			ServiceTabLabels[Index]->SetColorAndOpacity(FSlateColor(bLit ? TextColor : WoRVendorScreen::IsBuilt(Tabs[Index]) ? DimColor : OffColor));
		}
	}
	for (int32 Index = 0; Index < MemberTabs.Num(); ++Index)
	{
		const bool bShown = Members.IsValidIndex(Index);
		SetShown(MemberTabs[Index], bShown);
		if (bShown)
		{
			MemberTabLabels[Index]->SetText(Members[Index].Name);
			MemberTabs[Index]->SetBrushColor(Index == MemberIndex ? FocusColor : PlateColor);
			MemberTabLabels[Index]->SetColorAndOpacity(FSlateColor(Index == MemberIndex ? TextColor : DimColor));
		}
	}
	const bool bFilteredOut = IsTileGrid() && ShownRows.IsEmpty() && !Page.Rows.IsEmpty();
	const FText AboveRows = Page.EmptyNote.IsEmpty() ? Page.Intro : Page.EmptyNote;
	EmptyText->SetText(AboveRows);
	SetShown(EmptyText, !AboveRows.IsEmpty());
	StockEmptyText->SetText(LOCTEXT("EmptyFilter", "None of this kind here."));
	SetShown(StockEmptyText, bFilteredOut);
	FText Hints;
	switch (GetTab())
	{
	case EVendorScreenTab::Buy:
		Hints = LOCTEXT("HintsBuy", "{Arrows}  Move        {Confirm}  Add        {Second}  Take one back        {SubTabs}  For        {Toggle}  Buy        {Tabs}  Service        {Back}  Leave");
		break;
	case EVendorScreenTab::ItemSlots:
		Hints = LOCTEXT("HintsItemSlots", "{Tabs}  Service        {Confirm}  Buy        {Back}  Leave");
		break;
	case EVendorScreenTab::Repair:
		Hints = LOCTEXT("HintsRepair", "{Tabs}  Service        {Confirm}  Repair this        {Toggle}  Repair all        {Back}  Leave");
		break;
	case EVendorScreenTab::Curses:
		Hints = LOCTEXT("HintsCurses", "{Tabs}  Service        {Confirm}  Cleanse        {Back}  Leave");
		break;
	case EVendorScreenTab::Release:
		Hints = LOCTEXT("HintsRelease", "{Tabs}  Service        {Confirm}  Release        {Back}  Leave");
		break;
	case EVendorScreenTab::PortalBuy:
		Hints = LOCTEXT("HintsPortalBuy", "{Arrows}  Move        {Confirm}  Buy        {Back}  Leave");
		break;
	case EVendorScreenTab::Merge:
		Hints = LOCTEXT("HintsMerge", "{SubTabs}  Character        {Tabs}  Service        Left / Right  Tier        {Confirm}  Merge        {Back}  Leave");
		break;
	case EVendorScreenTab::Upgrade:
		Hints = LOCTEXT("HintsUpgrade", "{SubTabs}  Character        {Tabs}  Service        {Second}  Tier        {Confirm}  Upgrade        {Back}  Leave");
		break;
	case EVendorScreenTab::SkillUpgrade:
		Hints = LOCTEXT("HintsSkillUpgrade", "{SubTabs}  Character        {Tabs}  Service        {Confirm}  Upgrade        {Back}  Leave");
		break;
	default:
		Hints = FText::FormatNamed(LOCTEXT("Hints", "{SubTabs}  Character        {Tabs}  Service        {Confirm}  {Verb}        {Toggle}  Whole stack        {Back}  Leave"), TEXT("Verb"),
							  WoRVendorScreen::GetTabName(GetTab()));
		break;
	}
	if (IsOnFilters())
	{
		Hints = LOCTEXT("HintsFilters", "{Arrows}  Filter        {Confirm}  To the tiles        {Back}  Back");
	}
	WoRKeyHints::SetHint(HintsText, Hints);
	SetShown(RowScroll, !IsTileGrid());
	SetShown(GridColumnWidget, IsTileGrid());
	RefreshGrid();

	while (RowWidgets.Num() < Page.Rows.Num())
	{
		RowWidgets.Add(BuildRow());
	}
	for (int32 Index = 0; Index < RowWidgets.Num(); ++Index)
	{
		const FRowWidgets &Widgets = RowWidgets[Index];
		const bool bShown = Page.Rows.IsValidIndex(Index);
		SetShown(Widgets.Frame.Get(), bShown);
		if (!bShown || !Widgets.ElementMark.IsValid() || !Widgets.Name.IsValid() || !Widgets.Sub.IsValid() || !Widgets.PipRow.IsValid() ||
			!Widgets.Tier.IsValid() || !Widgets.Count.IsValid())
		{
			continue;
		}
		const FVendorScreenRow &Row = Page.Rows[Index];
		const bool bRefused = !Row.Refusal.IsEmpty();
		Widgets.ElementMark->SetBrushColor(MarkColor(Row.Element));
		Widgets.Name->SetText(Row.Name);
		Widgets.Name->SetColorAndOpacity(FSlateColor(bRefused ? OffColor : TextColor));
		Widgets.Sub->SetText(bRefused ? Row.Refusal : Row.KindLine);
		Widgets.Sub->SetColorAndOpacity(FSlateColor(bRefused ? WarnColor : DimColor));
		SetShown(Widgets.PipRow.Get(), Row.SlotsMax > 0);
		for (int32 Pip = 0; Pip < Widgets.Pips.Num(); ++Pip)
		{
			if (UBorder *Mark = Widgets.Pips[Pip].Get())
			{
				Mark->SetBrushColor(Pip < Row.Slots ? CyanColor : Pip < Row.SlotsMax ? TrackColor : FLinearColor::Transparent);
			}
		}
		SetIcon(Widgets.Icon.Get(), WoRIcons::Find(Row.Icon));
		const bool bTierBadge = SetIcon(Widgets.TierBadge.Get(), Row.bTierBadge ? WoRIcons::GetTierBadge(Row.TierValue) : nullptr);
		Widgets.Tier->SetText(bTierBadge ? FText::GetEmpty() : Row.Tier);
		Widgets.Count->SetText(!Row.State.IsEmpty()						  ? Row.State
							   : Row.Row.Count > (bBuy ? 0 : 1) && !bMerge ? FText::Format(LOCTEXT("StackCount", "x{0}"), FText::AsNumber(Row.Row.Count))
																		   : FText::GetEmpty());
		Widgets.Count->SetColorAndOpacity(FSlateColor(Row.bStateIsBad ? WarnColor : CyanColor));
		if (UBorder *AddButton = Widgets.AddButton.Get())
		{
			AddButton->SetVisibility(!bBuy ? ESlateVisibility::Collapsed : bRefused ? ESlateVisibility::Hidden : ESlateVisibility::Visible);
		}
	}
}

void UVendorScreenWidget::UpdateShownRows()
{
	ShownRows.Reset();
	const FVendorGridFilter Filter = Filters.IsValidIndex(FilterIndex) ? Filters[FilterIndex] : FVendorGridFilter();
	for (int32 Index = 0; Index < Page.Rows.Num(); ++Index)
	{
		if (WoRVendorScreen::PassesFilter(Page.Rows[Index], Filter))
		{
			ShownRows.Add(Index);
		}
	}
	if (!ShownRows.IsEmpty() && !ShownRows.Contains(SelectedRow))
	{
		SelectedRow = ShownRows[0];
	}
}

void UVendorScreenWidget::RefreshGrid()
{
	using namespace VendorScreenStyle;

	if (!GridPanel || !IsTileGrid())
	{
		return;
	}
	const bool bBuy = IsBuy();
	GridTitleText->SetText(WoRVendorScreen::GetGridTitle(GetTab()));
	GridCountText->SetText(WoRVendorScreen::GetGridCount(Vendor, GetTab(), ShownRows.Num()));

	SetShown(FilterRow, Filters.Num() > 1);
	while (FilterTabs.Num() < Filters.Num())
	{
		UBorder *Tab = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Tab->SetPadding(FMargin(FilterPadding));
		UHorizontalBox *Content = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Tab->SetContent(Content);
		UImage *Icon = MakeIcon(WidgetTree, FilterIconSize);
		UTextBlock *Label = MakeText(WidgetTree, SmallFontSize, TextColor, true);
		AddToRow(Content, Icon, FMargin(0.0f), VAlign_Center);
		AddToRow(Content, Label, FMargin(0.0f), VAlign_Center);
		AddToRow(FilterRow, Tab, FMargin(0.0f, 0.0f, TabGap, 0.0f));
		FilterTabs.Add(Tab);
		FilterIcons.Add(Icon);
		FilterLabels.Add(Label);
	}
	for (int32 Index = 0; Index < FilterTabs.Num(); ++Index)
	{
		const bool bShown = Filters.IsValidIndex(Index);
		SetShown(FilterTabs[Index], bShown);
		if (!bShown)
		{
			continue;
		}
		FilterTabs[Index]->SetBrushColor(Index == FilterIndex ? FocusColor : PlateColor);
		const FWoRIcon Icon = WoRVendorScreen::GetFilterIcon(Filters[Index]);
		const bool bPicture = SetIcon(FilterIcons[Index], WoRIcons::Find(Icon));
		FilterLabels[Index]->SetText(Icon.Name);
		SetShown(FilterLabels[Index], !bPicture);
	}

	while (TileWidgets.Num() < ShownRows.Num())
	{
		TileWidgets.Add(BuildTile(TileWidgets.Num()));
	}
	for (int32 Index = 0; Index < TileWidgets.Num(); ++Index)
	{
		const FTileWidgets &Tile = TileWidgets[Index];
		const bool bShown = ShownRows.IsValidIndex(Index);
		SetShown(Tile.Frame.Get(), bShown);
		if (!bShown || !Tile.Icon.IsValid() || !Tile.Word.IsValid() || !Tile.TierText.IsValid() || !Tile.Count.IsValid())
		{
			continue;
		}
		const FVendorScreenRow &Row = Page.Rows[ShownRows[Index]];
		const bool bRefused = !Row.Refusal.IsEmpty();
		// S-31b: as the v6 grid's item tile (GetItemIcon), a potion without a picture of its own shows its effect's
		UTexture2D *Own = WoRIcons::Find(Row.Icon);
		const bool bPicture = SetIcon(Tile.Icon.Get(), Own ? Own : WoRIcons::Find(Row.EffectIcon));
		SetIcon(Tile.IconCentre.Get(), Own ? WoRIcons::FindCentre(Row.Icon) : nullptr);
		Tile.Icon->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, bRefused ? LockedTileOpacity : 1.0f));
		Tile.Word->SetText(Row.Name);
		Tile.Word->SetColorAndOpacity(FSlateColor(bRefused ? OffColor : DimColor));
		SetShown(Tile.Word.Get(), !bPicture);
		const bool bBadge = SetIcon(Tile.TierBadge.Get(), Row.bTierBadge ? WoRIcons::GetTierBadge(Row.TierValue) : nullptr);
		Tile.TierText->SetText(Row.Tier);
		SetShown(Tile.TierText.Get(), !bBadge && !Row.Tier.IsEmpty());
		Tile.Count->SetText(FText::Format(LOCTEXT("TileCount", "x{0}"), FText::AsNumber(Row.Row.Count)));
		SetShown(Tile.Count.Get(), Row.Row.Count > 1);
		SetShown(Tile.InCart.Get(), bBuy && Row.Row.Count > 0);
		SetShown(Tile.Lock.Get(), bRefused);
		// S-63: the name's box itself narrows beside the lock; a fixed-width box in a narrower padding spilled past both edges
		if (USizeBox *WordBox = Cast<USizeBox>(Tile.Word->GetParent()))
		{
			const float LockRoom = bRefused ? TileLockRoom : 0.0f;
			WordBox->SetWidthOverride(TileSize - 2.0f * TileMarkInset - LockRoom);
			FitTileWord(Tile.Word.Get(), TileSize - 2.0f * TileMarkInset - LockRoom);
			if (UOverlaySlot *WordLayer = Cast<UOverlaySlot>(WordBox->Slot))
			{
				WordLayer->SetPadding(FMargin(TileMarkInset, TileMarkInset, TileMarkInset + LockRoom, TileMarkInset));
			}
		}
	}
	SetShown(LegendCart, bBuy);
}

int32 UVendorScreenWidget::FindTileUnder(const FPointerEvent &MouseEvent) const
{
	const int32 Tile = WoRMenuStyle::FindScrolledRowUnder(GridScroll, FMath::Min(TileWidgets.Num(), ShownRows.Num()),
														  [this](int32 Index) -> const UWidget * { return TileWidgets[Index].Frame.Get(); },
														  MouseEvent.GetScreenSpacePosition());
	return Tile == INDEX_NONE ? INDEX_NONE : ShownRows[Tile];
}

void UVendorScreenWidget::MoveInGrid(int32 DeltaX, int32 DeltaY)
{
	using VendorScreenStyle::GridColumns;
	if (!IsTileGrid())
	{
		MoveRow(DeltaY);
		return;
	}
	if (bOnFilters)
	{
		if (DeltaX != 0)
		{
			PickFilter(((FilterIndex + DeltaX) % Filters.Num() + Filters.Num()) % Filters.Num());
		}
		else if (DeltaY > 0)
		{
			bOnFilters = false;
			RefreshData();
			RefreshSelection();
		}
		return;
	}
	const int32 At = ShownRows.IndexOfByKey(SelectedRow);
	if (DeltaY < 0 && At != INDEX_NONE && At < GridColumns && Filters.Num() > 1)
	{
		bOnFilters = true;
		bConfirming = false;
		RefreshData();
		RefreshSelection();
		return;
	}
	const int32 To = WoRLoadoutV2Grid::Move(At, ShownRows.Num(), GridColumns, DeltaX, DeltaY);
	if (ShownRows.IsValidIndex(To))
	{
		SelectRow(ShownRows[To]);
	}
}

void UVendorScreenWidget::PickFilter(int32 Index)
{
	if (!Filters.IsValidIndex(Index))
	{
		return;
	}
	FilterIndex = Index;
	bConfirming = false;
	Status = FText::GetEmpty();
	UpdateShownRows();
	if (!ShownRows.IsEmpty())
	{
		SelectedRow = ShownRows[0];
	}
	RefreshData();
	RefreshSelection();
}

void UVendorScreenWidget::PressSecond()
{
	if (IsBuy())
	{
		RemoveFocusedFromCart();
	}
	else if (GetTab() == EVendorScreenTab::Upgrade)
	{
		MoveUpgradeTarget(1);
	}
}

void UVendorScreenWidget::RefreshSelection(bool bScrollIntoView)
{
	using namespace VendorScreenStyle;

	const FVendorScreenRow *Focused = FocusedRow();
	if (!Focused)
	{
		bConfirming = false;
	}
	for (int32 Index = 0; Index < RowWidgets.Num(); ++Index)
	{
		if (UBorder *Frame = RowWidgets[Index].Frame.Get())
		{
			Frame->SetBrushColor(Focused && Index == SelectedRow ? FocusColor : PlateColor);
		}
	}
	for (int32 Index = 0; Index < TileWidgets.Num(); ++Index)
	{
		if (UBorder *Frame = TileWidgets[Index].Frame.Get())
		{
			const bool bLit = Focused && !IsOnFilters() && ShownRows.IsValidIndex(Index) && ShownRows[Index] == SelectedRow;
			Frame->SetBrushColor(bLit ? FocusColor : PlateColor);
		}
	}
	SyncYesNoBox();
	if (!DetailTitle)
	{
		return;
	}
	SetShown(DetailPanel, Focused != nullptr || !Status.IsEmpty() || bConfirmingAll);
	const bool bBuy = IsBuy();
	const bool bSlots = IsItemSlots();
	const bool bSpirit = IsAskedService();
	const FVendorScreenRow Row = Focused ? *Focused : FVendorScreenRow();
	const int32 Count = bBuy || bSpirit ? 1 : WoRVendorScreen::GetTakeCount(Row, bWholeStack);
	const FText What = Row.Tier.IsEmpty() ? Row.Name : FText::Format(LOCTEXT("NameAndTier", "{0} ({1})"), Row.Name, Row.Tier);
	bool bTitleBadge = false;
	FText Title;
	switch (GetTab())
	{
	case EVendorScreenTab::Buy:
	case EVendorScreenTab::PortalBuy:
		// S-31c: the tier as the hex badge beside the name, as on the tile
		bTitleBadge = SetIcon(DetailTitleBadge, Focused && Row.bTierBadge ? WoRIcons::GetTierBadge(Row.TierValue) : nullptr);
		Title = bTitleBadge ? Row.Name : What;
		break;
	case EVendorScreenTab::ItemSlots:
		Title = LOCTEXT("DetailItemSlot", "Buy slot");
		break;
	case EVendorScreenTab::Curses:
		Title = FText::Format(LOCTEXT("DetailCurse", "Cleanse {0}"), Row.Name);
		break;
	case EVendorScreenTab::Merge:
		Title = FText::Format(LOCTEXT("DetailMerge", "Merge into {0}"), What);
		break;
	default:
		Title = FText::Format(LOCTEXT("DetailTitle", "{0} {1}"), WoRVendorScreen::GetTabName(GetTab()), What);
		break;
	}
	DetailTitle->SetText(Focused ? Title : FText::GetEmpty());
	SetShown(DetailTitleBadge, bTitleBadge);
	PayLabel->SetText(bBuy || bSlots || bSpirit ? LOCTEXT("Price", "Price") : LOCTEXT("YouGet", "You get"));
	SetShown(PayLabel, Focused != nullptr);
	// S-81: a refused row keeps its price on the Price line, the reason after it (it went under the stats, a stray line)
	const FText Pay = Count > 1 ? FText::Format(LOCTEXT("PayEach", "{0} each, for {1}"), Row.Pay, FText::AsNumber(Count)) : Row.Pay;
	DetailPay->SetText(Row.Refusal.IsEmpty() ? Pay
					   : Row.Pay.IsEmpty()	 ? Row.Refusal
											 : FText::Format(LOCTEXT("PayAndRefusal", "{0} · {1}"), Pay, Row.Refusal));
	DetailPay->SetColorAndOpacity(FSlateColor(Row.Refusal.IsEmpty() ? TextColor : WarnColor));

	TArray<FText> Lines;
	int32 StatCount = 0;
	UTexture2D *EffectIcon = (bBuy || bSlots || bSpirit) && Focused && !Row.Note.IsEmpty() ? WoRIcons::Find(Row.EffectIcon) : nullptr;
	if ((bBuy || bSlots || bSpirit) && Focused)
	{
		for (const FLoadoutScreenDetail &Detail : Row.Details)
		{
			// S-31c: a labelled detail goes in the label and value columns while there's a row free
			if (!Detail.Label.IsEmpty() && DetailStatRows.IsValidIndex(StatCount))
			{
				DetailStatLabels[StatCount]->SetText(Detail.Label);
				DetailStatValues[StatCount]->SetText(Detail.Value);
				++StatCount;
				continue;
			}
			Lines.Add(Detail.Label.IsEmpty() ? Detail.Value : FText::Format(LOCTEXT("DetailLine", "{0}:  {1}"), Detail.Label, Detail.Value));
		}
		if (!Row.Note.IsEmpty() && !EffectIcon)
		{
			Lines.Add(Row.Note);
		}
	}
	for (int32 Index = 0; Index < DetailStatRows.Num(); ++Index)
	{
		SetShown(DetailStatRows[Index], Index < StatCount);
	}
	DetailLines->SetText(FText::Join(FText::FromString(TEXT("\n")), Lines));
	SetShown(DetailLines, !Lines.IsEmpty());
	DetailKind->SetText(Focused ? Row.KindLine : FText::GetEmpty());
	SetShown(DetailKind, Focused && !Row.KindLine.IsEmpty());
	TArray<FText> Changes;
	TArray<FText> Shorts;
	for (const FVendorScreenChange &Change : Row.Changes)
	{
		// S-31b: a change with no after-value is a shortfall: orange, no arrow
		if (Change.New.IsEmpty())
		{
			Shorts.Add(FText::Format(LOCTEXT("ShortLine", "{0}:  {1}"), Change.Label, Change.Old));
			continue;
		}
		Changes.Add(FText::Format(LOCTEXT("ChangeLine", "{0}:  {1}  →  {2}"), Change.Label, Change.Old, Change.New));
	}
	DetailChanges->SetText(FText::Join(FText::FromString(TEXT("\n")), Changes));
	SetShown(DetailChanges, Focused && !Changes.IsEmpty());
	DetailShort->SetText(FText::Join(FText::FromString(TEXT("\n")), Shorts));
	SetShown(DetailShort, Focused && !Shorts.IsEmpty());
	// S-31b: the portal shop's big picture, as the tile's (a potion's is its effect's)
	const bool bPictureTab = Focused && GetTab() == EVendorScreenTab::PortalBuy;
	UTexture2D *OwnPicture = bPictureTab ? WoRIcons::Find(Row.Icon) : nullptr;
	UTexture2D *Picture = OwnPicture ? OwnPicture : bPictureTab ? WoRIcons::Find(Row.EffectIcon) : nullptr;
	SetIcon(DetailPicture, Picture);
	SetIcon(DetailPictureCentre, OwnPicture ? WoRIcons::FindCentre(Row.Icon) : nullptr);
	SetShown(DetailPictureFrame, Picture != nullptr);
	SetIcon(DetailEffectIcon, EffectIcon);
	DetailEffectText->SetText(EffectIcon ? Row.Note : FText::GetEmpty());
	SetShown(DetailEffectRow, EffectIcon != nullptr);
	const bool bBuyFor = bBuy && Members.IsValidIndex(MemberIndex);
	SetShown(BuyForButton, bBuyFor);
	if (bBuyFor)
	{
		WoRKeyHints::SetHint(BuyForText, FText::FormatNamed(LOCTEXT("BuyingFor", "{SubTabs}  For:  {Who}"), TEXT("Who"), Members[MemberIndex].Name));
	}

	EVendorService Service = EVendorService::Sell;
	const bool bService = WoRVendorScreen::GetService(GetTab(), Service);
	const bool bRepair = GetTab() == EVendorScreenTab::Repair;
	const bool bStack = Focused && bService && Row.Row.Count > 1;
	SetShown(WholeStackText, bStack || (bRepair && !Page.Rows.IsEmpty()));
	if (bRepair)
	{
		WoRKeyHints::SetHint(WholeStackText, Page.AllRefusal.IsEmpty() ? FText::FormatNamed(LOCTEXT("RepairAllLine", "{Toggle}  Repair all:  {Pay}"), TEXT("Pay"), Page.AllPay)
														  : FText::FormatNamed(LOCTEXT("RepairAllRefused", "{Toggle}  Repair all:  {Pay} ({Why})"), TEXT("Pay"), Page.AllPay, TEXT("Why"), Page.AllRefusal));
	}
	else
	{
		WoRKeyHints::SetHint(WholeStackText, bWholeStack ? FText::FormatNamed(LOCTEXT("WholeStackOn", "{Toggle}  Whole stack: on (all {Count})"), TEXT("Count"), FText::AsNumber(Row.Row.Count))
											: LOCTEXT("WholeStackOff", "{Toggle}  Whole stack: off (one at a time)"));
	}
	// S-31b; S-31d (check 21): a filter that hides every row lights no tile, so the middle panel stays empty, rule line too
	const bool bNoneShown = IsTileGrid() && ShownRows.IsEmpty() && !Page.Rows.IsEmpty();
	const FText &Rule = Focused && !Row.Rule.IsEmpty() ? Row.Rule : bNoneShown ? FText::GetEmpty() : Page.Rule;
	RuleText->SetText(Rule);
	SetShown(RuleText, !Rule.IsEmpty());
	StatusText->SetText(Status);
	StatusText->SetColorAndOpacity(FSlateColor(bStatusIsRefusal ? WarnColor : GoodColor));
	SetShown(StatusText, !Status.IsEmpty());

	if (bScrollIntoView && IsTileGrid())
	{
		const int32 Tile = ShownRows.IndexOfByKey(SelectedRow);
		if (UWidget *TileFrame = GridScroll && TileWidgets.IsValidIndex(Tile) ? TileWidgets[Tile].Frame.Get() : nullptr)
		{
			GridScroll->ScrollWidgetIntoView(TileFrame, /*AnimateScroll=*/false);
		}
	}
	else if (bScrollIntoView && RowScroll && RowWidgets.IsValidIndex(SelectedRow))
	{
		if (UWidget *RowFrame = RowWidgets[SelectedRow].Frame.Get())
		{
			RowScroll->ScrollWidgetIntoView(RowFrame, /*AnimateScroll=*/false);
		}
	}
}

void UVendorScreenWidget::RefreshCart()
{
	using namespace VendorScreenStyle;

	if (!CartPanel)
	{
		return;
	}
	SetShown(CartPanel, IsBuy());
	UWorld *World = GetWorld();
	TArray<FText> Lines;
	for (const FVendorCartLine &Line : Cart)
	{
		Lines.Add(WoRVendorScreen::GetCartLineText(World, Line));
	}
	CartLinesText->SetText(Cart.IsEmpty() ? LOCTEXT("CartNothing", "Nothing yet.") : FText::Join(FText::FromString(TEXT("\n")), Lines));
	CartLinesText->SetColorAndOpacity(FSlateColor(Cart.IsEmpty() ? OffColor : TextColor));

	const FVendorCartSummary Summary = WoRVendorScreen::BuildCartSummary(World, Payer.Get(), Cart);
	const bool bCanBuy = !Cart.IsEmpty() && Summary.Refusal.IsEmpty();
	CartTotalText->SetText(Summary.Refusal.IsEmpty() ? FText::Format(LOCTEXT("CartTotal", "Total:  {0}\nAfter purchase:  {1}"), Summary.Total, Summary.After)
													 : FText::Format(LOCTEXT("CartTotalShort", "Total:  {0}\n{1}"), Summary.Total, Summary.Refusal));
	CartTotalText->SetColorAndOpacity(FSlateColor(Summary.Refusal.IsEmpty() ? TextColor : WarnColor));
	SetShown(CartTotalText, !Cart.IsEmpty());
	PurchaseButton->SetBrushColor(bCanBuy ? FocusColor : PlateColor);
	PurchaseText->SetColorAndOpacity(FSlateColor(bCanBuy ? TextColor : OffColor));
}

void UVendorScreenWidget::AddFocusedToCart()
{
	const FVendorScreenRow *Focused = FocusedRow();
	if (!IsBuy() || !Focused || !Members.IsValidIndex(MemberIndex))
	{
		return;
	}
	const FVendorScreenRow Row = *Focused;
	Status = WoRVendorScreen::AddToCart(Payer.Get(), Row, Members[MemberIndex], Cart);
	bStatusIsRefusal = !Status.IsEmpty();
	RefreshData();
	RefreshSelection(/*bScrollIntoView=*/false);
}

void UVendorScreenWidget::RemoveFocusedFromCart()
{
	const FVendorScreenRow *Focused = FocusedRow();
	if (IsBuy() && Focused && WoRVendorScreen::RemoveFromCart(*Focused, MemberKey(), Cart))
	{
		Status = FText::GetEmpty();
		RefreshData();
		RefreshSelection(/*bScrollIntoView=*/false);
	}
}

void UVendorScreenWidget::Purchase()
{
	if (!IsBuy())
	{
		return;
	}
	const FText Total = WoRVendorScreen::BuildCartSummary(GetWorld(), Payer.Get(), Cart).Total;
	const bool bBuysSkill = Cart.ContainsByPredicate([](const FVendorCartLine &Line) { return Cast<USkillDataBase>(Line.Stock.Asset) != nullptr; });
	const FText Failure = WoRVendorScreen::PurchaseCart(GetWorld(), Payer.Get(), Cart);
	bStatusIsRefusal = !Failure.IsEmpty();
	const FText Bought = FText::Format(LOCTEXT("DoneBuy", "Bought for {0}."), Total);
	Status = bStatusIsRefusal ? Failure : bBuysSkill ? WoRTrialPoolLook::WithSlotToKeepNote(GetWorld(), Bought) : Bought;
	UE_LOG(LogWoRUI, Log, TEXT("[VendorScreen] Purchase: %s"), *Status.ToString());
	RefreshData();
	RefreshSelection(/*bScrollIntoView=*/false);
}

void UVendorScreenWidget::MoveRow(int32 Delta)
{
	SelectRow(SelectedRow + Delta);
}

void UVendorScreenWidget::SelectRow(int32 Index, bool bScrollIntoView)
{
	if (ShownRows.Contains(Index) && Index != SelectedRow)
	{
		SelectedRow = Index;
		bConfirming = false;
		bConfirmingAll = false;
		Status = FText::GetEmpty();
		RefreshSelection(bScrollIntoView);
	}
}

void UVendorScreenWidget::MoveTab(int32 Delta)
{
	if (Tabs.Num() < 2)
	{
		return;
	}
	TabIndex = ((TabIndex + Delta) % Tabs.Num() + Tabs.Num()) % Tabs.Num();
	SelectedRow = 0;
	Filters.Reset();
	bOnFilters = false;
	bConfirming = false;
	bConfirmingAll = false;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection();
}

void UVendorScreenWidget::MoveMember(int32 Delta)
{
	if (Members.Num() < 2 || (!HasMemberTabs() && !IsBuy()))
	{
		return;
	}
	MemberIndex = ((MemberIndex + Delta) % Members.Num() + Members.Num()) % Members.Num();
	SelectedRow = IsBuy() ? SelectedRow : 0;
	bConfirming = false;
	bConfirmingAll = false;
	MergeTargets.Reset();
	UpgradeTargets.Reset();
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection();
}

void UVendorScreenWidget::Confirm()
{
	if (IsBuy())
	{
		AddFocusedToCart();
		return;
	}
	if (YesNoBox && YesNoBox->IsOpen())
	{
		YesNoBox->Answer();
		return;
	}
	if (bConfirmingAll)
	{
		DoRepairAll();
		return;
	}
	const FVendorScreenRow *Focused = FocusedRow();
	const bool bSlots = IsItemSlots();
	const bool bSpirit = IsAskedService();
	EVendorService Service = EVendorService::Sell;
	if (!Focused || (!bSlots && !bSpirit && !WoRVendorScreen::GetService(GetTab(), Service)))
	{
		return;
	}
	const FVendorScreenRow Row = *Focused;
	if (!Row.Refusal.IsEmpty())
	{
		bConfirming = false;
		Status = Row.Refusal;
		bStatusIsRefusal = true;
		RefreshSelection();
		return;
	}
	if (!bConfirming)
	{
		// D-016
		bConfirming = true;
		Status = FText::GetEmpty();
		RefreshSelection();
		return;
	}
	bConfirming = false;
	const int32 Count = WoRVendorScreen::GetTakeCount(Row, bWholeStack);
	const FText Failure = bSlots	? WoRVendorScreen::BuyItemSlot(GetWorld(), Payer.Get(), Row)
						  : bSpirit ? WoRVendorScreen::RunService(GetWorld(), Payer.Get(), MemberKey(), GetTab(), Row)
									: WoRVendorServices::Run(GetWorld(), Vendor, Service, MemberKey(), Row.Row, Count);
	bStatusIsRefusal = !Failure.IsEmpty();
	if (bStatusIsRefusal)
	{
		Status = Failure;
	}
	else if (bSpirit)
	{
		Status = WoRVendorScreen::GetDoneText(GetTab(), Row);
	}
	else if (bSlots)
	{
		Status = FText::Format(LOCTEXT("DoneItemSlot", "Pouch: {1} slots."), Row.Name, FText::AsNumber(Row.Slots + 1));
	}
	else if (Count > 1)
	{
		Status = Service == EVendorService::Sell
					 ? FText::Format(LOCTEXT("DoneSellMany", "Sold {0} x {1} for {2} each."), FText::AsNumber(Count), Row.Name, Row.Pay)
					 : FText::Format(LOCTEXT("DoneDismantleMany", "Dismantled {0} x {1} for {2} each."), FText::AsNumber(Count), Row.Name, Row.Pay);
	}
	else
	{
		Status = Service == EVendorService::Sell ? FText::Format(LOCTEXT("DoneSell", "Sold {0} for {1}."), Row.Name, Row.Pay)
												 : FText::Format(LOCTEXT("DoneDismantle", "Dismantled {0} for {1}."), Row.Name, Row.Pay);
	}
	UE_LOG(LogWoRUI, Log, TEXT("[VendorScreen] %s"), *Status.ToString());
	RefreshData();
	RefreshSelection();
}

void UVendorScreenWidget::PressRepairAll()
{
	if (GetTab() != EVendorScreenTab::Repair)
	{
		return;
	}
	if (YesNoBox && YesNoBox->IsOpen())
	{
		YesNoBox->Answer();
		return;
	}
	bConfirming = false;
	if (!Page.AllRefusal.IsEmpty())
	{
		Status = Page.AllRefusal;
		bStatusIsRefusal = true;
	}
	else
	{
		bConfirmingAll = true;  // D-016
		Status = FText::GetEmpty();
	}
	RefreshSelection(/*bScrollIntoView=*/false);
}

UWoRYesNoBox *UVendorScreenWidget::GetOrMakeYesNoBox()
{
	if (!YesNoBox)
	{
		YesNoBox = CreateWidget<UWoRYesNoBox>(this, UWoRYesNoBox::StaticClass());
	}
	return YesNoBox;
}

void UVendorScreenWidget::SyncYesNoBox()
{
	const FVendorScreenRow *Focused = FocusedRow();
	const bool bSlots = IsItemSlots();
	const bool bSpirit = IsAskedService();
	EVendorService Service = EVendorService::Sell;
	const bool bService = WoRVendorScreen::GetService(GetTab(), Service);
	const bool bAsking = bConfirmingAll || (bConfirming && Focused && (bSlots || bSpirit || bService));
	if (!GetOrMakeYesNoBox() || bAsking == YesNoBox->IsOpen())
	{
		return;
	}
	if (!bAsking)
	{
		YesNoBox->Close();
		return;
	}
	const FText Question = bConfirmingAll ? WoRVendorScreen::GetRepairAllConfirmText(Page)
						   : bSlots		  ? WoRVendorScreen::GetItemSlotConfirmText(*Focused)
						   : bSpirit	  ? WoRVendorScreen::GetConfirmText(GetTab(), *Focused)
										  : WoRVendorServices::GetConfirmText(GetWorld(), Service, MemberKey(), Focused->Row);
	YesNoBox->Ask(Question, [WeakThis = TWeakObjectPtr<UVendorScreenWidget>(this)](bool bYes)
	{
		if (UVendorScreenWidget *Screen = WeakThis.Get())
		{
			Screen->AnswerAsk(bYes);
		}
	});
}

void UVendorScreenWidget::AnswerAsk(bool bYes)
{
	if (!bYes)
	{
		bConfirming = false;
		bConfirmingAll = false;
		RefreshSelection(/*bScrollIntoView=*/false);
		return;
	}
	if (bConfirmingAll)
	{
		DoRepairAll();
	}
	else
	{
		Confirm();
	}
}

void UVendorScreenWidget::DoRepairAll()
{
	bConfirmingAll = false;
	const FText AllPay = Page.AllPay;
	const FText Failure = WoRVendorScreen::RepairAll(GetWorld(), Payer.Get());
	bStatusIsRefusal = !Failure.IsEmpty();
	Status = bStatusIsRefusal ? Failure : FText::Format(LOCTEXT("DoneRepairAll", "All repaired for {0}."), AllPay);
	UE_LOG(LogWoRUI, Log, TEXT("[VendorScreen] Repair all: %s"), *Status.ToString());
	RefreshData();
	RefreshSelection();
}

void UVendorScreenWidget::MoveMergeTarget(int32 Delta)
{
	const FVendorScreenRow *Focused = FocusedRow();
	if (GetTab() != EVendorScreenTab::Merge || !Focused)
	{
		return;
	}
	MergeTargets.Add(Focused->Row.Item.Type, WoRVendorScreen::StepMergeTarget(Focused->Row.Item.Tier, Delta));
	bConfirming = false;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection(/*bScrollIntoView=*/false);
}

void UVendorScreenWidget::MoveUpgradeTarget(int32 Delta)
{
	const FVendorScreenRow *Focused = FocusedRow();
	if (GetTab() != EVendorScreenTab::Upgrade || !Focused)
	{
		return;
	}
	UpgradeTargets.Add(Focused->Row.GearID, WoRVendorScreen::StepUpgradeTarget(Focused->Row.Tier, Focused->UpgradeTo, Delta));
	bConfirming = false;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection(/*bScrollIntoView=*/false);
}

void UVendorScreenWidget::ToggleWholeStack()
{
	EVendorService Service;
	if (!WoRVendorScreen::GetService(GetTab(), Service))
	{
		return;
	}
	bWholeStack = !bWholeStack;
	bConfirming = false;
	RefreshSelection(/*bScrollIntoView=*/false);
}

FReply UVendorScreenWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	using namespace WoRMenuStyle;
	const FKey Key = InKeyEvent.GetKey();
	if (YesNoBox && YesNoBox->IsOpen())
	{
		if (!InKeyEvent.IsRepeat())
		{
			YesNoBox->HandleKey(Key);
		}
		return FReply::Handled();
	}
	// Q-616b
	if (IsUpKey(Key) || IsDownKey(Key) || (IsTileGrid() && (IsLeftKey(Key) || IsRightKey(Key))))
	{
		MoveInGrid(IsLeftKey(Key) ? -1 : IsRightKey(Key) ? 1 : 0, IsDownKey(Key) ? 1 : IsUpKey(Key) ? -1 : 0);
		return FReply::Handled();
	}
	const bool bBuy = IsBuy();
	if (GetTab() == EVendorScreenTab::Merge && (IsLeftKey(Key) || IsRightKey(Key)))
	{
		MoveMergeTarget(IsRightKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsOnFilters() && (IsSecondActionKey(Key) || IsToggleKey(Key)))
	{
		return FReply::Handled();
	}
	if (IsSecondActionKey(Key))
	{
		PressSecond();
		return FReply::Handled();
	}
	if (InKeyEvent.IsRepeat())
	{
		return FReply::Handled();
	}
	if (IsConfirmKey(Key))
	{
		if (IsOnFilters())
		{
			MoveInGrid(0, 1);
		}
		else
		{
			Confirm();
		}
		return FReply::Handled();
	}
	if (IsToggleKey(Key))
	{
		if (bBuy)
		{
			Purchase();
		}
		else if (GetTab() == EVendorScreenTab::Repair)
		{
			PressRepairAll();
		}
		else
		{
			ToggleWholeStack();
		}
		return FReply::Handled();
	}
	if (IsTabPrevKey(Key) || IsTabNextKey(Key))
	{
		MoveTab(IsTabNextKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsSubTabPrevKey(Key) || IsSubTabNextKey(Key))
	{
		MoveMember(IsSubTabNextKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsBackKey(Key))
	{
		HandleBackAction();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

int32 UVendorScreenWidget::FindRowUnder(const FPointerEvent &MouseEvent) const
{
	if (IsTileGrid())
	{
		return FindTileUnder(MouseEvent);
	}
	return WoRMenuStyle::FindScrolledRowUnder(RowScroll, FMath::Min(RowWidgets.Num(), Page.Rows.Num()),
											  [this](int32 Index) -> const UWidget * { return RowWidgets[Index].Frame.Get(); },
											  MouseEvent.GetScreenSpacePosition());
}

FReply UVendorScreenWidget::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (!InMouseEvent.GetCursorDelta().IsZero() && !(YesNoBox && YesNoBox->IsOpen()))
	{
		const int32 Over = FindRowUnder(InMouseEvent);
		if (Over != INDEX_NONE && IsOnFilters())
		{
			bOnFilters = false;
			RefreshData();
			RefreshSelection(/*bScrollIntoView=*/false);
		}
		SelectRow(Over, /*bScrollIntoView=*/false);
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UVendorScreenWidget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (YesNoBox && YesNoBox->IsOpen())
	{
		return FReply::Handled();
	}
	const bool bBuy = IsBuy();
	if (bBuy && InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton && FindRowUnder(InMouseEvent) != INDEX_NONE)
	{
		SelectRow(FindRowUnder(InMouseEvent), /*bScrollIntoView=*/false);
		RemoveFocusedFromCart();
		return FReply::Handled();
	}
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	const FVector2D Position = InMouseEvent.GetScreenSpacePosition();
	if (bBuy && PurchaseButton && PurchaseButton->GetCachedGeometry().IsUnderLocation(Position))
	{
		Purchase();
		return FReply::Handled();
	}
	if (bBuy && BuyForButton && DetailPanel && DetailPanel->IsVisible() && BuyForButton->GetCachedGeometry().IsUnderLocation(Position) &&
		DetailScroll && DetailScroll->GetCachedGeometry().IsUnderLocation(Position))
	{
		MoveMember(1);
		return FReply::Handled();
	}
	for (int32 Index = 0; Index < ServiceTabs.Num() && Index < Tabs.Num(); ++Index)
	{
		if (ServiceTabs[Index] && ServiceTabs[Index]->GetCachedGeometry().IsUnderLocation(Position))
		{
			if (Index != TabIndex)
			{
				MoveTab(Index - TabIndex);
			}
			return FReply::Handled();
		}
	}
	for (int32 Index = 0; HasMemberTabs() && Index < MemberTabs.Num() && Index < Members.Num(); ++Index)
	{
		if (MemberTabs[Index] && MemberTabs[Index]->GetCachedGeometry().IsUnderLocation(Position))
		{
			if (Index != MemberIndex)
			{
				MoveMember(Index - MemberIndex);
			}
			return FReply::Handled();
		}
	}
	for (int32 Index = 0; IsTileGrid() && Filters.Num() > 1 && Index < FilterTabs.Num() && Index < Filters.Num(); ++Index)
	{
		if (FilterTabs[Index] && FilterTabs[Index]->GetCachedGeometry().IsUnderLocation(Position))
		{
			bOnFilters = false;
			PickFilter(Index);
			return FReply::Handled();
		}
	}
	const int32 OverRow = FindRowUnder(InMouseEvent);
	if (OverRow != INDEX_NONE && IsTileGrid())
	{
		if (bOnFilters)
		{
			bOnFilters = false;
			RefreshData();
			RefreshSelection(/*bScrollIntoView=*/false);
		}
		ClickRow(OverRow, bBuy && OverRow == SelectedRow);
		return FReply::Handled();
	}
	if (OverRow != INDEX_NONE)
	{
		const UBorder *AddButton = RowWidgets[OverRow].AddButton.Get();
		ClickRow(OverRow, bBuy && AddButton && AddButton->IsVisible() && AddButton->GetCachedGeometry().IsUnderLocation(Position));
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

EVendorRowClick UVendorScreenWidget::GetRowClick(bool bBuy, bool bOnAddButton, bool bAlreadySelected)
{
	if (bBuy)
	{
		return bOnAddButton ? EVendorRowClick::Add : EVendorRowClick::Select;
	}
	return bAlreadySelected ? EVendorRowClick::Confirm : EVendorRowClick::Select;
}

void UVendorScreenWidget::ClickRow(int32 Index, bool bOnAddButton)
{
	if (!Page.Rows.IsValidIndex(Index))
	{
		return;
	}
	const EVendorRowClick Click = GetRowClick(IsBuy(), bOnAddButton, Index == SelectedRow);
	SelectRow(Index, /*bScrollIntoView=*/false);
	if (Click == EVendorRowClick::Add)
	{
		AddFocusedToCart();
	}
	else if (Click == EVendorRowClick::Confirm)
	{
		Confirm();
	}
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GVendorScreenOpenCommand(
	TEXT("wor.UI.VendorScreen"),
	TEXT("B-456a to B-456d: open the vendor screen. Usage: wor.UI.VendorScreen [Blacksmith|Jeweler|Spiritualist] (default Blacksmith)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
	{
		EMerchantType Vendor = EMerchantType::Blacksmith;
		if (Args.Num() > 0)
		{
			const int64 Value = StaticEnum<EMerchantType>()->GetValueByNameString(Args[0]);
			if (Value == INDEX_NONE)
			{
				UE_LOG(LogWoRUI, Warning, TEXT("[VendorScreen] Unknown vendor '%s' - use Blacksmith, Jeweler or Spiritualist"), *Args[0]);
				return;
			}
			Vendor = static_cast<EMerchantType>(Value);
		}
		if (!UVendorScreenWidget::Open(World ? World->GetFirstPlayerController() : nullptr, Vendor))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[VendorScreen] wor.UI.VendorScreen: not opened (no hub controller with a root layout, or no shop screen)"));
		}
	}));
#endif

#undef LOCTEXT_NAMESPACE
