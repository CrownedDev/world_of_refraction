
#include "UI/Hub/RestSpotWidget.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Player/WoRGameState.h"

#include "Player/WoRPlayerState.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Trial/RunRewards.h"
#include "Trial/TrialRestSpot.h"
#include "Trial/TrialRunSubsystem.h"
#include "Online/HostSuccession.h"
#include "UI/Coop/HandOverConfirmWidget.h"
#include "UI/Coop/InviteScreenWidget.h"
#include "UI/Hub/InventoryWidget.h"
#include "UI/Hub/LevelDropWidget.h"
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
	// TODO: style pass (placeholder until the CommonUI screens).
	const FLinearColor OverlayColor(0.0f, 0.0f, 0.0f, 0.7f);
	constexpr int32 FontSize = 22;
	constexpr float RowPadding = 6.0f;
	constexpr int32 ZOrder = 50;

	UTextBlock *AddText(UWidgetTree *Tree, UVerticalBox *Box)
	{
		UTextBlock *Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FontSize;
		Text->SetFont(Font);
		Text->SetAutoWrapText(true);
		if (UVerticalBoxSlot *BoxSlot = Box->AddChildToVerticalBox(Text))
		{
			BoxSlot->SetPadding(FMargin(RowPadding));
		}
		return Text;
	}

	UButton *AddButton(UWidgetTree *Tree, UVerticalBox *Box, const FText &Label)
	{
		UButton *Button = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock *Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FontSize;
		Text->SetFont(Font);
		Text->SetText(Label);
		Button->AddChild(Text);
		if (UVerticalBoxSlot *BoxSlot = Box->AddChildToVerticalBox(Button))
		{
			BoxSlot->SetPadding(FMargin(RowPadding));
		}
		return Button;
	}
}

URestSpotWidget *URestSpotWidget::Open(APlayerController *PC)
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
	Widget->AddToViewport(RestSpotStyle::ZOrder);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Widget->TakeWidget());
	PC->SetInputMode(InputMode);
	PC->SetShowMouseCursor(true);
	WoRMenuStyle::PaintButtonList(WoRMenuStyle::GatherButtons(Widget->WidgetTree), Widget->LitButton);  // S-25: focus on the lit row
	return Widget;
}

TSharedRef<SWidget> URestSpotWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder *Overlay = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Overlay"));
		Overlay->SetBrushColor(RestSpotStyle::OverlayColor);
		Overlay->SetHorizontalAlignment(HAlign_Center);
		Overlay->SetVerticalAlignment(VAlign_Center);
		WidgetTree->RootWidget = Overlay;

		UVerticalBox *Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Rows"));
		Overlay->SetContent(Box);

		RestSpotStyle::AddText(WidgetTree, Box)->SetText(LOCTEXT("Rested", "The party is restored."));
		ServiceText = RestSpotStyle::AddText(WidgetTree, Box);
		PayoutText = RestSpotStyle::AddText(WidgetTree, Box);
		UButton *LevelUpButton = RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("LevelUp", "Level up"));
		LevelUpButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleLevelUpClicked);
		// TODO: a server RPC so a client places its own pillar levels at the host's rest spot.
		const bool bMenuOnClient = GetWorld() && GetWorld()->GetNetMode() == NM_Client;
		LevelUpButton->SetVisibility(bMenuOnClient ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("Inventory", "Inventory"))
			->OnClicked.AddDynamic(this, &URestSpotWidget::HandleInventoryClicked);
		// D-214
		ServiceButton = RestSpotStyle::AddButton(WidgetTree, Box, FText::GetEmpty());
		ServiceButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleServiceClicked);
		ReviveButton = RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("Revive", "Revive"));
		ReviveButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleReviveClicked);
		ReviveLabel = Cast<UTextBlock>(ReviveButton->GetChildAt(0));
		VoteText = RestSpotStyle::AddText(WidgetTree, Box);
		VoteYesButton = RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("VoteYes", "Yes"));
		VoteYesButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleVoteYesClicked);
		VoteNoButton = RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("VoteNo", "No"));
		VoteNoButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleVoteNoClicked);
		HandOverButton = RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("HandOver", "Hand over host"));
		HandOverButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleHandOverClicked);
		InviteButton = RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("Invite", "Invite"));
		InviteButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleInviteClicked);
		LeaveButton = RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("Extract", "Extract"));  // D-186
		LeaveButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleLeaveClicked);
		ConfirmText = RestSpotStyle::AddText(WidgetTree, Box);
		ConfirmButton = RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("ConfirmLeave", "Leave"));
		ConfirmButton->OnClicked.AddDynamic(this, &URestSpotWidget::HandleConfirmLeaveClicked);
		RestSpotStyle::AddButton(WidgetTree, Box, LOCTEXT("Close", "Close"))->OnClicked.AddDynamic(this, &URestSpotWidget::HandleCloseClicked);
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
	Refresh();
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
	Refresh();
}

void URestSpotWidget::HandleVoteYesClicked()
{
	URestSpotWidget::CastReviveVoteFor(GetOwningPlayer(), true);
}

void URestSpotWidget::HandleVoteNoClicked()
{
	URestSpotWidget::CastReviveVoteFor(GetOwningPlayer(), false);
}

void URestSpotWidget::Refresh()
{
	const UGameInstance *GI = GetGameInstance();
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	// Q-187e
	const bool bOnClient = GetWorld() && GetWorld()->GetNetMode() == NM_Client;
	// D-186
	const bool bCanLeave = bOnClient || WoRRestSpot::CanExtractHere(GetWorld());
	if (!bCanLeave)
	{
		bConfirmingLeave = false;
	}
	// D-214
	const ATrialRestSpot *Here = Spot.Get();
	const ERestService Service = Here ? Here->GetService() : ERestService::None;
	if (ServiceText)
	{
		// D-289: replaces the one awake shrine per run
		const FText Line = !Here ? FText::GetEmpty()
						   : Here->IsMiniBossSpot() ? LOCTEXT("FreePoints", "Where a mini-boss fell: the first rest here gives each member a free pillar point, placed under Level up.")
						   : Here->IsRunStartSpot() ? LOCTEXT("RunStartPoints", "The first rest here gives each member a free pillar point, and each can buy one more: under Level up.")
						   : bOnClient ? LOCTEXT("PointsSoldGuest", "Pillar points are sold here, at a high price. Only the host can buy for now.")
									   : LOCTEXT("PointsSold", "Pillar points are sold here, at a high price: under Level up.");
		ServiceText->SetText(Line);
		ServiceText->SetVisibility(Line.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (ServiceButton)
	{
		// D-178
		EMerchantType Vendor = EMerchantType::Blacksmith;
		const bool bIsVendor = WoRRestSpot::GetServiceVendor(Service, Vendor);
		ServiceButton->SetVisibility(bIsVendor ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (UTextBlock *ServiceLabel = bIsVendor ? Cast<UTextBlock>(ServiceButton->GetChildAt(0)) : nullptr)
		{
			ServiceLabel->SetText(WoRGameNames::GetMerchantTypeName(Vendor));
		}
	}
	if (UTextBlock *LeaveLabel = LeaveButton ? Cast<UTextBlock>(LeaveButton->GetChildAt(0)) : nullptr)
	{
		LeaveLabel->SetText(bOnClient ? LOCTEXT("LeaveSession", "Leave") : LOCTEXT("Extract", "Extract"));
	}
	if (LeaveButton)
	{
		LeaveButton->SetVisibility(bCanLeave ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (PayoutText)
	{
		PayoutText->SetVisibility(bOnClient || !bCanLeave ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		const FRunPayout Earned = Run ? Run->GetRunEndPayout() : FRunPayout();
		PayoutText->SetText(FText::Format(LOCTEXT("EarnedDormant", "Earned so far: {0} Gold, {1} Dormant Essence (leaving now pays {2}%)."),
										  FText::AsNumber(Earned.HubGold), FText::AsNumber(Earned.GetDormantEssence()),
										  FText::AsNumber(FMath::RoundToInt(RunRewards::LEAVE_EARLY_SHARE * 100.0f))));
	}
	if (ConfirmText)
	{
		const FText Confirm = bOnClient ? LOCTEXT("LeaveSessionConfirm", "Leave your friends' run? You go back to your hub; this run's rewards stay with them.")
										: WoRRestSpot::GetLeaveConfirmText();
		ConfirmText->SetText(bConfirmingLeave ? Confirm : FText::GetEmpty());
	}
	if (ConfirmButton)
	{
		ConfirmButton->SetVisibility(bConfirmingLeave ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (HandOverButton)
	{
		const UWoRHostHandOverSubsystem *HandOver = GI ? GI->GetSubsystem<UWoRHostHandOverSubsystem>() : nullptr;
		const UWorld *World = GetWorld();
		const bool bCanHandOver = HandOver && World && WoRHostSuccession::CanHandOverFrom(World->GetNetMode(), HandOver->GetKnownOrder().Num());
		HandOverButton->SetVisibility(bCanHandOver ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (InviteButton)
	{
		const UWorld *World = GetWorld();
		InviteButton->SetVisibility(World && World->GetNetMode() != NM_Client ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	const bool bCanRevive = bOnClient ? bHostCanRevive : WoRRestSpot::CanReviveHere(GetWorld());
	// Q-187e
	const AWoRGameState *GameState = GetWorld() ? GetWorld()->GetGameState<AWoRGameState>() : nullptr;
	const FReviveVote *Vote = GameState ? &GameState->GetReviveVote() : nullptr;
	const APlayerState *Me = GetOwningPlayer() ? GetOwningPlayer()->PlayerState.Get() : nullptr;
	const bool bVoteOpen = Vote && Vote->bOpen;
	const bool bMyTurn = bVoteOpen && Me && ReviveVote::IsWaitingFor(*Vote, Me->GetPlayerId());
	if (ReviveButton)
	{
		ReviveButton->SetVisibility(bCanRevive && !bVoteOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (VoteText)
	{
		VoteText->SetVisibility(bVoteOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (bVoteOpen)
		{
			VoteText->SetText(FText::Format(LOCTEXT("VoteLine", "Revive vote: {0} of {1} said yes (everyone outside a fight must agree)"),
											FText::AsNumber(Vote->YesIds.Num()), FText::AsNumber(Vote->VoterIds.Num())));
		}
	}
	for (UButton *Answer : {VoteYesButton.Get(), VoteNoButton.Get()})
	{
		if (Answer)
		{
			Answer->SetVisibility(bMyTurn ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
	}
	const int32 RevivalNumber = bOnClient ? HostRevivalNumber : WoRRestSpot::GetNextRevivalNumber(GetWorld());
	if (ReviveLabel && bCanRevive)
	{
		// Q-450, D-187
		const FText Opponent = bOnClient ? HostOpponentName : WoRRestSpot::GetReviveOpponentName(GetWorld());
		ReviveLabel->SetText(WoRRestSpot::MakeReviveRowText(Opponent, RevivalNumber));
	}
	WoRMenuStyle::PaintButtonList(WoRMenuStyle::GatherButtons(WidgetTree), LitButton);
}

FReply URestSpotWidget::NativeOnPreviewKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	if (WoRMenuStyle::HandleButtonListKey(WoRMenuStyle::GatherButtons(WidgetTree), LitButton, InKeyEvent.GetKey(), InKeyEvent.IsRepeat()))
	{
		return FReply::Handled();
	}
	if (WoRMenuStyle::IsBackKey(InKeyEvent.GetKey()) && !InKeyEvent.IsRepeat())
	{
		if (bConfirmingLeave)
		{
			bConfirmingLeave = false;  // Back first takes back the leave question
			Refresh();
			return FReply::Handled();
		}
		HandleCloseClicked();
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
	return FString::Printf(TEXT("[RestSpotMenu] %s | %s | host revive: %s (%d) | revive row: %s"), PayoutText ? *PayoutText->GetText().ToString() : TEXT("-"),
						   bConfirmingLeave ? TEXT("confirming leave") : TEXT("menu"), bHostCanRevive ? TEXT("yes") : TEXT("no"), HostRevivalNumber,
						   *GetReviveRowText().ToString());
}

FText URestSpotWidget::GetReviveRowText() const
{
	const bool bShown = ReviveButton && ReviveButton->GetVisibility() == ESlateVisibility::Visible;
	return bShown && ReviveLabel ? ReviveLabel->GetText() : FText::GetEmpty();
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
	WoRRestSpot::StepAway(GetWorld());
	CloseMenu();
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

void URestSpotWidget::HandleLeaveClicked()
{
	bConfirmingLeave = true;
	Refresh();
}

void URestSpotWidget::HandleConfirmLeaveClicked()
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
	CloseMenu();
	if (!UInviteScreenWidget::Open(PC))
	{
		UInviteWidget::Open(PC);
	}
}

void URestSpotWidget::HandleCloseClicked()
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
