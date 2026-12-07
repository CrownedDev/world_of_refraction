// S-106

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/Transition/ReturnFade.h"

namespace
{
	constexpr double FADE_TEST_START = 10.0;
	constexpr double FADE_TEST_JUST_BEFORE = 0.01;
	constexpr double FADE_TEST_LOAD_SECONDS = 0.2;
	constexpr float FADE_TEST_TOLERANCE = 0.01f;
	constexpr double FADE_TEST_PAST = 1.0e-6;  // just past a phase end: clock sums are not exact
}

BEGIN_DEFINE_SPEC(FReturnFadeSpec, "WoR.Combat.Transition.ReturnFade", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FReturnFadeSpec)

void FReturnFadeSpec::Define()
{
	using namespace WoRReturnFade;

	It("fades to black, holds it through the map load and a settle, then fades in", [this]()
	{
		FClock Clock;
		TestEqual(TEXT("Idle: no black"), Clock.GetBlackAlpha(FADE_TEST_START), 0.0f);
		Clock.Start(FADE_TEST_START);
		TestEqual(TEXT("Halfway out: half black"), Clock.GetBlackAlpha(FADE_TEST_START + FADE_OUT_SECONDS / 2.0), 0.5f, FADE_TEST_TOLERANCE);
		TestFalse(TEXT("No map load before the black: ignored"), Clock.MapLoaded(FADE_TEST_START));
		TestFalse(TEXT("Not black yet"), Clock.Update(FADE_TEST_START + FADE_OUT_SECONDS - FADE_TEST_JUST_BEFORE));
		TestTrue(TEXT("Black at the end of the fade out"), Clock.Update(FADE_TEST_START + FADE_OUT_SECONDS + FADE_TEST_PAST) && Clock.Phase == EPhase::Black);
		TestTrue(TEXT("Black covers"), Clock.IsCovering());

		const double Loaded = FADE_TEST_START + FADE_OUT_SECONDS + FADE_TEST_PAST + FADE_TEST_LOAD_SECONDS;
		TestFalse(TEXT("Black holds until the field loads"), Clock.Update(Loaded));
		TestTrue(TEXT("The field loads: settle"), Clock.MapLoaded(Loaded) && Clock.Phase == EPhase::Settling);
		TestTrue(TEXT("The settle still covers"), Clock.IsCovering() && Clock.GetBlackAlpha(Loaded) == 1.0f);
		TestFalse(TEXT("Still settling"), Clock.Update(Loaded + ARRIVAL_SETTLE_SECONDS - FADE_TEST_JUST_BEFORE));
		const double FadeIn = Loaded + ARRIVAL_SETTLE_SECONDS;
		FClock Hitched = Clock;
		bool bFadedIn = false;
		for (int32 Frame = 0; Frame < ARRIVAL_SETTLE_MIN_FRAMES && !bFadedIn; ++Frame)
		{
			bFadedIn = Clock.Update(FadeIn + FADE_TEST_PAST) && Clock.Phase == EPhase::FadingIn;
		}
		TestTrue(TEXT("Then the fade in"), bFadedIn);
		TestFalse(TEXT("One long frame doesn't use the settle up"), Hitched.Update(FadeIn + FADE_IN_SECONDS));
		TestFalse(TEXT("Fading in: not covering"), Clock.IsCovering());
		TestEqual(TEXT("Halfway in: half black"), Clock.GetBlackAlpha(FadeIn + FADE_IN_SECONDS / 2.0), 0.5f, FADE_TEST_TOLERANCE);
		TestTrue(TEXT("Done"), Clock.Update(FadeIn + FADE_IN_SECONDS + 2.0 * FADE_TEST_PAST) && Clock.Phase == EPhase::Idle);
		TestEqual(TEXT("Idle again: no black"), Clock.GetBlackAlpha(FadeIn + FADE_IN_SECONDS), 0.0f);
	});

	It("fades back in when no map load ever comes, and keeps the fades short", [this]()
	{
		FClock Clock;
		Clock.Start(FADE_TEST_START);
		const double Black = FADE_TEST_START + FADE_OUT_SECONDS + FADE_TEST_PAST;
		Clock.Update(Black);
		TestFalse(TEXT("Black waits"), Clock.Update(Black + MAX_BLACK_SECONDS - FADE_TEST_JUST_BEFORE));
		TestTrue(TEXT("A refused travel fades back in"), Clock.Update(Black + MAX_BLACK_SECONDS + FADE_TEST_PAST) && Clock.Phase == EPhase::FadingIn);
		FClock Failed;
		Failed.Start(FADE_TEST_START);
		Failed.Update(Black);
		TestTrue(TEXT("A failed travel fades back in at once"), Failed.TravelFailed(Black) && Failed.Phase == EPhase::FadingIn);
		TestFalse(TEXT("Only from black"), Failed.TravelFailed(Black));
		TestTrue(TEXT("Fades are 0.25-0.35 s"), FADE_OUT_SECONDS >= 0.25f && FADE_OUT_SECONDS <= 0.35f && FADE_IN_SECONDS >= 0.25f && FADE_IN_SECONDS <= 0.35f);
	});
}

#endif
