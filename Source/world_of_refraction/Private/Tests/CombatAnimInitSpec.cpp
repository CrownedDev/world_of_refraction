
#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/CombatAnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FCombatAnimInitSpec, "WoR.Combat.AnimInit", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FCombatAnimInitSpec)

void FCombatAnimInitSpec::Define()
{
	It("keeps the montage notify bound once when the init runs twice on one instance", [this]()
	{
		USkeletalMeshComponent *Mesh = NewObject<USkeletalMeshComponent>(GetTransientPackage());
		UAnimInstance *Anim = NewObject<UCombatAnimInstance>(Mesh);
		Anim->NativeInitializeAnimation();
		Anim->NativeInitializeAnimation();
		TestEqual(TEXT("bound once"), Anim->OnPlayMontageNotifyBegin.GetAllObjects().Num(), 1);
	});

	It("S-145: a stopped copy of the clip that ends under a new cast of it leaves the new one playing", [this]()
	{
		USkeletalMeshComponent *Mesh = NewObject<USkeletalMeshComponent>(GetTransientPackage());
		UCombatAnimInstance *Anim = NewObject<UCombatAnimInstance>(Mesh);
		UAnimMontage *Cast = NewObject<UAnimMontage>(GetTransientPackage());  // AN_Cast_PrepareAndFire, cast twice in a row
		constexpr int32 CutCopy = 1;
		constexpr int32 NewCopy = 2;
		Anim->CurrentActionMontage = Cast;
		Anim->CurrentActionInstanceId = NewCopy;
		Anim->bIsPlayingAction = true;

		Anim->OnActionMontageEndedInternal(Cast, /*bInterrupted=*/true, CutCopy);
		TestTrue(TEXT("the new cast still plays"), Anim->IsPlayingAction());
		TestTrue(TEXT("and stays the current clip"), Anim->CurrentActionMontage == Cast && Anim->CurrentActionInstanceId == NewCopy);
		Anim->OnActionMontageEndedInternal(Cast, /*bInterrupted=*/false, NewCopy);
		TestFalse(TEXT("its own end ends it"), Anim->IsPlayingAction());
		TestNull(TEXT("and lets go of the clip"), Anim->CurrentActionMontage);
	});
}

#endif
