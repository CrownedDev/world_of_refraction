// S-58

#include "UI/Menus/LoadoutV6ScreenWidget.h"

#include "Algo/IndexOf.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Player/WoRHubController.h"
#include "UI/Menus/LoadoutV2ScreenWidget.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV6Screen"

namespace LoadoutV6ScreenStyle
{
	// TODO: Crown's look pass against 1_overview.png (placeholder layout, built unseen).
	using namespace WoRMenuStyle;
	constexpr float ListWidth = 560.0f;
	constexpr float DetailsWidth = 480.0f;
	constexpr float PanelPadding = 24.0f;
	constexpr float RowPadding = 9.0f;
	constexpr float ChipGap = 12.0f;
	// shortcut: fixed pools of lines, built once (the TransBuffer gotcha); raise them if a list ever runs past its pool
	constexpr int32 MaxListRows = 32;
	constexpr int32 MaxSetLines = 20;
	constexpr int32 MaxDetailLines = 24;

	TAutoConsoleVariable<int32> CVarLoadoutV6(TEXT("wor.UI.LoadoutV6"), 0,
											  TEXT("S-58: 1 opens the menus' Equipment page as Loadout v6 (BUILD.md); 0 keeps v2. Default 0 until Crown's PIE pass."));

	UBorder *MakePanel(UWidgetTree *Tree, UWidget *Content)
	{
		UBorder *Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(PanelColor);
		Panel->SetPadding(FMargin(PanelPadding));
		Panel->SetContent(Content);
		return Panel;
	}

	void AddLinePool(UWidgetTree *Tree, UVerticalBox *Column, int32 Count, TArray<TObjectPtr<UTextBlock>> &OutLines)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			UTextBlock *Line = MakeWrappedText(Tree, LineFontSize, TextColor);
			AddToColumn(Column, Line, FMargin(0.0f, LineGap, 0.0f, 0.0f));
			OutLines.Add(Line);
		}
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

void ULoadoutV6ScreenWidget::PressSelect()
{
	if (!GetLitRow())
	{
		return;
	}
	// TODO: S-58 steps 3 and 5: the gear view and the item picker; v2's Equipment page does it until then
	UE_LOG(LogWoRUI, Log, TEXT("[LoadoutV6] Select on row %d: v2's Equipment page (the gear view and item picker are later steps)"), Row);
	OpenV2();
}

void ULoadoutV6ScreenWidget::PressOptions()
{
	// Q-S58 (b): v2's options list
	OpenV2();
}

void ULoadoutV6ScreenWidget::OpenV2Page(int32 V2Page)
{
	ULoadoutV2ScreenWidget *V2 = OpenV2();
	for (int32 Step = 0; V2 && V2->GetPageIndex() != V2Page && Step < ULoadoutV2ScreenWidget::PAGE_COUNT; ++Step)
	{
		V2->SwitchTab(1);
	}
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
	ActiveRow.bActive = Entry->bActive || !Pages.Weapons.Entries.ContainsByPredicate([](const FLoadoutV2Entry &Each) { return Each.bActive; });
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

		UHorizontalBox *Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		MemberText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToRow(Header, MemberText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		PageText = MakeText(WidgetTree, RowFontSize, CyanColor);
		AddToRow(Header, PageText);
		AddToColumn(Main, Header, FMargin(0.0f, 0.0f, 0.0f, SectionGap));

		UHorizontalBox *Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UScrollBox *List = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		for (int32 Index = 0; Index < MaxListRows; ++Index)
		{
			UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Frame->SetPadding(FMargin(RowPadding));
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UVerticalBox *Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock *Name = MakeText(WidgetTree, RowFontSize, TextColor);
			UTextBlock *Sub = MakeText(WidgetTree, SmallFontSize, DimColor);
			AddToColumn(Words, Name);
			AddToColumn(Words, Sub);
			AddToRow(Line, Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *Chip = MakeText(WidgetTree, SmallFontSize, CyanColor, true);
			AddToRow(Line, Chip, FMargin(ChipGap, 0.0f, 0.0f, 0.0f), VAlign_Center);
			Frame->SetContent(Line);
			List->AddChild(Frame);
			RowFrames.Add(Frame);
			RowNames.Add(Name);
			RowLines.Add(Sub);
			RowChips.Add(Chip);
		}
		AddToRow(Body, MakeSized(WidgetTree, ListWidth, 0.0f, MakePanel(WidgetTree, List)));

		UVerticalBox *SetColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock *SetTitle = MakeText(WidgetTree, SmallFontSize, DimColor, true);
		SetTitle->SetText(LOCTEXT("SetTitle", "In this set"));
		AddToColumn(SetColumn, SetTitle);
		AddLinePool(WidgetTree, SetColumn, MaxSetLines, SetLines);
		AddToRow(Body, MakePanel(WidgetTree, SetColumn), FMargin(SectionGap, 0.0f))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UVerticalBox *DetailColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		DetailTitle = MakeWrappedText(WidgetTree, NameFontSize, TextColor, true);
		AddToColumn(DetailColumn, DetailTitle);
		AddLinePool(WidgetTree, DetailColumn, MaxDetailLines, DetailLines);
		AddToRow(Body, MakeSized(WidgetTree, DetailsWidth, 0.0f, MakePanel(WidgetTree, DetailColumn)));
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

void ULoadoutV6ScreenWidget::FillLines(const TArray<TObjectPtr<UTextBlock>> &Lines, const TArray<FText> &Texts, int32 DimFrom) const
{
	using namespace LoadoutV6ScreenStyle;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const bool bShown = Texts.IsValidIndex(Index) && !Texts[Index].IsEmpty();
		Lines[Index]->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Lines[Index]->SetText(bShown ? Texts[Index] : FText::GetEmpty());
		Lines[Index]->SetColorAndOpacity(FSlateColor(DimFrom != INDEX_NONE && Index >= DimFrom ? DimColor : TextColor));
	}
}

void ULoadoutV6ScreenWidget::Refresh()
{
	using namespace LoadoutV6ScreenStyle;
	if (!MemberText)
	{
		return;
	}
	const FLoadoutScreenMember *Member = Members.IsValidIndex(MemberIndex) ? &Members[MemberIndex] : nullptr;
	FFormatNamedArguments MemberArgs;
	MemberArgs.Add(TEXT("Name"), Member ? Member->Name : FText::GetEmpty());
	MemberArgs.Add(TEXT("Class"), Member ? WoRGameNames::GetCharacterClassName(Member->Class) : FText::GetEmpty());
	WoRKeyHints::SetHint(MemberText, Member ? LOCTEXT("Member", "{SubTabPrev}  {Name} · {Class}  {SubTabNext}") : LOCTEXT("NoMembers", "No party members"), MemberArgs);
	WoRKeyHints::SetHint(PageText, LOCTEXT("Pages", "{TabPrev}  Equipment  ·  Apparel  ·  Cosmetics  {TabNext}"));

	for (int32 Index = 0; Index < RowFrames.Num(); ++Index)
	{
		const FLoadoutV6Row *Each = Rows.IsValidIndex(Index) ? &Rows[Index] : nullptr;
		RowFrames[Index]->SetVisibility(Each ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!Each)
		{
			continue;
		}
		RowFrames[Index]->SetBrushColor(Index == Row ? FocusColor : Each->IsHeader() ? FLinearColor::Transparent : PlateColor);
		RowNames[Index]->SetText(Each->Name);
		RowNames[Index]->SetColorAndOpacity(FSlateColor(Each->IsHeader() ? DimColor : Each->bDim ? OffColor : TextColor));
		RowLines[Index]->SetText(Each->Line);
		RowLines[Index]->SetVisibility(Each->Line.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		RowChips[Index]->SetText(Each->Chip);
		RowChips[Index]->SetVisibility(Each->Chip.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	const FLoadoutV6Row *Lit = GetLitRow();
	TArray<FText> Set;
	int32 SetDimFrom = INDEX_NONE;
	TArray<FText> Details;
	FText Title = Lit ? Lit->Name : FText::GetEmpty();
	if (Lit && Lit->Kind == ELoadoutV6RowKind::Entry && Pages.Weapons.Entries.IsValidIndex(Lit->Index))
	{
		const FLoadoutV6SetView View = WoRLoadoutV6::BuildSetView(Pages.Loadout, Pages.Class, Pages.Weapons, Pages.Skills, Lit->Index);
		for (const FLoadoutV6SetPiece &Piece : View.Pieces)
		{
			Set.Add(FText::Format(LOCTEXT("SetPiece", "{0}    {1}"), Piece.Place, Piece.Name));
		}
		if (!View.SkillsLine.IsEmpty())
		{
			Set.Add(View.SkillsLine);
		}
		for (const FLoadoutV6SkillLine &Skill : View.Skills)
		{
			Set.Add(FText::Format(LOCTEXT("SetSkill", "{0}   {1} · {2} · {3} EP"), Skill.Number, Skill.Name, Skill.Source, Skill.EnergyCost));
		}
		if (!View.EmptySlotsLine.IsEmpty())
		{
			SetDimFrom = Set.Num();
			Set.Add(View.EmptySlotsLine);
		}
		for (const FLoadoutV2DetailLine &Line : WoRLoadoutV2::BuildEntryDetails(Pages.Loadout, Pages.Weapons.Entries[Lit->Index], /*bSimple=*/true))
		{
			Details.Add(Line.Value.IsEmpty() ? Line.Label : FText::Format(LOCTEXT("DetailLine", "{0}   {1}"), Line.Label, Line.Value));
		}
	}
	else if (Lit && Lit->Kind == ELoadoutV6RowKind::Item)
	{
		Details.Add(Lit->Line);
	}
	else if (!Pages.bFound && Member)
	{
		Title = FText::Format(LOCTEXT("NotHere", "{0} isn't here."), Member->Name);
	}
	FillLines(SetLines, Set, SetDimFrom);
	DetailTitle->SetText(Title);
	FillLines(DetailLines, Details);
	MessageText->SetText(Message);
	MessageText->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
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
