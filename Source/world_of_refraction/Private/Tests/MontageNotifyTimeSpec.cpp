#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Animation/AnimMontage.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Combat/CombatConstants.h"
#include "Combat/CombatNotify.h"
#include "RootMotionModifier_SkewWarp.h"
#include "Debug/Combat/MontageNotifyTimeDebug.h"

namespace
{
	constexpr float MONTAGE_LENGTH = 2.0f;
	constexpr float IMPACT_TIME = 0.5f;
	constexpr float LATE_TIME = 1.5f;
	constexpr float TELEGRAPH_LEAD = 0.3f;
	constexpr float WINDOW_START = 0.2f;
	constexpr float WINDOW_LENGTH = 0.4f;

	UAnimMontage *MakeMontage()
	{
		UAnimMontage *Montage = NewObject<UAnimMontage>(GetTransientPackage());
		Montage->SetCompositeLength(MONTAGE_LENGTH);
		Montage->AnimNotifyTracks.Add(FAnimNotifyTrack(TEXT("1"), FLinearColor::White));
		for (const float Time : {IMPACT_TIME, LATE_TIME})
		{
			UCombatNotify *Notify = NewObject<UCombatNotify>(Montage);
			Notify->TelegraphLeadSeconds = TELEGRAPH_LEAD;
			FAnimNotifyEvent &Event = Montage->Notifies.AddDefaulted_GetRef();
			Event.Link(Montage, Time);
			Event.Notify = Notify;
			Event.NotifyName = TEXT("Impact0");
		}
		Montage->RefreshCacheData();
		return Montage;
	}
}

BEGIN_DEFINE_SPEC(FMontageNotifyTimeSpec, "WoR.Anim.NotifyTime", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FMontageNotifyTimeSpec)

void FMontageNotifyTimeSpec::Define()
{
	It("lists each notify's index, class, time and telegraph lead", [this]()
	{
		const FString List = WoRMontageNotifyTime::GetNotifiesString(*MakeMontage());
		TestTrue(TEXT("first notify"), List.Contains(TEXT("[0] CombatNotify Impact0 at 0.500 s (telegraph lead 0.30 s)")));
		TestTrue(TEXT("second notify"), List.Contains(TEXT("[1] CombatNotify Impact0 at 1.500 s")));
	});

	It("moves a notify inside the montage and re-sorts by time", [this]()
	{
		UAnimMontage *Montage = MakeMontage();
		TestEqual(TEXT("accepted"), WoRMontageNotifyTime::SetNotifyTime(*Montage, 0, 1.8f), FString());
		TestEqual(TEXT("the other notify is now first"), Montage->Notifies[0].GetTime(), LATE_TIME);
		TestEqual(TEXT("the moved notify is last, at its new time"), Montage->Notifies[1].GetTime(), 1.8f);
		TestEqual(TEXT("the montage end itself is allowed"), WoRMontageNotifyTime::SetNotifyTime(*Montage, 0, MONTAGE_LENGTH), FString());
	});

	It("refuses a time outside the montage or a missing index, and changes nothing", [this]()
	{
		UAnimMontage *Montage = MakeMontage();
		TestFalse(TEXT("before the start"), WoRMontageNotifyTime::SetNotifyTime(*Montage, 0, -0.1f).IsEmpty());
		TestFalse(TEXT("past the end"), WoRMontageNotifyTime::SetNotifyTime(*Montage, 0, MONTAGE_LENGTH + 0.1f).IsEmpty());
		TestFalse(TEXT("no such notify"), WoRMontageNotifyTime::SetNotifyTime(*Montage, 2, 1.0f).IsEmpty());
		TestFalse(TEXT("not a number"), WoRMontageNotifyTime::SetNotifyTime(*Montage, 0, NAN).IsEmpty());
		TestEqual(TEXT("first notify unmoved"), Montage->Notifies[0].GetTime(), IMPACT_TIME);
		TestEqual(TEXT("second notify unmoved"), Montage->Notifies[1].GetTime(), LATE_TIME);
	});

	It("moves a notify state with its duration, and refuses an end past the montage", [this]()
	{
		UAnimMontage *Montage = MakeMontage();
		FAnimNotifyEvent &Window = Montage->Notifies.AddDefaulted_GetRef();
		Window.Link(Montage, WINDOW_START);
		Window.NotifyStateClass = NewObject<UAnimNotifyState_MotionWarping>(Montage);
		Window.SetDuration(WINDOW_LENGTH);
		Window.EndLink.Link(Montage, WINDOW_START + WINDOW_LENGTH);
		Montage->RefreshCacheData();
		TestEqual(TEXT("precondition: the window sorts first"), Montage->Notifies[0].GetDuration(), WINDOW_LENGTH);
		TestFalse(TEXT("its end would pass the montage"), WoRMontageNotifyTime::SetNotifyTime(*Montage, 0, MONTAGE_LENGTH - WINDOW_LENGTH / 2).IsEmpty());
		TestEqual(TEXT("accepted"), WoRMontageNotifyTime::SetNotifyTime(*Montage, 0, 1.0f), FString());
		const FAnimNotifyEvent *Moved = Montage->Notifies.FindByPredicate([](const FAnimNotifyEvent &Event) { return Event.GetDuration() > 0.0f; });
		if (!TestNotNull(TEXT("the window"), Moved)) return;
		TestEqual(TEXT("new start"), Moved->GetTime(), 1.0f);
		TestEqual(TEXT("same duration"), Moved->GetDuration(), WINDOW_LENGTH);
		TestEqual(TEXT("end follows"), Moved->EndLink.GetTime(), 1.0f + WINDOW_LENGTH);
	});

	It("S-101b: adds a Combat Notify of a family at a time, indexed after that family's notifies", [this]()
	{
		UAnimMontage *Montage = MakeMontage();
		CastChecked<UCombatNotify>(Montage->Notifies[1].Notify)->Index = 1; // the fixture's two are both Impact0
		TestEqual(TEXT("Impact accepted"), WoRMontageNotifyTime::AddCombatNotify(*Montage, ECombatNotifyFamily::Impact, 1.8f), FString());
		TestEqual(TEXT("Cast accepted"), WoRMontageNotifyTime::AddCombatNotify(*Montage, ECombatNotifyFamily::Cast, 0.1f), FString());
		TestEqual(TEXT("four notifies"), Montage->Notifies.Num(), 4);
		const UCombatNotify *Cast0 = Cast<UCombatNotify>(Montage->Notifies[0].Notify);
		const UCombatNotify *Impact2 = Cast<UCombatNotify>(Montage->Notifies[3].Notify);
		if (!TestNotNull(TEXT("the Cast sorts first"), Cast0) || !TestNotNull(TEXT("the Impact sorts last"), Impact2)) return;
		TestTrue(TEXT("Cast family"), Cast0->Family == ECombatNotifyFamily::Cast);
		TestTrue(TEXT("Cast colour, not the Impact default"), Cast0->NotifyColor != GetDefault<UCombatNotify>()->NotifyColor);
		TestEqual(TEXT("first Cast is Cast0"), Cast0->Index, 0);
		TestEqual(TEXT("third Impact is Impact2"), Impact2->Index, 2);
		TestEqual(TEXT("at its time"), Montage->Notifies[3].GetTime(), 1.8f);
		TestEqual(TEXT("named after its family and index"), Montage->Notifies[3].NotifyName, FName(TEXT("Impact2")));
		TestTrue(TEXT("owned by the montage"), Impact2->GetOuter() == Montage);
	});

	It("S-101b: adds the first notify to a montage with none", [this]()
	{
		UAnimMontage *Montage = NewObject<UAnimMontage>(GetTransientPackage());
		Montage->SetCompositeLength(MONTAGE_LENGTH);
		TestEqual(TEXT("accepted"), WoRMontageNotifyTime::AddCombatNotify(*Montage, ECombatNotifyFamily::Impact, IMPACT_TIME), FString());
		TestEqual(TEXT("one notify track"), Montage->AnimNotifyTracks.Num(), 1);
		if (!TestEqual(TEXT("one notify"), Montage->Notifies.Num(), 1)) return;
		TestEqual(TEXT("Impact0"), Montage->Notifies[0].NotifyName, FName(TEXT("Impact0")));
	});

	It("S-101b: refuses to add outside the montage, and changes nothing", [this]()
	{
		UAnimMontage *Montage = MakeMontage();
		TestFalse(TEXT("before the start"), WoRMontageNotifyTime::AddCombatNotify(*Montage, ECombatNotifyFamily::Impact, -0.1f).IsEmpty());
		TestFalse(TEXT("past the end"), WoRMontageNotifyTime::AddCombatNotify(*Montage, ECombatNotifyFamily::Impact, MONTAGE_LENGTH + 0.1f).IsEmpty());
		TestFalse(TEXT("not a number"), WoRMontageNotifyTime::AddCombatNotify(*Montage, ECombatNotifyFamily::Impact, NAN).IsEmpty());
		TestFalse(TEXT("before the family's last notify"), WoRMontageNotifyTime::AddCombatNotify(*Montage, ECombatNotifyFamily::Impact, 1.0f).IsEmpty());
		TestEqual(TEXT("still two notifies"), Montage->Notifies.Num(), 2);
		TestEqual(TEXT("another family may go earlier"), WoRMontageNotifyTime::AddCombatNotify(*Montage, ECombatNotifyFamily::Cast, 1.0f), FString());
	});

	It("S-101c: adds a warp window with the game's settings: skew warp to WarpTarget, remaining root motion subtracted", [this]()
	{
		UAnimMontage *Montage = MakeMontage();
		TestEqual(TEXT("accepted"), WoRMontageNotifyTime::AddWarpWindow(*Montage, WINDOW_START, WINDOW_LENGTH), FString());
		const FAnimNotifyEvent *Window = Montage->Notifies.FindByPredicate([](const FAnimNotifyEvent &Event) { return Event.GetDuration() > 0.0f; });
		if (!TestNotNull(TEXT("the window"), Window)) return;
		TestEqual(TEXT("start"), Window->GetTime(), WINDOW_START);
		TestEqual(TEXT("duration"), Window->GetDuration(), WINDOW_LENGTH);
		TestEqual(TEXT("end"), Window->EndLink.GetTime(), WINDOW_START + WINDOW_LENGTH);
		const UAnimNotifyState_MotionWarping *State = Cast<UAnimNotifyState_MotionWarping>(Window->NotifyStateClass);
		const URootMotionModifier_SkewWarp *Warp = State ? Cast<URootMotionModifier_SkewWarp>(State->RootMotionModifier) : nullptr;
		if (!TestNotNull(TEXT("a skew warp"), Warp)) return;
		TestEqual(TEXT("ApproachWarp's target"), Warp->WarpTargetName, FName(CombatConstants::WARP_TARGET_NAME));
		TestTrue(TEXT("remaining root motion subtracted"), Warp->bSubtractRemainingRootMotion);
		TestTrue(TEXT("owned by the montage"), State->GetOuter() == Montage);
	});

	It("S-101c: copies another montage's warp settings into its own objects", [this]()
	{
		UAnimMontage *Source = MakeMontage();
		WoRMontageNotifyTime::AddWarpWindow(*Source, WINDOW_START, WINDOW_LENGTH);
		const FAnimNotifyEvent *SourceWindow = Source->Notifies.FindByPredicate([](const FAnimNotifyEvent &Event) { return Event.GetDuration() > 0.0f; });
		URootMotionModifier_SkewWarp *SourceWarp = SourceWindow ? Cast<URootMotionModifier_SkewWarp>(Cast<UAnimNotifyState_MotionWarping>(SourceWindow->NotifyStateClass)->RootMotionModifier) : nullptr;
		if (!TestNotNull(TEXT("the source warp"), SourceWarp)) return;
		SourceWarp->WarpTargetName = TEXT("OtherTarget");
		SourceWarp->bSubtractRemainingRootMotion = false;

		UAnimMontage *Montage = MakeMontage();
		TestEqual(TEXT("accepted"), WoRMontageNotifyTime::AddWarpWindow(*Montage, LATE_TIME - WINDOW_LENGTH, WINDOW_LENGTH, Source), FString());
		const FAnimNotifyEvent *Window = Montage->Notifies.FindByPredicate([](const FAnimNotifyEvent &Event) { return Event.GetDuration() > 0.0f; });
		const UAnimNotifyState_MotionWarping *State = Window ? Cast<UAnimNotifyState_MotionWarping>(Window->NotifyStateClass) : nullptr;
		const URootMotionModifier_SkewWarp *Warp = State ? Cast<URootMotionModifier_SkewWarp>(State->RootMotionModifier) : nullptr;
		if (!TestNotNull(TEXT("the copied warp"), Warp)) return;
		TestEqual(TEXT("its target name"), Warp->WarpTargetName, FName(TEXT("OtherTarget")));
		TestFalse(TEXT("its root motion setting"), Warp->bSubtractRemainingRootMotion);
		TestTrue(TEXT("its own copy"), Warp != SourceWarp && State->GetOuter() == Montage && Warp->GetOuter() == State);
		TestEqual(TEXT("at the asked time"), Window->GetTime(), LATE_TIME - WINDOW_LENGTH);
	});

	It("S-101c: refuses a window of no length, outside the montage, a second one, or a copy-from without one", [this]()
	{
		UAnimMontage *Montage = MakeMontage();
		TestFalse(TEXT("no length"), WoRMontageNotifyTime::AddWarpWindow(*Montage, WINDOW_START, 0.0f).IsEmpty());
		TestFalse(TEXT("ends past the montage"), WoRMontageNotifyTime::AddWarpWindow(*Montage, MONTAGE_LENGTH - WINDOW_LENGTH / 2, WINDOW_LENGTH).IsEmpty());
		TestFalse(TEXT("copy-from without a window"), WoRMontageNotifyTime::AddWarpWindow(*Montage, WINDOW_START, WINDOW_LENGTH, MakeMontage()).IsEmpty());
		TestEqual(TEXT("nothing added"), Montage->Notifies.Num(), 2);
		TestEqual(TEXT("the first"), WoRMontageNotifyTime::AddWarpWindow(*Montage, WINDOW_START, WINDOW_LENGTH), FString());
		TestFalse(TEXT("a second"), WoRMontageNotifyTime::AddWarpWindow(*Montage, 1.0f, WINDOW_LENGTH).IsEmpty());
		TestEqual(TEXT("one window"), Montage->Notifies.Num(), 3);
	});

	It("does not save a transient montage", [this]()
	{
		AddExpectedError(TEXT("is transient"), EAutomationExpectedErrorFlags::Contains, 1);
		TestFalse(TEXT("transient"), WoRMontageNotifyTime::SaveMontage(*MakeMontage()));
	});
}

#endif
