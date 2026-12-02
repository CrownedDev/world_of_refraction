// S-33 step 2

#include "UI/Trial/GateKitV5Widget.h"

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
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Party/Party.h"
#include "Player/WoRHubController.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/Trial/GateKitV5Model.h"
#include "UI/Trial/GateKitWidget.h"
#include "UI/WoRIconTable.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRGateKitV5Screen"

namespace GateKitV5ScreenStyle
{
	// TODO: Crown's look pass. Loadout v6's sizes (LoadoutV6ScreenWidget.cpp, S-58 2b-3c), the same look as BUILD.md asks.
	using namespace WoRMenuStyle;
	constexpr float ListWidth = 560.0f;
	constexpr float DetailsWidth = 480.0f;
	constexpr float PanelPadding = 24.0f;
	constexpr float RowPadding = 9.0f;
	constexpr float RowGap = 6.0f;
	constexpr float SlimRowPaddingY = RowPadding * 0.5f;
	constexpr float PieceIconInset = 2.0f;
	constexpr float ArrowGap = 4.0f;
	constexpr float ChipGap = 12.0f;
	constexpr float ChipPaddingX = 9.0f;
	constexpr float ChipPaddingY = 3.0f;
	constexpr float IconBoxSize = 48.0f;
	constexpr float PieceIconSize = 30.0f;
	constexpr float PlaceWidth = 120.0f;
	constexpr float ArrowWidth = 44.0f;
	constexpr int32 ArrowFontSize = TitleFontSize;
	constexpr int32 CellsFontSize = TitleFontSize;
	constexpr float CornerRadius = 3.0f;
	constexpr float OutlineWidth = 1.0f;
	constexpr float DividerHeight = 1.0f;
	// shortcut: fixed pools, built once (the TransBuffer gotcha); a start kit has a few rows, raise these when D-293.1 adds more
	constexpr int32 MaxListRows = 16;
	constexpr int32 MaxSetPieces = 4;
	constexpr int32 MaxSkillRows = 8;
	constexpr int32 MaxStatRows = 10;
	const TCHAR *const ArrowGlyph = TEXT("▶");

	TAutoConsoleVariable<int32> CVarGateKitV5(TEXT("wor.UI.GateKitV5"), 0,
											  TEXT("S-33: 1 opens the Gate's starting equipment page as v5 (BUILD.md); 0 keeps the old row page. Default 0 until Crown's PIE pass."));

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

	UHorizontalBox *MakeSplitRow(UWidgetTree *Tree, UTextBlock *Left, UTextBlock *Right)
	{
		UHorizontalBox *Line = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(Line, Left)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Right->SetJustification(ETextJustify::Right);
		AddToRow(Line, Right);
		return Line;
	}
}

UGateKitV5Widget::UGateKitV5Widget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

bool UGateKitV5Widget::IsOn()
{
	return GateKitV5ScreenStyle::CVarGateKitV5.GetValueOnGameThread() > 0;
}

UGateKitV5Widget *UGateKitV5Widget::Open(APlayerController *PC)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[GateKitV5] Not opened: no AWoRHubController with a root layout"));
		return nullptr;
	}
	UGateKitV5Widget *Screen = Cast<UGateKitV5Widget>(Root->PushToMenu(UGateKitV5Widget::StaticClass()));
	if (Screen)
	{
		Screen->Load();
		UE_LOG(LogWoRUI, Log, TEXT("[GateKitV5] Opened: %d member(s)"), Screen->Members.Num());
	}
	return Screen;
}

UObject *UGateKitV5Widget::OpenStartingEquipment(APlayerController *PC)
{
	if (IsOn())
	{
		if (UGateKitV5Widget *Screen = Open(PC))
		{
			return Screen;
		}
	}
	return UGateKitWidget::Open(PC);
}

void UGateKitV5Widget::Load()
{
	Members = WoRGateKit::GatherMembers(GetWorld());
	MemberIndex = 0;
	Row = INDEX_NONE;
	RefreshData();
}

void UGateKitV5Widget::RefreshData()
{
	const FGateKitMember *Member = GetMember();
	const UGameInstance *GI = GetGameInstance();
	const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	const FClassDefaultLoadout *Kit = Member && TrialRun ? TrialRun->GetStartKit(Member->Key) : nullptr;
	// no member, no picks: the starter table needn't load
	const TOptional<FClassStarterList> List = Member ? WoRGateKit::FindStarterList(GI) : TOptional<FClassStarterList>();
	bHasList = List.IsSet();
	bSet = Kit != nullptr;
	// as UGateKitWidget::LoadMemberPick: the saved kit, else the class's first picks
	Pick = Kit ? WoRGateKit::PickFromKit(*Kit) : Member && List ? WoRGateKit::MakeDefaultPick(Member->Class, *List) : FStartKitPick();
	const TMap<FCrystalId, int32> Owned = Member && Pool ? Pool->GetPouch(Member->Key).Stacks : TMap<FCrystalId, int32>();
	Rows = Member ? WoRGateKitV5::BuildOverviewRows(Member->Class, Member->InnateElement, Pick, Owned) : TArray<FLoadoutV6Row>();
	if (!Rows.IsValidIndex(Row) || Rows[Row].IsHeader())
	{
		Row = Rows.IndexOfByPredicate([](const FLoadoutV6Row &Each) { return !Each.IsHeader(); });
	}
	Refresh();
}

void UGateKitV5Widget::MoveMember(int32 Delta)
{
	if (Members.Num() > 1)
	{
		MemberIndex = (MemberIndex + Delta + Members.Num()) % Members.Num();
		Row = INDEX_NONE;
		RefreshData();
	}
}

void UGateKitV5Widget::MoveRow(int32 Delta)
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
	Refresh();
}

void UGateKitV5Widget::PressSelect()
{
	const FGateKitMember *Member = GetMember();
	const FLoadoutV6Row *Lit = GetLitRow();
	// + Add gear has nothing to open yet; a dim item (none left) still opens, to change it
	if (!Member || !Lit || Lit->Kind == ELoadoutV6RowKind::AddGear)
	{
		return;
	}
	UGateKitWidget *Old = UGateKitWidget::Open(GetOwningPlayer());
	if (!Old)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[GateKitV5] Select on row %d: the old row page didn't open"), Row);
		return;
	}
	OldPage = Old;
	Old->MoveMember(MemberIndex - Old->GetMemberIndex());
	const int32 OldRow = WoRGateKitV5::GetOldRow(Member->Class, Pick, *Lit);
	Old->MoveRow(OldRow - Old->GetRow());
	UE_LOG(LogWoRUI, Log, TEXT("[GateKitV5] Select on row %d: the old row page, row %d"), Row, OldRow);
}

TSharedRef<SWidget> UGateKitV5Widget::RebuildWidget()
{
	using namespace GateKitV5ScreenStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
		Screen->SetBrushColor(ScreenColor);
		Screen->SetPadding(FMargin(ScreenPadding));
		WidgetTree->RootWidget = Screen;
		UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Screen->SetContent(Main);

		// BUILD.md §0 top: member tabs (Q / E), "Starting equipment", the class; the saved line top right
		UHorizontalBox *MemberRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(MemberRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabPrev", "{TabPrev}")), FMargin(0.0f, 0.0f, SectionGap, 0.0f));
		for (int32 Index = 0; Index < PartyConstants::MAX_PARTY_MEMBERS; ++Index)
		{
			UTextBlock *Label = nullptr;
			MemberTabs.Add(MakeTab(WidgetTree, Label));
			MemberTabLabels.Add(Label);
			AddToRow(MemberRow, MemberTabs.Last(), FMargin(0.0f, 0.0f, TabGap, 0.0f));
		}
		AddToRow(MemberRow, MakeKeyLabel(WidgetTree, LOCTEXT("KeyTabNext", "{TabNext}")), FMargin(TabGap, 0.0f, 0.0f, 0.0f));
		SavedText = MakeText(WidgetTree, SmallFontSize, GoodColor, true);
		SavedText->SetJustification(ETextJustify::Right);
		AddToRow(MemberRow, SavedText, FMargin(SectionGap, 0.0f, 0.0f, 0.0f), VAlign_Center)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AddToColumn(Main, MemberRow);
		UHorizontalBox *TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock *Title = MakeText(WidgetTree, TitleFontSize, TextColor, true);
		Title->SetText(LOCTEXT("Title", "Starting equipment"));
		AddToRow(TitleRow, Title, FMargin(0.0f, 0.0f, SectionGap, 0.0f), VAlign_Bottom);
		ClassText = MakeText(WidgetTree, NameFontSize, DimColor);
		AddToRow(TitleRow, ClassText, FMargin(0.0f), VAlign_Bottom);
		AddToColumn(Main, TitleRow, FMargin(0.0f, SectionGap, 0.0f, SectionGap));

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
			UTextBlock *Sub = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
			AddToColumn(Words, Name);
			AddToColumn(Words, Sub);
			AddToRow(Line, Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *ChipLabel = MakeText(WidgetTree, SmallFontSize, DimColor, true);
			ChipLabel->SetText(LOCTEXT("CellsLabel", "Cells"));
			AddToRow(Line, ChipLabel, FMargin(ChipGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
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
			if (UScrollBoxSlot *BoxSlot = Cast<UScrollBoxSlot>(Box->Slot))
			{
				BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, RowGap));
			}
			RowBoxes.Add(Box);
			RowFrames.Add(Frame);
			RowIconBoxes.Add(SizedIconBox);
			RowIcons.Add(Icon);
			RowNames.Add(Name);
			RowLines.Add(Sub);
			RowChipLabels.Add(ChipLabel);
			RowChipBoxes.Add(ChipBox);
			RowChips.Add(Chip);
			RowArrows.Add(Pointer);
		}
		AddToRow(Body, MakeSized(WidgetTree, ListWidth, 0.0f, ListBox), FMargin(0.0f), VAlign_Fill);

		// BUILD.md §0 middle, "In this set": the pieces, then "Skills n / m" and the numbered rows
		UVerticalBox *SetColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		SetTitle = MakeText(WidgetTree, RowFontSize, TextColor, true);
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
		UBorder *MiddleBox = MakeBorder(WidgetTree, PanelColor, OffColor, FMargin(PanelPadding), SetColumn);
		MiddleBox->SetVerticalAlignment(VAlign_Fill);
		AddToRow(Body, MiddleBox, FMargin(SectionGap, 0.0f), VAlign_Fill)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		// BUILD.md §0 right: the set's name, "kind · element", its numbers
		UVerticalBox *DetailColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		DetailTitle = MakeWrappedText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(DetailColumn, DetailTitle);
		DetailSub = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(DetailColumn, DetailSub, FMargin(0.0f, RowGap, 0.0f, SectionGap));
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

		HintsBar = MakeHintBar(WidgetTree);
		WoRKeyHints::SetHint(HintsBar, LOCTEXT("Hints", "{Tabs}  Member        Up / Down  Entry        {Confirm}  Select        {Back}  Back"));
		AddToColumn(Main, HintsBar)->SetHorizontalAlignment(HAlign_Right);
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	Refresh();
	return Built;
}

void UGateKitV5Widget::NativeOnActivated()
{
	Super::NativeOnActivated();
	// back from the old page: stay on the member it was left on (Q / E there)
	if (const UGateKitWidget *Old = OldPage.Get(); Old && Members.IsValidIndex(Old->GetMemberIndex()))
	{
		MemberIndex = Old->GetMemberIndex();
	}
	OldPage.Reset();
	if (!Members.IsEmpty())
	{
		RefreshData();
	}
}

UWidget *UGateKitV5Widget::NativeGetDesiredFocusTarget() const
{
	return const_cast<UGateKitV5Widget *>(this);
}

void UGateKitV5Widget::Refresh()
{
	if (!SavedText)
	{
		return;
	}
	RefreshHeader();
	RefreshList();
	const FGateKitMember *Member = GetMember();
	const FLoadoutV6Row *Lit = GetLitRow();
	const bool bSetRow = Member && Lit && (Lit->Kind == ELoadoutV6RowKind::Entry || Lit->Kind == ELoadoutV6RowKind::Innate);
	const FLoadoutV6SetView View = bSetRow ? WoRGateKitV5::BuildSetView(Member->Class, Member->InnateElement, Pick, *Lit) : FLoadoutV6SetView();
	RefreshSet(bSetRow ? &View : nullptr);
	RefreshDetails(bSetRow ? &View : nullptr);
}

void UGateKitV5Widget::RefreshHeader()
{
	using namespace GateKitV5ScreenStyle;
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
	const FGateKitMember *Member = GetMember();
	ClassText->SetText(Member ? WoRGameNames::GetCharacterClassName(Member->Class) : LOCTEXT("NoMembers", "No party members"));
	// BUILD.md §0: green when set, amber when the class's own equipment is used
	SavedText->SetText(!bHasList ? LOCTEXT("NoList", "No starter list yet: trials start on the class equipment.")
					   : bSet	 ? LOCTEXT("Saved", "Saved: every trial starts with this.")
								 : LOCTEXT("NotSet", "Not set: trials start on the class equipment."));
	SavedText->SetColorAndOpacity(FSlateColor(bSet ? GoodColor : WarnColor));
}

void UGateKitV5Widget::RefreshList()
{
	using namespace GateKitV5ScreenStyle;
	UE_CLOG(Rows.Num() > RowBoxes.Num(), LogWoRUI, Warning, TEXT("[GateKitV5] %d rows, the list shows %d"), Rows.Num(), RowBoxes.Num());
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
		// as Loadout v6: an item with no picture of its own shows its effect's, else the stone socket, else the empty socket
		UTexture2D *Texture = WoRIcons::Find(Each->Icon);
		Texture = Texture ? Texture : WoRIcons::Find(Each->FallbackIcon);
		Texture = Texture || Each->Kind != ELoadoutV6RowKind::Item ? Texture : WoRIcons::GetStoneSocket();
		Texture = Texture || Each->Kind != ELoadoutV6RowKind::Item ? Texture : WoRIcons::GetEmptySocket();
		const bool bIcon = !bHeader && !bAdd && SetIcon(RowIcons[Index], Texture);
		const bool bIconBox = Each->Kind == ELoadoutV6RowKind::Entry || Each->Kind == ELoadoutV6RowKind::Innate || Each->Kind == ELoadoutV6RowKind::Item;
		SetShown(RowIconBoxes[Index], !bHeader && !bAdd && (bIcon || bIconBox));
		RowNames[Index]->SetText(Each->Name);
		RowNames[Index]->SetColorAndOpacity(FSlateColor(bHeader ? DimColor : Each->bDim ? OffColor : TextColor));
		RowLines[Index]->SetText(bHeader ? FText::GetEmpty() : Each->Line);
		SetShown(RowLines[Index], !bHeader && !Each->Line.IsEmpty());
		RowChips[Index]->SetText(Each->Chip);
		RowChips[Index]->SetColorAndOpacity(FSlateColor(bHeader ? DimColor : TextColor));
		FSlateFontInfo ChipFont = RowChips[Index]->GetFont();
		ChipFont.Size = Each->Kind == ELoadoutV6RowKind::GearHeader ? CellsFontSize : SmallFontSize;
		RowChips[Index]->SetFont(ChipFont);
		SetShown(RowChipLabels[Index], Each->Kind == ELoadoutV6RowKind::GearHeader);
		RowChipBoxes[Index]->SetBrush(bHeader ? MakeBox(FLinearColor::Transparent, FLinearColor::Transparent) : MakeBox(ScreenColor, TextColor));
		SetShown(RowChipBoxes[Index], !Each->Chip.IsEmpty());
		RowArrows[Index]->SetVisibility(bLit ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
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

void UGateKitV5Widget::RefreshSet(const FLoadoutV6SetView *View)
{
	using namespace GateKitV5ScreenStyle;
	const FLoadoutV6Row *Lit = GetLitRow();
	// 5_refractor.png: the Innate entry has no "In this set" header, only its Skills
	SetShown(SetTitle, View && Lit && Lit->Kind != ELoadoutV6RowKind::Innate);
	const TArray<FLoadoutV6SetPiece> NoPieces;
	const TArray<FLoadoutV6SetPiece> &Pieces = View ? View->Pieces : NoPieces;
	UE_CLOG(Pieces.Num() > PieceFrames.Num(), LogWoRUI, Warning, TEXT("[GateKitV5] %d pieces, the set shows %d"), Pieces.Num(), PieceFrames.Num());
	// shortcut: as Loadout v6, a filled place shows the entry's icon until pieces carry their own
	UTexture2D *EntryIcon = View && Lit ? WoRIcons::Find(Lit->Icon) : nullptr;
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
	UE_CLOG(SkillCount + (bEmptyLine ? 1 : 0) > SkillFrames.Num(), LogWoRUI, Warning, TEXT("[GateKitV5] %d skill rows, the set shows %d"), SkillCount, SkillFrames.Num());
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
		SkillNumbers[Index]->SetText(FText::AsNumber(Skill ? Skill->Number : View->FirstEmptyNumber));
		SkillNumbers[Index]->SetColorAndOpacity(FSlateColor(bEmpty ? OffColor : TextColor));
		SkillNames[Index]->SetText(Skill ? Skill->Name : View->EmptySlotsLine);
		SkillNames[Index]->SetColorAndOpacity(FSlateColor(bEmpty ? OffColor : TextColor));
		SkillSources[Index]->SetText(Skill ? Skill->Source : FText::GetEmpty());
		SkillCosts[Index]->SetText(Skill ? FText::Format(LOCTEXT("SkillCost", "{0} EP"), Skill->EnergyCost) : FText::GetEmpty());
	}
}

void UGateKitV5Widget::RefreshDetails(const FLoadoutV6SetView *View)
{
	using namespace GateKitV5ScreenStyle;
	const FLoadoutV6Row *Lit = GetLitRow();
	FText Hint;
	if (Lit && Lit->Kind != ELoadoutV6RowKind::AddGear)
	{
		Hint = View												   ? LOCTEXT("HintEntry", "{Confirm}: change its pieces and skills.")
			   : Lit->Kind == ELoadoutV6RowKind::Item || Lit->Kind == ELoadoutV6RowKind::AddItem ? LOCTEXT("HintItem", "{Confirm}: change the items you start with.")
																								  : FText::GetEmpty();
	}
	const TArray<FLoadoutV6Stat> NoStats;
	const TArray<FLoadoutV6Stat> &Stats = View ? View->Stats : NoStats;
	UE_CLOG(Stats.Num() > StatRows.Num(), LogWoRUI, Warning, TEXT("[GateKitV5] %d stats, the panel shows %d"), Stats.Num(), StatRows.Num());
	DetailTitle->SetText(Lit ? Lit->Name : FText::GetEmpty());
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

FReply UGateKitV5Widget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	using namespace WoRMenuStyle;
	const FKey Key = InKeyEvent.GetKey();
	if (IsUpKey(Key) || IsDownKey(Key))
	{
		MoveRow(IsDownKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsTabPrevKey(Key) || IsTabNextKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			MoveMember(IsTabNextKey(Key) ? 1 : -1);
		}
		return FReply::Handled();
	}
	if (IsConfirmKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			PressSelect();
		}
		return FReply::Handled();
	}
	if (IsBackKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			HandleBackAction();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

int32 UGateKitV5Widget::FindRowUnder(const FPointerEvent &MouseEvent) const
{
	for (int32 Index = 0; Index < RowBoxes.Num(); ++Index)
	{
		const UWidget *Box = RowBoxes[Index];
		if (Rows.IsValidIndex(Index) && !Rows[Index].IsHeader() && Box && Box->IsVisible() && Box->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FReply UGateKitV5Widget::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	const int32 Under = InMouseEvent.GetCursorDelta().IsZero() ? INDEX_NONE : FindRowUnder(InMouseEvent);
	if (Under != INDEX_NONE && Under != Row)
	{
		Row = Under;
		Refresh();
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UGateKitV5Widget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	const int32 Under = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? FindRowUnder(InMouseEvent) : INDEX_NONE;
	if (Under == INDEX_NONE)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	Row = Under;
	Refresh();
	PressSelect();
	return FReply::Handled();
}

static FAutoConsoleCommandWithWorld GGateKitV5OpenCommand(
	TEXT("wor.UI.GateKitV5.Open"),
	TEXT("S-33: open the Gate's Starting equipment v5 page (whatever wor.UI.GateKitV5 says; Q / E member, Up / Down entry, A opens the old row page for now)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		if (!UGateKitV5Widget::Open(World ? World->GetFirstPlayerController() : nullptr))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[GateKitV5] wor.UI.GateKitV5.Open: not opened (use a level with a hub controller)"));
		}
	}));

#undef LOCTEXT_NAMESPACE
