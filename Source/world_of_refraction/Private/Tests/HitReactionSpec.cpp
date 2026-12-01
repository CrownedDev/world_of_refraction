// S-27

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Animation/AnimMontage.h"
#include "Character/CharacterData.h"
#include "Combat/Mechanics/HitReaction.h"

namespace
{
	constexpr int32 HIT_REACT_TEST_MAX_HP = 100;
	constexpr int32 HIT_REACT_TEST_SMALL_HIT = 10;
	constexpr float HIT_REACT_TEST_DISTANCE = 200.0f;
}

BEGIN_DEFINE_SPEC(FHitReactionSpec, "WoR.Combat.HitReaction", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	EHitReaction SideOf(const FVector &AttackerOffset) const
	{
		return HitReaction::PickSide(FVector::ForwardVector, FVector::ZeroVector, AttackerOffset * HIT_REACT_TEST_DISTANCE);
	}
END_DEFINE_SPEC(FHitReactionSpec)

void FHitReactionSpec::Define()
{
	It("picks the side the attacker stands on, against the defender's facing", [this]()
	{
		TestEqual(TEXT("ahead: front"), SideOf(FVector::ForwardVector), EHitReaction::Front);
		TestEqual(TEXT("behind: back"), SideOf(-FVector::ForwardVector), EHitReaction::Back);
		TestEqual(TEXT("on its right: right"), SideOf(FVector::RightVector), EHitReaction::Right);
		TestEqual(TEXT("on its left: left"), SideOf(-FVector::RightVector), EHitReaction::Left);
		TestEqual(TEXT("ahead and a little right: still front"), SideOf(FVector(1.0f, 0.5f, 0.0f)), EHitReaction::Front);
		TestEqual(TEXT("height does not count"), SideOf(FVector(-1.0f, 0.0f, 5.0f)), EHitReaction::Back);
		TestEqual(TEXT("same place: front"), HitReaction::PickSide(FVector::ForwardVector, FVector::ZeroVector, FVector::ZeroVector), EHitReaction::Front);
	});

	It("plays light by side, heavy on a crit or a big hit", [this]()
	{
		const int32 Big = FMath::CeilToInt(HIT_REACT_TEST_MAX_HP * HitReaction::HEAVY_SHARE_OF_MAX_HP);
		TestEqual(TEXT("a small hit: light, by side"), HitReaction::Pick(EHitReaction::Left, HIT_REACT_TEST_SMALL_HIT, HIT_REACT_TEST_MAX_HP, false, false, false, false), EHitReaction::Left);
		TestEqual(TEXT("a crit: heavy"), HitReaction::Pick(EHitReaction::Left, HIT_REACT_TEST_SMALL_HIT, HIT_REACT_TEST_MAX_HP, true, false, false, false), EHitReaction::Heavy);
		TestEqual(TEXT("a quarter of Max HP: heavy"), HitReaction::Pick(EHitReaction::Back, Big, HIT_REACT_TEST_MAX_HP, false, false, false, false), EHitReaction::Heavy);
		TestEqual(TEXT("just under a quarter: light"), HitReaction::Pick(EHitReaction::Back, Big - 1, HIT_REACT_TEST_MAX_HP, false, false, false, false), EHitReaction::Back);
	});

	It("skips no damage, a Perfect Guard and a fallen defender; a normal Guard is light", [this]()
	{
		TestEqual(TEXT("0 damage: none"), HitReaction::Pick(EHitReaction::Front, 0, HIT_REACT_TEST_MAX_HP, true, false, false, false), EHitReaction::None);
		TestEqual(TEXT("Perfect Guard: none"), HitReaction::Pick(EHitReaction::Front, HIT_REACT_TEST_SMALL_HIT, HIT_REACT_TEST_MAX_HP, false, true, true, false), EHitReaction::None);
		TestEqual(TEXT("fallen: none (the downed pose plays)"), HitReaction::Pick(EHitReaction::Front, HIT_REACT_TEST_MAX_HP, HIT_REACT_TEST_MAX_HP, true, false, false, true), EHitReaction::None);
		TestEqual(TEXT("a guarded crit: light"), HitReaction::Pick(EHitReaction::Right, HIT_REACT_TEST_MAX_HP, HIT_REACT_TEST_MAX_HP, true, true, false, false), EHitReaction::Right);
	});

	It("falls back to the light Front montage when a side or the heavy one is missing", [this]()
	{
		UCharacterData *Data = NewObject<UCharacterData>(GetTransientPackage());
		UAnimMontage *Front = NewObject<UAnimMontage>(GetTransientPackage());
		UAnimMontage *Back = NewObject<UAnimMontage>(GetTransientPackage());
		Data->HitLightFrontMontage = Front;
		Data->HitLightBackMontage = Back;
		TestTrue(TEXT("back: its own"), HitReaction::GetMontage(Data, EHitReaction::Back).Get() == Back);
		TestTrue(TEXT("left missing: front"), HitReaction::GetMontage(Data, EHitReaction::Left).Get() == Front);
		TestTrue(TEXT("heavy missing: front"), HitReaction::GetMontage(Data, EHitReaction::Heavy).Get() == Front);
		TestTrue(TEXT("none: no montage"), HitReaction::GetMontage(Data, EHitReaction::None).IsNull());
		TestTrue(TEXT("no data: no montage"), HitReaction::GetMontage(nullptr, EHitReaction::Front).IsNull());
	});
}

#endif
