
#include "UI/Hub/LevelUpScreenModel.h"

#include "Character/CharacterDataComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialRestSpot.h"
#include "Trial/TrialRunSubsystem.h"

#define LOCTEXT_NAMESPACE "LevelUpScreenModel"

bool WoRLevelUpScreen::IsSoldHere(const FLevelUpInput &Input)
{
	return Input.ForSale != 0;
}

bool WoRLevelUpScreen::CanAfford(const FLevelUpInput &Input)
{
	return Input.Wallet >= Input.Price;
}

ELevelUpAction WoRLevelUpScreen::GetAction(const FLevelUpInput &Input)
{
	const bool bCanBuyHere = Input.bCanBuy && IsSoldHere(Input) && CanAfford(Input);
	if (Input.bRestPointRow)
	{
		return bCanBuyHere ? ELevelUpAction::Buy : ELevelUpAction::None;
	}
	if (Input.bPillarFull)
	{
		return ELevelUpAction::None;
	}
	if (Input.Points > 0)
	{
		return ELevelUpAction::Place;
	}
	return bCanBuyHere ? ELevelUpAction::BuyAndPlace : ELevelUpAction::None;
}

FText WoRLevelUpScreen::GetForSaleLine(int32 ForSale)
{
	if (ForSale == UNLIMITED_FOR_SALE)
	{
		// TODO: S-29 default "Available" without a number at a found spot; Crown can change it.
		return LOCTEXT("ForSaleUnlimited", "Available");
	}
	return ForSale > 0 ? FText::Format(LOCTEXT("ForSaleCount", "{0} available"), FText::AsNumber(ForSale)) : LOCTEXT("ForSaleNone", "None");
}

FText WoRLevelUpScreen::GetLevelText(int32 Live, int32 OverCap)
{
	const FText Level = FText::Format(LOCTEXT("LevelOfCap", "{0} / {1}"), FText::AsNumber(Live), FText::AsNumber(WorldStatConstants::LIVE_MAX));
	return OverCap > 0 ? FText::Format(LOCTEXT("LevelOverCap", "{0}  +{1} extra"), Level, FText::AsNumber(OverCap)) : Level;
}

FText WoRLevelUpScreen::GetNextLevelText(int32 Live, int32 OverCap)
{
	return Live < WorldStatConstants::LIVE_MAX ? FText::AsNumber(Live + 1)
											   : FText::Format(LOCTEXT("NextOverCap", "+{0} extra"), FText::AsNumber(OverCap + 1));
}

int32 WoRLevelUpScreen::GetForSaleHere(const UWorld *World, const FPartyMember &Member)
{
	if (!WoRRestSpot::SellsPointsHere(World))
	{
		return 0;
	}
	const ATrialRestSpot *Spot = WoRRestSpot::FindRestingSpot(World);
	if (!Spot || !Spot->IsRunStartSpot())
	{
		return UNLIMITED_FOR_SALE;
	}
	const UGameInstance *GI = World->GetGameInstance();
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const int32 Bought = Run ? Run->GetRunStartSpotBuys(UPoolSubsystem::GetCharacterKey(Member)) : 0;
	return FMath::Max(0, WoRRestSpot::RUN_START_SPOT_POINTS_FOR_SALE - Bought);
}

FString WoRLevelUpScreen::GetLevelUpInputString(const FLevelUpInput &Input)
{
	static const TCHAR *ActionNames[] = {TEXT("None"), TEXT("Place"), TEXT("BuyAndPlace"), TEXT("Buy")};
	return FString::Printf(TEXT("points %d, for sale %d, price %d, wallet %d, can buy %d, full %d, rest row %d -> %s"), Input.Points, Input.ForSale,
						   Input.Price, Input.Wallet, Input.bCanBuy, Input.bPillarFull, Input.bRestPointRow,
						   ActionNames[static_cast<uint8>(GetAction(Input))]);
}

#undef LOCTEXT_NAMESPACE
