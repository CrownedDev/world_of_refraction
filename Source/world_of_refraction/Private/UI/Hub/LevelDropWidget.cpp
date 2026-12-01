
#include "UI/Hub/LevelDropWidget.h"

#include "Player/RunStateComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/OverCapRules.h"
#include "Components/ButtonSlot.h"
#include "Components/Spacer.h"
#include "Currency/CurrencyComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Character/PlayerBuild.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Player/WoRPlayerState.h"
#include "Trial/LevelDropPlacement.h"
#include "Trial/TrialRestSpot.h"
#include "Pool/PoolSubsystem.h"
#include "Currency/CurrencyTypes.h"
#include "WoRGameNames.h"
#include "UI/Menus/MenuScreenStyle.h"

#define LOCTEXT_NAMESPACE "LevelDropWidget"

namespace LevelDropStyle
{
	using namespace WoRMenuStyle;
	// TODO: Crown's look pass (S-29, built to run/rest_spot/v2).
	const FLinearColor OverlayColor(0.0f, 0.0f, 0.0f, 0.7f);
	constexpr int32 ZOrder = 50;
	constexpr float RowsWidth = 700.0f;
	constexpr float PanelWidth = 520.0f;
	constexpr float PanelPadding = 24.0f;
	constexpr float RowPaddingX = 21.0f;
	constexpr float RowPaddingY = 12.0f;
	constexpr float ChipPaddingX = 15.0f;
	constexpr float ChipPaddingY = 6.0f;

	const EWorldPillar Pillars[] = {EWorldPillar::Mind, EWorldPillar::Body, EWorldPillar::Spirit};

	// CL-39: the substats each pillar scales.
	FText GetScalesLine(EWorldPillar Pillar)
	{
		switch (Pillar)
		{
		case EWorldPillar::Mind:
			return LOCTEXT("ScalesMind", "Scales Efficiency, Spell Damage, Crit Damage, Spell Speed");
		case EWorldPillar::Body:
			return LOCTEXT("ScalesBody", "Scales Defence, Action Speed, Raw Damage, Reflex");
		default:
			return LOCTEXT("ScalesSpirit", "Scales Resistance, Status Multiplier, Luck");
		}
	}

	UButton *MakeRowButton(UWidgetTree *Tree, UWidget *Content)
	{
		UButton *Button = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle Style = Button->GetStyle();
		const FSlateColorBrush Flat(FLinearColor::White);
		Style.SetNormal(Flat);
		Style.SetHovered(Flat);
		Style.SetPressed(Flat);
		Style.SetNormalPadding(FMargin(RowPaddingX, RowPaddingY));
		Style.SetPressedPadding(FMargin(RowPaddingX, RowPaddingY));
		Button->SetStyle(Style);
		if (UButtonSlot *ContentSlot = Cast<UButtonSlot>(Button->AddChild(Content)))
		{
			ContentSlot->SetHorizontalAlignment(HAlign_Fill);
			ContentSlot->SetVerticalAlignment(VAlign_Center);
		}
		return Button;
	}

	UBorder *MakeChip(UWidgetTree *Tree, UTextBlock *Text)
	{
		UBorder *Chip = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Chip->SetBrushColor(PlateColor);
		Chip->SetPadding(FMargin(ChipPaddingX, ChipPaddingY));
		Chip->SetContent(Text);
		return Chip;
	}

	void AddFill(UWidgetTree *Tree, UHorizontalBox *Row)
	{
		AddToRow(Row, Tree->ConstructWidget<USpacer>(USpacer::StaticClass()))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
}

ULevelDropWidget *ULevelDropWidget::Open(APlayerController *PC)
{
	if (!PC)
	{
		return nullptr;
	}
	ULevelDropWidget *Widget = CreateWidget<ULevelDropWidget>(PC, ULevelDropWidget::StaticClass());
	if (!Widget)
	{
		return nullptr;
	}
	Widget->AddToViewport(LevelDropStyle::ZOrder);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Widget->TakeWidget());
	PC->SetInputMode(InputMode);
	PC->SetShowMouseCursor(true);
	Widget->PaintRows();  // S-25: focus on the lit row
	return Widget;
}

TSharedRef<SWidget> ULevelDropWidget::RebuildWidget()
{
	using namespace LevelDropStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Overlay"));
		Screen->SetBrushColor(OverlayColor);
		Screen->SetPadding(FMargin(ScreenPadding));
		WidgetTree->RootWidget = Screen;
		UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Screen->SetContent(Main);

		UHorizontalBox *Top = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		AddToRow(Top, MakeChipRow(WidgetTree, PartyConstants::MAX_PARTY_MEMBERS, LOCTEXT("PrevMember", "{SubTabPrev}"), LOCTEXT("NextMember", "{SubTabNext}"),
								  MemberTabs));
		AddFill(WidgetTree, Top);
		PointsText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToRow(Top, MakeChip(WidgetTree, PointsText), FMargin(0.0f, 0.0f, TabGap, 0.0f));
		PrismsText = MakeText(WidgetTree, RowFontSize, CyanColor, true);
		AddToRow(Top, MakeChip(WidgetTree, PrismsText));
		AddToColumn(Main, Top);
		TitleText = MakeText(WidgetTree, TitleFontSize, TextColor, true);
		AddToColumn(Main, TitleText, FMargin(0.0f, SectionGap));

		UHorizontalBox *Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBox *Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const TStaticArray<FName, 3> Handlers = {GET_FUNCTION_NAME_CHECKED(ULevelDropWidget, HandleMindClicked),
												 GET_FUNCTION_NAME_CHECKED(ULevelDropWidget, HandleBodyClicked),
												 GET_FUNCTION_NAME_CHECKED(ULevelDropWidget, HandleSpiritClicked)};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Pillars); ++Index)
		{
			UHorizontalBox *Content = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UVerticalBox *Names = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock *Name = MakeText(WidgetTree, NameFontSize, TextColor, true);
			Name->SetText(WoRLevelDrops::GetPillarName(Pillars[Index]));
			AddToColumn(Names, Name);
			UTextBlock *Sub = MakeText(WidgetTree, SmallFontSize, DimColor);
			Sub->SetText(GetScalesLine(Pillars[Index]));
			AddToColumn(Names, Sub, FMargin(0.0f, LineGap, 0.0f, 0.0f));
			PillarSubTexts.Add(Sub);
			AddToRow(Content, Names)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *Level = MakeText(WidgetTree, NameFontSize, TextColor, true);
			AddToRow(Content, Level, FMargin(WordGap, 0.0f));
			PillarLevelTexts.Add(Level);
			UTextBlock *Next = MakeText(WidgetTree, RowFontSize, CyanColor, true);
			AddToRow(Content, Next, FMargin(WordGap, 0.0f, 0.0f, 0.0f));
			PillarNextTexts.Add(Next);
			UButton *Button = MakeRowButton(WidgetTree, Content);
			FScriptDelegate Click;
			Click.BindUFunction(this, Handlers[Index]);
			Button->OnClicked.Add(Click);
			AddToColumn(Rows, Button, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		}
		UHorizontalBox *RestContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBox *RestNames = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		RestPointName = MakeText(WidgetTree, RowFontSize, TextColor, true);
		RestPointName->SetText(LOCTEXT("RestPoint", "Rest point"));
		AddToColumn(RestNames, RestPointName);
		RestPointLine = MakeText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(RestNames, RestPointLine, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		AddToRow(RestContent, RestNames)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		RestPointPrice = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToRow(RestContent, RestPointPrice);
		UButton *RestButton = MakeRowButton(WidgetTree, RestContent);
		RestButton->OnClicked.AddDynamic(this, &ULevelDropWidget::HandleBuyClicked);
		AddToColumn(Rows, RestButton, FMargin(0.0f, SectionGap - LineGap, 0.0f, 0.0f));
		AddToRow(Body, MakeSized(WidgetTree, RowsWidth, 0.0f, Rows), FMargin(0.0f), VAlign_Top);

		UBorder *Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(PanelColor);
		Panel->SetPadding(FMargin(PanelPadding));
		UVerticalBox *PanelColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(PanelColumn);
		PanelHeading = MakeText(WidgetTree, NameFontSize, TextColor, true);
		AddToColumn(PanelColumn, PanelHeading, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		PanelLine = MakeWrappedText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(PanelColumn, PanelLine);
		PanelShort = MakeText(WidgetTree, LineFontSize, BadColor, true);
		PanelShort->SetText(FText::Format(LOCTEXT("Short", "Not enough {0}"), WoRGameNames::GetCurrencyName(ECurrencyType::Gold)));  // D-159
		AddToColumn(PanelColumn, PanelShort, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		UTextBlock *Footer = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		Footer->SetText(FText::Format(LOCTEXT("Footer", "Points are for this run only. {0} is the cap; a point past it banks as +1 extra."),
									  FText::AsNumber(WorldStatConstants::LIVE_MAX)));
		AddToColumn(PanelColumn, Footer, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
		StatusLine = MakeWrappedText(WidgetTree, LineFontSize, CyanColor, true);
		AddToColumn(PanelColumn, StatusLine, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
		AddToRow(Body, MakeSized(WidgetTree, PanelWidth, 0.0f, Panel), FMargin(SectionGap * 2.0f, 0.0f, 0.0f, 0.0f), VAlign_Top);
		AddToColumn(Main, Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		HintBar = MakeHintBar(WidgetTree);
		AddToColumn(Main, HintBar)->SetHorizontalAlignment(HAlign_Right);
		SetIsFocusable(true);
	}
	return Super::RebuildWidget();
}

FReply ULevelDropWidget::NativeOnPreviewKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (WoRMenuStyle::IsSubTabPrevKey(Key) || WoRMenuStyle::IsSubTabNextKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			MoveMember(WoRMenuStyle::IsSubTabNextKey(Key) ? 1 : -1);
		}
		return FReply::Handled();
	}
	if (WoRMenuStyle::HandleButtonListKey(WoRMenuStyle::GatherButtons(WidgetTree), LitButton, Key, InKeyEvent.IsRepeat()))
	{
		Refresh();
		return FReply::Handled();
	}
	if (WoRMenuStyle::IsBackKey(Key) && !InKeyEvent.IsRepeat())
	{
		Close();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void ULevelDropWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

TArray<const FPartyMember *> ULevelDropWidget::GatherMembers() const
{
	TArray<const FPartyMember *> Members;
	const UGameInstance *GI = GetGameInstance();
	const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
	if (Party)
	{
		for (const FPartyMember &Member : Party->Members)
		{
			if (Member.CharacterData)
			{
				Members.Add(&Member);
			}
		}
	}
	return Members;
}

const FPartyMember *ULevelDropWidget::SelectedMember() const
{
	const TArray<const FPartyMember *> Members = GatherMembers();
	return Members.IsValidIndex(MemberIndex) ? Members[MemberIndex] : nullptr;
}

FText ULevelDropWidget::MemberNameOf(const FPartyMember &Member) const
{
	// D-241
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
	return WoRPlayerBuild::GetMemberListName(Member, Party ? TConstArrayView<FPartyMember>(Party->Members) : TConstArrayView<FPartyMember>(), GetWorld());
}

void ULevelDropWidget::MoveMember(int32 Delta)
{
	const int32 Count = GatherMembers().Num();
	MemberIndex = Count > 0 ? (MemberIndex + Delta + Count) % Count : 0;
	StatusText = FText::GetEmpty();
	Refresh();
}

int32 ULevelDropWidget::GetWalletPrisms() const
{
	const APlayerController *PC = GetOwningPlayer();
	const AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
	const UCurrencyComponent *Wallet = Player ? Player->GetWallet() : nullptr;
	return Wallet ? Wallet->GetBalance(ECurrencyType::Gold) : 0;  // D-159
}

FLevelUpInput ULevelDropWidget::MakeInput(const FPartyMember &Member, int32 Row) const
{
	const UWorld *World = GetWorld();
	FLevelUpInput Input;
	Input.Points = URunStateComponent::GetUnspentLevels(this, UPoolSubsystem::GetCharacterKey(Member));
	Input.ForSale = WoRLevelUpScreen::GetForSaleHere(World, Member);
	Input.Price = WoRRestSpot::GetPointPriceHere(World, Member);
	Input.Wallet = GetWalletPrisms();
	Input.bCanBuy = World && World->GetNetMode() != NM_Client;
	Input.bRestPointRow = Row == REST_POINT_ROW;
	Input.bPillarFull = Row < REST_POINT_ROW && WoRLevelDrops::IsPillarFull(World, Member, LevelDropStyle::Pillars[Row]);
	return Input;
}

void ULevelDropWidget::PaintRows()
{
	const TArray<UButton *> Buttons = WoRMenuStyle::GatherButtons(WidgetTree);
	WoRMenuStyle::PaintButtonList(Buttons, LitButton);
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		Buttons[Index]->SetBackgroundColor(Index == LitButton ? WoRMenuStyle::FocusColor : WoRMenuStyle::PlateColor);
	}
}

void ULevelDropWidget::Refresh()
{
	using namespace LevelDropStyle;
	if (!TitleText || !RestPointLine || !PanelHeading || PillarLevelTexts.Num() != UE_ARRAY_COUNT(Pillars))
	{
		return;
	}
	PaintRows();
	const TArray<const FPartyMember *> Members = GatherMembers();
	TArray<FChipState> Tabs;
	for (const FPartyMember *Each : Members)
	{
		Tabs.Add({MemberNameOf(*Each)});
	}
	SetChips(MemberTabs, Tabs, MemberIndex);
	PrismsText->SetText(FText::Format(LOCTEXT("Prisms", "{0}  {1}"), FText::AsNumber(GetWalletPrisms()), WoRGameNames::GetCurrencyName(ECurrencyType::Gold)));

	const FPartyMember *Member = SelectedMember();
	if (!Member)
	{
		TitleText->SetText(LOCTEXT("NoMember", "No party member"));
		PointsText->SetText(FText::GetEmpty());
		return;
	}
	TitleText->SetText(MemberNameOf(*Member));
	const UWorld *World = GetWorld();
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Pillars); ++Index)
	{
		const int32 Live = WoRLevelDrops::GetLiveLevel(World, *Member, Pillars[Index]);
		const int32 Over = WoRLevelDrops::GetOverCap(World, *Member, Pillars[Index]);
		const bool bLit = Index == LitButton;
		PillarLevelTexts[Index]->SetText(WoRLevelUpScreen::GetLevelText(Live, Over));
		PillarSubTexts[Index]->SetColorAndOpacity(FSlateColor(bLit ? TextColor : DimColor));
		const bool bActs = bLit && WoRLevelUpScreen::GetAction(MakeInput(*Member, Index)) != ELevelUpAction::None;
		PillarNextTexts[Index]->SetText(bActs ? FText::Format(LOCTEXT("Next", "→ {0}"), WoRLevelUpScreen::GetNextLevelText(Live, Over)) : FText::GetEmpty());
	}
	const FLevelUpInput RestInput = MakeInput(*Member, REST_POINT_ROW);
	const bool bSold = WoRLevelUpScreen::IsSoldHere(RestInput);
	PointsText->SetText(FText::Format(LOCTEXT("Points", "{0}  Points"), FText::AsNumber(RestInput.Points)));
	RestPointName->SetColorAndOpacity(FSlateColor(bSold ? TextColor : OffColor));
	RestPointLine->SetText(WoRLevelUpScreen::GetForSaleLine(RestInput.ForSale));
	RestPointLine->SetColorAndOpacity(FSlateColor(bSold ? DimColor : OffColor));
	RestPointPrice->SetText(bSold ? FText::Format(LOCTEXT("Price", "{0} {1}"), FText::AsNumber(RestInput.Price), WoRGameNames::GetCurrencyName(ECurrencyType::Gold))
								  : FText::GetEmpty());
	RestPointPrice->SetColorAndOpacity(FSlateColor(WoRLevelUpScreen::CanAfford(RestInput) ? TextColor : BadColor));
	RefreshPanel(*Member);
	StatusLine->SetText(StatusText);
	StatusLine->SetColorAndOpacity(FSlateColor(bStatusRefused ? BadColor : CyanColor));
}

void ULevelDropWidget::RefreshPanel(const FPartyMember &Member)
{
	using namespace LevelDropStyle;
	const int32 Row = FMath::Clamp(LitButton, 0, static_cast<int32>(REST_POINT_ROW));
	const FLevelUpInput Input = MakeInput(Member, Row);
	const ELevelUpAction Action = WoRLevelUpScreen::GetAction(Input);
	const FText Price = FText::Format(LOCTEXT("Price", "{0} {1}"), FText::AsNumber(Input.Price), WoRGameNames::GetCurrencyName(ECurrencyType::Gold));
	// TryBuyPointHere's refusal on a client (TrialRestSpot.cpp).
	const FText HostOnly = LOCTEXT("HostBuys", "Only the host can buy for now.");
	bool bBuyLine = WoRLevelUpScreen::IsSoldHere(Input) && Input.bCanBuy;
	FText Heading;
	FText Line;
	if (Input.bRestPointRow)
	{
		Heading = LOCTEXT("RestPoint", "Rest point");
		Line = !WoRLevelUpScreen::IsSoldHere(Input) ? LOCTEXT("NoneSold", "None.")
			   : !Input.bCanBuy						? HostOnly
													: FText::Format(LOCTEXT("BuyLine", "Buy a point to place: {0}"), Price);
	}
	else
	{
		const EWorldPillar Pillar = Pillars[Row];
		const int32 Live = WoRLevelDrops::GetLiveLevel(GetWorld(), Member, Pillar);
		const int32 Over = WoRLevelDrops::GetOverCap(GetWorld(), Member, Pillar);
		const FText Now = Over > 0 ? FText::Format(LOCTEXT("NowOverCap", "+{0} extra"), FText::AsNumber(Over)) : FText::AsNumber(Live);
		Heading = Action == ELevelUpAction::None ? WoRLevelDrops::GetPillarName(Pillar)
												 : FText::Format(LOCTEXT("Step", "{0} {1} → {2}"), WoRLevelDrops::GetPillarName(Pillar), Now,
																 WoRLevelUpScreen::GetNextLevelText(Live, Over));
		Line = Input.bPillarFull ? FText::Format(LOCTEXT("Full", "Full: {0} and +{1} extra."), FText::AsNumber(WorldStatConstants::LIVE_MAX),
												 FText::AsNumber(OverCapRules::MAX_PER_PILLAR))
			   : Input.Points > 0						? FText::GetEmpty()
			   : !WoRLevelUpScreen::IsSoldHere(Input) ? LOCTEXT("NoPoints", "No points to place.")
			   : !Input.bCanBuy						? HostOnly
													: FText::Format(LOCTEXT("BuyAndPlaceLine", "Buy and place: {0}"), Price);
		bBuyLine &= !Input.bPillarFull && Input.Points == 0;
	}
	const bool bShort = bBuyLine && !WoRLevelUpScreen::CanAfford(Input);
	PanelHeading->SetText(Heading);
	PanelLine->SetText(Line);
	PanelLine->SetColorAndOpacity(FSlateColor(bShort ? OffColor : TextColor));
	SetShown(PanelShort, bShort);

	FFormatNamedArguments Extra;
	Extra.Add(TEXT("Action"), Action == ELevelUpAction::Place		  ? LOCTEXT("ActPlace", "Place")
							  : Action == ELevelUpAction::BuyAndPlace ? LOCTEXT("ActBuyAndPlace", "Buy and place")
																	  : LOCTEXT("ActBuy", "Buy"));
	WoRKeyHints::SetHint(HintBar,
						 Action == ELevelUpAction::None ? LOCTEXT("Hints", "{SubTabPrev} {SubTabNext}  Member        {Back}  Done")
														: LOCTEXT("HintsAct", "{SubTabPrev} {SubTabNext}  Member        {Confirm}  {Action}        {Back}  Done"),
						 Extra);
}

FString ULevelDropWidget::GetLevelDropWidgetString() const
{
	FString Out = TEXT("[LevelDrop] ") + (TitleText ? TitleText->GetText().ToString() : FString());
	if (PointsText)
	{
		Out += TEXT(" | ") + PointsText->GetText().ToString();
	}
	for (int32 Index = 0; Index < PillarLevelTexts.Num(); ++Index)
	{
		Out += FString::Printf(TEXT(" | %s %s"), *WoRLevelDrops::GetPillarName(LevelDropStyle::Pillars[Index]).ToString(), *PillarLevelTexts[Index]->GetText().ToString());
	}
	if (RestPointLine && RestPointPrice)
	{
		Out += TEXT(" | Rest point ") + RestPointLine->GetText().ToString() + TEXT(" ") + RestPointPrice->GetText().ToString();
	}
	if (const FPartyMember *Member = SelectedMember())
	{
		Out += FString::Printf(TEXT(" | lit %d: %s"), LitButton, *WoRLevelUpScreen::GetLevelUpInputString(MakeInput(*Member, FMath::Clamp(LitButton, 0, static_cast<int32>(REST_POINT_ROW)))));
	}
	if (!StatusText.IsEmpty())
	{
		Out += TEXT(" | ") + StatusText.ToString();
	}
	return Out;
}

void ULevelDropWidget::Place(EWorldPillar Pillar)
{
	const FPartyMember *Member = SelectedMember();
	if (!Member)
	{
		return;
	}
	const FText Refusal = WoRLevelDrops::TryPlaceLevel(GetWorld(), *Member, Pillar);
	bStatusRefused = !Refusal.IsEmpty();
	StatusText = Refusal.IsEmpty()
					 ? FText::Format(LOCTEXT("Placed", "{0} +1 {1}"), MemberNameOf(*Member), WoRLevelDrops::GetPillarName(Pillar))
					 : Refusal;
	Refresh();
	UE_LOG(LogTemp, Log, TEXT("%s"), *GetLevelDropWidgetString());
}

void ULevelDropWidget::ActOnPillar(EWorldPillar Pillar)
{
	const FPartyMember *Member = SelectedMember();
	if (!Member)
	{
		return;
	}
	switch (WoRLevelUpScreen::GetAction(MakeInput(*Member, static_cast<int32>(Pillar))))
	{
	case ELevelUpAction::Place:
		Place(Pillar);
		return;
	case ELevelUpAction::BuyAndPlace:
	{
		// S-29 (new): buy here, then place on this pillar in one press.
		const FText Refusal = WoRRestSpot::TryBuyPointHere(GetWorld(), *Member);
		if (Refusal.IsEmpty())
		{
			Place(Pillar);
			return;
		}
		bStatusRefused = true;
		StatusText = Refusal;
		Refresh();
		return;
	}
	default:
		return;
	}
}

void ULevelDropWidget::HandleMindClicked() { ActOnPillar(EWorldPillar::Mind); }

void ULevelDropWidget::HandleBodyClicked() { ActOnPillar(EWorldPillar::Body); }

void ULevelDropWidget::HandleSpiritClicked() { ActOnPillar(EWorldPillar::Spirit); }

void ULevelDropWidget::HandleBuyClicked()
{
	const FPartyMember *Member = SelectedMember();
	if (!Member || WoRLevelUpScreen::GetAction(MakeInput(*Member, REST_POINT_ROW)) != ELevelUpAction::Buy)
	{
		return;
	}
	const FText Refusal = WoRRestSpot::TryBuyPointHere(GetWorld(), *Member);
	bStatusRefused = !Refusal.IsEmpty();
	StatusText = Refusal.IsEmpty() ? FText::Format(LOCTEXT("Bought", "{0}: +1 point to place"), MemberNameOf(*Member)) : Refusal;
	Refresh();
}

void ULevelDropWidget::Close()
{
	WoRRestSpot::StepAway(GetWorld());
	if (APlayerController *PC = GetOwningPlayer())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
	RemoveFromParent();
}

static FAutoConsoleCommandWithWorld GLevelDropUICommand(
	TEXT("wor.UI.LevelDrop"),
	TEXT("PLACEHOLDER UI: place the pillar levels a won fight dropped on a party member's Mind, Body or Spirit (B-223)."),
	FConsoleCommandWithWorldDelegate::CreateLambda(
		[](UWorld *World)
		{
			if (!ULevelDropWidget::Open(World ? World->GetFirstPlayerController() : nullptr))
			{
				UE_LOG(LogTemp, Warning, TEXT("[LevelDrop] wor.UI.LevelDrop: no player controller"));
			}
		}));

#undef LOCTEXT_NAMESPACE
