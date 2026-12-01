// D-289

#include "UI/Hub/PortalShopWidget.h"

#include "Algo/Count.h"
#include "Character/CharacterData.h"
#include "Components/Border.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/CurrencyWallet.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/EquipmentDataBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hub/PortalShop.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Player/WoRHubController.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/LevelDropPlacement.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/Menus/YesNoBox.h"
#include "UI/WoRKeyHintText.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRPortalShop"

namespace PortalShopStyle
{
	// TODO: Crown's look pass (placeholder, built unseen).
	using namespace WoRMenuStyle;
	constexpr float CardWidth = 860.0f;
	constexpr float CardPadding = 54.0f;
	constexpr float RowPadding = 10.0f;
	constexpr EWorldPillar Pillars[] = {EWorldPillar::Mind, EWorldPillar::Body, EWorldPillar::Spirit};
	constexpr int32 PillarRows = UE_ARRAY_COUNT(Pillars);
}

namespace
{
	UTrialRunSubsystem *FindRun(const UObject *Context)
	{
		const UWorld *World = Context ? Context->GetWorld() : nullptr;
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	}
}

UPortalShopWidget::UPortalShopWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

UPortalShopWidget *UPortalShopWidget::Open(APlayerController *PC)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[PortalShop] Not opened: no AWoRHubController with a root layout"));
		return nullptr;
	}
	UPortalShopWidget *Screen = Cast<UPortalShopWidget>(Root->PushToMenu(UPortalShopWidget::StaticClass()));
	UE_CLOG(Screen, LogWoRUI, Log, TEXT("[PortalShop] Opened"));
	return Screen;
}

TArray<const FPartyMember *> UPortalShopWidget::GetMembers() const
{
	TArray<const FPartyMember *> Members;
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *Session = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	if (const UParty *Party = Session ? Session->GetLocalParty() : nullptr)
	{
		for (const FPartyMember &Each : Party->Members)
		{
			if (Each.CharacterData && !Each.bRunOnly)
			{
				Members.Add(&Each);
			}
		}
	}
	return Members;
}

UCurrencyComponent *UPortalShopWidget::GetWallet() const
{
	return CurrencyWallet::FindFor(GetOwningPlayerPawn() ? static_cast<const AActor *>(GetOwningPlayerPawn()) : GetOwningPlayer());
}

void UPortalShopWidget::MoveRow(int32 Delta)
{
	const int32 Count = RowFrames.Num();
	if (Count > 0)
	{
		Row = (Row + Delta + Count) % Count;
		Refresh();
	}
}

void UPortalShopWidget::MoveMember(int32 Delta)
{
	const int32 Count = GetMembers().Num();
	if (Count > 0)
	{
		Member = (Member + Delta + Count) % Count;
		Row = 0;  // S-19: a new hero starts at the first row
		Message = FText::GetEmpty();
		Refresh();
	}
}

void UPortalShopWidget::AskToBuy()
{
	using namespace PortalShopStyle;
	const TArray<const FPartyMember *> Members = GetMembers();
	const UTrialRunSubsystem *Run = FindRun(this);
	if (!Run || !Members.IsValidIndex(Member) || !RowFrames.IsValidIndex(Row))
	{
		return;
	}
	const FText Name = FText::FromString(Members[Member]->CharacterData->Name);
	const FText Gold = WoRGameNames::GetCurrencyName(PortalShopRules::PRICE_CURRENCY);
	const FText Question = Row < PillarRows
							   ? FText::Format(LOCTEXT("AskPoint", "Buy {0} +1 {1} for the next run, for {2} {3}?"), Name, WoRLevelDrops::GetPillarName(Pillars[Row]),
											   FText::AsNumber(WoRPortalShop::GetPointPrice(*Run, UPoolSubsystem::GetCharacterKey(*Members[Member]))), Gold)
							   : FText::Format(LOCTEXT("AskGear", "Buy {0} {1} for the next run, for {2} {3}?"), Name,
											   FText::FromString(Gear[Row - PillarRows]->GetDisplayName()), FText::AsNumber(PortalShopRules::GEAR_PRICE), Gold);
	const int32 BuyRow = Row, BuyMember = Member;
	YesNoBox->Ask(Question, [WeakThis = TWeakObjectPtr<UPortalShopWidget>(this), BuyRow, BuyMember](bool bYes)
	{
		if (UPortalShopWidget *Screen = WeakThis.Get())
		{
			if (bYes)
			{
				Screen->Buy(BuyRow, BuyMember);
			}
			Screen->Refresh();
		}
	});
}

void UPortalShopWidget::Buy(int32 BuyRow, int32 BuyMember)
{
	using namespace PortalShopStyle;
	const TArray<const FPartyMember *> Members = GetMembers();
	UTrialRunSubsystem *Run = FindRun(this);
	if (!Run || !Members.IsValidIndex(BuyMember))
	{
		return;
	}
	const FPartyMember &Buyer = *Members[BuyMember];
	const FText Refusal = BuyRow < PillarRows ? WoRPortalShop::TryBuyPoint(*Run, Buyer, Pillars[BuyRow], GetWallet())
											  : WoRPortalShop::TryBuyGear(*Run, Buyer, Gear.IsValidIndex(BuyRow - PillarRows) ? Gear[BuyRow - PillarRows].Get() : nullptr, GetWallet());
	Message = Refusal.IsEmpty() ? LOCTEXT("Bought", "Bought. It lasts the next run only.") : Refusal;
}

TSharedRef<SWidget> UPortalShopWidget::RebuildWidget()
{
	using namespace PortalShopStyle;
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
		Title->SetText(LOCTEXT("Title", "Portal Shop"));
		AddToColumn(Column, Title)->SetHorizontalAlignment(HAlign_Center);
		GoldText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(Column, GoldText, FMargin(0.0f, LineGap, 0.0f, 0.0f))->SetHorizontalAlignment(HAlign_Center);
		MemberText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(Column, MemberText, FMargin(0.0f, LineGap, 0.0f, 0.0f))->SetHorizontalAlignment(HAlign_Center);
		MessageText = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(Column, MessageText, FMargin(0.0f, LineGap, 0.0f, SectionGap));
		YesNoBox = CreateWidget<UWoRYesNoBox>(this, UWoRYesNoBox::StaticClass());
		AddToColumn(Column, YesNoBox, FMargin(0.0f, 0.0f, 0.0f, SectionGap));

		RowList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		AddToColumn(Column, RowList)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		const UTrialRunSubsystem *Run = FindRun(this);
		const TArray<UEquipmentDataBase *> ForSale = Run ? WoRPortalShop::GetGearForSale(*Run) : TArray<UEquipmentDataBase *>();
		Gear.Append(ForSale);
		for (int32 Index = 0; Index < PillarRows + Gear.Num(); ++Index)
		{
			UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Frame->SetBrushColor(PlateColor);
			Frame->SetPadding(FMargin(RowPadding));
			UTextBlock *Label = MakeWrappedText(WidgetTree, RowFontSize, TextColor);
			Frame->SetContent(Label);
			RowFrames.Add(Frame);
			RowTexts.Add(Label);
			if (UScrollBoxSlot *RowSlot = Cast<UScrollBoxSlot>(RowList->AddChild(Frame)))
			{
				RowSlot->SetPadding(FMargin(0.0f, LineGap, 0.0f, 0.0f));
			}
		}

		UVerticalBoxSlot *CardSlot = AddToColumn(Main, MakeSized(WidgetTree, CardWidth, 0.0f, Panel));
		CardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CardSlot->SetHorizontalAlignment(HAlign_Center);
		CardSlot->SetVerticalAlignment(VAlign_Center);
		UTextBlock *Hints = MakeHintBar(WidgetTree);
		WoRKeyHints::SetHint(Hints, LOCTEXT("Hints", "Left / Right  Member        Up / Down  Row        {Confirm}  Buy        {Back}  Back"));
		AddToColumn(Main, Hints)->SetHorizontalAlignment(HAlign_Right);
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	Refresh();
	return Built;
}

UWidget *UPortalShopWidget::NativeGetDesiredFocusTarget() const
{
	return const_cast<UPortalShopWidget *>(this);
}

void UPortalShopWidget::Refresh()
{
	using namespace PortalShopStyle;
	if (!GoldText)
	{
		return;
	}
	const UTrialRunSubsystem *Run = FindRun(this);
	const UCurrencyComponent *Wallet = GetWallet();
	const FText Gold = WoRGameNames::GetCurrencyName(PortalShopRules::PRICE_CURRENCY);
	GoldText->SetText(FText::Format(LOCTEXT("Gold", "{0}: {1}"), Gold, FText::AsNumber(Wallet ? Wallet->GetBalance(PortalShopRules::PRICE_CURRENCY) : 0)));
	const TArray<const FPartyMember *> Members = GetMembers();
	Member = Members.IsEmpty() ? 0 : FMath::Clamp(Member, 0, Members.Num() - 1);
	const FPartyMember *Buyer = Members.IsValidIndex(Member) ? Members[Member] : nullptr;
	const FName Key = Buyer ? UPoolSubsystem::GetCharacterKey(*Buyer) : NAME_None;
	const FPortalBuys *Buys = Run && Buyer ? Run->GetPortalBuys(Key) : nullptr;
	MemberText->SetText(Buyer ? FText::Format(LOCTEXT("Member", "For {0}  ({1} of {2})"), FText::FromString(Buyer->CharacterData->Name),
											  FText::AsNumber(Member + 1), FText::AsNumber(Members.Num()))
							  : LOCTEXT("NoMembers", "No party members"));
	MessageText->SetText(!Message.IsEmpty() ? Message : LOCTEXT("Note", "Everything here lasts the next run only; every run starts at 1 / 1 / 1."));
	const int32 PointPrice = Run && Buyer ? WoRPortalShop::GetPointPrice(*Run, Key) : 0;
	for (int32 Index = 0; Index < RowFrames.Num(); ++Index)
	{
		FText Line;
		if (Index < PillarRows)
		{
			Line = FText::Format(LOCTEXT("PointRow", "+1 {0}  (bought: {1})    [{2} {3}]"), WoRLevelDrops::GetPillarName(Pillars[Index]),
								 FText::AsNumber(Buys ? Buys->Get(Pillars[Index]) : 0), FText::AsNumber(PointPrice), Gold);
		}
		else if (Gear.IsValidIndex(Index - PillarRows) && Gear[Index - PillarRows])
		{
			const UEquipmentDataBase *Piece = Gear[Index - PillarRows];
			const int32 Owned = Buys ? Algo::Count(Buys->Gear, Piece) : 0;
			Line = FText::Format(LOCTEXT("GearRow", "{0}  (bought: {1})    [{2} {3}]"), FText::FromString(Piece->GetDisplayName()), FText::AsNumber(Owned),
								 FText::AsNumber(PortalShopRules::GEAR_PRICE), Gold);
		}
		RowTexts[Index]->SetText(Line);
		RowFrames[Index]->SetBrushColor(Index == Row ? FocusColor : PlateColor);
	}
	if (RowList && RowFrames.IsValidIndex(Row))
	{
		RowList->ScrollWidgetIntoView(RowFrames[Row], /*AnimateScroll=*/false);
	}
}

FReply UPortalShopWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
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
	if (IsUpKey(Key) || IsDownKey(Key))
	{
		MoveRow(IsDownKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsLeftKey(Key) || IsRightKey(Key))
	{
		MoveMember(IsRightKey(Key) ? 1 : -1);
		return FReply::Handled();
	}
	if (IsConfirmKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			AskToBuy();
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

static FAutoConsoleCommandWithWorld GPortalShopOpenCommand(
	TEXT("wor.PortalShop.Open"),
	TEXT("D-289: open the portal shop's page (Left / Right member, Up / Down row, Confirm buys after a Yes / No). Hub only, outside a run."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		if (!UPortalShopWidget::Open(World ? World->GetFirstPlayerController() : nullptr))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[PortalShop] wor.PortalShop.Open: not opened (use a level with a hub controller)"));
		}
	}));

static FAutoConsoleCommandWithWorld GPortalShopPrintCommand(
	TEXT("wor.PortalShop.Print"),
	TEXT("D-289: what the portal shop sells and what each member has bought for the next run."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
		UE_LOG(LogWoR, Display, TEXT("%s"), Run ? *WoRPortalShop::GetPortalShopString(*Run) : TEXT("[PortalShop] no game instance"));
	}));

#undef LOCTEXT_NAMESPACE
