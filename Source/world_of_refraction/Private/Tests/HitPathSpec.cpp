// Q-031, Q-032, D-092

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/CombatPresentationComponent.h"
#include "Combat/Damage/DamageCalculator.h"
#include "ElementDamageRecorder.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"

namespace
{
	constexpr int32 HIT_PATH_TEST_BASE = 100;
	constexpr float HIT_PATH_TEST_REFLECT_PERCENT = 50.0f;
	constexpr int32 HIT_PATH_TEST_EFFECT_TURNS = 3;
	constexpr int32 HIT_PATH_TEST_TOUGH_HP = 10000;
	constexpr float HIT_PATH_TEST_LAST_STAND_PERCENT = 50.0f;
	constexpr int32 HIT_PATH_TEST_LAST_STAND_ID = 1;
	constexpr int32 HIT_PATH_TEST_FRAIL_HP = 10;
	constexpr int32 HIT_PATH_TEST_HEAVY_HP = 200;
	constexpr float HIT_PATH_TEST_BEHIND = 300.0f;
	constexpr float HIT_PATH_TEST_GUARD_FACTOR = 0.5f;
}

BEGIN_DEFINE_SPEC(FHitPathSpec, "WoR.Combat.HitPath",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
TUniquePtr<FWoRTestWorld> TestWorld;
UActionExecutor *Executor = nullptr;
AActor *Attacker = nullptr;

FActionHitInput DamageOnlyHit(AActor *Target, EActionType ActionType) const
{
	FActionHitInput Hit;
	Hit.Attacker = Attacker;
	Hit.Target = Target;
	Hit.ActionType = ActionType;
	Hit.BaseDamage = HIT_PATH_TEST_BASE;
	Hit.bCanCrit = false;
	return Hit;
}

AActor *SpawnWithHP(int32 HP)
{
	AActor *Target = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
	UCharacterDataComponent *Comp = Target->FindComponentByClass<UCharacterDataComponent>();
	Comp->MaxHP = HP;
	Comp->CurrentHP = HP;
	return Target;
}

AActor *SpawnTough()
{
	return SpawnWithHP(HIT_PATH_TEST_TOUGH_HP);
}

AActor *SpawnWithReflect(ESkillEffectType ReflectType, int32 HP = HIT_PATH_TEST_TOUGH_HP, ESpellElement Scope = ESpellElement::None)
{
	AActor *Target = SpawnWithHP(HP);
	FActiveSkillEffect Reflect = FActiveSkillEffect::CreateBuff(TEXT("Test reflect"), 0, ReflectType, HIT_PATH_TEST_REFLECT_PERCENT,
																HIT_PATH_TEST_EFFECT_TURNS);
	Reflect.Element = Scope;
	TestWorld->GetSubsystem<USkillEffectManager>()->ApplyEffect(Target, Reflect, Target);
	return Target;
}

FActionHitInput ElementHit(AActor *Target, ESpellElement Element) const
{
	FActionHitInput Hit = DamageOnlyHit(Target, EActionType::Spell);
	Hit.Element = Element;
	return Hit;
}

int32 AttackerHP() const
{
	return Attacker->FindComponentByClass<UCharacterDataComponent>()->CurrentHP;
}

int32 ReflectedShare(int32 Dealt) const
{
	return FMath::RoundToInt(Dealt * HIT_PATH_TEST_REFLECT_PERCENT / 100.0f);
}
END_DEFINE_SPEC(FHitPathSpec)

void FHitPathSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world created"), TestWorld->Create());
		Executor = TestWorld->GetSubsystem<UActionExecutor>();
		Attacker = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
	});

	AfterEach([this]()
	{
		TestWorld.Reset();
		Executor = nullptr;
		Attacker = nullptr;
	});

	It("ApplyDamage deals the damage calculator's number, as before the merge", [this]()
	{
		UDamageCalculator *Calculator = TestWorld->GetSubsystem<UDamageCalculator>();
		if (!TestTrue(TEXT("setup"), Executor && Attacker && Calculator))
		{
			return;
		}
		AActor *Target = SpawnTough();
		FDamageCalculationInput Input;
		Input.BaseDamage = HIT_PATH_TEST_BASE;
		Input.Element = ESpellElement::Fire;
		Input.bCanCrit = false;
		const int32 Expected = Calculator->CalculateDamage(Attacker, Target, Input).FinalDamage;
		TestTrue(TEXT("a number to compare"), Expected > 0);
		TestEqual(TEXT("ApplyDamage"),
				  Executor->ApplyDamage(Attacker, Target, HIT_PATH_TEST_BASE, ESpellElement::Fire, false).DamageDealt, Expected);
	});

	It("ApplyDamage is reflected like any hit", [this]()
	{
		if (!TestTrue(TEXT("setup"), Executor && Attacker))
		{
			return;
		}
		AActor *Target = SpawnWithReflect(ESkillEffectType::DamageReflect);
		const int32 HPBefore = AttackerHP();
		const int32 Dealt = Executor->ApplyDamage(Attacker, Target, HIT_PATH_TEST_BASE, ESpellElement::None, false).DamageDealt;
		TestTrue(TEXT("a reflect to measure"), ReflectedShare(Dealt) > 0);
		TestEqual(TEXT("attacker lost the reflected share"), HPBefore - AttackerHP(), ReflectedShare(Dealt));
	});

	It("spell reflect hits spells only, physical reflect abilities only", [this]()
	{
		if (!TestTrue(TEXT("setup"), Executor && Attacker))
		{
			return;
		}
		int32 HPBefore = AttackerHP();
		Executor->ApplyHit(DamageOnlyHit(SpawnWithReflect(ESkillEffectType::ReflectSpellDamage), EActionType::Ability));
		TestEqual(TEXT("an ability isn't spell-reflected"), AttackerHP(), HPBefore);
		const int32 SpellDealt =
			Executor->ApplyHit(DamageOnlyHit(SpawnWithReflect(ESkillEffectType::ReflectSpellDamage), EActionType::Spell)).DamageDealt;
		TestEqual(TEXT("a spell is"), HPBefore - AttackerHP(), ReflectedShare(SpellDealt));

		HPBefore = AttackerHP();
		Executor->ApplyHit(DamageOnlyHit(SpawnWithReflect(ESkillEffectType::ReflectPhysicalDamage), EActionType::Spell));
		TestEqual(TEXT("a spell isn't physical-reflected"), AttackerHP(), HPBefore);
		const int32 AbilityDealt =
			Executor->ApplyHit(DamageOnlyHit(SpawnWithReflect(ESkillEffectType::ReflectPhysicalDamage), EActionType::Ability)).DamageDealt;
		TestEqual(TEXT("an ability is"), HPBefore - AttackerHP(), ReflectedShare(AbilityDealt));
	});

	It("a Fire-scoped reflect bounces Fire hits only; an unscoped one every hit (B-042j3, D-092)", [this]()
	{
		if (!TestTrue(TEXT("setup"), Executor && Attacker))
		{
			return;
		}
		AActor *FireWarded = SpawnWithReflect(ESkillEffectType::DamageReflect, HIT_PATH_TEST_TOUGH_HP, ESpellElement::Fire);
		int32 HPBefore = AttackerHP();
		const int32 FireDealt = Executor->ApplyHit(ElementHit(FireWarded, ESpellElement::Fire)).DamageDealt;
		TestTrue(TEXT("a Fire hit to measure"), FireDealt > 0);
		TestEqual(TEXT("a Fire hit is reflected"), HPBefore - AttackerHP(), ReflectedShare(FireDealt));
		HPBefore = AttackerHP();
		const int32 WaterDealt = Executor->ApplyHit(ElementHit(FireWarded, ESpellElement::Water)).DamageDealt;
		TestTrue(TEXT("a Water hit lands"), WaterDealt > 0);
		TestEqual(TEXT("a Water hit is not"), HPBefore - AttackerHP(), 0);

		AActor *Unscoped = SpawnWithReflect(ESkillEffectType::DamageReflect);
		HPBefore = AttackerHP();
		const int32 Dealt = Executor->ApplyHit(ElementHit(Unscoped, ESpellElement::Water)).DamageDealt;
		TestEqual(TEXT("an unscoped reflect bounces a Water hit"), HPBefore - AttackerHP(), ReflectedShare(Dealt));
	});

	It("an overkilling hit reflects a share of the HP the target lost (Q-032)", [this]()
	{
		if (!TestTrue(TEXT("setup"), Executor && Attacker))
		{
			return;
		}
		const int32 HPBefore = AttackerHP();
		const FCombatHitResult Hit =
			Executor->ApplyHit(DamageOnlyHit(SpawnWithReflect(ESkillEffectType::DamageReflect, HIT_PATH_TEST_FRAIL_HP), EActionType::None));
		TestTrue(TEXT("the hit killed"), Hit.bTargetDied);
		TestEqual(TEXT("lost only its HP"), Hit.DamageDealt, HIT_PATH_TEST_FRAIL_HP);
		TestEqual(TEXT("reflect is a share of that"), HPBefore - AttackerHP(), ReflectedShare(HIT_PATH_TEST_FRAIL_HP));
	});

	It("a Last Stand save still reflects a share of the HP the target had (Q-032)", [this]()
	{
		if (!TestTrue(TEXT("setup"), Executor && Attacker))
		{
			return;
		}
		AActor *Target = SpawnWithReflect(ESkillEffectType::DamageReflect, HIT_PATH_TEST_FRAIL_HP);
		TestWorld->GetSubsystem<USkillEffectManager>()->ApplyEffect(
			Target,
			FActiveSkillEffect::CreateBuff(TEXT("Test last stand"), HIT_PATH_TEST_LAST_STAND_ID, ESkillEffectType::LastStand, HIT_PATH_TEST_LAST_STAND_PERCENT,
										   HIT_PATH_TEST_EFFECT_TURNS),
			Target);
		const int32 HPBefore = AttackerHP();
		const FCombatHitResult Hit = Executor->ApplyHit(DamageOnlyHit(Target, EActionType::None));
		TestFalse(TEXT("Last Stand saved it"), Hit.bTargetDied);
		TestEqual(TEXT("reflect is a share of the HP it had"), HPBefore - AttackerHP(), ReflectedShare(HIT_PATH_TEST_FRAIL_HP));
	});

	It("DoubleHit skips its second hit when the first one killed (Q-032)", [this]()
	{
		if (!TestTrue(TEXT("setup"), Executor && Attacker))
		{
			return;
		}
		USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
		Effects->ApplyEffect(Attacker,
							 FActiveSkillEffect::CreateBuff(TEXT("Test double hit"), 0, ESkillEffectType::DoubleHit, 0.0f,
															HIT_PATH_TEST_EFFECT_TURNS),
							 Attacker);
		UElementDamageRecorder *Recorder = NewObject<UElementDamageRecorder>();
		Recorder->Listen(Executor);
		Executor->ApplyHit(DamageOnlyHit(SpawnWithHP(HIT_PATH_TEST_FRAIL_HP), EActionType::None));
		TestEqual(TEXT("one hit on the killed target"), Recorder->Entries.Num(), 1);
		Executor->ApplyHit(DamageOnlyHit(SpawnTough(), EActionType::None));
		TestEqual(TEXT("a survivor still takes the second hit"), Recorder->Entries.Num(), 3);
	});

	It("S-27: a hit sends its reaction: by the attacker's side, heavy on a big hit, none on a Perfect Guard", [this]()
	{
		AActor *Target = SpawnTough();
		AActor *Sturdy = SpawnWithHP(HIT_PATH_TEST_HEAVY_HP);
		if (!TestTrue(TEXT("setup"), Executor && Attacker && Target && Sturdy))
		{
			return;
		}
		const UCombatPresentationComponent *Shown = FWoRTestWorld::AddComponent<UCombatPresentationComponent>(Target);
		Attacker->SetRootComponent(FWoRTestWorld::AddComponent<USceneComponent>(Attacker));
		Attacker->SetActorLocation(FVector(-HIT_PATH_TEST_BEHIND, 0.0f, 0.0f));
		TestTrue(TEXT("hit"), Executor->ApplyHit(DamageOnlyHit(Target, EActionType::Ability)).DamageDealt > 0);
		TestTrue(TEXT("from behind, a small hit: light back"), Shown->GetDebugString().Contains(TEXT("hit react last Back")));
		FActionHitInput Perfect = DamageOnlyHit(Target, EActionType::Ability);
		Perfect.GuardFactor = HIT_PATH_TEST_GUARD_FACTOR;
		Perfect.bPerfectGuard = true;
		Executor->ApplyHit(Perfect);
		TestTrue(TEXT("a Perfect Guard: none"), Shown->GetDebugString().Contains(TEXT("hit react last None")));
		const UCombatPresentationComponent *SturdyShown = FWoRTestWorld::AddComponent<UCombatPresentationComponent>(Sturdy);
		const int32 Dealt = Executor->ApplyHit(DamageOnlyHit(Sturdy, EActionType::Ability)).DamageDealt;
		TestTrue(TEXT("the heavy share of Max HP or more, survived"), Dealt >= HIT_PATH_TEST_HEAVY_HP * HitReaction::HEAVY_SHARE_OF_MAX_HP && Dealt < HIT_PATH_TEST_HEAVY_HP);
		TestTrue(TEXT("a big hit: heavy"), SturdyShown->GetDebugString().Contains(TEXT("hit react last Heavy")));
	});
}

#endif
