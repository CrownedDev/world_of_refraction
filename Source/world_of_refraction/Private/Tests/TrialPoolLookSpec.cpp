
#if WITH_DEV_AUTOMATION_TESTS

#include "Inventory/ItemTier.h"
#include "Misc/AutomationTest.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialPoolLook.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Trial/DuplicateDropWidget.h"
#include "WoRTestWorld.h"

namespace
{
	constexpr int32 TRIAL_POOL_LOOK_TEST_SEED = 573;
}

BEGIN_DEFINE_SPEC(FTrialPoolLookSpec, "WoR.Trial.PoolLook", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FTrialPoolLookSpec)

void FTrialPoolLookSpec::Define()
{
	It("names a dropped piece and its tier, says a prebuilt has its crystal, and gives a skill or crystal no such word (S-92)", [this]()
	{
		FTrialDropView Drop = WoRTrialPoolLook::MakeDropExample();
		TestEqual(TEXT("unbuilt: no word"), WoRTrialPoolLook::GetDroppedLine(Drop).ToString(), FString(TEXT("Arming Sword (D)")));
		Drop.bPrebuilt = true;
		TestEqual(TEXT("built (D-231)"), WoRTrialPoolLook::GetDroppedLine(Drop).ToString(), FString(TEXT("Arming Sword (D), with its crystal")));
		Drop.bIsPiece = false;
		TestEqual(TEXT("no word"), WoRTrialPoolLook::GetDroppedLine(Drop).ToString(), FString(TEXT("Arming Sword (D)")));
		Drop.bIsSkill = true;
		TestEqual(TEXT("a found skill says to slot it (S-11, ER-65h)"), WoRTrialPoolLook::GetDroppedLine(Drop).ToString(),
				  FString(TEXT("Arming Sword (D). Slot it to keep it after the run.")));
	});

	It("adds the slot-to-keep note to a bought or taught skill only during a run (S-11)", [this]()
	{
		FWoRTestWorld TestWorld;
		UTrialRunSubsystem *Run = TestWorld.Create() ? TestWorld.GetSubsystem<UTrialRunSubsystem>() : nullptr;
		if (!TestNotNull(TEXT("trial run"), Run))
		{
			return;
		}
		const FText Taught = FText::FromString(TEXT("Taught Bolt."));
		TestEqual(TEXT("in the hub: kept anyway, no note"), WoRTrialPoolLook::WithSlotToKeepNote(TestWorld.GetWorld(), Taught).ToString(), Taught.ToString());
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), TRIAL_POOL_LOOK_TEST_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
		TestEqual(TEXT("in a run: the note"), WoRTrialPoolLook::WithSlotToKeepNote(TestWorld.GetWorld(), Taught).ToString(),
				  FString(TEXT("Taught Bolt. Slot it to keep it after the run.")));
	});

	It("asks about a duplicate with both tiers and offers the three choices", [this]()
	{
		const FDuplicateDropView View = WoRTrialPoolLook::MakeDuplicateExample();
		TestEqual(TEXT("question"), WoRTrialPoolLook::GetDuplicateQuestion(View).ToString(), FString(TEXT("You already have Arming Sword (F). This one is D.")));
		TestEqual(TEXT("three choices"), static_cast<int32>(UE_ARRAY_COUNT(WoRTrialPoolLook::DUPLICATE_CHOICES)), 3);
		TestTrue(TEXT("convert names the essence"), WoRTrialPoolLook::GetDuplicateChoiceText(EDuplicateChoice::Convert, View).ToString().Contains(FString::FromInt(View.EssenceValue)));
		TestTrue(TEXT("Back keeps both (Q-565)"), WoRTrialPoolLook::DUPLICATE_BACK_CHOICE == EDuplicateChoice::Add);
	});

	It("shows an enemy's pieces and skills, and never a rank word (D-187)", [this]()
	{
		const FEnemyKitCard Card = WoRTrialPoolLook::MakeKitCardExample();
		TestEqual(TEXT("one piece"), Card.Pieces.Num(), 1);
		TestEqual(TEXT("the default three skills"), Card.Skills.Num(), 3);
		const FString Shown = WoRTrialPoolLook::GetKitCardString(Card);
		for (const TCHAR *Rank : {TEXT("Elite"), TEXT("Mini-boss"), TEXT("Boss")})
		{
			TestFalse(FString::Printf(TEXT("no %s"), Rank), Shown.Contains(Rank));
		}
	});

	It("hands the prompt's choice over once", [this]()
	{
		UDuplicateDropWidget *Prompt = NewObject<UDuplicateDropWidget>();
		int32 Calls = 0;
		EDuplicateChoice Got = EDuplicateChoice::Replace;
		Prompt->SetView(WoRTrialPoolLook::MakeDuplicateExample(), [&Calls, &Got](EDuplicateChoice Choice) { ++Calls; Got = Choice; });
		Prompt->MoveSelection(-1);
		TestEqual(TEXT("Up from the first wraps to Convert"), Prompt->GetSelectedChoice(), 2);
		Prompt->Choose(EDuplicateChoice::Convert);
		Prompt->Choose(EDuplicateChoice::Add);
		TestEqual(TEXT("once"), Calls, 1);
		TestTrue(TEXT("the first choice"), Got == EDuplicateChoice::Convert);
	});
}

#endif
