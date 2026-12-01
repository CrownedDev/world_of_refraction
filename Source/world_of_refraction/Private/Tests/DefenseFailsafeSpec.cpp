// S-41

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Combat/Defense/DefenseSystem.h"

namespace
{
	/** A short failsafe so the spec stays quick; the test world ticks 0.01 s a frame. */
	constexpr float FAILSAFE_SPEC_SECONDS = 0.5f;
	constexpr int32 FAILSAFE_SPEC_FRAMES_BEFORE = 30;
	constexpr int32 FAILSAFE_SPEC_FRAMES_PAST = 30;
	constexpr float FAILSAFE_SPEC_SIZE = 1.0f;
	constexpr int32 FAILSAFE_SPEC_DAMAGE = 100;
	constexpr float FAILSAFE_SPEC_REACTION_SECONDS = 0.3f;
}

BEGIN_DEFINE_SPEC(FDefenseFailsafeSpec, "WoR.Defense.Failsafe",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UDefenseSystem *Defense = nullptr;
	AActor *Attacker = nullptr;
	AActor *Defender = nullptr;

	void OpenCountBased()
	{
		Defense->OpenDefenseWindow(Attacker, Defender, FAILSAFE_SPEC_SIZE, FAILSAFE_SPEC_DAMAGE, FAILSAFE_SPEC_REACTION_SECONDS,
								   /*bManualClose=*/true);
	}
END_DEFINE_SPEC(FDefenseFailsafeSpec)

void FDefenseFailsafeSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Defense = TestWorld->GetSubsystem<UDefenseSystem>();
		Attacker = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData(), true);
		Defender = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (Defense)
		{
			Defense->MaxWindowDuration = FAILSAFE_SPEC_SECONDS;
		}
	});

	AfterEach([this]()
	{
		TestWorld.Reset();
		Defense = nullptr;
		Attacker = Defender = nullptr;
	});

	It("closes a count-based window nobody closes once its failsafe runs out, not before", [this]()
	{
		if (!TestNotNull(TEXT("Defense system"), Defense) || !TestNotNull(TEXT("Defender"), Defender)) return;
		OpenCountBased();

		TestWorld->Tick(FAILSAFE_SPEC_FRAMES_BEFORE);
		TestTrue(TEXT("still open before the failsafe"), Defense->IsDefenseWindowOpen(Defender));

		TestWorld->Tick(FAILSAFE_SPEC_FRAMES_PAST);
		TestFalse(TEXT("closed by the failsafe"), Defense->IsDefenseWindowOpen(Defender));
	});

	It("starts the failsafe again on a reopen, and still closes the reopened window", [this]()
	{
		if (!TestNotNull(TEXT("Defense system"), Defense) || !TestNotNull(TEXT("Defender"), Defender)) return;
		OpenCountBased();
		TestWorld->Tick(FAILSAFE_SPEC_FRAMES_BEFORE);

		OpenCountBased(); // the spell's per-impact reopen (ActionExecutor spell path)
		TestWorld->Tick(FAILSAFE_SPEC_FRAMES_BEFORE);
		TestTrue(TEXT("the reopened window is still open: its own failsafe started at the reopen"),
				 Defense->IsDefenseWindowOpen(Defender));

		TestWorld->Tick(FAILSAFE_SPEC_FRAMES_PAST);
		TestFalse(TEXT("the reopened window closed by its failsafe"), Defense->IsDefenseWindowOpen(Defender));
	});
}

#endif
