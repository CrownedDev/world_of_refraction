// LoadingScreenSpec.cpp
// B-468: the loading screen's model. The card is one the player has met, never the one just shown while another
// exists; no cards gives no card; the nebula's angle wraps. The screen itself is the PIE sheet (docs/PIE/B-468.md).

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UI/Menus/LoadingScreenModel.h"

namespace
{
	FLoadingCard MakeCard(const TCHAR *Id)
	{
		FLoadingCard Card;
		Card.Id = FName(Id);
		Card.Title = FText::FromString(Id);
		Card.Body = FText::FromString(TEXT("Words."));
		return Card;
	}

	constexpr int32 SEED_COUNT = 64;
}

BEGIN_DEFINE_SPEC(FLoadingScreenSpec, "WoR.UI.Loading", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FLoadingScreenSpec)

void FLoadingScreenSpec::Define()
{
	It("gives no card when nothing has been met, and gathers none without a game instance", [this]()
	{
		TestFalse(TEXT("no cards, no card"), WoRLoadingScreen::PickCard(TArray<FLoadingCard>(), NAME_None, 1).IsValid());
		TestEqual(TEXT("no game instance"), WoRLoadingScreen::GatherMetCards(nullptr).Num(), 0);
	});

	It("picks only from the cards it was given", [this]()
	{
		const TArray<FLoadingCard> Cards = {MakeCard(TEXT("Ember")), MakeCard(TEXT("Tide")), MakeCard(TEXT("Gale"))};
		for (int32 Seed = 0; Seed < SEED_COUNT; ++Seed)
		{
			const FLoadingCard Picked = WoRLoadingScreen::PickCard(Cards, NAME_None, Seed);
			TestTrue(TEXT("one of the three"), Cards.ContainsByPredicate([&Picked](const FLoadingCard &Card) { return Card.Id == Picked.Id; }));
		}
	});

	It("never repeats the last card while another exists", [this]()
	{
		const TArray<FLoadingCard> Cards = {MakeCard(TEXT("Ember")), MakeCard(TEXT("Tide"))};
		for (int32 Seed = 0; Seed < SEED_COUNT; ++Seed)
		{
			TestEqual(TEXT("the other one"), WoRLoadingScreen::PickCard(Cards, FName(TEXT("Ember")), Seed).Id, FName(TEXT("Tide")));
		}
	});

	It("shows the only card again when there is just one", [this]()
	{
		const TArray<FLoadingCard> Cards = {MakeCard(TEXT("Ember"))};
		TestEqual(TEXT("the only card"), WoRLoadingScreen::PickCard(Cards, FName(TEXT("Ember")), 3).Id, FName(TEXT("Ember")));
	});

	It("turns the nebula at its speed and wraps", [this]()
	{
		TestEqual(TEXT("at rest"), WoRLoadingScreen::GetSpinAngle(0.0f), 0.0f);
		TestEqual(TEXT("ten seconds"), WoRLoadingScreen::GetSpinAngle(10.0f), 10.0f * WoRLoadingScreen::SPIN_DEGREES_PER_SECOND);
		TestEqual(TEXT("a full minute is back at the start"), WoRLoadingScreen::GetSpinAngle(60.0f), 0.0f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("no negative time"), WoRLoadingScreen::GetSpinAngle(-5.0f), 0.0f);
		TestFalse(TEXT("the saving mark has words"), WoRLoadingScreen::GetSavingText().IsEmpty());
	});
}

#endif
