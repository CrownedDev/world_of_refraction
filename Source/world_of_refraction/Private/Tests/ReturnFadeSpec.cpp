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
	constexpr double FADE_TEST_CARD_SECONDS = 2.0;
	constexpr int32 FADE_TEST_SETTLE_FRAMES = 10;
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
		for (int32 Frame = 0; Frame < ARRIVAL_CAMERA_CUT_FRAMES + ARRIVAL_HISTORY_FRAMES && !bFadedIn; ++Frame)  // S-109b: the history frames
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

	It("S-109b: cuts the camera on the first settle frames only, then waits uncut frames before the fade in, capped on slow frames", [this]()
	{
		FClock Clock;
		Clock.Start(FADE_TEST_START);
		const double Black = FADE_TEST_START + FADE_OUT_SECONDS + FADE_TEST_PAST;
		Clock.Update(Black);
		const double Loaded = Black + FADE_TEST_LOAD_SECONDS;
		TestFalse(TEXT("no cut while black before the load"), Clock.ShouldCutCamera());
		Clock.MapLoaded(Loaded);
		FClock Slow = Clock;

		const double Settled = Loaded + ARRIVAL_SETTLE_SECONDS + FADE_TEST_PAST;  // past the settle time: only frames hold the black now
		int32 CutFrames = 0;
		int32 FramesBeforeFadeIn = 0;
		while (Clock.Phase == EPhase::Settling && FramesBeforeFadeIn <= ARRIVAL_CAMERA_CUT_FRAMES + ARRIVAL_HISTORY_FRAMES)
		{
			CutFrames += Clock.ShouldCutCamera();
			Clock.Update(Settled);
			++FramesBeforeFadeIn;
		}
		TestEqual(TEXT("cut on the first frames only"), CutFrames, ARRIVAL_CAMERA_CUT_FRAMES);
		TestEqual(TEXT("then the uncut frames, then the fade in"), FramesBeforeFadeIn, ARRIVAL_CAMERA_CUT_FRAMES + ARRIVAL_HISTORY_FRAMES);
		TestTrue(TEXT("fading in"), Clock.Phase == EPhase::FadingIn);
		TestFalse(TEXT("no cut while fading in"), Clock.ShouldCutCamera());

		for (int32 Frame = 0; Frame < ARRIVAL_SETTLE_MIN_FRAMES; ++Frame)
		{
			Slow.Update(Settled);
		}
		TestTrue(TEXT("slow frames: still black before the cap"), !Slow.Update(Loaded + MAX_ARRIVAL_SETTLE_SECONDS - FADE_TEST_JUST_BEFORE) && Slow.Phase == EPhase::Settling);
		TestTrue(TEXT("and fade in at the cap"), Slow.Update(Loaded + MAX_ARRIVAL_SETTLE_SECONDS + FADE_TEST_PAST) && Slow.Phase == EPhase::FadingIn);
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

	It("S-109: holds the black while the loading card is up, then fades in from it after the card goes (S-109c: cut and uncut frames first)", [this]()
	{
		FClock Clock;
		Clock.Start(FADE_TEST_START);
		const double Black = FADE_TEST_START + FADE_OUT_SECONDS + FADE_TEST_PAST;
		Clock.Update(Black);
		const double Loaded = Black + FADE_TEST_LOAD_SECONDS;
		TestTrue(TEXT("The hub loads under the card: settle"), Clock.MapLoaded(Loaded));
		const double CardGone = Loaded + FADE_TEST_CARD_SECONDS;
		bool bFadedUnderCard = false;
		bool bCutEveryCardFrame = true;
		for (int32 Frame = 1; Frame <= FADE_TEST_SETTLE_FRAMES; ++Frame)
		{
			bCutEveryCardFrame &= Clock.ShouldCutCamera();
			bFadedUnderCard |= Clock.Update(Loaded + (CardGone - Loaded) * Frame / FADE_TEST_SETTLE_FRAMES - FADE_TEST_JUST_BEFORE, /*bCardShown=*/true);
		}
		TestFalse(TEXT("No fade in behind the card, past the settle"), bFadedUnderCard);
		TestTrue(TEXT("S-109c: the camera is cut on every frame under the card"), bCutEveryCardFrame);
		TestTrue(TEXT("Still black under the card"), Clock.Phase == EPhase::Settling && FMath::IsNearlyEqual(Clock.GetBlackAlpha(CardGone), 1.0f));
		int32 CutFrames = 0;
		int32 FramesBeforeFadeIn = 0;
		while (Clock.Phase == EPhase::Settling && FramesBeforeFadeIn <= ARRIVAL_CAMERA_CUT_FRAMES + ARRIVAL_HISTORY_FRAMES)
		{
			CutFrames += Clock.ShouldCutCamera();
			Clock.Update(CardGone, /*bCardShown=*/false);
			++FramesBeforeFadeIn;
		}
		TestEqual(TEXT("S-109c: the card goes, then the camera is cut on the first frames after it"), CutFrames, ARRIVAL_CAMERA_CUT_FRAMES);
		TestEqual(TEXT("then the uncut frames, then the fade in"), FramesBeforeFadeIn, ARRIVAL_CAMERA_CUT_FRAMES + ARRIVAL_HISTORY_FRAMES);
		TestTrue(TEXT("fading in"), Clock.Phase == EPhase::FadingIn);
		TestEqual(TEXT("from full black"), Clock.GetBlackAlpha(CardGone), 1.0f, FADE_TEST_TOLERANCE);

		FClock SlowAfterCard;
		SlowAfterCard.Start(FADE_TEST_START);
		SlowAfterCard.Update(Black);
		SlowAfterCard.MapLoaded(Loaded);
		const double LastCardFrame = CardGone - FADE_TEST_JUST_BEFORE;
		SlowAfterCard.Update(LastCardFrame, /*bCardShown=*/true);
		for (int32 Frame = 0; Frame < ARRIVAL_SETTLE_MIN_FRAMES; ++Frame)
		{
			SlowAfterCard.Update(CardGone);
		}
		TestTrue(TEXT("slow frames after the card: the cap counts from the card going, not the load"),
				 !SlowAfterCard.Update(LastCardFrame + MAX_ARRIVAL_SETTLE_SECONDS - FADE_TEST_JUST_BEFORE) && SlowAfterCard.Phase == EPhase::Settling);
		TestTrue(TEXT("and fade in at that cap"),
				 SlowAfterCard.Update(LastCardFrame + MAX_ARRIVAL_SETTLE_SECONDS + FADE_TEST_PAST) && SlowAfterCard.Phase == EPhase::FadingIn);

		FClock Stuck;
		Stuck.Start(FADE_TEST_START);
		Stuck.Update(Black);
		Stuck.MapLoaded(Loaded);
		for (int32 Frame = 1; Frame <= FADE_TEST_SETTLE_FRAMES; ++Frame)
		{
			Stuck.Update(Loaded + ARRIVAL_SETTLE_SECONDS * Frame, /*bCardShown=*/true);
		}
		TestFalse(TEXT("A card that stays: black waits up to its limit"), Stuck.Update(Loaded + MAX_CARD_WAIT_SECONDS - FADE_TEST_JUST_BEFORE, true));
		TestTrue(TEXT("then fades in anyway"), Stuck.Update(Loaded + MAX_CARD_WAIT_SECONDS + FADE_TEST_PAST, true) && Stuck.Phase == EPhase::FadingIn);
	});
}

#endif
