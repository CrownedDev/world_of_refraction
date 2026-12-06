
#include "UI/Hub/RestSpotWidget.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Player/WoRGameState.h"

#include "Player/WoRPlayerState.h"

#include "Blueprint/WidgetTree.h"
#include "Character/PlayerBuild.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/Spacer.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Player/WoRHubController.h"
#include "TimerManager.h"
#include "UI/WoRRootLayout.h"
#include "Currency/CurrencyComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Player/RunStateComponent.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/LevelDropPlacement.h"
#include "Trial/RunRewards.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRestSpot.h"
#include "Trial/TrialRunSubsystem.h"
#include "Online/HostSuccession.h"
#include "UI/Coop/HandOverConfirmWidget.h"
#include "UI/Coop/InviteScreenWidget.h"
#include "UI/Hub/InventoryWidget.h"
#include "UI/Hub/LevelDropWidget.h"
#include "UI/Menus/InventoryScreenWidget.h"
#include "UI/Menus/YesNoBox.h"
#include "UI/Party/InviteWidget.h"
#include "Merchant/MerchantData.h"
#include "Shop/MerchantShopSubsystem.h"
#include "UI/Menus/VendorScreenWidget.h"
#include "WoRGameNames.h"
#include "WoRLog.h"
#include "UI/Menus/MenuScreenStyle.h"

#define LOCTEXT_NAMESPACE "RestSpotWidget"

namespace RestSpotStyle
{
	using namespace WoRMenuStyle;
	// TODO: Crown's look pass (S-29, built to run/rest_spot/v2).
	const FLinearColor OverlayColor(0.0f, 0.0f, 0.0f, 0.45f);
	constexpr int32 ZOrder = 50;
	constexpr float RowsWidth = 420.0f;
	constexpr float PartyWidth = 470.0f;
	constexpr float SideWidth = 420.0f;
	constexpr float ConfirmWidth = 640.0f;
	constexpr float PanelPadding = 24.0f;
	constexpr float PanelGap = 30.0f;
	constexpr float MemberNameWidth = 170.0f;
	constexpr float PoolBarWidth = 120.0f;
	constexpr float PayoutColumnWidth = 160.0f;
	constexpr float ChipPaddingX = 15.0f;
	constexpr float ChipPaddingY = 6.0f;
	// S-44: a row's count has its own column, so a label knows the width it must fit.
	constexpr float RowBadgeWidth = 64.0f;
	constexpr float ButtonSlotPaddingX = 4.0f;  // UButtonSlot's default, inside the plate's padding
	constexpr float RowLabelWidth = RowsWidth - 2.0f * (RowPlatePaddingX + ButtonSlotPaddingX) - WordGap - RowBadgeWidth;
	/** A row button stays clickable (SetShown's SelfHitTestInvisible would block the mouse). */
	void ShowRow(UButton *Button, bool bShown)
	{
		if (Button)
		{
			Button->SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
	}

	UBorder *MakePanel(UWidgetTree *Tree, UWidget *Content)
	{
		UBorder *Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(PanelColor);
		Panel->SetPadding(FMargin(PanelPadding));
		Panel->SetContent(Content);
		return Panel;
	}

	void AddFill(UWidgetTree *Tree, UHorizontalBox *Row)
	{
		AddToRow(Row, Tree->ConstructWidget<USpacer>(USpacer::StaticClass()))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	/** S-39 (as the battle cards, S-24): one line that shrinks to fit its place, never wraps or runs into the next panel. */
	UScaleBox *MakeShrinkFit(UWidgetTree *Tree, UTextBlock *Text)
	{
		UScaleBox *Fit = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Fit->SetStretch(EStretch::ScaleToFit);
		Fit->SetStretchDirection(EStretchDirection::DownOnly);
		if (UScaleBoxSlot *TextSlot = Cast<UScaleBoxSlot>(Fit->AddChild(Text)))
		{
			TextSlot->SetHorizontalAlignment(HAlign_Left);
		}
		return Fit;
	}

	/** A left-column row: its label, and a badge on the right. */
	UButton *MakeRow(UWidgetTree *Tree, UVerticalBox *Rows, const FText &Label, TObjectPtr<UTextBlock> *OutLabel = nullptr,
					 TObjectPtr<UTextBlock> *OutBadge = nullptr)
	{
		UHorizontalBox *Content = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock *LabelText = MakeText(Tree, RowFontSize, TextColor, true);
		LabelText->SetText(Label);
		UScaleBox *LabelFit = MakeShrinkFit(Tree, LabelText);
		LabelFit->SetClipping(EWidgetClipping::ClipToBounds);  // S-44: a label never paints over its count
		AddToRow(Content, LabelFit)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UTextBlock *Badge = MakeText(Tree, LineFontSize, CyanColor, true);
		Badge->SetJustification(ETextJustify::Right);
		AddToRow(Content, MakeSized(Tree, RowBadgeWidth, 0.0f, Badge), FMargin(WordGap, 0.0f, 0.0f, 0.0f));
		UButton *Button = MakeRowPlate(Tree, Content);
		AddToColumn(Rows, Button, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		if (OutLabel)
		{
			*OutLabel = LabelText;
		}
		if (OutBadge)
		{
			*OutBadge = Badge;
		}
		return Button;
	}

	/** S-44: a long label takes a smaller font measured at that size; the scale box alone drew it wider than it measured. */
	void FitRowLabel(UTextBlock *Label)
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
		}, RowLabelWidth);
		Label->SetFont(Font);
	}

	TArray<const FPartyMember *> GatherMembers(const UGameInstance *GI)
	{
		TArray<const FPartyMember *> Members;
		const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
		if (const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr)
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

	FText MemberName(const UWorld *World, const FPartyMember &Member)
	{
		// D-241
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
		const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		return WoRPlayerBuild::GetMemberListName(Member, Party ? TConstArrayView<FPartyMember>(Party->Members) : TConstArrayView<FPartyMember>(), World);
	}
}

namespace
{
	// shortcut: one open menu per process (each co-op client opens its own), so split-screen would share it; keep one per player if split-screen comes.
	TWeakObjectPtr<URestSpotWidget> OpenRestMenu;  // S-52b: weak, so a PIE end or a closed menu reads as not open
}

bool URestSpotWidget::IsOpenFor(const APlayerController *PC)
{
	const URestSpotWidget *Menu = OpenRestMenu.Get();
	return PC && Menu && Menu->IsInViewport() && Menu->GetOwningPlayer() == PC;
}

URestSpotWidget *URestSpotWidget::Open(APlayerController *PC, int32 LitRow)
{
	if (!PC)
	{
		return nullptr;
	}
	URestSpotWidget *Widget = CreateWidget<URestSpotWidget>(PC, URestSpotWidget::StaticClass());
	if (!Widget)
	{
		return nullptr;
	}
	Widget->LitButton = LitRow;
	Widget->AddToViewport(RestSpotStyle::ZOrder);
	OpenRestMenu = Widget;
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Widget->TakeWidget());
	PC->SetInputMode(InputMode);
	PC->SetShowMouseCursor(true);
	WoRMenuStyle::PaintRowPlates(WoRMenuStyle::GatherButtons(Widget->WidgetTree), Widget->LitButton);  // S-25: focus on the lit row
	return Widget;
}

TSharedRef<SWidget> URestSpotWidget::RebuildWidget()
{
	using namespace RestSpotStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay *Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		UBorder *Screen = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Overlay"));
		Screen->SetBrushColor(OverlayColor);
		Screen->SetPadding(FMargin(ScreenPadding));
		UOverlaySlot *ScreenSlot = Root->AddChildToOverlay(Screen);
		ScreenSlot->SetHorizontalAlignment(HAlign_Fill);
		ScreenSlot->SetVerticalAlignment(VAlign_Fill);
		UVerticalBox *Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Screen->SetContent(Main);

		// Header: title and the spot kind · trial; the run wallet chip on the right.
		UHorizontalBox *Top = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBox *Titles = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock *Title = MakeText(WidgetTree, TitleFontSize, TextColor, true);
		Title->SetText(LOCTEXT("Title", "Rest spot"));
		AddToColumn(Titles, Title);
		SubtitleText = MakeText(WidgetTree, SubtitleFontSize, DimColor);
		AddToColumn(Titles, SubtitleText);
		AddToRow(Top, Titles);
		AddFill(WidgetTree, Top);
		UBorder *Chip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Chip->SetBrushColor(PlateColor);
		Chip->SetPadding(FMargin(ChipPaddingX, ChipPaddingY));
		PrismsText = MakeText(WidgetTree, RowFontSize, CyanColor, true);
		Chip->SetContent(PrismsText);
		AddToRow(Top, Chip, FMargin(0.0f), VAlign_Top);
		AddToColumn(Main, Top, FMargin(0.0f, 0.0f, 0.0f, SectionGap * 2.0f));

		UHorizontalBox *Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBox *Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		LevelUpButton = MakeRow(WidgetTree, Rows, LOCTEXT("LevelUp", "Level up"), nullptr, &LevelUpBadge);
		LevelUpButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleLevelUpClicked);
		InventoryButton = MakeRow(WidgetTree, Rows, LOCTEXT("Inventory", "Inventory"));
		InventoryButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleInventoryClicked);
		// D-214
		ServiceButton = MakeRow(WidgetTree, Rows, FText::GetEmpty(), &ServiceLabel);
		ServiceButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleServiceClicked);
		PortalShopButton = MakeRow(WidgetTree, Rows, WoRGameNames::GetMerchantTypeName(EMerchantType::PortalShop));
		PortalShopButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandlePortalShopClicked);
		UpgradeButton = MakeRow(WidgetTree, Rows, WoRGameNames::GetMerchantTypeName(EMerchantType::RunUpgrades));
		UpgradeButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleUpgradeClicked);
		ReviveButton = MakeRow(WidgetTree, Rows, FText::GetEmpty(), &ReviveLabel, &ReviveBadge);
		ReviveButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleReviveClicked);
		InviteButton = MakeRow(WidgetTree, Rows, LOCTEXT("Invite", "Invite"));
		InviteButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleInviteClicked);
		HandOverButton = MakeRow(WidgetTree, Rows, LOCTEXT("HandOver", "Hand over host"));
		HandOverButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleHandOverClicked);
		LeaveButton = MakeRow(WidgetTree, Rows, LOCTEXT("Extract", "Extract"), &LeaveLabel);  // D-186
		LeaveButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleLeaveClicked);
		AddToRow(Body, MakeSized(WidgetTree, RowsWidth, 0.0f, Rows), FMargin(0.0f), VAlign_Top);

		// Middle: the party restored.
		UVerticalBox *Party = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock *Restored = MakeText(WidgetTree, RowFontSize, CyanColor, true);
		Restored->SetText(LOCTEXT("PartyRested", "The party has rested."));  // S-57: a Broken Darkness member keeps 0 EP (PA-18), so no promise of full EP
		AddToColumn(Party, Restored, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		for (int32 Index = 0; Index < PartyConstants::MAX_PARTY_MEMBERS; ++Index)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UTextBlock *Name = MakeText(WidgetTree, LineFontSize, TextColor, true);
			AddToRow(Line, MakeSized(WidgetTree, MemberNameWidth, 0.0f, MakeShrinkFit(WidgetTree, Name)), FMargin(0.0f), VAlign_Center);
			UProgressBar *HP = nullptr;
			UTextBlock *HPValue = nullptr;
			AddToRow(Line, MakeSized(WidgetTree, PoolBarWidth, BarWithValueHeight, MakeBarWithValue(WidgetTree, HPColor, HP, HPValue)),
					 FMargin(WordGap, 0.0f));
			UProgressBar *EP = nullptr;
			UTextBlock *EPValue = nullptr;
			AddToRow(Line, MakeSized(WidgetTree, PoolBarWidth, BarWithValueHeight, MakeBarWithValue(WidgetTree, EPColor, EP, EPValue)),
					 FMargin(WordGap, 0.0f, 0.0f, 0.0f));
			AddToColumn(Party, Line, FMargin(0.0f, 0.0f, 0.0f, LineGap));
			MemberRows.Add(Line);
			MemberNames.Add(Name);
			HPBars.Add(HP);
			HPValues.Add(HPValue);
			EPBars.Add(EP);
			EPValues.Add(EPValue);
		}
		PartyPanel = MakeSized(WidgetTree, PartyWidth, 0.0f, MakePanel(WidgetTree, Party));
		AddToRow(Body, PartyPanel, FMargin(PanelGap, 0.0f, 0.0f, 0.0f), VAlign_Top);

		// Right: the lit row described (or the revive vote).
		UVerticalBox *Side = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		SideHeading = MakeText(WidgetTree, NameFontSize, TextColor, true);
		AddToColumn(Side, SideHeading, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		SideBody = MakeWrappedText(WidgetTree, LineFontSize, TextColor);
		AddToColumn(Side, SideBody, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		for (int32 Index = 0; Index < MAX_SIDE_LINES; ++Index)
		{
			UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UTextBlock *Label = MakeText(WidgetTree, LineFontSize, DimColor, true);
			Label->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
			AddToRow(Line, Label)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock *Value = MakeText(WidgetTree, LineFontSize, TextColor, true);
			AddToRow(Line, Value, FMargin(WordGap, 0.0f, 0.0f, 0.0f));
			AddToColumn(Side, Line, FMargin(0.0f, 0.0f, 0.0f, LineGap));
			SideLineRows.Add(Line);
			SideLineLabels.Add(Label);
			SideLineValues.Add(Value);
		}
		SideFoot = MakeText(WidgetTree, LineFontSize, CyanColor, true);
		AddToColumn(Side, SideFoot, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		SideNote = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(Side, SideNote, FMargin(0.0f, SectionGap, 0.0f, 0.0f));
		SidePanel = MakeSized(WidgetTree, SideWidth, 0.0f, MakePanel(WidgetTree, Side));
		AddToRow(Body, SidePanel, FMargin(PanelGap, 0.0f, 0.0f, 0.0f), VAlign_Top);
		AddToColumn(Main, Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		HintBar = MakeHintBar(WidgetTree);
		AddToColumn(Main, HintBar)->SetHorizontalAlignment(HAlign_Right);

		// Extract / Leave confirm, over the menu. (D-286)
		UVerticalBox *Confirm = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ConfirmText = MakeWrappedText(WidgetTree, LineFontSize, TextColor);
		AddToColumn(Confirm, ConfirmText, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		UVerticalBox *Table = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const FText Headers[] = {FText::GetEmpty(), LOCTEXT("Earned", "Earned"), LOCTEXT("YouGet", "You get")};
		const FText Kinds[] = {LOCTEXT("Gold", "Gold"), LOCTEXT("DormantEssence", "Dormant Essence")};
		for (int32 Line = 0; Line <= UE_ARRAY_COUNT(Kinds); ++Line)
		{
			UHorizontalBox *Cells = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			for (int32 Column = 0; Column < UE_ARRAY_COUNT(Headers); ++Column)
			{
				UTextBlock *Cell = MakeText(WidgetTree, LineFontSize, Line == 0 || Column == 1 ? DimColor : TextColor, Line == 0 || Column > 0);
				Cell->SetJustification(Column == 0 ? ETextJustify::Left : ETextJustify::Right);
				if (Line == 0)
				{
					Cell->SetText(Headers[Column]);
				}
				else if (Column == 0)
				{
					Cell->SetText(Kinds[Line - 1]);
				}
				else
				{
					PayoutValues.Add(Cell);
				}
				AddToRow(Cells, MakeSized(WidgetTree, Column == 0 ? PayoutColumnWidth * 1.5f : PayoutColumnWidth, 0.0f, Cell));
			}
			AddToColumn(Table, Cells, FMargin(0.0f, 0.0f, 0.0f, LineGap));
		}
		PayoutTable = Table;
		AddToColumn(Confirm, Table, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		YesNoBox = CreateWidget<UWoRYesNoBox>(this, UWoRYesNoBox::StaticClass());
		AddToColumn(Confirm, YesNoBox);
		ConfirmPanel = MakeSized(WidgetTree, ConfirmWidth, 0.0f, MakePanel(WidgetTree, Confirm));
		UOverlaySlot *ConfirmSlot = Root->AddChildToOverlay(ConfirmPanel);
		ConfirmSlot->SetHorizontalAlignment(HAlign_Center);
		ConfirmSlot->SetVerticalAlignment(VAlign_Center);
		SetShown(ConfirmPanel, false);
		SetIsFocusable(true);
	}
	return Super::RebuildWidget();
}

void URestSpotWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (AWoRGameState *GameState = GetWorld() ? GetWorld()->GetGameState<AWoRGameState>() : nullptr)
	{
		GameState->OnReviveVoteChanged.AddUniqueDynamic(this, &URestSpotWidget::HandleReviveVoteChanged);
	}
	const bool bOnClient = GetWorld() && GetWorld()->GetNetMode() == NM_Client;
	Spot = bOnClient ? Cast<ATrialRestSpot>(ATrialMapFeature::FindNearestInRange(GetOwningPlayerPawn())) : WoRRestSpot::FindRestingSpot(GetWorld());
	HandleReviveVoteChanged();
}

void URestSpotWidget::NativeDestruct()
{
	if (AWoRGameState *GameState = GetWorld() ? GetWorld()->GetGameState<AWoRGameState>() : nullptr)
	{
		GameState->OnReviveVoteChanged.RemoveDynamic(this, &URestSpotWidget::HandleReviveVoteChanged);
	}
	Super::NativeDestruct();
}

void URestSpotWidget::HandleReviveVoteChanged()
{
	// A vote waiting on this player lights its row, so the vote panel and its A / X answers are in front.
	if (IsMyVoteTurn())
	{
		LitButton = WoRMenuStyle::GatherButtons(WidgetTree).IndexOfByKey(ReviveButton);
	}
	Refresh();
}

bool URestSpotWidget::IsLit(const UButton *Button) const
{
	const TArray<UButton *> Buttons = WoRMenuStyle::GatherButtons(WidgetTree);
	return Button && Buttons.IsValidIndex(LitButton) && Buttons[LitButton] == Button;
}

bool URestSpotWidget::IsVoteOpen() const
{
	const AWoRGameState *GameState = GetWorld() ? GetWorld()->GetGameState<AWoRGameState>() : nullptr;
	return GameState && GameState->GetReviveVote().bOpen;
}

bool URestSpotWidget::IsMyVoteTurn() const
{
	// Q-187e
	const AWoRGameState *GameState = GetWorld() ? GetWorld()->GetGameState<AWoRGameState>() : nullptr;
	const APlayerState *Me = GetOwningPlayer() ? GetOwningPlayer()->PlayerState.Get() : nullptr;
	return GameState && Me && GameState->GetReviveVote().bOpen && ReviveVote::IsWaitingFor(GameState->GetReviveVote(), Me->GetPlayerId());
}

int32 URestSpotWidget::GetRevivalNumber() const
{
	const bool bOnClient = GetWorld() && GetWorld()->GetNetMode() == NM_Client;
	return bOnClient ? HostRevivalNumber : WoRRestSpot::GetNextRevivalNumber(GetWorld());
}

FText URestSpotWidget::GetReviveOpponent() const
{
	// Q-450, D-187
	const bool bOnClient = GetWorld() && GetWorld()->GetNetMode() == NM_Client;
	return bOnClient ? HostOpponentName : WoRRestSpot::GetReviveOpponentName(GetWorld());
}

void URestSpotWidget::Refresh()
{
	using namespace RestSpotStyle;
	if (!LeaveButton || !SideHeading)
	{
		return;
	}
	const UWorld *World = GetWorld();
	const UGameInstance *GI = GetGameInstance();
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	// Q-187e
	const bool bOnClient = World && World->GetNetMode() == NM_Client;
	// D-186
	const bool bCanLeave = bOnClient || WoRRestSpot::CanExtractHere(World);
	if (!bCanLeave)
	{
		bConfirmingLeave = false;
	}
	// D-214
	const ATrialRestSpot *Here = Spot.Get();
	const ERestService Service = Here ? Here->GetService() : ERestService::None;
	const UTrialData *Trial = Run ? Run->GetActiveTrial() : nullptr;
	const FText TrialName = Trial && !Trial->Name.IsEmpty() ? Trial->Name : LOCTEXT("TrialTitle", "Trial");
	const FText Kind = GetSpotKindName(Here);
	SubtitleText->SetText(Kind.IsEmpty() ? TrialName : FText::Format(LOCTEXT("Subtitle", "{0} · {1}"), Kind, TrialName));
	const APlayerController *PC = GetOwningPlayer();
	const AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
	const UCurrencyComponent *Wallet = Player ? Player->GetWallet() : nullptr;
	PrismsText->SetText(FText::Format(LOCTEXT("Prisms", "{0}  {1}"), FText::AsNumber(Wallet ? Wallet->GetBalance(ECurrencyType::Gold) : 0),
									  WoRGameNames::GetCurrencyName(ECurrencyType::Gold)));  // D-159

	// TODO: a server RPC so a client places its own pillar levels at the host's rest spot.
	ShowRow(LevelUpButton, !bOnClient);
	int32 Unspent = 0;
	for (const FPartyMember *Member : GatherMembers(GI))
	{
		Unspent += URunStateComponent::GetUnspentLevels(this, UPoolSubsystem::GetCharacterKey(*Member));
	}
	LevelUpBadge->SetText(Unspent > 0 ? FText::Format(LOCTEXT("Badge", "+{0}"), FText::AsNumber(Unspent)) : FText::GetEmpty());
	// D-178
	EMerchantType Vendor = EMerchantType::Blacksmith;
	const bool bIsVendor = WoRRestSpot::GetServiceVendor(Service, Vendor);
	ShowRow(ServiceButton, bIsVendor);
	ServiceLabel->SetText(bIsVendor ? WoRGameNames::GetMerchantTypeName(Vendor) : FText::GetEmpty());
	ShowRow(PortalShopButton, Here && Here->IsRunStartSpot());  // S-31
	ShowRow(UpgradeButton, Here && Here->IsRunStartSpot());		// S-69 (D-303)
	const bool bCanRevive = bOnClient ? bHostCanRevive : WoRRestSpot::CanReviveHere(World);
	const bool bVoteOpen = IsVoteOpen();
	ShowRow(ReviveButton, bCanRevive || bVoteOpen);
	// S-82: the row stays short so it keeps the row font (a long foe name shrank it); the side panel names the foe
	ReviveLabel->SetText(bVoteOpen ? LOCTEXT("ReviveVoteOpen", "Revive: vote open") : LOCTEXT("ReviveRow", "Revive"));
	FitRowLabel(ServiceLabel);
	FitRowLabel(ReviveLabel);
	ReviveBadge->SetText(bVoteOpen ? FText::GetEmpty()
								   : FText::Format(LOCTEXT("ReviveBadge", "{0} of {1}"), FText::AsNumber(GetRevivalNumber()),
												   FText::AsNumber(MiniBossRevival::MAX_REVIVALS)));
	ShowRow(InviteButton, World && !bOnClient);
	const UWoRHostHandOverSubsystem *HandOver = GI ? GI->GetSubsystem<UWoRHostHandOverSubsystem>() : nullptr;
	ShowRow(HandOverButton, HandOver && World && WoRHostSuccession::CanHandOverFrom(World->GetNetMode(), HandOver->GetKnownOrder().Num()));
	ShowRow(LeaveButton, bCanLeave);
	LeaveLabel->SetText(bOnClient ? LOCTEXT("LeaveSession", "Leave") : LOCTEXT("Extract", "Extract"));

	// Extract / Leave confirm: the leave text, the Earned / You get table for the host. (ER-65d, D-189)
	SetShown(ConfirmPanel, bConfirmingLeave);
	if (!bConfirmingLeave && YesNoBox && YesNoBox->IsOpen())
	{
		YesNoBox->Close();
	}
	ConfirmText->SetText(bOnClient ? LOCTEXT("LeaveSessionConfirm", "Leave your friends' run? You go back to your hub; this run's rewards stay with them.")
								   : WoRRestSpot::GetLeaveConfirmText());
	SetShown(PayoutTable, !bOnClient);
	const FRunPayout Earned = Run ? Run->GetRunEndPayoutIf(false) : FRunPayout();
	const FRunPayout YouGet = Run ? Run->GetRunEndPayoutIf(true) : FRunPayout();
	const int32 Values[] = {Earned.HubGold, YouGet.HubGold, Earned.GetDormantEssence(), YouGet.GetDormantEssence()};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Values) && PayoutValues.IsValidIndex(Index); ++Index)
	{
		PayoutValues[Index]->SetText(FText::AsNumber(Values[Index]));
	}

	const TArray<UButton *> Buttons = WoRMenuStyle::GatherButtons(WidgetTree);
	WoRMenuStyle::PaintRowPlates(Buttons, LitButton);
	for (UButton *Button : Buttons)
	{
		// Under the confirm the rows take no mouse clicks (keys already go to the Yes / No box).
		if (WoRMenuStyle::IsButtonShown(Button))
		{
			Button->SetVisibility(bConfirmingLeave ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);
		}
	}
	RefreshParty();
	RefreshSide();
}

void URestSpotWidget::RefreshParty()
{
	using namespace RestSpotStyle;
	const TArray<const FPartyMember *> Members = GatherMembers(GetGameInstance());
	for (int32 Index = 0; Index < MemberRows.Num(); ++Index)
	{
		const bool bShown = Members.IsValidIndex(Index);
		SetShown(MemberRows[Index], bShown);
		if (!bShown)
		{
			continue;
		}
		const WoRLevelDrops::FShownPools Pools = WoRLevelDrops::GetShownPools(GetWorld(), *Members[Index]);
		MemberNames[Index]->SetText(MemberName(GetWorld(), *Members[Index]));
		HPBars[Index]->SetPercent(Pools.MaxHP > 0 ? static_cast<float>(Pools.HP) / Pools.MaxHP : 0.0f);
		HPValues[Index]->SetText(FText::Format(LOCTEXT("Pool", "{0}/{1}"), FText::AsNumber(Pools.HP), FText::AsNumber(Pools.MaxHP)));
		EPBars[Index]->SetPercent(Pools.MaxEP > 0 ? static_cast<float>(Pools.EP) / Pools.MaxEP : 0.0f);
		EPValues[Index]->SetText(FText::Format(LOCTEXT("Pool", "{0}/{1}"), FText::AsNumber(Pools.EP), FText::AsNumber(Pools.MaxEP)));
	}
}

void URestSpotWidget::SetSideLines(const TArray<TPair<FText, FText>> &Lines, const TArray<FLinearColor> &Colors)
{
	for (int32 Index = 0; Index < SideLineRows.Num(); ++Index)
	{
		const bool bShown = Lines.IsValidIndex(Index);
		WoRMenuStyle::SetShown(SideLineRows[Index], bShown);
		SideLineLabels[Index]->SetText(bShown ? Lines[Index].Key : FText::GetEmpty());
		SideLineValues[Index]->SetText(bShown ? Lines[Index].Value : FText::GetEmpty());
		SideLineValues[Index]->SetColorAndOpacity(FSlateColor(Colors.IsValidIndex(Index) ? Colors[Index] : WoRMenuStyle::TextColor));
	}
}

void URestSpotWidget::RefreshSide()
{
	using namespace RestSpotStyle;
	const UWorld *World = GetWorld();
	const bool bOnClient = World && World->GetNetMode() == NM_Client;
	const ATrialRestSpot *Here = Spot.Get();
	const bool bVotePanel = IsLit(ReviveButton) && IsVoteOpen();
	// S-39 (BUILD.md §4): the Extract confirm stands over the rows alone, so it covers neither panel.
	SetShown(PartyPanel, !bVotePanel && !bConfirmingLeave);
	SetShown(SidePanel, !bConfirmingLeave);
	TArray<TPair<FText, FText>> Lines;
	TArray<FLinearColor> Colors;
	FText Heading;
	FText Body;
	FText Foot;
	FText Note;
	const FText ReviveMeaning = FText::Format(LOCTEXT("ReviveMeaning", "It comes back one tier stronger, its level drops at the higher tier (revival {0} of {1})."),
											  FText::AsNumber(GetRevivalNumber()), FText::AsNumber(MiniBossRevival::MAX_REVIVALS));  // ER-09c
	if (bVotePanel)
	{
		// §3: the revive vote. (Q-187e)
		const AWoRGameState *GameState = World->GetGameState<AWoRGameState>();
		const FReviveVote &Vote = GameState->GetReviveVote();
		Heading = FText::Format(LOCTEXT("VoteHeading", "Revive the {0}?"), GetReviveOpponent());
		Body = FText::Format(LOCTEXT("VoteBody", "{0}\nEveryone must agree."), ReviveMeaning);
		for (const int32 VoterId : Vote.VoterIds)
		{
			const TObjectPtr<APlayerState> *Voter = GameState->PlayerArray.FindByPredicate([VoterId](const APlayerState *Each) { return Each && Each->GetPlayerId() == VoterId; });
			const bool bYes = Vote.YesIds.Contains(VoterId);
			Lines.Add({Voter ? FText::FromString((*Voter)->GetPlayerName()) : FText::AsNumber(VoterId), bYes ? LOCTEXT("VotedYes", "Yes") : INVTEXT("…")});
			Colors.Add(bYes ? GoodColor : DimColor);
		}
		Foot = FText::Format(LOCTEXT("VoteCount", "{0} of {1} said yes"), FText::AsNumber(Vote.YesIds.Num()), FText::AsNumber(Vote.VoterIds.Num()));
	}
	else if (IsLit(LevelUpButton))
	{
		Heading = LOCTEXT("LevelUp", "Level up");
		Body = LOCTEXT("LevelUpBody", "Place the pillar points your party has banked.");
		for (const FPartyMember *Member : GatherMembers(GetGameInstance()))
		{
			const int32 Points = URunStateComponent::GetUnspentLevels(this, UPoolSubsystem::GetCharacterKey(*Member));
			Lines.Add({MemberName(World, *Member), Points > 0 ? FText::Format(LOCTEXT("Badge", "+{0}"), FText::AsNumber(Points)) : INVTEXT("—")});
			Colors.Add(Points > 0 ? CyanColor : OffColor);
		}
		// D-289: replaces the one awake shrine per run
		Note = !Here ? FText::GetEmpty()
			   : Here->IsMiniBossSpot() ? LOCTEXT("FreePoints", "Where a strong foe fell: the first rest here gives each member a free pillar point, placed under Level up.")
			   : Here->IsRunStartSpot() ? LOCTEXT("RunStartPoints", "The first rest here gives each member a free pillar point, and each can buy one more: under Level up.")
			   : bOnClient				? LOCTEXT("PointsSoldGuest", "Pillar points are sold here, at a high price. Only the host can buy for now.")
										: LOCTEXT("PointsSold", "Pillar points are sold here, at a high price: under Level up.");
	}
	else if (IsLit(InventoryButton))
	{
		Heading = LOCTEXT("Inventory", "Inventory");
		Body = LOCTEXT("InventoryBody", "Look at, use and give the party's items.");
	}
	else if (IsLit(ServiceButton))
	{
		Heading = ServiceLabel->GetText();
		Body = FText::Format(LOCTEXT("VendorBody", "Opens the {0}'s screen."), Heading);
	}
	else if (IsLit(PortalShopButton))
	{
		Heading = WoRGameNames::GetMerchantTypeName(EMerchantType::PortalShop);
		Body = LOCTEXT("PortalShopBody", "Buy starting equipment and items for this run, with the run's Prisms. What you buy goes to the inventory.");
	}
	else if (IsLit(UpgradeButton))
	{
		Heading = WoRGameNames::GetMerchantTypeName(EMerchantType::RunUpgrades);
		Body = LOCTEXT("UpgradeBody", "Upgrade any piece of gear or skill you own, or merge crystals, as in the hub and at its prices.");
	}
	else if (IsLit(ReviveButton))
	{
		Heading = FText::Format(LOCTEXT("ReviveLabel", "Revive the {0}"), GetReviveOpponent());
		Body = FText::Format(LOCTEXT("ReviveBody", "{0}\nEveryone outside a fight must agree."), ReviveMeaning);
	}
	else if (IsLit(InviteButton))
	{
		Heading = LOCTEXT("Invite", "Invite");
		Body = LOCTEXT("InviteBody", "Invite friends into this run; the party waits here.");
	}
	else if (IsLit(HandOverButton))
	{
		Heading = LOCTEXT("HandOver", "Hand over host");
		Body = LOCTEXT("HandOverBody", "Hand the run to the next player.");
	}
	else if (IsLit(LeaveButton))
	{
		Heading = LeaveLabel->GetText();
		Body = bOnClient ? LOCTEXT("LeaveBody", "Go back to your hub; this run's rewards stay with your friends.")
						 : LOCTEXT("ExtractBody", "Leave the trial now and keep half of what you earned.");
	}
	SideHeading->SetText(Heading);
	SideBody->SetText(Body);
	SetSideLines(Lines, Colors);
	SideFoot->SetText(Foot);
	SetShown(SideFoot, !Foot.IsEmpty());
	SideNote->SetText(Note);
	SetShown(SideNote, !Note.IsEmpty());
	const bool bMyTurn = IsMyVoteTurn();
	WoRKeyHints::SetHint(HintBar, bConfirmingLeave						  ? LOCTEXT("HintsConfirm", "{Arrows}  Yes / No        {Confirm}  Answer        {Back}  Stay")
								  : bVotePanel && bMyTurn				  ? LOCTEXT("HintsVote", "{Confirm}  Yes        {Toggle}  No        {Back}  Back")
								  : bVotePanel							  ? LOCTEXT("HintsVoted", "{Back}  Back")
																		  : LOCTEXT("Hints", "{Confirm}  Select        {Back}  Close"));
}

FReply URestSpotWidget::NativeOnPreviewKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (bConfirmingLeave && YesNoBox && YesNoBox->IsOpen())
	{
		if (!InKeyEvent.IsRepeat())
		{
			YesNoBox->HandleKey(Key);
		}
		return FReply::Handled();
	}
	if (WoRMenuStyle::IsToggleKey(Key) && IsMyVoteTurn())
	{
		if (!InKeyEvent.IsRepeat())
		{
			CastReviveVoteFor(GetOwningPlayer(), false);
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

void URestSpotWidget::SetHostRevive(bool bCanRevive, int32 RevivalNumber, const FText &OpponentName)
{
	bHostCanRevive = bCanRevive;
	HostRevivalNumber = RevivalNumber;
	HostOpponentName = OpponentName;
	Refresh();
}

void URestSpotWidget::HandleReviveClicked()
{
	// Q-187e
	if (IsVoteOpen())
	{
		if (IsMyVoteTurn())
		{
			CastReviveVoteFor(GetOwningPlayer(), true);
		}
		return;
	}
	UWorld *World = GetWorld();
	APlayerController *PC = GetOwningPlayer();
	AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
	if (World && World->GetNetMode() == NM_Client)
	{
		if (Player)
		{
			Player->ServerReviveMiniBoss();
		}
		Refresh();
		return;
	}
	AWoRGameState *GameState = World ? World->GetGameState<AWoRGameState>() : nullptr;
	if (!GameState || !Player)
	{
		CloseMenu();
		WoRRestSpot::ReviveMiniBoss(World);
		return;
	}
	if (GameState->StartReviveVote(Player) == EReviveVoteResult::Passed)
	{
		CloseMenu();
		return;
	}
	Refresh();
}

void URestSpotWidget::CastReviveVoteFor(APlayerController *PC, bool bYes)
{
	AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
	UWorld *World = PC ? PC->GetWorld() : nullptr;
	if (!Player || !World)
	{
		return;
	}
	if (World->GetNetMode() == NM_Client)
	{
		Player->ServerCastReviveVote(bYes);
	}
	else if (AWoRGameState *GameState = World->GetGameState<AWoRGameState>())
	{
		GameState->CastReviveVote(Player, bYes);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GTrialVoteCommand(
	TEXT("wor.Trial.Vote"),
	TEXT("B-187e: answer the mini-boss revive vote: wor.Trial.Vote yes | no (placeholder until the real screen)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
	{
		if (Args.Num() == 0 || (!Args[0].Equals(TEXT("yes"), ESearchCase::IgnoreCase) && !Args[0].Equals(TEXT("no"), ESearchCase::IgnoreCase)))
		{
			UE_LOG(LogWoR, Display, TEXT("[ReviveVote] usage: wor.Trial.Vote yes | no"));
			return;
		}
		URestSpotWidget::CastReviveVoteFor(World ? World->GetFirstPlayerController() : nullptr, Args[0].Equals(TEXT("yes"), ESearchCase::IgnoreCase));
	}));

FString URestSpotWidget::GetRestSpotWidgetString() const
{
	FString Shown;
	for (const UButton *Button : WoRMenuStyle::GatherButtons(WidgetTree))
	{
		Shown += WoRMenuStyle::IsButtonShown(Button) ? TEXT("#") : TEXT(".");
	}
	return FString::Printf(TEXT("[RestSpotMenu] rows %s lit %d | %s | %s | host revive: %s (%d) | revive row: %s"), *Shown, LitButton,
						   SideHeading ? *SideHeading->GetText().ToString() : TEXT("-"), bConfirmingLeave ? TEXT("confirming leave") : TEXT("menu"),
						   bHostCanRevive ? TEXT("yes") : TEXT("no"), HostRevivalNumber, *GetReviveRowText().ToString());
}

FText URestSpotWidget::GetReviveRowText() const
{
	const bool bShown = WoRMenuStyle::IsButtonShown(ReviveButton) && !IsVoteOpen();
	return bShown ? WoRRestSpot::MakeReviveRowText(GetReviveOpponent(), GetRevivalNumber()) : FText::GetEmpty();
}

void URestSpotWidget::HandleLevelUpClicked()
{
	APlayerController *PC = GetOwningPlayer();
	CloseMenu();
	ULevelDropWidget::Open(PC);  // D-156
}

void URestSpotWidget::HandleInventoryClicked()
{
	APlayerController *PC = GetOwningPlayer();
	const int32 InventoryRow = GetRowIndex(InventoryButton);
	CloseMenu();
	// S-29: the approved inventory screen (B-441, has Give); the old page only where no root layout exists.
	if (UInventoryScreenWidget::Open(PC))
	{
		ReturnHereAfterScreens(PC, InventoryRow);  // S-39: still at the spot, so Back comes here (S-44: to this row)
		return;
	}
	WoRRestSpot::StepAway(GetWorld());
	UInventoryWidget::Open(PC);
}

void URestSpotWidget::HandleServiceClicked()
{
	APlayerController *PC = GetOwningPlayer();
	const ATrialRestSpot *Here = Spot.Get();
	UGameInstance *GI = GetGameInstance();
	WoRRestSpot::StepAway(GetWorld());
	CloseMenu();
	EMerchantType Vendor = EMerchantType::Blacksmith;
	if (!PC || !Here || !WoRRestSpot::GetServiceVendor(Here->GetService(), Vendor))
	{
		return;
	}
	// ER-18
	UMerchantShopSubsystem *Shop = GI ? GI->GetSubsystem<UMerchantShopSubsystem>() : nullptr;
	if (UMerchantData *Stock = Here->GetServiceMerchant(); Stock && Shop)
	{
		Shop->OpenForMerchant(Stock, PC->GetPawn());
	}
	else
	{
		UVendorScreenWidget::Open(PC, Vendor);
	}
}

void URestSpotWidget::HandlePortalShopClicked()
{
	APlayerController *PC = GetOwningPlayer();
	WoRRestSpot::StepAway(GetWorld());
	CloseMenu();
	if (PC)
	{
		UVendorScreenWidget::Open(PC, EMerchantType::PortalShop);
	}
}

void URestSpotWidget::HandleUpgradeClicked()
{
	APlayerController *PC = GetOwningPlayer();
	WoRRestSpot::StepAway(GetWorld());
	CloseMenu();
	if (PC)
	{
		UVendorScreenWidget::Open(PC, EMerchantType::RunUpgrades);
	}
}

void URestSpotWidget::HandleLeaveClicked()
{
	if (!YesNoBox)
	{
		return;
	}
	bConfirmingLeave = true;
	// D-286: opens on No; the body above the box carries the question.
	YesNoBox->Ask(FText::GetEmpty(), [WeakThis = TWeakObjectPtr<URestSpotWidget>(this)](bool bYes)
	{
		URestSpotWidget *Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		Self->bConfirmingLeave = false;
		if (bYes)
		{
			Self->ConfirmLeave();
			return;
		}
		Self->Refresh();
	});
	Refresh();
}

void URestSpotWidget::ConfirmLeave()
{
	UWorld *World = GetWorld();
	APlayerController *PC = GetOwningPlayer();
	CloseMenu();
	// Q-187e
	if (World && World->GetNetMode() == NM_Client && PC)
	{
		UE_LOG(LogWoR, Log, TEXT("[RestSpot] A client leaves the session from the rest menu"));
		PC->ConsoleCommand(TEXT("disconnect"));
		return;
	}
	WoRRestSpot::LeaveRun(World);
}

void URestSpotWidget::HandleHandOverClicked()
{
	UWorld *World = GetWorld();
	UGameInstance *GI = GetGameInstance();
	UWoRHostHandOverSubsystem *HandOver = GI ? GI->GetSubsystem<UWoRHostHandOverSubsystem>() : nullptr;
	APlayerController *PC = GetOwningPlayer();
	CloseMenu();
	if (!UHandOverConfirmWidget::Open(PC) && HandOver)
	{
		HandOver->BeginPlannedHandOver(World);
	}
}

void URestSpotWidget::HandleInviteClicked()
{
	APlayerController *PC = GetOwningPlayer();
	const int32 InviteRow = GetRowIndex(InviteButton);
	CloseMenu();
	if (UInviteScreenWidget::Open(PC))
	{
		ReturnHereAfterScreens(PC, InviteRow);  // S-39, S-44
		return;
	}
	UInviteWidget::Open(PC);
}

void URestSpotWidget::ReturnHereAfterScreens(APlayerController *PC, int32 LitRow, int32 TicksLeft)
{
	const AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (Root && !Root->HasActiveScreen() && TicksLeft > 0)
	{
		// The stack shows a pushed screen only after its transition, so wait for it before asking to be told when all close.
		PC->GetWorldTimerManager().SetTimerForNextTick([WeakPC = TWeakObjectPtr<APlayerController>(PC), LitRow, TicksLeft]()
		{
			if (APlayerController *Again = WeakPC.Get())
			{
				ReturnHereAfterScreens(Again, LitRow, TicksLeft - 1);
			}
		});
		return;
	}
	if (!Root || !Root->HasActiveScreen())
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[RestSpot] No screen showed after the rest menu: no way back, so the party steps away from the spot"));
		WoRRestSpot::StepAway(PC ? PC->GetWorld() : nullptr);
		return;
	}
	// shortcut: a later RunWhenAllClosed (pause menu, hand-over) replaces this one, and the party stays at the spot until it rests or leaves; queue the waiters if that ever matters.
	Root->RunWhenAllClosed([WeakPC = TWeakObjectPtr<APlayerController>(PC), LitRow]()
	{
		APlayerController *Back = WeakPC.Get();
		const UGameInstance *GI = Back ? Back->GetGameInstance() : nullptr;
		const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
		if (Run && Run->IsAtRestSpot())
		{
			UE_LOG(LogWoRUI, Log, TEXT("[RestSpot] The screen opened from the rest menu closed: back to the rest menu (S-39)"));
			Open(Back, LitRow);
		}
	});
}

int32 URestSpotWidget::FitRowLabelFontSize(TFunctionRef<float(int32 FontSize)> WidthAtSize, float Width)
{
	int32 Size = WoRMenuStyle::RowFontSize;
	while (Size > ROW_LABEL_MIN_FONT_SIZE && WidthAtSize(Size) > Width)
	{
		--Size;
	}
	return Size;
}

int32 URestSpotWidget::GetRowIndex(const UButton *Row) const
{
	return WoRMenuStyle::GatherButtons(WidgetTree).IndexOfByKey(Row);
}

FText URestSpotWidget::GetSubtitle() const
{
	return SubtitleText ? SubtitleText->GetText() : FText::GetEmpty();
}

FText URestSpotWidget::GetSpotKindName(const ATrialRestSpot *Spot)
{
	if (!Spot)
	{
		return FText::GetEmpty();
	}
	const FText Service = WoRGameNames::GetRestServiceName(Spot->GetService());
	if (!Service.IsEmpty())
	{
		return Service;
	}
	if (Spot->IsMiniBossSpot())
	{
		// Q-450: the opponent's name, never its rank.
		return Spot->GetOpponentName().IsEmpty() ? LOCTEXT("KindFoe", "A foe's spot") : Spot->GetOpponentName();
	}
	return Spot->IsRunStartSpot() ? LOCTEXT("KindEntrance", "Entrance") : LOCTEXT("KindWild", "In the wild");  // ER-09c3
}

void URestSpotWidget::Close()
{
	WoRRestSpot::StepAway(GetWorld());
	CloseMenu();
}

void URestSpotWidget::CloseMenu()
{
	if (APlayerController *PC = GetOwningPlayer())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
	RemoveFromParent();
}

#undef LOCTEXT_NAMESPACE
