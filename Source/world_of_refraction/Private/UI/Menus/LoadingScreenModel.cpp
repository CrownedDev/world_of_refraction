// LoadingScreenModel.cpp

#include "UI/Menus/LoadingScreenModel.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRLoadingScreen"

namespace
{
	constexpr float FULL_TURN_DEGREES = 360.0f;
}

TArray<FLoadingCard> WoRLoadingScreen::GatherMetCards(const UGameInstance *GameInstance)
{
	TArray<FLoadingCard> Cards;
	const UMemoryJournalSubsystem *Journal = GameInstance ? GameInstance->GetSubsystem<UMemoryJournalSubsystem>() : nullptr;
	if (!Journal)
	{
		return Cards;
	}
	for (const FJournalLoreEntry &Entry : Journal->GetLore())
	{
		if (Entry.LoreId.IsNone() || Entry.Body.IsEmpty())
		{
			continue;
		}
		FLoadingCard &Card = Cards.AddDefaulted_GetRef();
		Card.Id = Entry.LoreId;
		Card.Title = Entry.Title;
		Card.Body = Entry.Body;
	}
	return Cards;
}

FLoadingCard WoRLoadingScreen::PickCard(const TArray<FLoadingCard> &Cards, FName LastShown, uint32 Seed)
{
	if (Cards.IsEmpty())
	{
		return FLoadingCard();
	}
	FRandomStream Random(static_cast<int32>(Seed));
	TArray<const FLoadingCard *> Choices;
	for (const FLoadingCard &Card : Cards)
	{
		if (Card.Id != LastShown)
		{
			Choices.Add(&Card);
		}
	}
	if (Choices.IsEmpty())
	{
		return Cards[0]; // the only card there is
	}
	return *Choices[Random.RandRange(0, Choices.Num() - 1)];
}

float WoRLoadingScreen::GetSpinAngle(float Seconds)
{
	return FMath::Fmod(FMath::Max(Seconds, 0.0f) * SPIN_DEGREES_PER_SECOND, FULL_TURN_DEGREES);
}

FText WoRLoadingScreen::GetSavingText()
{
	return LOCTEXT("Saving", "Saving…");
}

FString WoRLoadingScreen::GetLoadingString(const UGameInstance *GameInstance)
{
	const TArray<FLoadingCard> Cards = GatherMetCards(GameInstance);
	FString Out = FString::Printf(TEXT("[Loading] %d met card(s)"), Cards.Num());
	for (const FLoadingCard &Card : Cards)
	{
		Out += FString::Printf(TEXT("\n  %s: %s"), *Card.Id.ToString(), *Card.Title.ToString());
	}
	return Out;
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommand GLoadingPrintCommand(
	TEXT("wor.UI.PrintLoading"),
	TEXT("B-468: log the cards the loading screen may show (the lore the player has read)."),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		const UGameInstance *GameInstance = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameInstance() : nullptr;
		UE_LOG(LogWoRUI, Log, TEXT("%s"), *WoRLoadingScreen::GetLoadingString(GameInstance));
	}));
#endif

#undef LOCTEXT_NAMESPACE
