#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "DefenseOutcomeRecorder.h"
#include "Combat/CombatConstants.h"
#include "Combat/Defense/DefenseSystem.h"
#include "WoRGameNames.h"
#include "Skills/Effects/SkillEffectManager.h"

// S-118 (Crown): every defence attempt resolves to one result per impact, shown and broadcast once.
namespace
{
	constexpr float ATTEMPT_TEST_WINDOW_SECONDS = 0.5f;
	constexpr int32 ATTEMPT_TEST_BASE_DAMAGE = 10;
	constexpr float ATTEMPT_TEST_ATTACK_SIZE = 1.0f;
	constexpr double ATTEMPT_TEST_IMPACT_LEAD_SECONDS = 10.0;
	constexpr EActionType ATTEMPT_TEST_ATTACK_TYPE = EActionType::Ability;
	constexpr double ATTEMPT_TEST_HALF = 0.5;
	constexpr double ATTEMPT_TEST_OUTSIDE = 1.5;
	constexpr float ATTEMPT_TEST_TIMING_TOLERANCE = 0.001f;
}

BEGIN_DEFINE_SPEC(FDefenseAttemptSpec, "WoR.Defense.Attempt",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UDefenseSystem *DefenseSystem = nullptr;
	UDefenseOutcomeRecorder *Recorder = nullptr;
	AActor *Attacker = nullptr;
	AActor *Defender = nullptr;
	double Impact = 0.0;
	double BeforeWindow = 0.0;

	void Press(EDefenseType Type, double InputTime)
	{
		DefenseSystem->SubmitDefenseInput(Defender, Type, EDefenseDirection::Left, InputTime);
	}

	/** What ResolveImpactDefense does per impact: match, reduce, report (no luck dodge). */
	void Resolve(double ImpactTime, int32 ImpactIndex)
	{
		const FDefenseInputMatch Match = DefenseSystem->MatchAndConsumeInput(Defender, ImpactTime, ATTEMPT_TEST_ATTACK_TYPE, FDefenseDifficultyTriple());
		const FDefenseResult Result = DefenseSystem->CalculateDefenseResult(ATTEMPT_TEST_BASE_DAMAGE, Match.bMatched ? Match.Type : EDefenseType::None,
																			 Match.bMatched, Match.bPerfect);
		DefenseSystem->ReportImpactAttempt(Defender, Attacker, ImpactIndex, ImpactTime,
										   UDefenseSystem::ClassifyAttempt(Match, Result.DefenseType, Result.bSuccess), Match.TimingSeconds);
	}

	bool TestOnly(const TCHAR *What, EDefenseAttemptResult Expected)
	{
		return TestEqual(FString(What) + TEXT(": one result"), Recorder->Attempts.Num(), 1) &&
			   TestEqual(FString(What) + TEXT(": the result"), Recorder->Attempts[0], Expected);
	}
END_DEFINE_SPEC(FDefenseAttemptSpec)

void FDefenseAttemptSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		DefenseSystem = TestWorld->GetSubsystem<UDefenseSystem>();
		Attacker = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData(), true);
		Defender = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestNotNull(TEXT("DefenseSystem"), DefenseSystem) || !TestNotNull(TEXT("Attacker"), Attacker) ||
			!TestNotNull(TEXT("Defender"), Defender))
		{
			DefenseSystem = nullptr;
			return;
		}
		Recorder = NewObject<UDefenseOutcomeRecorder>();
		Recorder->AddToRoot();
		Recorder->Listen(DefenseSystem, Defender);
		DefenseSystem->OpenDefenseWindow(Attacker, Defender, ATTEMPT_TEST_ATTACK_SIZE, ATTEMPT_TEST_BASE_DAMAGE, ATTEMPT_TEST_WINDOW_SECONDS, true);
		Impact = UDefenseSystem::GetDefenseClockSeconds(DefenseSystem) + ATTEMPT_TEST_IMPACT_LEAD_SECONDS;
		BeforeWindow = DefenseSystem->GetEffectiveDefenseInputWindow(Defender, Attacker, ATTEMPT_TEST_ATTACK_TYPE);
		TestTrue(TEXT("The window is wider than the perfect band"), BeforeWindow > DefenseSystem->PerfectThreshold);
	});

	AfterEach([this]()
	{
		if (DefenseSystem && Defender)
		{
			DefenseSystem->CloseDefenseWindow(Defender);
		}
		if (Recorder)
		{
			Recorder->RemoveFromRoot();
		}
		Recorder = nullptr;
		DefenseSystem = nullptr;
		Attacker = nullptr;
		Defender = nullptr;
		TestWorld.Reset();
	});

	It("calls a dead-on Guard press a Perfect Guard", [this]()
	{
		if (!DefenseSystem) return;
		Press(EDefenseType::Block, Impact);
		Resolve(Impact, 0);
		if (TestOnly(TEXT("dead-on"), EDefenseAttemptResult::PerfectGuard))
		{
			TestEqual(TEXT("timing 0 s"), Recorder->AttemptTimings[0], 0.0f, ATTEMPT_TEST_TIMING_TOLERANCE);
		}
	});

	It("calls a Guard press inside the window but outside the perfect band a Guard", [this]()
	{
		if (!DefenseSystem) return;
		const double Lead = DefenseSystem->PerfectThreshold + (BeforeWindow - DefenseSystem->PerfectThreshold) * ATTEMPT_TEST_HALF;
		Press(EDefenseType::Block, Impact - Lead);
		Resolve(Impact, 0);
		if (TestOnly(TEXT("in the window"), EDefenseAttemptResult::Guard))
		{
			TestEqual(TEXT("timing: how long before the impact"), Recorder->AttemptTimings[0], static_cast<float>(Lead), ATTEMPT_TEST_TIMING_TOLERANCE);
		}
	});

	It("calls a Dodge press in the window a Dodge", [this]()
	{
		if (!DefenseSystem) return;
		Press(EDefenseType::Dodge, Impact);
		Resolve(Impact, 0);
		TestOnly(TEXT("dodge"), EDefenseAttemptResult::Dodge);
	});

	It("calls a press before the window Too early and uses it up", [this]()
	{
		if (!DefenseSystem) return;
		const double Lead = BeforeWindow * ATTEMPT_TEST_OUTSIDE;
		Press(EDefenseType::Block, Impact - Lead);
		Resolve(Impact, 0);
		if (TestOnly(TEXT("before the window"), EDefenseAttemptResult::TooEarly))
		{
			TestEqual(TEXT("timing: how long before the impact"), Recorder->AttemptTimings[0], static_cast<float>(Lead), ATTEMPT_TEST_TIMING_TOLERANCE);
		}
		Resolve(Impact, 1);
		TestTrue(TEXT("the next impact finds no press: it waits as a miss, not Too early again"), DefenseSystem->HasMissedImpactWaiting(Defender));
		TestEqual(TEXT("and nothing more is reported yet"), Recorder->Attempts.Num(), 1);
	});

	It("keeps a press that is Too early for a Hard hit for a following Easy hit whose window it is in", [this]()
	{
		if (!DefenseSystem) return;
		const double HardWindow = FMath::Max(CombatConstants::MINIMUM_DEFENSE_WINDOW, BeforeWindow * CombatConstants::DEFENSE_DIFFICULTY_HARD);
		if (!TestTrue(TEXT("Hard is narrower than Easy here"), HardWindow < BeforeWindow)) return;
		const double PressTime = Impact - (HardWindow + BeforeWindow) * ATTEMPT_TEST_HALF;
		FDefenseDifficultyTriple Hard;
		Hard.Block = EDefenseDifficulty::Hard;
		Press(EDefenseType::Block, PressTime);
		const FDefenseInputMatch HardHit = DefenseSystem->MatchAndConsumeInput(Defender, Impact, ATTEMPT_TEST_ATTACK_TYPE, Hard);
		TestTrue(TEXT("Too early for the Hard hit"), !HardHit.bMatched && HardHit.bTooEarly);
		TestTrue(TEXT("and still there for the Easy hit"),
				 DefenseSystem->MatchAndConsumeInput(Defender, Impact, ATTEMPT_TEST_ATTACK_TYPE, FDefenseDifficultyTriple()).bMatched);
	});

	It("calls an impact with no press No defence once the late grace has passed", [this]()
	{
		if (!DefenseSystem) return;
		Resolve(Impact, 0);
		TestEqual(TEXT("nothing yet: a late press may still come"), Recorder->Attempts.Num(), 0);
		TestTrue(TEXT("the miss waits"), DefenseSystem->HasMissedImpactWaiting(Defender));
		DefenseSystem->ResolveMissedImpact(Defender);  // what its DEFENSE_TOO_LATE_SECONDS timer calls
		TestOnly(TEXT("no press"), EDefenseAttemptResult::NoDefence);
		DefenseSystem->ResolveMissedImpact(Defender);
		TestEqual(TEXT("reported once"), Recorder->Attempts.Num(), 1);
	});

	It("calls a press just after an undefended impact Too late; the hit still landed and the press counts for nothing else", [this]()
	{
		if (!DefenseSystem) return;
		const double After = CombatConstants::DEFENSE_TOO_LATE_SECONDS * ATTEMPT_TEST_HALF;
		Resolve(Impact, 0);
		Press(EDefenseType::Block, Impact + After);
		if (TestOnly(TEXT("just after"), EDefenseAttemptResult::TooLate))
		{
			TestEqual(TEXT("timing: negative, after the impact"), Recorder->AttemptTimings[0], static_cast<float>(-After), ATTEMPT_TEST_TIMING_TOLERANCE);
		}
		TestFalse(TEXT("the wait is over"), DefenseSystem->HasMissedImpactWaiting(Defender));
		TestFalse(TEXT("the late press is not kept for another impact"),
				  DefenseSystem->MatchAndConsumeInput(Defender, Impact + After, ATTEMPT_TEST_ATTACK_TYPE, FDefenseDifficultyTriple()).bMatched);
	});

	It("ends the wait as No defence when a press comes after the late grace, and keeps that press", [this]()
	{
		if (!DefenseSystem) return;
		const double After = CombatConstants::DEFENSE_TOO_LATE_SECONDS * ATTEMPT_TEST_OUTSIDE;
		Resolve(Impact, 0);
		Press(EDefenseType::Block, Impact + After);
		TestOnly(TEXT("past the grace"), EDefenseAttemptResult::NoDefence);
		TestTrue(TEXT("the press waits for its own impact"),
				 DefenseSystem->MatchAndConsumeInput(Defender, Impact + After, ATTEMPT_TEST_ATTACK_TYPE, FDefenseDifficultyTriple()).bMatched);
	});

	It("judges a multi-hit attack per hit: hit 1 Perfect Guard, hit 2 Too late", [this]()
	{
		if (!DefenseSystem) return;
		const double SecondImpact = Impact + BeforeWindow + CombatConstants::DEFENSE_TOO_LATE_SECONDS;
		Press(EDefenseType::Block, Impact);
		Resolve(Impact, 0);
		Resolve(SecondImpact, 1);
		Press(EDefenseType::Block, SecondImpact + CombatConstants::DEFENSE_TOO_LATE_SECONDS * ATTEMPT_TEST_HALF);
		if (TestEqual(TEXT("two results"), Recorder->Attempts.Num(), 2))
		{
			TestEqual(TEXT("hit 1"), Recorder->Attempts[0], EDefenseAttemptResult::PerfectGuard);
			TestEqual(TEXT("hit 1's index"), Recorder->AttemptImpacts[0], 0);
			TestEqual(TEXT("hit 2"), Recorder->Attempts[1], EDefenseAttemptResult::TooLate);
			TestEqual(TEXT("hit 2's index"), Recorder->AttemptImpacts[1], 1);
		}
	});

	It("ends an older waiting miss as No defence when the next impact resolves", [this]()
	{
		if (!DefenseSystem) return;
		const double SecondImpact = Impact + CombatConstants::DEFENSE_TOO_LATE_SECONDS * ATTEMPT_TEST_HALF;
		Resolve(Impact, 0);
		Resolve(SecondImpact, 1);
		if (TestOnly(TEXT("hit 1 ended by hit 2"), EDefenseAttemptResult::NoDefence))
		{
			TestEqual(TEXT("it was hit 1"), Recorder->AttemptImpacts[0], 0);
		}
		TestTrue(TEXT("hit 2 now waits for its own late press"), DefenseSystem->HasMissedImpactWaiting(Defender));
	});

	It("still calls a press Too late after the window has closed (the last hit)", [this]()
	{
		if (!DefenseSystem) return;
		Resolve(Impact, 0);
		DefenseSystem->CloseDefenseWindow(Defender);
		Press(EDefenseType::Block, Impact + CombatConstants::DEFENSE_TOO_LATE_SECONDS * ATTEMPT_TEST_HALF);
		TestOnly(TEXT("after the close"), EDefenseAttemptResult::TooLate);
	});

	It("calls a luck dodge a Dodge, and names every result for the player", [this]()
	{
		TestEqual(TEXT("luck dodge"), UDefenseSystem::ClassifyAttempt(FDefenseInputMatch(), EDefenseType::Dodge, true), EDefenseAttemptResult::Dodge);
		for (const EDefenseAttemptResult Result : {EDefenseAttemptResult::NoDefence, EDefenseAttemptResult::PerfectGuard, EDefenseAttemptResult::Guard,
												   EDefenseAttemptResult::Dodge, EDefenseAttemptResult::TooEarly, EDefenseAttemptResult::TooLate})
		{
			TestFalse(*FString::Printf(TEXT("%s has a name"), *UEnum::GetValueAsString(Result)), WoRGameNames::GetDefenseAttemptName(Result).IsEmpty());
		}
		// S-118b: Crown's list, one word on screen and in the log (AnnounceAttempt)
		TestEqual(TEXT("Perfect Guard"), WoRGameNames::GetDefenseAttemptName(EDefenseAttemptResult::PerfectGuard).ToString(), FString(TEXT("Perfect Guard")));
		TestEqual(TEXT("Guard, not Guarded"), WoRGameNames::GetDefenseAttemptName(EDefenseAttemptResult::Guard).ToString(), FString(TEXT("Guard")));
		TestEqual(TEXT("Dodge, not Dodged"), WoRGameNames::GetDefenseAttemptName(EDefenseAttemptResult::Dodge).ToString(), FString(TEXT("Dodge")));
	});

	It("S-152: calls an undefended impact on a fighter holding Defend Guarding, not No defence", [this]()
	{
		USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
		if (!DefenseSystem || !TestNotNull(TEXT("effect manager"), Effects)) return;
		const FActiveSkillEffect DefendBuff = FActiveSkillEffect::CreateBuff(TEXT("Defending"), CombatConstants::DEFEND_EFFECT_ID, ESkillEffectType::ReduceDamageTaken,
																			 CombatConstants::DEFEND_DAMAGE_TAKEN_DOWN_PERCENT, CombatConstants::DEFEND_TURNS);
		Effects->ApplyEffect(Defender, DefendBuff, Defender, TEXT("Defend"));
		TestEqual(TEXT("no press while Defending"), DefenseSystem->GetShownAttemptName(Defender, EDefenseAttemptResult::NoDefence).ToString(),
				  WoRGameNames::GetGuardingName().ToString());
		TestEqual(TEXT("a timed Guard keeps its word"), DefenseSystem->GetShownAttemptName(Defender, EDefenseAttemptResult::Guard).ToString(),
				  WoRGameNames::GetDefenseAttemptName(EDefenseAttemptResult::Guard).ToString());
		TestEqual(TEXT("no press and no Defend"), DefenseSystem->GetShownAttemptName(Attacker, EDefenseAttemptResult::NoDefence).ToString(),
				  WoRGameNames::GetDefenseAttemptName(EDefenseAttemptResult::NoDefence).ToString());
	});
}

#endif
