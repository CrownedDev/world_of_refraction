// D-288

#include "UI/Hub/VoidMarketWidget.h"

#include "Components/Border.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/CurrencyWallet.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hub/VoidMarketData.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Player/WoRHubController.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/Menus/YesNoBox.h"
#include "UI/WoRKeyHintText.h"
#include "UI/WoRRootLayout.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRVoidMarket"

namespace VoidMarketStyle
{
	// TODO: Crown's look pass (placeholder, built unseen).
	using namespace WoRMenuStyle;
	constexpr float CardWidth = 860.0f;
	constexpr float CardPadding = 54.0f;
	constexpr float RowPadding = 10.0f;
	// D-159: hub Gold is ECurrencyType::Prisms in code.
	constexpr ECurrencyType HubGold = ECurrencyType::Prisms;
}

UVoidMarketWidget::UVoidMarketWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	SetIsFocusable(true);
}

UVoidMarketWidget *UVoidMarketWidget::Open(APlayerController *PC)
{
	AWoRHubController *Hub = Cast<AWoRHubController>(PC);
	UWoRRootLayout *Root = Hub ? Hub->GetRootLayout() : nullptr;
	if (!Root)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[VoidMarket] Not opened: no AWoRHubController with a root layout"));
		return nullptr;
	}
	UVoidMarketWidget *Screen = Cast<UVoidMarketWidget>(Root->PushToMenu(UVoidMarketWidget::StaticClass()));
	UE_CLOG(Screen, LogWoRUI, Log, TEXT("[VoidMarket] Opened"));
	return Screen;
}

TArray<FText> UVoidMarketWidget::GetRowLines(const UVoidMarketSubsystem &Market, const UCurrencyComponent *Wallet)
{
	TArray<FText> Lines;
	const UVoidMarketData *Data = Market.GetData();
	for (const FVoidMarketUpgrade &Upgrade : Data ? Data->Upgrades : TArray<FVoidMarketUpgrade>())
	{
		const EVoidBuyResult Result = Market.CanBuy(Upgrade.Id, Wallet);
		const FText Price = FText::Format(LOCTEXT("Price", "{0} {1}"), FText::AsNumber(Upgrade.Cost), WoRGameNames::GetCurrencyName(VoidMarketStyle::HubGold));
		// S-81: a row you can't buy yet still shows its price
		const bool bPriced = Result == EVoidBuyResult::NotEnough || Result == EVoidBuyResult::NeedsFirst;
		const FText State = Result == EVoidBuyResult::Ok ? FText::Format(LOCTEXT("Buy", "Buy ({0})"), Price)
							: bPriced					 ? FText::Format(LOCTEXT("PriceAndRefusal", "{0} · {1}"), Price, Market.GetRefusalText(Result, Upgrade.Id))
														 : Market.GetRefusalText(Result, Upgrade.Id);
		Lines.Add(FText::Format(LOCTEXT("Row", "{0}: {1}    [{2}]"), Upgrade.Name, Upgrade.Description, State));
	}
	return Lines;
}

UCurrencyComponent *UVoidMarketWidget::GetWallet() const
{
	return CurrencyWallet::FindFor(GetOwningPlayerPawn() ? static_cast<const AActor *>(GetOwningPlayerPawn()) : GetOwningPlayer());
}

void UVoidMarketWidget::MoveRow(int32 Delta)
{
	const int32 Count = RowFrames.Num();
	if (Count > 0)
	{
		Row = (Row + Delta + Count) % Count;
		Refresh();
	}
}

void UVoidMarketWidget::AskToBuy()
{
	const UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(this);
	const UVoidMarketData *Data = Market ? Market->GetData() : nullptr;
	if (!Data || !Data->Upgrades.IsValidIndex(Row))
	{
		return;
	}
	const FVoidMarketUpgrade &Upgrade = Data->Upgrades[Row];
	const EVoidBuyResult Result = Market->CanBuy(Upgrade.Id, GetWallet());
	if (Result != EVoidBuyResult::Ok)
	{
		Message = Market->GetRefusalText(Result, Upgrade.Id);
		Refresh();
		return;
	}
	const FName Id = Upgrade.Id;
	const FText Question = FText::Format(LOCTEXT("Ask", "Buy {0} for {1} {2}? It is kept for good."), Upgrade.Name, FText::AsNumber(Upgrade.Cost),
										 WoRGameNames::GetCurrencyName(VoidMarketStyle::HubGold));
	YesNoBox->Ask(Question, [WeakThis = TWeakObjectPtr<UVoidMarketWidget>(this), Id](bool bYes)
	{
		if (UVoidMarketWidget *Screen = WeakThis.Get())
		{
			if (bYes)
			{
				Screen->Buy(Id);
			}
			Screen->Refresh();
		}
	});
}

void UVoidMarketWidget::Buy(FName Id)
{
	UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(this);
	const EVoidBuyResult Result = Market ? Market->Buy(Id, GetWallet()) : EVoidBuyResult::Unknown;
	const FVoidMarketUpgrade *Upgrade = Market && Market->GetData() ? Market->GetData()->Find(Id) : nullptr;
	Message = Result == EVoidBuyResult::Ok ? FText::Format(LOCTEXT("Bought", "Bought {0}."), Upgrade ? Upgrade->Name : FText::FromName(Id))
										   : (Market ? Market->GetRefusalText(Result, Id) : FText::GetEmpty());
}

TSharedRef<SWidget> UVoidMarketWidget::RebuildWidget()
{
	using namespace VoidMarketStyle;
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
		Title->SetText(LOCTEXT("Title", "Void Market"));
		AddToColumn(Column, Title)->SetHorizontalAlignment(HAlign_Center);
		GoldText = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(Column, GoldText, FMargin(0.0f, LineGap, 0.0f, 0.0f))->SetHorizontalAlignment(HAlign_Center);
		MessageText = MakeWrappedText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(Column, MessageText, FMargin(0.0f, LineGap, 0.0f, SectionGap));
		YesNoBox = CreateWidget<UWoRYesNoBox>(this, UWoRYesNoBox::StaticClass());
		AddToColumn(Column, YesNoBox, FMargin(0.0f, 0.0f, 0.0f, SectionGap));

		// S-15: the rows scroll inside the panel, so a long list never runs past it at 720p
		RowList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		AddToColumn(Column, RowList)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		const UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(this);
		const UVoidMarketData *Data = Market ? Market->GetData() : nullptr;
		const int32 Rows = Data ? Data->Upgrades.Num() : 0;
		for (int32 Index = 0; Index < Rows; ++Index)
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
		WoRKeyHints::SetHint(Hints, LOCTEXT("Hints", "Up / Down  Upgrade        {Confirm}  Buy        {Back}  Back"));
		AddToColumn(Main, Hints)->SetHorizontalAlignment(HAlign_Right);
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	Refresh();
	return Built;
}

UWidget *UVoidMarketWidget::NativeGetDesiredFocusTarget() const
{
	return const_cast<UVoidMarketWidget *>(this);
}

void UVoidMarketWidget::Refresh()
{
	using namespace VoidMarketStyle;
	if (!GoldText)
	{
		return;
	}
	const UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(this);
	const UCurrencyComponent *Wallet = GetWallet();
	GoldText->SetText(FText::Format(LOCTEXT("Gold", "{0}: {1}"), WoRGameNames::GetCurrencyName(HubGold), FText::AsNumber(Wallet ? Wallet->GetBalance(HubGold) : 0)));
	const TArray<FText> Lines = Market ? GetRowLines(*Market, Wallet) : TArray<FText>();
	MessageText->SetText(!Message.IsEmpty() ? Message
						 : Lines.IsEmpty()	? LOCTEXT("Empty", "Nothing for sale yet (an editor step makes the market's list).")
											: LOCTEXT("Note", "Each upgrade is bought once and kept for good."));
	for (int32 Index = 0; Index < RowFrames.Num(); ++Index)
	{
		RowTexts[Index]->SetText(Lines.IsValidIndex(Index) ? Lines[Index] : FText::GetEmpty());
		RowFrames[Index]->SetBrushColor(Index == Row ? FocusColor : PlateColor);
	}
	if (RowList && RowFrames.IsValidIndex(Row))
	{
		RowList->ScrollWidgetIntoView(RowFrames[Row], /*AnimateScroll=*/false);
	}
}

FReply UVoidMarketWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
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

static FAutoConsoleCommandWithWorld GVoidMarketOpenCommand(
	TEXT("wor.VoidMarket.Open"),
	TEXT("D-288: open the Void Market's page (Up / Down upgrade, Confirm buys after a Yes / No). Hub only."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		if (!UVoidMarketWidget::Open(World ? World->GetFirstPlayerController() : nullptr))
		{
			UE_LOG(LogWoRUI, Warning, TEXT("[VoidMarket] wor.VoidMarket.Open: not opened (use a level with a hub controller)"));
		}
	}));

#undef LOCTEXT_NAMESPACE
