// RestSpotMenuModelSpec.cpp
// B-464: the rest spot menu's rows, pending badge and currency strip (headless, no world).

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UI/Hub/RestSpotMenuModel.h"

namespace
{
	bool HasRow(const TArray<FRestMenuRow> &Rows, ERestMenuRow Row)
	{
		return Rows.ContainsByPredicate([Row](const FRestMenuRow &R) { return R.Row == Row; });
	}
}

BEGIN_DEFINE_SPEC(FRestSpotMenuModelSpec, "WoR.UI.RestMenu", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FRestSpotMenuModelSpec)

void FRestSpotMenuModelSpec::Define()
{
	It("pending levels read +N and nothing when zero", [this]()
	{
		TestEqual(TEXT("+1"), WoRRestMenu::FormatPending(1).ToString(), FString(TEXT("+1")));
		TestEqual(TEXT("+2"), WoRRestMenu::FormatPending(2).ToString(), FString(TEXT("+2")));
		TestTrue(TEXT("zero is empty"), WoRRestMenu::FormatPending(0).IsEmpty());
		TestTrue(TEXT("negative is empty"), WoRRestMenu::FormatPending(-3).IsEmpty());
	});

	It("a lone host in the wild sees Level up, Loadout, Inventory, Invite and no Extract", [this]()
	{
		const TArray<FRestMenuRow> Rows = WoRRestMenu::BuildRows(FRestMenuInput());
		TestTrue(TEXT("level up"), HasRow(Rows, ERestMenuRow::LevelUp));
		TestTrue(TEXT("loadout"), HasRow(Rows, ERestMenuRow::Loadout));
		TestTrue(TEXT("inventory"), HasRow(Rows, ERestMenuRow::Inventory));
		TestTrue(TEXT("invite"), HasRow(Rows, ERestMenuRow::Invite));
		TestFalse(TEXT("no extract in the wild (D-186)"), HasRow(Rows, ERestMenuRow::Extract));
		TestFalse(TEXT("no revive"), HasRow(Rows, ERestMenuRow::ReviveBoss));
		TestFalse(TEXT("no hand over alone"), HasRow(Rows, ERestMenuRow::HandOverHost));
	});

	It("a boss's rest spot adds Extract; revive and hand over follow their inputs", [this]()
	{
		FRestMenuInput Input;
		Input.bAtBossRestSpot = true;
		Input.bCanReviveBoss = true;
		Input.bHasOtherPlayer = true;
		const TArray<FRestMenuRow> Rows = WoRRestMenu::BuildRows(Input);
		TestTrue(TEXT("extract"), HasRow(Rows, ERestMenuRow::Extract));
		TestTrue(TEXT("revive boss"), HasRow(Rows, ERestMenuRow::ReviveBoss));
		TestTrue(TEXT("hand over"), HasRow(Rows, ERestMenuRow::HandOverHost));
		TestEqual(TEXT("extract is last"), Rows.Last().Row, ERestMenuRow::Extract);
	});

	It("a guest has no Invite and no Hand over host", [this]()
	{
		FRestMenuInput Input;
		Input.bIsHost = false;
		Input.bHasOtherPlayer = true;
		const TArray<FRestMenuRow> Rows = WoRRestMenu::BuildRows(Input);
		TestFalse(TEXT("invite"), HasRow(Rows, ERestMenuRow::Invite));
		TestFalse(TEXT("hand over"), HasRow(Rows, ERestMenuRow::HandOverHost));
	});

	It("the Level up row carries the pending badge and no other row does", [this]()
	{
		FRestMenuInput Input;
		Input.PendingLevels = 2;
		for (const FRestMenuRow &Row : WoRRestMenu::BuildRows(Input))
		{
			TestEqual(*Row.Label.ToString(), Row.Badge.ToString(), Row.Row == ERestMenuRow::LevelUp ? FString(TEXT("+2")) : FString());
		}
	});

	It("the currency strip lists GE, SE, EE, G, P in order", [this]()
	{
		FRestMenuCurrencies Currencies;
		Currencies.GearEssence = 12;
		Currencies.SkillEssence = 3;
		Currencies.ElementalEssence = 40;
		Currencies.Gold = 150;
		Currencies.Prisms = 9;
		TestEqual(TEXT("strip"), WoRRestMenu::BuildCurrencyStrip(Currencies).ToString(), FString(TEXT("GE 12  SE 3  EE 40  G 150  P 9")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
