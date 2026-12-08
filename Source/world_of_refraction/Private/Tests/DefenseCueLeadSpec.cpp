// S-136: a skill leg whose first hit comes right as it starts gets that hit's guard cue during its dash, the usual lead before it

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Animation/AnimMontage.h"
#include "UObject/StrongObjectPtr.h"
#include "WoRTestWorld.h"
#include "DefenseOutcomeRecorder.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/CombatNotify.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Skills/Definitions/AbilityData.h"

namespace
{
	constexpr float CUE_LEAD_SPEC_DASH_SECONDS = 0.6f;
	constexpr float CUE_LEAD_SPEC_SKILL_SECONDS = 1.0f;
	constexpr float CUE_LEAD_SPEC_FIRST_HIT = 0.03f;  // CrossCut's first hit, 0.03 s into its skill leg
	constexpr float CUE_LEAD_SPEC_LATER_HIT = 0.5f;
	/** The test world ticks 0.01 s a frame. */
	constexpr float CUE_LEAD_SPEC_FRAME_SECONDS = 0.01f;

	UAnimMontage *MakeMontage(float Length, TArray<float> ImpactTimes = {})
	{
		UAnimMontage *Montage = NewObject<UAnimMontage>(GetTransientPackage());
		Montage->SetCompositeLength(Length);
		Montage->AnimNotifyTracks.Add(FAnimNotifyTrack(TEXT("1"), FLinearColor::White));
		for (int32 Index = 0; Index < ImpactTimes.Num(); ++Index)
		{
			UCombatNotify *Notify = NewObject<UCombatNotify>(Montage);
			Notify->Index = Index;
			FAnimNotifyEvent &Event = Montage->Notifies.AddDefaulted_GetRef();
			Event.Link(Montage, ImpactTimes[Index]);
			Event.Notify = Notify;
		}
		Montage->RefreshCacheData();
		return Montage;
	}
}

BEGIN_DEFINE_SPEC(FDefenseCueLeadSpec, "WoR.Combat.DefenseCueLead", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FDefenseCueLeadSpec)

void FDefenseCueLeadSpec::Define()
{
	AfterEach([this]() { TestWorld.Reset(); });

	It("cues a hit 0.03 s into the skill leg during the dash, the usual lead before it, and not again when the skill leg starts", [this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		if (!TestTrue(TEXT("test world"), TestWorld->Create())) return;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		UDefenseSystem *Defense = TestWorld->GetSubsystem<UDefenseSystem>();
		AActor *Attacker = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *Defender = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("executor, defence and both fighters"), Executor && Defense && Attacker && Defender)) return;
		TStrongObjectPtr<UDefenseOutcomeRecorder> Cues(NewObject<UDefenseOutcomeRecorder>());
		Cues->Listen(Defense, Defender);

		UAbilityData *Skill = NewObject<UAbilityData>(GetTransientPackage());
		Skill->ApproachMontage = MakeMontage(CUE_LEAD_SPEC_DASH_SECONDS);
		Skill->SkillMontage = MakeMontage(CUE_LEAD_SPEC_SKILL_SECONDS, {CUE_LEAD_SPEC_FIRST_HIT, CUE_LEAD_SPEC_LATER_HIT});
		Executor->CurrentExecutionContext.Emplace();
		Executor->CurrentExecutionContext->Executor = Attacker;
		Executor->CurrentExecutionContext->bInProgress = true;
		Executor->CurrentExecutionContext->PendingDefenses.Add(Defender);
		Executor->bWaitingForAnimationEnd = true;
		Executor->BeginMontageChain(Attacker, Skill, 1.0f);

		const float FirstCueAt = CUE_LEAD_SPEC_DASH_SECONDS + CUE_LEAD_SPEC_FIRST_HIT - DefenseCueRules::DEFENSE_ICON_LEAD_SECONDS;
		TestWorld->Tick(FMath::FloorToInt(FirstCueAt / CUE_LEAD_SPEC_FRAME_SECONDS) - 2);
		TestEqual(TEXT("no cue yet, early in the dash"), Cues->CuesSeen, 0);
		TestWorld->Tick(FMath::CeilToInt((CUE_LEAD_SPEC_DASH_SECONDS - FirstCueAt) / CUE_LEAD_SPEC_FRAME_SECONDS) + 2);
		TestEqual(TEXT("the first hit's cue showed during the dash"), Cues->CuesSeen, 1);

		Executor->OnActionAnimationEnded(Skill->ApproachMontage, false);
		TestWorld->Tick(1);
		TestEqual(TEXT("the skill leg's start does not cue the first hit again"), Cues->CuesSeen, 1);
		TestWorld->Tick(FMath::CeilToInt(CUE_LEAD_SPEC_LATER_HIT / CUE_LEAD_SPEC_FRAME_SECONDS));
		TestEqual(TEXT("the later hit is cued from the skill leg as before"), Cues->CuesSeen, 2);
		Executor->CurrentExecutionContext.Reset();
	});
}

#endif
