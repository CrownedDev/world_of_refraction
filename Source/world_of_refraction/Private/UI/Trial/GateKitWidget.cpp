// D-288

#include "UI/Trial/GateKitWidget.h"

#include "Components/Border.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/SlateRenderer.h"
#include "UI/Hub/RestSpotWidget.h"
#include "HAL/IConsoleManager.h"
#include "Player/WoRHubController.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRGateKit"

namespace GateKitStyle
{
	// TODO: Crown's look pass (placeholder, built unseen).
	using namespace WoRMenuStyle;
	constexpr float CardWidth = 760.0f;
	constexpr float CardPadding = 54.0f;
	constexpr float RowPadding = 10.0f;
	constexpr float GlyphOverhangRoom = 6.0f;  // S-57: a last letter's tail (the "y") draws past the measured width
	constexpr int32 MaxRows = FMath::Max(1 + StartKitRules::GENERIC_SKILLS, FMath::Max(StartKitRules::RESONATOR_ADAPTERS, StartKitRules::REFRACTOR_SPELLS)) + StartKitRules::STARTER_ITEM_KINDS;
	constexpr float RowTextWidth = CardWidth - 2.0f * CardPadding - 2.0f * RowPadding - GlyphOverhangRoom;

	/** S-61: the scale box alone drew the item row wider than it measured (as S-44 found at the rest spot), so a long row takes a smaller font measured at that size. */
	void FitRowFont(UTextBlock *Label)
	{
		const FSlateRenderer *Renderer = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetRenderer() : nullptr;
		if (!Label || !Renderer)
		{
			return;
		}
		const TSharedRef<FSlateFontMeasure> Measure = Renderer->GetFontMeasureService();
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = URestSpotWidget::FitRowLabelFontSize([&](int32 Size)
		{
			Font.Size = Size;
			return static_cast<float>(Measure->Measure(Label->GetText(), Font).X);
		}, RowTextWidth);
		Label->SetFont(Font);
	}
}

UGateKitWidget::UGateKitWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

UGateKitWidget *UGateKitWidget::Open(APlayerController *PC)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[GateKit] Not opened: no AWoRHubController with a root layout"));
		return nullptr;
	}
	UGateKitWidget *Screen = Cast<UGateKitWidget>(Root->PushToMenu(UGateKitWidget::StaticClass()));
	if (Screen)
	{
		Screen->Load();
		UE_LOG(LogWoRUI, Log, TEXT("[GateKit] Opened: %d member(s)"), Screen->Members.Num());
	}
	return Screen;
}

void UGateKitWidget::Load()
{
	Members = WoRGateKit::GatherMembers(GetWorld());
	MemberIndex = 0;
	LoadMemberPick();
}

void UGateKitWidget::LoadMemberPick()
{
	Row = 0;
	Pick = FStartKitPick();
	bSet = false;
	const FGateKitMember *Member = GetMember();
	const UGameInstance *GI = GetGameInstance();
	const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const FClassDefaultLoadout *Kit = Member && TrialRun ? TrialRun->GetStartKit(Member->Key) : nullptr;
	const TOptional<FClassStarterList> List = WoRGateKit::FindStarterList(GI);
	if (Kit)
	{
		Pick = WoRGateKit::PickFromKit(*Kit);
		bSet = true;
	}
	else if (Member && List)
	{
		Pick = WoRGateKit::MakeDefaultPick(Member->Class, *List);
	}
	Refresh();
}

void UGateKitWidget::MoveMember(int32 Delta)
{
	if (Members.Num() > 1)
	{
		MemberIndex = (MemberIndex + Delta + Members.Num()) % Members.Num();
		LoadMemberPick();
	}
}

void UGateKitWidget::MoveRow(int32 Delta)
{
	const FGateKitMember *Member = GetMember();
	const int32 Count = Member ? WoRGateKit::GetRowCount(Member->Class, Pick) : 0;
	if (Count > 0)
	{
		Row = (Row + Delta + Count) % Count;
		Refresh();
	}
}

void UGateKitWidget::ChangeRow(int32 Delta)
{
	const FGateKitMember *Member = GetMember();
	TOptional<FClassStarterList> List = WoRGateKit::FindStarterList(GetGameInstance());
	if (!Member || !List)
	{
		return;
	}
	List->Items = WoRGateKit::GetItemChoices(GetGameInstance(), Member->Key);  // D-297.1: items come from the member's inventory
	const FStartKitPick Before = Pick;
	WoRGateKit::StepRow(Pick, Member->Class, *List, Row, Delta);
	const bool bChanged = Pick.Weapon != Before.Weapon || Pick.Skills != Before.Skills || Pick.Adapters != Before.Adapters || Pick.Spells != Before.Spells ||
						  Pick.Items != Before.Items;
	if (!bChanged)
	{
		return;
	}
	WoRGateKit::Save(GetGameInstance(), *Member, Pick);
	bSet = true;
	Row = FMath::Min(Row, WoRGateKit::GetRowCount(Member->Class, Pick) - 1);  // a removed item row shrinks the list
	Refresh();
}

TSharedRef<SWidget> UGateKitWidget::RebuildWidget()
{
	using namespace GateKitStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Screen"));
		Screen->SetBrushColor(ScreenColor);
		Screen->SetPadding(FMargin(ScreenPadding));
		WidgetTree->RootWidget = Screen;
		UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Screen->SetContent(Main);

		UBorder *Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(PanelColor);
		Panel->SetPadding(FMargin(CardPadding));
		UVerticalBox *Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);
		UTextBlock *Title = MakeText(WidgetTree, SmallFontSize, DimColor, true);
		Title->SetText(LOCTEXT("Title", "Starting kit"));
		AddToColumn(Column, Title)->SetHorizontalAlignment(HAlign_Center);
		MemberText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(Column, MemberText, FMargin(0.0f, LineGap, 0.0f, 0.0f))->SetHorizontalAlignment(HAlign_Center);
		StateText = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(Column, StateText, FMargin(0.0f, LineGap, 0.0f, SectionGap));
		for (int32 Index = 0; Index < MaxRows; ++Index)
		{
			UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Frame->SetBrushColor(PlateColor);
			Frame->SetPadding(FMargin(RowPadding));
			UTextBlock *Label = MakeText(WidgetTree, RowFontSize, TextColor, true);
			// S-53: a long row (an item with its cap and action note) shrinks to fit the card instead of running past its edge
			UScaleBox *Fit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
			Fit->SetStretch(EStretch::ScaleToFit);
			Fit->SetStretchDirection(EStretchDirection::DownOnly);
			if (UScaleBoxSlot *LabelSlot = Cast<UScaleBoxSlot>(Fit->AddChild(Label)))
			{
				LabelSlot->SetHorizontalAlignment(HAlign_Left);
				LabelSlot->SetPadding(FMargin(0.0f, 0.0f, GlyphOverhangRoom, 0.0f));
			}
			Frame->SetClipping(EWidgetClipping::ClipToBounds);
			Frame->SetContent(Fit);
			RowFrames.Add(Frame);
			RowTexts.Add(Label);
			AddToColumn(Column, Frame, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		}

		UVerticalBoxSlot *CardSlot = AddToColumn(Main, MakeSized(WidgetTree, CardWidth, 0.0f, Panel));
		CardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CardSlot->SetHorizontalAlignment(HAlign_Center);
		CardSlot->SetVerticalAlignment(VAlign_Center);
		UTextBlock *Hints = MakeHintBar(WidgetTree);
		WoRKeyHints::SetHint(Hints, LOCTEXT("Hints", "Q / E  Member        Up / Down  Row        Left / Right  Change        {Back}  Back"));
		AddToColumn(Main, Hints)->SetHorizontalAlignment(HAlign_Right);
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	Refresh();
	return Built;
}

UWidget *UGateKitWidget::NativeGetDesiredFocusTarget() const
{
	return const_cast<UGateKitWidget *>(this);
}

void UGateKitWidget::Refresh()
{
	using namespace GateKitStyle;
	if (!MemberText)
	{
		return;
	}
	const FGateKitMember *Member = GetMember();
	MemberText->SetText(Member ? FText::Format(LOCTEXT("Member", "< {0} ({1}) >"), Member->Name, WoRGameNames::GetCharacterClassName(Member->Class))
							   : LOCTEXT("NoMembers", "No party members"));
	const bool bHasList = WoRGateKit::FindStarterList(GetGameInstance()).IsSet();
	StateText->SetText(!bHasList ? LOCTEXT("NoList", "No starter list yet (an editor step): trials start on the class kit.")
						: bSet	 ? LOCTEXT("Set", "Saved: every trial starts with this until you change it.")
								 : LOCTEXT("NotSet", "Not set: trials start on the class kit. Change a row to set it."));
	const TArray<FText> Lines = Member ? WoRGateKit::GetRowLines(Member->Class, Pick) : TArray<FText>();
	for (int32 Index = 0; Index < RowFrames.Num(); ++Index)
	{
		const bool bShown = Lines.IsValidIndex(Index);
		RowFrames[Index]->SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		RowTexts[Index]->SetText(bShown ? Lines[Index] : FText::GetEmpty());
		GateKitStyle::FitRowFont(RowTexts[Index]);
		RowFrames[Index]->SetBrushColor(Index == Row ? FocusColor : PlateColor);
	}
}

FReply UGateKitWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	using namespace WoRMenuStyle;
	const FKey Key = InKeyEvent.GetKey();
	if (IsUpKey(Key) || IsDownKey(Key))
	{
		MoveRow(IsDownKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsLeftKey(Key) || IsRightKey(Key))
	{
		ChangeRow(IsRightKey(Key) ? 1 : -1);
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

int32 UGateKitWidget::FindRowUnder(const FPointerEvent &MouseEvent) const
{
	for (int32 Index = 0; Index < RowFrames.Num(); ++Index)
	{
		const UBorder *Frame = RowFrames[Index];
		if (Frame && Frame->IsVisible() && Frame->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FReply UGateKitWidget::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	const int32 Under = InMouseEvent.GetCursorDelta().IsZero() ? INDEX_NONE : FindRowUnder(InMouseEvent);
	if (Under != INDEX_NONE && Under != Row)
	{
		MoveRow(Under - Row);
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UGateKitWidget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	const int32 Under = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? FindRowUnder(InMouseEvent) : INDEX_NONE;
	if (Under == INDEX_NONE)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	Row = Under;
	ChangeRow(1);
	return FReply::Handled();
}

static FAutoConsoleCommandWithWorld GGateKitOpenCommand(
	TEXT("wor.UI.GateKit"),
	TEXT("D-288: open the Gate's starting kit page (Q / E member, Up / Down row, Left / Right change; saved at once). Also R / Y on the Gate."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		UE_LOG(LogWoRUI, Log, TEXT("%s"), *WoRGateKit::GetGateKitString(World));
		if (!UGateKitWidget::Open(World ? World->GetFirstPlayerController() : nullptr))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[GateKit] wor.UI.GateKit: not opened (use a level with a hub controller)"));
		}
	}));

static FAutoConsoleCommandWithWorld GGateKitClearCommand(
	TEXT("wor.UI.GateKit.Clear"),
	TEXT("D-288 QA: clear every member's saved starting kit (trials then start on the starter list's first picks). Saved with the next save."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		UTrialRunSubsystem *TrialRun = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
		if (!TrialRun)
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[GateKit] wor.UI.GateKit.Clear: no trial run subsystem"));
			return;
		}
		const int32 Cleared = TrialRun->GetAllStartKits().Num();
		TrialRun->RestoreStartKits({});
		UE_LOG(LogWoRUI, Log, TEXT("[GateKit] wor.UI.GateKit.Clear: %d starting kit(s) cleared"), Cleared);
	}));

#undef LOCTEXT_NAMESPACE
