#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Animation/AnimMontage.h"
#include "Combat/CombatNotify.h"
#include "Debug/Combat/MontageNotifyTimeDebug.h"

namespace
{
	constexpr float MONTAGE_LENGTH = 2.0f;
	constexpr float IMPACT_TIME = 0.5f;
	constexpr float LATE_TIME = 1.5f;
	constexpr float TELEGRAPH_LEAD = 0.3f;

	UAnimMontage *MakeMontage()
	{
		UAnimMontage *Montage = NewObject<UAnimMontage>(GetTransientPackage());
		Montage->SetCompositeLength(MONTAGE_LENGTH);
		for (const float Time : {IMPACT_TIME, LATE_TIME})
		{
			UCombatNotify *Notify = NewObject<UCombatNotify>(Montage);
			Notify->TelegraphLeadSeconds = TELEGRAPH_LEAD;
			FAnimNotifyEvent &Event = Montage->Notifies.AddDefaulted_GetRef();
			Event.Link(Montage, Time);
			Event.Notify = Notify;
			Event.NotifyName = TEXT("Impact0");
		}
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
		TestEqual(TEXT("first notify unmoved"), Montage->Notifies[0].GetTime(), IMPACT_TIME);
		TestEqual(TEXT("second notify unmoved"), Montage->Notifies[1].GetTime(), LATE_TIME);
	});

	It("does not save a transient montage", [this]()
	{
		AddExpectedError(TEXT("is transient"), EAutomationExpectedErrorFlags::Contains, 1);
		TestFalse(TEXT("transient"), WoRMontageNotifyTime::SaveMontage(*MakeMontage()));
	});
}

#endif
