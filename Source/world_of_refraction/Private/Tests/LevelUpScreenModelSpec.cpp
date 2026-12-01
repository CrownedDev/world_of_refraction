#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UI/Hub/LevelUpScreenModel.h"

BEGIN_DEFINE_SPEC(FLevelUpScreenModelSpec, "WoR.UI.LevelUpScreen", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FLevelUpScreenModelSpec)

void FLevelUpScreenModelSpec::Define()
{
	It("places on a pillar while the member has points", [this]()
	{
		FLevelUpInput Input;
		Input.Points = 1;
		Input.ForSale = 0;
		TestEqual(TEXT("place"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::Place);
		Input.bPillarFull = true;
		TestEqual(TEXT("a full pillar takes nothing"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::None);
	});

	It("with no points, A buys and places when a point is sold here and affordable", [this]()
	{
		FLevelUpInput Input;
		Input.ForSale = 1;
		Input.Price = 20;
		Input.Wallet = 1420;
		TestEqual(TEXT("buy and place"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::BuyAndPlace);
		Input.ForSale = WoRLevelUpScreen::UNLIMITED_FOR_SALE;
		TestEqual(TEXT("found spot too"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::BuyAndPlace);
		Input.Wallet = 12;
		TestEqual(TEXT("short: nothing"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::None);
		Input.Wallet = 1420;
		Input.ForSale = 0;
		TestEqual(TEXT("none sold: nothing"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::None);
		Input.ForSale = 1;
		Input.bCanBuy = false;
		TestEqual(TEXT("a client can't buy"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::None);
	});

	It("the Rest point row buys, even with points to place", [this]()
	{
		FLevelUpInput Input;
		Input.bRestPointRow = true;
		Input.Points = 2;
		Input.ForSale = 1;
		Input.Price = 20;
		Input.Wallet = 20;
		TestEqual(TEXT("buy"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::Buy);
		Input.Wallet = 19;
		TestEqual(TEXT("short"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::None);
		Input.Wallet = 20;
		Input.ForSale = 0;
		TestEqual(TEXT("sold out"), WoRLevelUpScreen::GetAction(Input), ELevelUpAction::None);
	});

	It("words the points for sale and the pillar levels", [this]()
	{
		TestEqual(TEXT("start area"), WoRLevelUpScreen::GetForSaleLine(1).ToString(), FString(TEXT("1 available")));
		TestEqual(TEXT("found spot"), WoRLevelUpScreen::GetForSaleLine(WoRLevelUpScreen::UNLIMITED_FOR_SALE).ToString(), FString(TEXT("Available")));
		TestEqual(TEXT("mini-boss spot"), WoRLevelUpScreen::GetForSaleLine(0).ToString(), FString(TEXT("None")));
		TestEqual(TEXT("level"), WoRLevelUpScreen::GetLevelText(5, 0).ToString(), FString(TEXT("5 / 7")));
		TestEqual(TEXT("over cap"), WoRLevelUpScreen::GetLevelText(7, 1).ToString(), FString(TEXT("7 / 7  +1 extra")));
		TestEqual(TEXT("next"), WoRLevelUpScreen::GetNextLevelText(5, 0).ToString(), FString(TEXT("6")));
		TestEqual(TEXT("next past the cap"), WoRLevelUpScreen::GetNextLevelText(7, 1).ToString(), FString(TEXT("+2 extra")));
	});
}

#endif
