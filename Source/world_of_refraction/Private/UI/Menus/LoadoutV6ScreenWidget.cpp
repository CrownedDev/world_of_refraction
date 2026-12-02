// S-58

#include "UI/Menus/LoadoutV6ScreenWidget.h"

#include "Algo/IndexOf.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Party/Party.h"
#include "Player/WoRHubController.h"
#include "UI/Menus/LoadoutV2ScreenWidget.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/WoRIconTable.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV6Screen"

namespace LoadoutV6ScreenStyle
{
	// S-58 step 2b: the look of 1_overview.png in the shared menu style (no new art)
	using namespace WoRMenuStyle;
	constexpr float ListWidth = 560.0f;
	constexpr float DetailsWidth = 480.0f;
	constexpr float PanelPadding = 24.0f;
	constexpr float RowPadding = 9.0f;
	constexpr float RowGap = 6.0f;
	// the set's piece and skill rows are slimmer than the list's
	constexpr float SlimRowPaddingY = RowPadding * 0.5f;
	constexpr float PieceIconInset = 2.0f;
	constexpr float ArrowGap = 4.0f;
	constexpr float ChipGap = 12.0f;
	constexpr float ChipPaddingX = 9.0f;
	constexpr float ChipPaddingY = 3.0f;
	constexpr float IconBoxSize = 48.0f;
	constexpr float PieceIconSize = 30.0f;
	constexpr float PlaceWidth = 120.0f;
	// S-58 step 2c: the lit-row arrow and the cells diamonds at 1_overview.png's size
	constexpr float ArrowWidth = 33.0f;
	constexpr int32 ArrowFontSize = NameFontSize;
	constexpr int32 CellsFontSize = NameFontSize;
	constexpr float CornerRadius = 3.0f;
	constexpr float OutlineWidth = 1.0f;
	constexpr float DividerHeight = 1.0f;
	// shortcut: fixed pools, built once (the TransBuffer gotcha); raise them if a list ever runs past its pool
	constexpr int32 MaxListRows = 32;
	constexpr int32 MaxSetPieces = 8;
	constexpr int32 MaxSkillRows = 16;
	constexpr int32 MaxStatRows = 16;
	const TCHAR *const ArrowGlyph = TEXT("▶");

	TAutoConsoleVariable<int32> CVarLoadoutV6(TEXT("wor.UI.LoadoutV6"), 0,
											  TEXT("S-58: 1 opens the menus' Equipment page as Loadout v6 (BUILD.md); 0 keeps v2. Default 0 until Crown's PIE pass."));

	FSlateRoundedBoxBrush MakeBox(const FLinearColor &Fill, const FLinearColor &Outline)
	{
		return FSlateRoundedBoxBrush(Fill, CornerRadius, Outline, OutlineWidth);
	}

	UBorder *MakeBorder(UWidgetTree *Tree, const FLinearColor &Fill, const FLinearColor &Outline, const FMargin &Padding, UWidget *Content)
	{
		UBorder *Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Border->SetBrush(MakeBox(Fill, Outline));
		Border->SetPadding(Padding);
		Border->SetVerticalAlignment(VAlign_Top);
		Border->SetContent(Content);
		return Border;
	}

	// A label left and a value right, as the details' stat rows and the section headers
	UHorizontalBox *MakeSplitRow(UWidgetTree *Tree, UTextBlock *Left, UTextBlock *Right)
	{
		UHorizontalBox *Line = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(Line, Left)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Right->SetJustification(ETextJustify::Right);
		AddToRow(Line, Right);
		return Line;
	}
}

ULoadoutV6ScreenWidget::ULoadoutV6ScreenWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

bool ULoadoutV6ScreenWidget::IsOn()
{
	return LoadoutV6ScreenStyle::CVarLoadoutV6.GetValueOnGameThread() > 0;
}

ULoadoutV6ScreenWidget *ULoadoutV6ScreenWidget::Open(APlayerController *PC, FName CharacterKey)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] No AWoRHubController with a root layout - is RootLayoutClass set?"));
		return nullptr;
	}
	ULoadoutV6ScreenWidget *Screen = Cast<ULoadoutV6ScreenWidget>(Root->PushToMenu(ULoadoutV6ScreenWidget::StaticClass()));
	if (Screen)
	{
		Screen->Load(CharacterKey);
	}
	return Screen;
}

void ULoadoutV6ScreenWidget::OpenEquipment(APlayerController *PC, FName CharacterKey)
{
	if (IsOn() && Open(PC, CharacterKey))
	{
		return;
	}
	CharacterKey.IsNone() ? ULoadoutV2ScreenWidget::OpenWithLoadout(PC) : ULoadoutV2ScreenWidget::OpenWithLoadoutOn(PC, CharacterKey);
}

void ULoadoutV6ScreenWidget::Load(FName CharacterKey)
{
	Members = WoRLoadoutScreen::BuildMembers(GetWorld());
	MemberIndex = FMath::Max(0, Algo::IndexOfByPredicate(Members, [CharacterKey](const FLoadoutScreenMember &Member) { return Member.Key == CharacterKey; }));
	Row = INDEX_NONE;
	Message = FText::GetEmpty();
	RefreshData();
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] Opened on character %d of %d"), MemberIndex, Members.Num());
}

void ULoadoutV6ScreenWidget::RefreshData()
{
	Pages = Members.IsValidIndex(MemberIndex) ? WoRLoadoutV6::BuildMemberPages(GetWorld(), Members[MemberIndex]) : FLoadoutV6MemberPages();
	Rows = Pages.bFound ? WoRLoadoutV6::BuildOverviewRows(Pages.Weapons, Pages.Skills) : TArray<FLoadoutV6Row>();
	if (Rows.Num() > LoadoutV6ScreenStyle::MaxListRows)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] %d rows, the list shows %d (raise MaxListRows)"), Rows.Num(), LoadoutV6ScreenStyle::MaxListRows);
		Rows.SetNum(LoadoutV6ScreenStyle::MaxListRows);
	}
	if (!Rows.IsValidIndex(Row) || Rows[Row].IsHeader())
	{
		Row = Rows.IndexOfByPredicate([](const FLoadoutV6Row &Each) { return !Each.IsHeader(); });
	}
	Refresh();
}

void ULoadoutV6ScreenWidget::MoveMember(int32 Delta)
{
	if (Members.Num() > 1)
	{
		MemberIndex = (MemberIndex + Delta + Members.Num()) % Members.Num();
		Row = INDEX_NONE;
		Message = FText::GetEmpty();
		RefreshData();
	}
}

void ULoadoutV6ScreenWidget::MoveRow(int32 Delta)
{
	for (int32 Step = 1; Step <= Rows.Num() && Row != INDEX_NONE; ++Step)
	{
		const int32 Next = ((Row + Delta * Step) % Rows.Num() + Rows.Num()) % Rows.Num();
		if (!Rows[Next].IsHeader())
		{
			Row = Next;
			break;
		}
	}
	Message = FText::GetEmpty();
	Refresh();
}

ULoadoutV2ScreenWidget *ULoadoutV6ScreenWidget::OpenV2() const
{
	return Members.IsValidIndex(MemberIndex) ? ULoadoutV2ScreenWidget::OpenWithLoadoutOn(GetOwningPlayer(), Members[MemberIndex].Key)
											 : ULoadoutV2ScreenWidget::OpenWithLoadout(GetOwningPlayer());
}

ULoadoutV2ScreenWidget *ULoadoutV6ScreenWidget::OpenV2OnLitRow(bool &bOutLanded)
{
	bOutLanded = false;
	// S-58 step 2b (PIE 11, 12): v2 keeps its last page, so go to Equipment and land on the row lit here
	ULoadoutV2ScreenWidget *V2 = OpenV2Page(ULoadoutV2ScreenWidget::EQUIPMENT_PAGE);
	const FLoadoutV6Row *Lit = GetLitRow();
	const int32 Line = !V2 || !Lit ? INDEX_NONE
					   : Lit->Kind == ELoadoutV6RowKind::Entry ? V2->FindListLine(ELoadoutV2ListRowKind::Entry, Lit->Index)
					   : Lit->Kind == ELoadoutV6RowKind::Item  ? V2->FindListLine(ELoadoutV2ListRowKind::Item, Lit->Index)
					   : Lit->Kind == ELoadoutV6RowKind::AddGear ? V2->FindListLine(ELoadoutV2ListRowKind::AddFrame)
																 : INDEX_NONE;
	if (Line != INDEX_NONE)
	{
		V2->MoveSelection(Line - V2->GetSelected());
		bOutLanded = true;
	}
	UE_CLOG(V2 && Lit && Line == INDEX_NONE, LogWoRUI, Log, TEXT("[LoadoutV6] row %d has no v2 line: v2 opens on its first line"), Row);
	return V2;
}

void ULoadoutV6ScreenWidget::PressSelect()
{
	if (!GetLitRow())
	{
		return;
	}
	// TODO: S-58 steps 3 and 5: the gear view and the item picker; v2's Equipment page does it until then
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] Select on row %d: v2's Equipment page (the gear view and item picker are later steps)"), Row);
	bool bLanded = false;
	OpenV2OnLitRow(bLanded);
}

void ULoadoutV6ScreenWidget::PressOptions()
{
	// Q-S58 (b): v2's options list for the lit row, as v2's own R / Y on its Equipment page; only on a row v2 has, so it never acts on another
	bool bLanded = false;
	ULoadoutV2ScreenWidget *V2 = OpenV2OnLitRow(bLanded);
	if (V2 && bLanded)
	{
		// S-58 step 2c (PIE 18): v2's activation comes after this and resets to its list, so v2 opens the options once it is active
		V2->RequestOptions();
	}
}

ULoadoutV2ScreenWidget *ULoadoutV6ScreenWidget::OpenV2Page(int32 V2Page)
{
	ULoadoutV2ScreenWidget *V2 = OpenV2();
	for (int32 Step = 0; V2 && V2->GetPageIndex() != V2Page && Step < ULoadoutV2ScreenWidget::PAGE_COUNT; ++Step)
	{
		V2->SwitchTab(1);
	}
	UE_CLOG(V2 && V2->GetPageIndex() != V2Page, LogWoRUI, Warning, TEXT("[LoadoutV6] v2 shows page %d, not %d"), V2->GetPageIndex(), V2Page);
	return V2;
}

void ULoadoutV6ScreenWidget::PressSetActive()
{
	const FLoadoutV6Row *Lit = GetLitRow();
	const FLoadoutV2Entry *Entry = Lit && Lit->Kind == ELoadoutV6RowKind::Entry && Pages.Weapons.Entries.IsValidIndex(Lit->Index) ? &Pages.Weapons.Entries[Lit->Index] : nullptr;
	if (!Entry || Entry->Kind != ELoadoutV2EntryKind::Weapon || !Members.IsValidIndex(MemberIndex))
	{
		Message = LOCTEXT("SetActiveNotWeapon", "Only a weapon entry can be set active.");
		Refresh();
		return;
	}
	// D-207, as ULoadoutV2ScreenWidget::PressSetActive
	FLoadoutScreenRow ActiveRow;
	ActiveRow.Kind = ELoadoutScreenRowKind::Weapon;
	ActiveRow.Place = Entry->Place == ELoadoutV2Place::Secondary ? ELoadoutScreenPlace::Secondary : ELoadoutScreenPlace::Primary;
	ActiveRow.bActive = WoRLoadoutV6::IsInHand(Pages.Weapons, Lit->Index);
	const FText Name = Entry->Name;
	Message = WoRLoadoutScreen::SetRowActive(GetWorld(), Members[MemberIndex], ActiveRow);
	UE_CLOG(Message.IsEmpty(), LogWoRUI, Log, TEXT("[LoadoutV6] %s: %s set active"), *Members[MemberIndex].Name.ToString(), *Name.ToString());
	RefreshData();
}

TSharedRef<SWidget> ULoadoutV6ScreenWidget::RebuildWidget()
{
	using namespace LoadoutV6ScreenStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
		Screen->SetBrushColor(ScreenColor);
		Screen->SetPadding(FMargin(ScreenPadding));
		WidgetTree->RootWidget = Screen;
		UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Screen->SetContent(Main);

		// Header: boxed member tabs (LT / RT), "Class · n of N" at the right; boxed page tabs (LB / RB) below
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
		PlaceText = MakeText(WidgetTree, NameFontSize, TextColor, true);
		PlaceText->SetJustification(ETextJustify::Right);
		AddToRow(MemberRow, PlaceText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToColumn(Main, MemberRow);

		UHorizontalBox *PageRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(PageRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabPrev", "{TabPrev}")), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
		for (const FText &PageName : {LOCTEXT("PageEquipment", "Equipment"), LOCTEXT("PageApparel", "Apparel"), LOCTEXT("PageCosmetics", "Cosmetics")})
		{
			UTextBlock *Label = nullptr;
			PageTabs.Add(MakeTab(WidgetTree, Label));
			PageTabLabels.Add(Label);
			Label->SetText(PageName);
			AddToRow(PageRow, PageTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
		}
		UTextBlock *Later = MakeText(WidgetTree, SmallFontSize, OffColor);
		Later->SetText(LOCTEXT("PageLater", "later"));
		AddToRow(PageRow, Later, FMargin(0.0f, 0.0f, TabGap, 0.0f), VAlign_Top);
		AddToRow(PageRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabNext", "{TabNext}")), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
		AddToColumn(Main, PageRow, FMargin(0.0f, SectionGap, 0.0f, SectionGap));

		// Three panels, full height and top-aligned, the same for every member
		UHorizontalBox *Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ListBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		for (int32 Index = 0; Index < MaxListRows; ++Index)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UImage *Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			UBorder *IconBox = MakeBorder(WidgetTree, ScreenColor, OffColor, FMargin(RowPadding), Icon);
			IconBox->SetHorizontalAlignment(HAlign_Center);
			IconBox->SetVerticalAlignment(VAlign_Center);
			UWidget *SizedIconBox = MakeSized(WidgetTree, IconBoxSize, IconBoxSize, IconBox);
			AddToRow(Line, SizedIconBox, FMargin(0.0f, 0.0f, ChipGap, 0.0f));
			UVerticalBox *Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock *Name = MakeText(WidgetTree, RowFontSize, TextColor, true);
			UTextBlock *Sub = MakeText(WidgetTree, SmallFontSize, DimColor);
			AddToColumn(Words, Name);
			AddToColumn(Words, Sub);
			AddToRow(Line, Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *Chip = MakeText(WidgetTree, SmallFontSize, TextColor, true);
			UBorder *ChipBox = MakeBorder(WidgetTree, ScreenColor, TextColor, FMargin(ChipPaddingX, ChipPaddingY), Chip);
			AddToRow(Line, ChipBox, FMargin(ChipGap, 0.0f, 0.0f, 0.0f), VAlign_Bottom);
			UBorder *Frame = MakeBorder(WidgetTree, PlateColor, OffColor, FMargin(RowPadding), Line);
			Frame->SetVerticalAlignment(VAlign_Center);

			UHorizontalBox *Box = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			AddToRow(Box, Frame)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *Pointer = MakeText(WidgetTree, ArrowFontSize, CyanColor);
			Pointer->SetText(FText::AsCultureInvariant(ArrowGlyph));
			AddToRow(Box, MakeSized(WidgetTree, ArrowWidth, 0.0f, Pointer), FMargin(ArrowGap, 0.0f, 0.0f, 0.0f));
			ListBox->AddChild(Box);
			UScrollBoxSlot *BoxSlot = Cast<UScrollBoxSlot>(Box->Slot);
			if (BoxSlot)
			{
				BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, RowGap));
			}
			RowBoxes.Add(Box);
			RowFrames.Add(Frame);
			RowIconBoxes.Add(SizedIconBox);
			RowIcons.Add(Icon);
			RowNames.Add(Name);
			RowLines.Add(Sub);
			RowChipBoxes.Add(ChipBox);
			RowChips.Add(Chip);
			RowArrows.Add(Pointer);
		}
		AddToRow(Body, MakeSized(WidgetTree, ListWidth, 0.0f, ListBox), FMargin(0.0f), VAlign_Fill);

		UVerticalBox *SetColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock *SetTitle = MakeText(WidgetTree, RowFontSize, TextColor, true);
		SetTitle->SetText(LOCTEXT("SetTitle", "In this set"));
		AddToColumn(SetColumn, SetTitle, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		for (int32 Index = 0; Index < MaxSetPieces; ++Index)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UOverlay *Holder = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UImage *Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			UTextBlock *Plus = MakeText(WidgetTree, LineFontSize, OffColor);
			Plus->SetText(LOCTEXT("PiecePlus", "+"));
			Holder->AddChildToOverlay(Icon);
			UOverlaySlot *PlusSlot = Holder->AddChildToOverlay(Plus);
			PlusSlot->SetHorizontalAlignment(HAlign_Center);
			PlusSlot->SetVerticalAlignment(VAlign_Center);
			UBorder *IconBox = MakeBorder(WidgetTree, ScreenColor, OffColor, FMargin(PieceIconInset), Holder);
			AddToRow(Line, MakeSized(WidgetTree, PieceIconSize, PieceIconSize, IconBox), FMargin(0.0f, 0.0f, ChipGap, 0.0f));
			UTextBlock *Place = MakeText(WidgetTree, SmallFontSize, DimColor);
			AddToRow(Line, MakeSized(WidgetTree, PlaceWidth, 0.0f, Place));
			UTextBlock *Name = MakeText(WidgetTree, LineFontSize, TextColor, true);
			AddToRow(Line, Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UBorder *Frame = MakeBorder(WidgetTree, PlateColor, OffColor, FMargin(RowPadding, SlimRowPaddingY), Line);
			AddToColumn(SetColumn, Frame, FMargin(0.0f, RowGap, 0.0f, 0.0f));
			PieceFrames.Add(Frame);
			PieceIcons.Add(Icon);
			PiecePluses.Add(Plus);
			PiecePlaces.Add(Place);
			PieceNames.Add(Name);
		}
		UTextBlock *SkillsTitle = MakeText(WidgetTree, LineFontSize, DimColor, true);
		SkillsTitle->SetText(LOCTEXT("SkillsTitle", "Skills"));
		SkillsCount = MakeText(WidgetTree, LineFontSize, DimColor, true);
		SkillsHeader = MakeSplitRow(WidgetTree, SkillsTitle, SkillsCount);
		AddToColumn(SetColumn, SkillsHeader, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
		for (int32 Index = 0; Index < MaxSkillRows; ++Index)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UTextBlock *Number = MakeText(WidgetTree, SmallFontSize, TextColor, true);
			UBorder *NumberBox = MakeBorder(WidgetTree, FocusColor, CyanColor, FMargin(0.0f), Number);
			NumberBox->SetHorizontalAlignment(HAlign_Center);
			NumberBox->SetVerticalAlignment(VAlign_Center);
			AddToRow(Line, MakeSized(WidgetTree, PieceIconSize, PieceIconSize, NumberBox), FMargin(0.0f, 0.0f, ChipGap, 0.0f));
			UTextBlock *Name = MakeText(WidgetTree, LineFontSize, TextColor, true);
			AddToRow(Line, Name, FMargin(0.0f, 0.0f, ChipGap, 0.0f));
			UTextBlock *Source = MakeText(WidgetTree, LineFontSize, TextColor);
			AddToRow(Line, Source)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *Cost = MakeText(WidgetTree, SmallFontSize, DimColor, true);
			AddToRow(Line, Cost, FMargin(ChipGap, 0.0f, 0.0f, 0.0f));
			UBorder *Frame = MakeBorder(WidgetTree, PlateColor, OffColor, FMargin(RowPadding, SlimRowPaddingY), Line);
			AddToColumn(SetColumn, Frame, FMargin(0.0f, RowGap, 0.0f, 0.0f));
			SkillFrames.Add(Frame);
			SkillNumberBoxes.Add(NumberBox);
			SkillNumbers.Add(Number);
			SkillNames.Add(Name);
			SkillSources.Add(Source);
			SkillCosts.Add(Cost);
		}
		AddToRow(Body, MakeBorder(WidgetTree, PanelColor, OffColor, FMargin(PanelPadding), SetColumn), FMargin(SectionGap, 0.0f), VAlign_Fill)
			->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UVerticalBox *DetailColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		DetailTitle = MakeWrappedText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(DetailColumn, DetailTitle);
		DetailSub = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(DetailColumn, DetailSub, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		for (int32 Index = 0; Index < MaxStatRows; ++Index)
		{
			UTextBlock *Label = MakeText(WidgetTree, LineFontSize, DimColor);
			UTextBlock *Value = MakeText(WidgetTree, LineFontSize, TextColor, true);
			UHorizontalBox *Line = MakeSplitRow(WidgetTree, Label, Value);
			AddToColumn(DetailColumn, Line, FMargin(0.0f, LineGap, 0.0f, 0.0f));
			StatRows.Add(Line);
			StatLabels.Add(Label);
			StatValues.Add(Value);
		}
		UBorder *Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Divider->SetBrushColor(OffColor);
		USizeBox *DividerBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		DividerBox->SetHeightOverride(DividerHeight);
		DividerBox->AddChild(Divider);
		DetailDivider = DividerBox;
		AddToColumn(DetailColumn, DetailDivider, FMargin(0.0f, SectionGap, 0.0f, LineGap));
		DetailHint = MakeHintText(WidgetTree, SmallFontSize, DimColor);
		DetailHint->SetAutoWrapText(true);
		AddToColumn(DetailColumn, DetailHint);
		AddToRow(Body, MakeSized(WidgetTree, DetailsWidth, 0.0f, MakeBorder(WidgetTree, PanelColor, CyanColor, FMargin(PanelPadding), DetailColumn)),
				 FMargin(0.0f), VAlign_Fill);
		AddToColumn(Main, Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		MessageText = MakeWrappedText(WidgetTree, SmallFontSize, WarnColor);
		AddToColumn(Main, MessageText, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		UTextBlock *Hints = MakeHintBar(WidgetTree);
		WoRKeyHints::SetHint(Hints, LOCTEXT("Hints", "{SubTabs}  Member        {Tabs}  Page        Up / Down  Entry        {Confirm}  Select        {SetActive}  Set active        {Second}  Options        {Back}  Back"));
		AddToColumn(Main, Hints)->SetHorizontalAlignment(HAlign_Right);
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	Refresh();
	return Built;
}

void ULoadoutV6ScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (!Members.IsEmpty())
	{
		Message = FText::GetEmpty();
		RefreshData();
	}
}

UWidget *ULoadoutV6ScreenWidget::NativeGetDesiredFocusTarget() const
{
	return const_cast<ULoadoutV6ScreenWidget *>(this);
}

void ULoadoutV6ScreenWidget::Refresh()
{
	if (!PlaceText)
	{
		return;
	}
	RefreshHeader();
	RefreshList();
	const FLoadoutV6Row *Lit = GetLitRow();
	const bool bEntry = Lit && Lit->Kind == ELoadoutV6RowKind::Entry && Pages.Weapons.Entries.IsValidIndex(Lit->Index);
	const FLoadoutV6SetView View = bEntry ? WoRLoadoutV6::BuildSetView(Pages.Loadout, Pages.Class, Pages.Weapons, Pages.Skills, Lit->Index) : FLoadoutV6SetView();
	RefreshSet(bEntry ? &View : nullptr);
	RefreshDetails(bEntry ? &View : nullptr);
	MessageText->SetText(Message);
	MessageText->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void ULoadoutV6ScreenWidget::RefreshHeader()
{
	using namespace LoadoutV6ScreenStyle;
	UE_CLOG(Members.Num() > MemberTabs.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d members, %d tabs"), Members.Num(), MemberTabs.Num());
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
	// Equipment is this screen; Apparel opens v2's page; Cosmetics comes later (Q-S58 a)
	for (int32 Index = 0; Index < PageTabs.Num(); ++Index)
	{
		PageTabs[Index]->SetBrushColor(Index == 0 ? FocusColor : PlateColor);
		PageTabLabels[Index]->SetColorAndOpacity(FSlateColor(Index == 0 ? TextColor : Index == PageTabs.Num() - 1 ? OffColor : DimColor));
	}
	const FLoadoutScreenMember *Member = Members.IsValidIndex(MemberIndex) ? &Members[MemberIndex] : nullptr;
	PlaceText->SetText(Member ? FText::Format(LOCTEXT("Place", "{0}  ·  {1} of {2}"), WoRGameNames::GetCharacterClassName(Member->Class), MemberIndex + 1, Members.Num())
							  : LOCTEXT("NoMembers", "No party members"));
}

void ULoadoutV6ScreenWidget::RefreshList()
{
	using namespace LoadoutV6ScreenStyle;
	for (int32 Index = 0; Index < RowBoxes.Num(); ++Index)
	{
		const FLoadoutV6Row *Each = Rows.IsValidIndex(Index) ? &Rows[Index] : nullptr;
		SetShown(RowBoxes[Index], Each != nullptr);
		if (!Each)
		{
			continue;
		}
		const bool bLit = Index == Row;
		const bool bAdd = Each->Kind == ELoadoutV6RowKind::AddGear || Each->Kind == ELoadoutV6RowKind::AddItem;
		const bool bHeader = Each->IsHeader();
		RowFrames[Index]->SetBrush(bHeader ? MakeBox(FLinearColor::Transparent, FLinearColor::Transparent)
								   : bLit  ? MakeBox(FocusColor, CyanColor)
								   : bAdd  ? MakeBox(FLinearColor::Transparent, OffColor)
										   : MakeBox(PlateColor, OffColor));
		RowFrames[Index]->SetPadding(bHeader ? FMargin(0.0f, RowPadding, 0.0f, 0.0f) : FMargin(RowPadding));
		// S-58 step 2c: an item with no icon of its own shows its effect's (v2's inventory grid), else the stone socket as the kind's
		UTexture2D *Texture = WoRIcons::Find(Each->Icon);
		Texture = Texture ? Texture : WoRIcons::Find(Each->FallbackIcon);
		Texture = Texture || Each->Kind != ELoadoutV6RowKind::Item ? Texture : WoRIcons::GetStoneSocket();
		const bool bIcon = !bHeader && !bAdd && SetIcon(RowIcons[Index], Texture);
		SetShown(RowIconBoxes[Index], !bHeader && !bAdd && (bIcon || Each->Kind == ELoadoutV6RowKind::Entry || Each->Kind == ELoadoutV6RowKind::Item));
		RowNames[Index]->SetText(Each->Name);
		RowNames[Index]->SetColorAndOpacity(FSlateColor(bHeader ? DimColor : Each->bDim ? OffColor : TextColor));
		RowLines[Index]->SetText(bHeader ? FText::GetEmpty() : Each->Line);
		SetShown(RowLines[Index], !bHeader && !Each->Line.IsEmpty());
		RowChips[Index]->SetText(Each->Chip);
		RowChips[Index]->SetColorAndOpacity(FSlateColor(bHeader ? DimColor : TextColor));
		// S-58 step 2c: the cells diamonds as large as 1_overview.png's
		FSlateFontInfo ChipFont = RowChips[Index]->GetFont();
		ChipFont.Size = Each->Kind == ELoadoutV6RowKind::GearHeader ? CellsFontSize : SmallFontSize;
		RowChips[Index]->SetFont(ChipFont);
		// the Skills chip is boxed; a header's right text (the cells, "3 of 10") is not
		RowChipBoxes[Index]->SetBrush(bHeader ? MakeBox(FLinearColor::Transparent, FLinearColor::Transparent) : MakeBox(ScreenColor, TextColor));
		SetShown(RowChipBoxes[Index], !Each->Chip.IsEmpty());
		RowArrows[Index]->SetVisibility(bLit ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	// S-58 step 2b (PIE 8): the lit row stays in view, also when Up wraps to the bottom; 2c: the first entry brings the Gear header back too
	const int32 FirstRow = Rows.IndexOfByPredicate([](const FLoadoutV6Row &Each) { return !Each.IsHeader(); });
	if (Row != INDEX_NONE && Row == FirstRow)
	{
		ListBox->ScrollToStart();
	}
	else if (RowBoxes.IsValidIndex(Row))
	{
		ListBox->ScrollWidgetIntoView(RowBoxes[Row], /*AnimateScroll=*/false);
	}
}

void ULoadoutV6ScreenWidget::RefreshSet(const FLoadoutV6SetView *View)
{
	using namespace LoadoutV6ScreenStyle;
	const TArray<FLoadoutV6SetPiece> NoPieces;
	const TArray<FLoadoutV6SetPiece> &Pieces = View ? View->Pieces : NoPieces;
	UE_CLOG(Pieces.Num() > PieceFrames.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d pieces, the set shows %d"), Pieces.Num(), PieceFrames.Num());
	// shortcut: the pieces have no icon of their own yet, so a filled place shows the entry's type icon; a piece icon when the set view carries one
	UTexture2D *EntryIcon = View ? WoRIcons::Find(Pages.Weapons.Entries[GetLitRow()->Index].TypeIcon) : nullptr;
	for (int32 Index = 0; Index < PieceFrames.Num(); ++Index)
	{
		const FLoadoutV6SetPiece *Piece = Pieces.IsValidIndex(Index) ? &Pieces[Index] : nullptr;
		SetShown(PieceFrames[Index], Piece != nullptr);
		if (!Piece)
		{
			continue;
		}
		const bool bIcon = !Piece->bEmpty && SetIcon(PieceIcons[Index], EntryIcon);
		SetShown(PiecePluses[Index], Piece->bEmpty);
		SetShown(PieceIcons[Index], bIcon);
		PieceFrames[Index]->SetBrush(MakeBox(Piece->bEmpty ? FLinearColor::Transparent : PlateColor, OffColor));
		PiecePlaces[Index]->SetText(Piece->bEmpty ? FText::GetEmpty() : Piece->Place);
		PieceNames[Index]->SetText(Piece->bEmpty ? FText::Format(LOCTEXT("PieceEmptyLine", "{0} empty"), Piece->Place) : Piece->Name);
		PieceNames[Index]->SetColorAndOpacity(FSlateColor(Piece->bEmpty ? OffColor : TextColor));
	}

	const bool bSkills = View && View->SkillsTotal > 0;
	SetShown(SkillsHeader, bSkills);
	SkillsCount->SetText(bSkills ? FText::Format(LOCTEXT("SkillsCount", "{0} / {1}"), View->SkillsFilled, View->SkillsTotal) : FText::GetEmpty());
	const int32 SkillCount = bSkills ? View->Skills.Num() : 0;
	const bool bEmptyLine = bSkills && !View->EmptySlotsLine.IsEmpty();
	UE_CLOG(SkillCount + (bEmptyLine ? 1 : 0) > SkillFrames.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d skill rows, the set shows %d"), SkillCount, SkillFrames.Num());
	for (int32 Index = 0; Index < SkillFrames.Num(); ++Index)
	{
		const bool bSkill = Index < SkillCount;
		const bool bEmpty = !bSkill && bEmptyLine && Index == SkillCount;
		SetShown(SkillFrames[Index], bSkill || bEmpty);
		if (!bSkill && !bEmpty)
		{
			continue;
		}
		const FLoadoutV6SkillLine *Skill = bSkill ? &View->Skills[Index] : nullptr;
		SkillFrames[Index]->SetBrush(MakeBox(bEmpty ? FLinearColor::Transparent : PlateColor, OffColor));
		SkillNumberBoxes[Index]->SetBrush(bEmpty ? MakeBox(FLinearColor::Transparent, OffColor) : MakeBox(FocusColor, CyanColor));
		// S-58 step 2c: the empty line's box shows the first empty slot's number
		SkillNumbers[Index]->SetText(FText::AsNumber(Skill ? Skill->Number : View->FirstEmptyNumber));
		SkillNumbers[Index]->SetColorAndOpacity(FSlateColor(bEmpty ? OffColor : TextColor));
		SkillNames[Index]->SetText(Skill ? Skill->Name : View->EmptySlotsLine);
		SkillNames[Index]->SetColorAndOpacity(FSlateColor(bEmpty ? OffColor : TextColor));
		SkillSources[Index]->SetText(Skill ? Skill->Source : FText::GetEmpty());
		SkillCosts[Index]->SetText(Skill ? FText::Format(LOCTEXT("SkillCost", "{0} EP"), Skill->EnergyCost) : FText::GetEmpty());
	}
}

void ULoadoutV6ScreenWidget::RefreshDetails(const FLoadoutV6SetView *View)
{
	using namespace LoadoutV6ScreenStyle;
	const FLoadoutV6Row *Lit = GetLitRow();
	const FLoadoutScreenMember *Member = Members.IsValidIndex(MemberIndex) ? &Members[MemberIndex] : nullptr;
	FText Title = Lit ? Lit->Name : FText::GetEmpty();
	FText Hint;
	// label left, value right; the pieces are in the middle panel, so only the numbers here
	const TArray<FLoadoutV6Stat> NoStats;
	const TArray<FLoadoutV6Stat> &Stats = View && Lit ? View->Stats : NoStats;
	if (View && Lit)
	{
		Hint = LOCTEXT("HintEntry", "{Confirm}: select it to change its pieces and skills.");
	}
	else if (Lit && Lit->Kind == ELoadoutV6RowKind::Item)
	{
		Hint = LOCTEXT("HintItem", "{Confirm}: change the items carried into a fight.");
	}
	else if (Lit && (Lit->Kind == ELoadoutV6RowKind::AddGear || Lit->Kind == ELoadoutV6RowKind::AddItem))
	{
		Hint = Lit->bDim ? LOCTEXT("HintAddFull", "No room to add more.") : LOCTEXT("HintAdd", "{Confirm}: pick one to add.");
	}
	else if (!Pages.bFound && Member)
	{
		Title = FText::Format(LOCTEXT("NotHere", "{0} isn't here."), Member->Name);
	}
	UE_CLOG(Stats.Num() > StatRows.Num(), LogWoRUI, Warning, TEXT("[LoadoutV6] %d stats, the panel shows %d"), Stats.Num(), StatRows.Num());
	DetailTitle->SetText(Title);
	DetailSub->SetText(Lit ? Lit->Line : FText::GetEmpty());
	SetShown(DetailSub, Lit && !Lit->Line.IsEmpty());
	for (int32 Index = 0; Index < StatRows.Num(); ++Index)
	{
		SetShown(StatRows[Index], Stats.IsValidIndex(Index));
		StatLabels[Index]->SetText(Stats.IsValidIndex(Index) ? Stats[Index].Label : FText::GetEmpty());
		StatValues[Index]->SetText(Stats.IsValidIndex(Index) ? Stats[Index].Value : FText::GetEmpty());
	}
	SetShown(DetailDivider, !Hint.IsEmpty());
	WoRKeyHints::SetHint(DetailHint, Hint);
	SetShown(DetailHint, !Hint.IsEmpty());
}

FReply ULoadoutV6ScreenWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	using namespace WoRMenuStyle;
	const FKey Key = InKeyEvent.GetKey();
	const bool bRepeat = InKeyEvent.IsRepeat();
	if (IsUpKey(Key) || IsDownKey(Key))
	{
		MoveRow(IsDownKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsSubTabPrevKey(Key) || IsSubTabNextKey(Key))
	{
		if (!bRepeat)
		{
			MoveMember(IsSubTabNextKey(Key) ? 1 : -1);
		}
		return FReply::Handled();
	}
	if (IsTabPrevKey(Key) || IsTabNextKey(Key))
	{
		if (!bRepeat)
		{
			OpenV2Page(IsTabNextKey(Key) ? APPAREL_V2_PAGE : COSMETICS_V2_PAGE);  // the page row wraps: RB Apparel, LB Cosmetics
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Gamepad_LeftThumbstick || Key == EKeys::Six)  // D-207, as v2
	{
		if (!bRepeat)
		{
			PressSetActive();
		}
		return FReply::Handled();
	}
	if (IsConfirmKey(Key) || IsSecondActionKey(Key))
	{
		if (!bRepeat)
		{
			IsConfirmKey(Key) ? PressSelect() : PressOptions();
		}
		return FReply::Handled();
	}
	if (IsBackKey(Key))
	{
		if (!bRepeat)
		{
			HandleBackAction();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

int32 ULoadoutV6ScreenWidget::FindRowUnder(const FPointerEvent &MouseEvent) const
{
	for (int32 Index = 0; Index < RowFrames.Num() && Index < Rows.Num(); ++Index)
	{
		const UBorder *Frame = RowFrames[Index];
		if (!Rows[Index].IsHeader() && Frame && Frame->IsVisible() && Frame->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FReply ULoadoutV6ScreenWidget::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	const int32 Under = InMouseEvent.GetCursorDelta().IsZero() ? INDEX_NONE : FindRowUnder(InMouseEvent);
	if (Under != INDEX_NONE && Under != Row)
	{
		Row = Under;
		Message = FText::GetEmpty();
		Refresh();
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply ULoadoutV6ScreenWidget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	const int32 Under = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? FindRowUnder(InMouseEvent) : INDEX_NONE;
	if (Under == INDEX_NONE)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	Row = Under;
	PressSelect();
	return FReply::Handled();
}

static FAutoConsoleCommandWithWorldAndArgs GLoadoutV6OpenCommand(
	TEXT("wor.UI.LoadoutV6.Open"),
	TEXT("S-58: wor.UI.LoadoutV6.Open [party slot] - open Loadout v6's overview whatever wor.UI.LoadoutV6 says (LT / RT member, Up / Down entry, L3 / 6 set active; A, Y, LB / RB open v2 until steps 3-5)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
	{
		const TArray<FLoadoutScreenMember> Members = WoRLoadoutScreen::BuildMembers(World);
		const int32 Slot = Args.Num() > 0 && Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : 0;
		if (!ULoadoutV6ScreenWidget::Open(World ? World->GetFirstPlayerController() : nullptr, Members.IsValidIndex(Slot) ? Members[Slot].Key : NAME_None))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[LoadoutV6] wor.UI.LoadoutV6.Open: not opened (use a level with a hub controller)"));
		}
	}));

#undef LOCTEXT_NAMESPACE
