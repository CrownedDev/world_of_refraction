
#include "UI/Menus/InventoryScreenWidget.h"

#include "Components/Border.h"
#include "Currency/CurrencyTypes.h"
#include "WoRGameNames.h"
#include "Components/ScrollBox.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Infusion/ElementColors.h"
#include "Party/Party.h"
#include "Player/WoRHubController.h"
#include "UI/Menus/LoadoutV2ScreenWidget.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/Menus/PauseMenuModel.h"
#include "UI/WoRIconTable.h"
#include "UI/WoRRootLayout.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRInventoryScreenWidget"

namespace InventoryScreenStyle
{
	using namespace WoRMenuStyle;
	constexpr int32 Columns = 6;
	constexpr float TileSize = 144.0f;
	constexpr float TileGap = 9.0f;
	constexpr float TilePadding = 9.0f;
	constexpr float GridWidth = Columns * (TileSize + 2.0f * TileGap);
	constexpr int32 MarkFontSize = 38;
	constexpr float TileIconSize = 72.0f;
	constexpr float TileBadgeSize = 32.0f;
	constexpr float DetailBadgeSize = 28.0f;
	constexpr float PanelGap = 45.0f;
	constexpr float PanelWidth = 753.0f;
	constexpr float PanelPadding = 30.0f;
	constexpr float DetailLabelWidth = 225.0f;
	constexpr float ChoiceWidth = 450.0f;
	constexpr float ChoicePadding = 15.0f;
	constexpr int32 MaxDetailLines = 6;
	constexpr int32 MaxChoices = 3;

	FLinearColor MarkColor(ESpellElement Element)
	{
		if (Element == ESpellElement::None)
		{
			return DimColor;
		}
		// D-106
		return ElementColors::NeedsTextOutline(Element) ? ElementColors::TextOutline : ElementColors::GetColorForElement(Element);
	}
}

UInventoryScreenWidget::UInventoryScreenWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

UInventoryScreenWidget *UInventoryScreenWidget::Open(APlayerController *PC)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[InventoryScreen] No AWoRHubController with a root layout - is RootLayoutClass set?"));
		return nullptr;
	}
	return Cast<UInventoryScreenWidget>(Root->PushToMenu(UInventoryScreenWidget::StaticClass()));
}

TSharedRef<SWidget> UInventoryScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UInventoryScreenWidget::BuildTree()
{
	using namespace InventoryScreenStyle;

	UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
	Screen->SetBrushColor(ScreenColor);
	Screen->SetPadding(FMargin(ScreenPadding));
	WidgetTree->RootWidget = Screen;
	UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Screen->SetContent(Main);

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
	PlaceText = MakeText(WidgetTree, LineFontSize, DimColor);
	PlaceText->SetJustification(ETextJustify::Right);
	AddToRow(MemberRow, PlaceText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	AddToColumn(Main, MemberRow);

	UHorizontalBox *PageRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(PageRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabPrev", "{TabPrev}")), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
	for (const EInventoryScreenTab PageTab : WoRInventoryScreen::GetTabs())
	{
		UTextBlock *Label = nullptr;
		PageTabs.Add(MakeTab(WidgetTree, Label));
		PageTabLabels.Add(Label);
		Label->SetText(WoRInventoryScreen::GetTabName(PageTab));
		AddToRow(PageRow, PageTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
	}
	AddToRow(PageRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabNext", "{TabNext}")), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
	AddToColumn(Main, PageRow, FMargin(0.0f, LineGap, 0.0f, 0.0f));

	UHorizontalBox *Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToColumn(Main, Body, FMargin(0.0f, SectionGap, 0.0f, SectionGap))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UVerticalBox *GridColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox *FilterBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	int32 LongestFilterRow = 0;
	for (const EInventoryScreenTab PageTab : WoRInventoryScreen::GetTabs())
	{
		LongestFilterRow = FMath::Max(LongestFilterRow, WoRInventoryScreen::GetFilters(PageTab).Num());
	}
	for (int32 Index = 0; Index < LongestFilterRow; ++Index)
	{
		UTextBlock *Label = nullptr;
		FilterTabs.Add(MakeTab(WidgetTree, Label));
		FilterTabLabels.Add(Label);
		AddToRow(FilterBox, FilterTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
	}
	FilterRow = FilterBox;
	AddToColumn(GridColumn, FilterRow, FMargin(TileGap, 0.0f, 0.0f, LineGap));
	HeadingText = MakeText(WidgetTree, LineFontSize, DimColor, true);
	EmptyText = MakeText(WidgetTree, LineFontSize, DimColor);
	AddToColumn(GridColumn, HeadingText, FMargin(TileGap, 0.0f, 0.0f, LineGap));
	AddToColumn(GridColumn, EmptyText, FMargin(TileGap, 0.0f, 0.0f, LineGap));
	TileScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	TileGrid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
	TileGrid->SetSlotPadding(FMargin(TileGap));
	TileScroll->AddChild(TileGrid);
	AddToColumn(GridColumn, TileScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UHorizontalBox *LegendRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock *Legend = MakeText(WidgetTree, SmallFontSize, DimColor);
	Legend->SetText(LOCTEXT("Legend", "E  Equipped"));
	AddToRow(LegendRow, Legend)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SortText = MakeText(WidgetTree, SmallFontSize, CyanColor);
	AddToRow(LegendRow, SortText);
	AddToColumn(GridColumn, LegendRow, FMargin(TileGap, LineGap, TileGap, 0.0f));
	AddToRow(Body, MakeSized(WidgetTree, GridWidth, 0.0f, GridColumn), FMargin(0.0f), VAlign_Fill);

	UBorder *Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrushColor(PanelColor);
	Panel->SetPadding(FMargin(PanelPadding));
	UVerticalBox *PanelColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(PanelColumn);
	DetailName = MakeText(WidgetTree, NameFontSize, TextColor, true);
	DetailKindLine = MakeText(WidgetTree, SmallFontSize, DimColor);
	DetailIcon = MakeIcon(WidgetTree, DetailBadgeSize);
	DetailTierBadge = MakeIcon(WidgetTree, DetailBadgeSize);
	UHorizontalBox *KindRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(KindRow, DetailIcon, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Center);
	AddToRow(KindRow, DetailKindLine, FMargin(0.0f), VAlign_Center);
	AddToColumn(PanelColumn, KindRow);
	UHorizontalBox *NameRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(NameRow, DetailName);
	AddToRow(NameRow, DetailTierBadge, FMargin(WordGap, 0.0f, 0.0f, 0.0f));
	AddToColumn(PanelColumn, NameRow, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
	for (int32 Index = 0; Index < MaxDetailLines; ++Index)
	{
		UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		DetailLabels.Add(MakeText(WidgetTree, LineFontSize, DimColor));
		DetailValues.Add(MakeWrappedText(WidgetTree, LineFontSize, TextColor, true));
		DetailLineIcons.Add(MakeIcon(WidgetTree, DetailBadgeSize));
		AddToRow(Line, DetailLineIcons.Last(), FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Top);
		AddToRow(Line, MakeSized(WidgetTree, DetailLabelWidth, 0.0f, DetailLabels.Last()), FMargin(0.0f), VAlign_Top);
		AddToRow(Line, DetailValues.Last(), FMargin(0.0f), VAlign_Top)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToColumn(PanelColumn, Line, FMargin(0.0f, 0.0f, 0.0f, LineGap));
	}
	DetailNote = MakeWrappedText(WidgetTree, LineFontSize, DimColor);
	DetailEffectIcon = MakeIcon(WidgetTree, DetailBadgeSize);
	UHorizontalBox *NoteRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	AddToRow(NoteRow, DetailEffectIcon, FMargin(0.0f, 0.0f, WordGap, 0.0f), VAlign_Top);
	AddToRow(NoteRow, DetailNote, FMargin(0.0f), VAlign_Top)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	DetailNoteRow = NoteRow;
	AddToColumn(PanelColumn, NoteRow, FMargin(0.0f, LineGap, 0.0f, SectionGap));

	ChoiceHeading = MakeText(WidgetTree, LineFontSize, DimColor, true);
	ChoiceHeading->SetText(LOCTEXT("GiveTo", "Give to"));
	AddToColumn(PanelColumn, ChoiceHeading, FMargin(0.0f, 0.0f, 0.0f, LineGap));
	for (int32 Index = 0; Index < MaxChoices; ++Index)
	{
		ChoiceWidgets.Add(BuildChoice(PanelColumn));
	}
	WholeStackText = MakeHintText(WidgetTree, LineFontSize, CyanColor);
	AddToColumn(PanelColumn, WholeStackText, FMargin(0.0f, LineGap, 0.0f, 0.0f));
	StatusText = MakeWrappedText(WidgetTree, LineFontSize, GoodColor);
	AddToColumn(PanelColumn, StatusText, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
	AddToRow(Body, MakeSized(WidgetTree, PanelWidth, 0.0f, Panel), FMargin(PanelGap, 0.0f, 0.0f, 0.0f), VAlign_Fill);

	UTextBlock *Hints = MakeHintBar(WidgetTree);
	WoRKeyHints::SetHint(Hints, LOCTEXT("Hints", "{SubTabs}  Character        {Tabs}  Tab        {Confirm}  Select        {Toggle}  Whole stack        {Second}  Sort        {Back}  Back"));
	AddToColumn(Main, Hints)->SetHorizontalAlignment(HAlign_Right);
}

UInventoryScreenWidget::FTileWidgets UInventoryScreenWidget::BuildTile(int32 Index)
{
	using namespace InventoryScreenStyle;

	FTileWidgets Widgets;
	UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetPadding(FMargin(TilePadding));
	UOverlay *Layers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Frame->SetContent(Layers);

	UTextBlock *Mark = MakeText(WidgetTree, MarkFontSize, DimColor, true);
	UOverlaySlot *MarkSlot = Layers->AddChildToOverlay(Mark);
	MarkSlot->SetHorizontalAlignment(HAlign_Center);
	MarkSlot->SetVerticalAlignment(VAlign_Center);
	UTextBlock *Worn = MakeText(WidgetTree, SmallFontSize, CyanColor, true);
	UOverlaySlot *WornSlot = Layers->AddChildToOverlay(Worn);
	WornSlot->SetHorizontalAlignment(HAlign_Left);
	WornSlot->SetVerticalAlignment(VAlign_Top);
	UTextBlock *Count = MakeText(WidgetTree, SmallFontSize, TextColor, true);
	UOverlaySlot *CountSlot = Layers->AddChildToOverlay(Count);
	CountSlot->SetHorizontalAlignment(HAlign_Right);
	CountSlot->SetVerticalAlignment(VAlign_Bottom);
	UImage *Icon = MakeIcon(WidgetTree, TileIconSize);
	UImage *IconCentre = nullptr;
	UOverlaySlot *IconSlot = Layers->AddChildToOverlay(MakeIconStack(WidgetTree, Icon, TileIconSize, IconCentre));
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	IconSlot->SetVerticalAlignment(VAlign_Center);
	UImage *TierBadge = MakeIcon(WidgetTree, TileBadgeSize);
	UOverlaySlot *BadgeSlot = Layers->AddChildToOverlay(TierBadge);
	BadgeSlot->SetHorizontalAlignment(HAlign_Right);
	BadgeSlot->SetVerticalAlignment(VAlign_Top);

	UWidget *Root = MakeSized(WidgetTree, TileSize, TileSize, Frame);
	TileGrid->AddChildToUniformGrid(Root, Index / Columns, Index % Columns);

	Widgets.Root = Root;
	Widgets.Frame = Frame;
	Widgets.Mark = Mark;
	Widgets.Worn = Worn;
	Widgets.Count = Count;
	Widgets.Icon = Icon;
	Widgets.IconCentre = IconCentre;
	Widgets.TierBadge = TierBadge;
	return Widgets;
}

UInventoryScreenWidget::FChoiceWidgets UInventoryScreenWidget::BuildChoice(UVerticalBox *Column)
{
	using namespace InventoryScreenStyle;

	FChoiceWidgets Widgets;
	UVerticalBox *Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetPadding(FMargin(ChoicePadding));
	UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Frame->SetContent(Line);
	UTextBlock *Label = MakeText(WidgetTree, RowFontSize, TextColor, true);
	UTextBlock *Note = MakeText(WidgetTree, SmallFontSize, DimColor);
	AddToRow(Line, Label)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	AddToRow(Line, Note);
	UTextBlock *Reason = MakeWrappedText(WidgetTree, SmallFontSize, OffColor);
	AddToColumn(Root, MakeSized(WidgetTree, ChoiceWidth, 0.0f, Frame))->SetHorizontalAlignment(HAlign_Left);
	AddToColumn(Root, Reason, FMargin(WordGap, 0.0f, 0.0f, 0.0f));
	AddToColumn(Column, Root, FMargin(0.0f, 0.0f, 0.0f, LineGap));

	Widgets.Root = Root;
	Widgets.Frame = Frame;
	Widgets.Label = Label;
	Widgets.Note = Note;
	Widgets.Reason = Reason;
	return Widgets;
}

void UInventoryScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	Tab = EInventoryScreenTab::Gear;
	Filter = EInventoryScreenFilter::All;
	Sort = EInventoryScreenSort::Kind;
	Focus = EInventoryScreenFocus::Grid;
	SelectedTile = 0;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection();
	UE_LOG(LogWoRUI, Log, TEXT("[InventoryScreen] Opened (%d member(s))"), Members.Num());
}

bool UInventoryScreenWidget::NativeOnHandleBackAction()
{
	if (Focus == EInventoryScreenFocus::Grid)
	{
		return Super::NativeOnHandleBackAction();
	}
	if (Focus == EInventoryScreenFocus::Filters)
	{
		Focus = EInventoryScreenFocus::Grid;
		RefreshSelection();
		return true;
	}
	const bool bFromGiveTo = Focus == EInventoryScreenFocus::Receivers;
	Focus = bFromGiveTo ? EInventoryScreenFocus::Verbs : EInventoryScreenFocus::Grid;
	Choice = bFromGiveTo ? FMath::Max(0, Verbs.IndexOfByPredicate([](const FInventoryScreenVerb &Verb) { return Verb.Verb == EInventoryVerb::Give; })) : 0;
	RefreshSelection();
	return true;
}

UWidget *UInventoryScreenWidget::NativeGetDesiredFocusTarget() const
{
	return const_cast<UInventoryScreenWidget *>(this);
}

FName UInventoryScreenWidget::MemberKey() const
{
	return Members.IsValidIndex(MemberIndex) ? Members[MemberIndex].Key : NAME_None;
}

const FInventoryScreenTile *UInventoryScreenWidget::FocusedTile() const
{
	return Page.Tiles.IsValidIndex(SelectedTile) ? &Page.Tiles[SelectedTile] : nullptr;
}

int32 UInventoryScreenWidget::ChoiceCount() const
{
	return Focus == EInventoryScreenFocus::Receivers ? Receivers.Num() : Verbs.Num();
}

void UInventoryScreenWidget::RefreshData()
{
	using namespace InventoryScreenStyle;

	UWorld *World = GetWorld();
	Members = WoRLoadoutScreen::BuildMembers(World);
	MemberIndex = Members.Num() > 0 ? FMath::Clamp(MemberIndex, 0, Members.Num() - 1) : 0;
	Filters = WoRInventoryScreen::GetFilters(Tab);
	if (!Filters.Contains(Filter))
	{
		Filter = EInventoryScreenFilter::All;
	}
	Page = WoRInventoryScreen::BuildPage(World, MemberKey(), Tab, Filter, Sort);
	SelectedTile = Page.Tiles.Num() > 0 ? FMath::Clamp(SelectedTile, 0, Page.Tiles.Num() - 1) : 0;

	SetShown(FilterRow, !Filters.IsEmpty());
	for (int32 Index = 0; Index < FilterTabs.Num(); ++Index)
	{
		const bool bShown = Filters.IsValidIndex(Index);
		SetShown(FilterTabs[Index], bShown);
		if (bShown)
		{
			FilterTabLabels[Index]->SetText(WoRInventoryScreen::GetFilterName(Filters[Index]));
			FilterTabs[Index]->SetBrushColor(Filters[Index] == Filter ? FocusColor : PlateColor);
			FilterTabLabels[Index]->SetColorAndOpacity(FSlateColor(Filters[Index] == Filter ? TextColor : DimColor));
		}
	}
	if (PlaceText && SortText)
	{
		const FPauseMenuHeader Place = WoRPauseMenu::BuildHeader(World);
		PlaceText->SetText(Place.Subtitle.IsEmpty() ? Place.Title : FText::Format(LOCTEXT("Place", "{0} · {1}"), Place.Title, Place.Subtitle));
		SortText->SetText(FText::Format(LOCTEXT("SortLine", "Sort: {0}"), WoRInventoryScreen::GetSortName(Sort)));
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
	const TArray<EInventoryScreenTab> &Tabs = WoRInventoryScreen::GetTabs();
	for (int32 Index = 0; Index < PageTabs.Num() && Index < Tabs.Num(); ++Index)
	{
		PageTabs[Index]->SetBrushColor(Tabs[Index] == Tab ? FocusColor : PlateColor);
		PageTabLabels[Index]->SetColorAndOpacity(FSlateColor(Tabs[Index] == Tab ? TextColor : DimColor));
	}
	if (!TileGrid || !HeadingText || !EmptyText)
	{
		return;
	}
	HeadingText->SetText(Page.Heading);
	SetShown(HeadingText, !Page.Heading.IsEmpty());
	EmptyText->SetText(Page.EmptyNote);
	SetShown(EmptyText, !Page.EmptyNote.IsEmpty());

	const int32 Shown = FMath::Max(Page.Tiles.Num(), Page.Slots) + Page.LockedSlots;
	while (TileWidgets.Num() < Shown)
	{
		TileWidgets.Add(BuildTile(TileWidgets.Num()));
	}
	for (int32 Index = 0; Index < TileWidgets.Num(); ++Index)
	{
		const FTileWidgets &Widgets = TileWidgets[Index];
		SetShown(Widgets.Root.Get(), Index < Shown);
		if (Index >= Shown || !Widgets.Mark.IsValid() || !Widgets.Worn.IsValid() || !Widgets.Count.IsValid())
		{
			continue;
		}
		const bool bTile = Page.Tiles.IsValidIndex(Index);
		const bool bLocked = !bTile && Index >= Page.Slots;
		const FInventoryScreenTile Tile = bTile ? Page.Tiles[Index] : FInventoryScreenTile();
		const bool bIcon = SetIcon(Widgets.Icon.Get(), bTile ? WoRIcons::Find(Tile.Icon) : nullptr);
		SetIcon(Widgets.IconCentre.Get(), bIcon ? WoRIcons::FindCentre(Tile.Icon) : nullptr);
		SetIcon(Widgets.TierBadge.Get(), bTile && Tile.bTierBadge ? WoRIcons::GetTierBadge(Tile.TierValue) : nullptr);
		Widgets.Mark->SetText(bIcon ? FText::GetEmpty() : Tile.Mark);
		Widgets.Mark->SetColorAndOpacity(FSlateColor(MarkColor(Tile.Element)));
		Widgets.Worn->SetText(bLocked ? LOCTEXT("LockedSlot", "Jeweler") : Tile.bWorn ? LOCTEXT("WornMark", "E") : FText::GetEmpty());
		Widgets.Worn->SetColorAndOpacity(FSlateColor(bLocked ? OffColor : CyanColor));
		Widgets.Count->SetText(bTile && Tile.IsStack() ? FText::Format(LOCTEXT("StackCount", "x{0}"), FText::AsNumber(Tile.Row.Count)) : FText::GetEmpty());
	}
}

void UInventoryScreenWidget::RefreshSelection(bool bScrollIntoView)
{
	using namespace InventoryScreenStyle;

	UWorld *World = GetWorld();
	const FInventoryScreenTile *Focused = FocusedTile();
	const FInventoryScreenTile Tile = Focused ? *Focused : FInventoryScreenTile();
	Verbs = Focused ? WoRInventoryScreen::BuildVerbs(World, MemberKey(), Tab, Tile) : TArray<FInventoryScreenVerb>();
	Receivers = Focused && Focus == EInventoryScreenFocus::Receivers ? WoRInventoryScreen::BuildReceivers(World, MemberKey(), Tile)
																	   : TArray<FInventoryScreenReceiver>();
	if ((IsChoosing() && ChoiceCount() == 0) || (Focus == EInventoryScreenFocus::Filters && Filters.IsEmpty()))
	{
		Focus = EInventoryScreenFocus::Grid;
	}
	Choice = ChoiceCount() > 0 ? FMath::Clamp(Choice, 0, ChoiceCount() - 1) : 0;

	const bool bTileLit = Focus != EInventoryScreenFocus::Filters;
	for (int32 Index = 0; Index < TileWidgets.Num(); ++Index)
	{
		if (UBorder *Frame = TileWidgets[Index].Frame.Get())
		{
			const bool bTile = Page.Tiles.IsValidIndex(Index);
			const bool bLocked = !bTile && Index >= Page.Slots;
			Frame->SetBrushColor(bTile && bTileLit && Index == SelectedTile ? FocusColor : bTile ? PlateColor : bLocked ? PanelColor : TrackColor);
		}
	}
	if (!DetailName)
	{
		return;
	}
	SetIcon(DetailIcon, Focused ? WoRIcons::Find(Tile.Icon) : nullptr);
	const bool bTierBadge = SetIcon(DetailTierBadge, Focused && Tile.bTierBadge ? WoRIcons::GetTierBadge(Tile.TierValue) : nullptr);
	DetailName->SetText(Focused && !Tile.Tier.IsEmpty() && !bTierBadge ? FText::Format(LOCTEXT("NameAndTier", "{0} ({1})"), Tile.Name, Tile.Tier) : Tile.Name);
	DetailKindLine->SetText(Tile.KindLine);
	for (int32 Index = 0; Index < DetailLabels.Num(); ++Index)
	{
		const bool bShown = Tile.Details.IsValidIndex(Index);
		const bool bLineIcon = SetIcon(DetailLineIcons[Index], bShown ? WoRIcons::Find(Tile.Details[Index].Icon) : nullptr);
		SetShown(DetailLabels[Index]->GetParent(), !bLineIcon);
		SetShown(DetailLabels[Index], bShown);
		SetShown(DetailValues[Index], bShown);
		if (bShown)
		{
			DetailLabels[Index]->SetText(Tile.Details[Index].Label);
			DetailValues[Index]->SetText(Tile.Details[Index].Value);
		}
	}
	DetailNote->SetText(Tile.Note);
	SetShown(DetailNoteRow, !Tile.Note.IsEmpty());
	SetIcon(DetailEffectIcon, Focused ? WoRIcons::Find(Tile.EffectIcon) : nullptr);

	const bool bGiving = Focus == EInventoryScreenFocus::Receivers;
	SetShown(ChoiceHeading, bGiving);
	for (int32 Index = 0; Index < ChoiceWidgets.Num(); ++Index)
	{
		const FChoiceWidgets &Widgets = ChoiceWidgets[Index];
		const bool bShown = Index < ChoiceCount();
		SetShown(Widgets.Root.Get(), bShown);
		if (!bShown || !Widgets.Frame.IsValid() || !Widgets.Label.IsValid() || !Widgets.Note.IsValid() || !Widgets.Reason.IsValid())
		{
			continue;
		}
		const FText Label = bGiving ? Receivers[Index].Name : Verbs[Index].Name;
		const FText Note = bGiving ? Receivers[Index].Note : FText::GetEmpty();
		const FText Reason = bGiving ? Receivers[Index].Refusal : Verbs[Index].Refusal;
		const bool bLit = IsChoosing() && Index == Choice;
		Widgets.Frame->SetBrushColor(bLit ? FocusColor : PlateColor);
		Widgets.Label->SetText(Label);
		Widgets.Label->SetColorAndOpacity(FSlateColor(Reason.IsEmpty() ? TextColor : OffColor));
		Widgets.Note->SetText(Note);
		Widgets.Note->SetColorAndOpacity(FSlateColor(Reason.IsEmpty() ? DimColor : WarnColor));
		Widgets.Reason->SetText(Reason);
		SetShown(Widgets.Reason.Get(), !Reason.IsEmpty());
	}
	const bool bStack = Focused && Tile.IsStack();
	SetShown(WholeStackText, bStack);
	WoRKeyHints::SetHint(WholeStackText, bWholeStack ? LOCTEXT("WholeStackOn", "{Toggle}  Whole stack: on") : LOCTEXT("WholeStackOff", "{Toggle}  Whole stack: off (one at a time)"));
	StatusText->SetText(Status);
	StatusText->SetColorAndOpacity(FSlateColor(bStatusIsRefusal ? WarnColor : GoodColor));
	SetShown(StatusText, !Status.IsEmpty());

	if (bScrollIntoView && TileScroll && TileWidgets.IsValidIndex(SelectedTile))
	{
		if (UWidget *TileRoot = TileWidgets[SelectedTile].Root.Get())
		{
			TileScroll->ScrollWidgetIntoView(TileRoot, /*AnimateScroll=*/false);
		}
	}
}

void UInventoryScreenWidget::MoveTile(int32 DeltaColumn, int32 DeltaRow)
{
	using namespace InventoryScreenStyle;

	if (DeltaRow < 0 && !Filters.IsEmpty() && (SelectedTile < Columns || Page.Tiles.IsEmpty()))
	{
		Focus = EInventoryScreenFocus::Filters;
		Status = FText::GetEmpty();
		RefreshSelection();
		return;
	}
	const int32 Column = SelectedTile % Columns + DeltaColumn;
	const int32 Target = SelectedTile + DeltaColumn + DeltaRow * Columns;
	if (Column >= 0 && Column < Columns)
	{
		SelectTile(Target);
	}
}

void UInventoryScreenWidget::MoveFilter(int32 Delta)
{
	SelectFilter(Filters.IndexOfByKey(Filter) + Delta);
}

void UInventoryScreenWidget::SelectFilter(int32 Index)
{
	if (!Filters.IsValidIndex(Index) || Filters[Index] == Filter)
	{
		return;
	}
	Filter = Filters[Index];
	if (IsChoosing())
	{
		Focus = EInventoryScreenFocus::Grid;
	}
	SelectedTile = 0;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection();
}

void UInventoryScreenWidget::CycleSort()
{
	if (IsChoosing())
	{
		return;
	}
	Sort = WoRInventoryScreen::GetNextSort(Sort);
	SelectedTile = 0;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection();
}

void UInventoryScreenWidget::SelectTile(int32 Index, bool bScrollIntoView)
{
	if (Page.Tiles.IsValidIndex(Index) && (Index != SelectedTile || Focus != EInventoryScreenFocus::Grid))
	{
		SelectedTile = Index;
		Focus = EInventoryScreenFocus::Grid;
		Status = FText::GetEmpty();
		RefreshSelection(bScrollIntoView);
	}
}

void UInventoryScreenWidget::MoveTab(int32 Delta)
{
	const TArray<EInventoryScreenTab> &Tabs = WoRInventoryScreen::GetTabs();
	const int32 Index = ((Tabs.IndexOfByKey(Tab) + Delta) % Tabs.Num() + Tabs.Num()) % Tabs.Num();
	Tab = Tabs[Index];
	Filter = EInventoryScreenFilter::All;
	Focus = EInventoryScreenFocus::Grid;
	SelectedTile = 0;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection();
}

void UInventoryScreenWidget::OpenLoadoutScreen()
{
	ULoadoutV2ScreenWidget *Loadout = ULoadoutV2ScreenWidget::Open(GetOwningPlayer());
	if (!Loadout)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[InventoryScreen] the Loadout screen did not open"));
		return;
	}
	Loadout->ClickMemberChip(MemberIndex);
	UE_LOG(LogWoRUI, Log, TEXT("[InventoryScreen] Loadout tab: opened the Equipment screen for member %d"), MemberIndex);
}

void UInventoryScreenWidget::MoveMember(int32 Delta)
{
	if (Members.Num() < 2)
	{
		return;
	}
	MemberIndex = ((MemberIndex + Delta) % Members.Num() + Members.Num()) % Members.Num();
	Focus = EInventoryScreenFocus::Grid;
	SelectedTile = 0;
	Status = FText::GetEmpty();
	RefreshData();
	RefreshSelection();
}

void UInventoryScreenWidget::MoveChoice(int32 Delta)
{
	if (IsChoosing() && ChoiceCount() > 0)
	{
		Choice = ((Choice + Delta) % ChoiceCount() + ChoiceCount()) % ChoiceCount();
		RefreshSelection();
	}
}

void UInventoryScreenWidget::Confirm()
{
	if (Focus == EInventoryScreenFocus::Filters)
	{
		Focus = EInventoryScreenFocus::Grid;
		RefreshSelection();
		return;
	}
	if (Tab == EInventoryScreenTab::Loadout)
	{
		OpenLoadoutScreen();
		return;
	}
	if (!FocusedTile())
	{
		return;
	}
	switch (Focus)
	{
	case EInventoryScreenFocus::Filters:
		break;
	case EInventoryScreenFocus::Grid:
	{
		const int32 FirstAllowed = Verbs.IndexOfByPredicate([](const FInventoryScreenVerb &Verb) { return Verb.Refusal.IsEmpty(); });
		Focus = EInventoryScreenFocus::Verbs;
		Choice = FMath::Max(0, FirstAllowed);
		Status = FText::GetEmpty();
		RefreshSelection();
		break;
	}
	case EInventoryScreenFocus::Verbs:
	{
		if (!Verbs.IsValidIndex(Choice))
		{
			return;
		}
		const FInventoryScreenVerb Verb = Verbs[Choice];
		if (!Verb.Refusal.IsEmpty())
		{
			Status = Verb.Refusal;
			bStatusIsRefusal = true;
			RefreshSelection();
		}
		else if (Verb.Verb == EInventoryVerb::Give)
		{
			Focus = EInventoryScreenFocus::Receivers;
			Receivers = WoRInventoryScreen::BuildReceivers(GetWorld(), MemberKey(), *FocusedTile());
			Choice = FMath::Max(0, Receivers.IndexOfByPredicate([](const FInventoryScreenReceiver &Receiver) { return Receiver.Refusal.IsEmpty(); }));
			Status = FText::GetEmpty();
			RefreshSelection();
		}
		else
		{
			RunVerb(Verb.Verb, nullptr);
		}
		break;
	}
	case EInventoryScreenFocus::Receivers:
		if (!Receivers.IsValidIndex(Choice))
		{
			return;
		}
		if (!Receivers[Choice].Refusal.IsEmpty())
		{
			Status = Receivers[Choice].Refusal;
			bStatusIsRefusal = true;
			RefreshSelection();
		}
		else
		{
			const FInventoryScreenReceiver Receiver = Receivers[Choice];
			RunVerb(EInventoryVerb::Give, &Receiver);
		}
		break;
	}
}

void UInventoryScreenWidget::RunVerb(EInventoryVerb Verb, const FInventoryScreenReceiver *Receiver)
{
	const FInventoryScreenTile *Focused = FocusedTile();
	if (!Focused)
	{
		return;
	}
	const FInventoryScreenTile Tile = *Focused;
	const FName ReceiverKey = Receiver ? Receiver->Key : NAME_None;
	const int32 Count = WoRInventoryScreen::GetMoveCount(GetWorld(), Verb, MemberKey(), ReceiverKey, Tile, bWholeStack);
	const int32 Essence = WoRInventoryVerbs::GetConvertEssence(GetWorld(), Tile.Row);  // read before the piece is gone
	const FText Refusal = WoRInventoryVerbs::Run(GetWorld(), Verb, MemberKey(), ReceiverKey, Tile.Row, Count);
	bStatusIsRefusal = !Refusal.IsEmpty();
	if (bStatusIsRefusal)
	{
		Status = Refusal;
	}
	else
	{
		const FText What = !Tile.IsStack() ? Tile.Name : FText::Format(LOCTEXT("CountAndName", "{0} x {1}"), FText::AsNumber(Count), Tile.Name);
		switch (Verb)
		{
		case EInventoryVerb::Give:
			Status = FText::Format(LOCTEXT("DoneGive", "Gave {0} to {1}."), What, Receiver ? Receiver->Name : FText::GetEmpty());
			break;
		case EInventoryVerb::Store:
			Status = FText::Format(LOCTEXT("DoneStore", "Stored {0}."), What);
			break;
		case EInventoryVerb::ConvertToEssence:
			// S-35 (D-293.7)
			Status = FText::Format(LOCTEXT("DoneConvertToEssence", "Converted {0} to {1} {2}."), What, Essence,
								   WoRGameNames::GetCurrencyName(ECurrencyType::GearEssence));
			break;
		default:
			Status = FText::Format(LOCTEXT("DoneTake", "Took {0}."), What);
			break;
		}
	}
	UE_LOG(LogWoRUI, Log, TEXT("[InventoryScreen] %s"), *Status.ToString());
	Focus = EInventoryScreenFocus::Grid;
	RefreshData();
	RefreshSelection();
}

void UInventoryScreenWidget::ToggleWholeStack()
{
	bWholeStack = !bWholeStack;
	RefreshSelection(/*bScrollIntoView=*/false);
}

FReply UInventoryScreenWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	using namespace WoRMenuStyle;
	const FKey Key = InKeyEvent.GetKey();
	const bool bGrid = Focus == EInventoryScreenFocus::Grid;
	const bool bFilters = Focus == EInventoryScreenFocus::Filters;
	if (IsUpKey(Key) || IsDownKey(Key))
	{
		const int32 Delta = IsDownKey(Key) ? 1 : -1;
		if (bFilters)
		{
			if (Delta > 0)
			{
				Confirm();
			}
		}
		else
		{
			bGrid ? MoveTile(0, Delta) : MoveChoice(Delta);
		}
		return FReply::Handled();
	}
	if (IsLeftKey(Key) || IsRightKey(Key))
	{
		const int32 Delta = IsRightKey(Key) ? 1 : -1;
		if (bFilters)
		{
			MoveFilter(Delta);
		}
		else if (bGrid)
		{
			MoveTile(Delta, 0);
		}
		return FReply::Handled();
	}
	if (InKeyEvent.IsRepeat())
	{
		return FReply::Handled();
	}
	if (IsConfirmKey(Key))
	{
		Confirm();
		return FReply::Handled();
	}
	if (IsToggleKey(Key))
	{
		ToggleWholeStack();
		return FReply::Handled();
	}
	if (IsSecondActionKey(Key))
	{
		CycleSort();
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

int32 UInventoryScreenWidget::FindTileUnder(const FPointerEvent &MouseEvent) const
{
	return WoRMenuStyle::FindScrolledRowUnder(TileScroll, FMath::Min(TileWidgets.Num(), Page.Tiles.Num()),
											  [this](int32 Index) -> const UWidget * { return TileWidgets[Index].Frame.Get(); },
											  MouseEvent.GetScreenSpacePosition());
}

int32 UInventoryScreenWidget::FindChoiceUnder(const FPointerEvent &MouseEvent) const
{
	for (int32 Index = 0; Index < ChoiceWidgets.Num() && Index < ChoiceCount(); ++Index)
	{
		const UBorder *Frame = ChoiceWidgets[Index].Frame.Get();
		if (Frame && Frame->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FReply UInventoryScreenWidget::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (!InMouseEvent.GetCursorDelta().IsZero())
	{
		const int32 OverChoice = FindChoiceUnder(InMouseEvent);
		if (!IsChoosing())
		{
			SelectTile(FindTileUnder(InMouseEvent), /*bScrollIntoView=*/false);
		}
		else if (OverChoice != INDEX_NONE && OverChoice != Choice)
		{
			Choice = OverChoice;
			RefreshSelection(/*bScrollIntoView=*/false);
		}
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UInventoryScreenWidget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	const FVector2D Position = InMouseEvent.GetScreenSpacePosition();
	for (int32 Index = 0; Index < MemberTabs.Num() && Index < Members.Num(); ++Index)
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
	const TArray<EInventoryScreenTab> &Tabs = WoRInventoryScreen::GetTabs();
	for (int32 Index = 0; Index < PageTabs.Num() && Index < Tabs.Num(); ++Index)
	{
		if (PageTabs[Index] && PageTabs[Index]->GetCachedGeometry().IsUnderLocation(Position))
		{
			if (Tabs[Index] != Tab)
			{
				MoveTab(Index - Tabs.IndexOfByKey(Tab));
			}
			if (Tab == EInventoryScreenTab::Loadout)
			{
				OpenLoadoutScreen();
			}
			return FReply::Handled();
		}
	}
	for (int32 Index = 0; Index < FilterTabs.Num() && Index < Filters.Num(); ++Index)
	{
		if (FilterTabs[Index] && FilterTabs[Index]->GetCachedGeometry().IsUnderLocation(Position))
		{
			SelectFilter(Index);
			return FReply::Handled();
		}
	}
	const int32 OverChoice = FindChoiceUnder(InMouseEvent);
	if (OverChoice != INDEX_NONE)
	{
		if (!IsChoosing())
		{
			Focus = EInventoryScreenFocus::Verbs;
		}
		Choice = OverChoice;
		Confirm();
		return FReply::Handled();
	}
	const int32 OverTile = FindTileUnder(InMouseEvent);
	if (OverTile != INDEX_NONE)
	{
		SelectTile(OverTile, /*bScrollIntoView=*/false);
		Confirm();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GInventoryScreenOpenCommand(
	TEXT("wor.UI.InventoryScreen"),
	TEXT("B-441: open the inventory screen (Gear, Pouch, Chest; Give, Store, Take), as the game menu's Inventory page does."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		if (!UInventoryScreenWidget::Open(World ? World->GetFirstPlayerController() : nullptr))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[InventoryScreen] wor.UI.InventoryScreen: not opened (no hub controller with a root layout)"));
		}
	}));
#endif

#undef LOCTEXT_NAMESPACE
