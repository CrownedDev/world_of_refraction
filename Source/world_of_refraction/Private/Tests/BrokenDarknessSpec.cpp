// ED-39, ED-40, ED-41, SB-06

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/Resistance/ClassInnateResistanceTable.h"
#include "Skills/Definitions/EScalingTier.h"
#include "Skills/Definitions/WorldStatRequirements.h"
#include "Skills/Effects/BuildupMath.h"
#include "Skills/Effects/StatusBuildupManager.h"

namespace
{
	constexpr float B287_ED39_ELEMENT_RESISTANCE = -5.0f;
	constexpr float B287_ED39_REALITY_RESISTANCE = -15.0f;
	constexpr float B287_ED39_PHYSICAL_RESISTANCE = 0.0f;
	constexpr float B287_ED40_GUARD_RATE = 0.25f; // D-299
	constexpr float B287_ED40_PERFECT_GUARD_RATE = 0.25f; // D-299
	constexpr float B287_ED40_PERFECT_MULTIPLIER = 2.0f;
	constexpr float B287_ED40_OVERLOAD_FRACTION = 0.30f;
	constexpr int32 B299_SPIRIT_LOW = 1;
	constexpr int32 B299_SPIRIT_HIGH = 7;
	constexpr float B299_ROOM_AT_SPIRIT_LOW = 0.35f;
	constexpr float B299_ROOM_AT_SPIRIT_HIGH = 0.65f;
	constexpr float B287_ED41_SELF_DAMAGE_FRACTION = 0.25f;
	constexpr float B287_SB06_SELF_BUILDUP_FRACTION = 0.25f;
	constexpr float B287_SB06_STACK_MULTIPLIERS[] = {1.0f, 1.0f, 2.0f, 4.0f};
	constexpr float B287_NO_STACK_MULTIPLIER = 1.0f;

	constexpr float B287_HIT_EP_COST = 100.0f;
	/** D-294: small enough that a Perfect Guard's share fits the EP pool, so the overload cap (ET-30) doesn't clip the check. */
	constexpr float B287_ED40_GUARDED_HIT_COST = 40.0f;
	constexpr int32 B295_MIND_LOW = 1;
	constexpr int32 B295_MIND_HIGH = 7;
	constexpr float B295_FACTOR_AT_MIND_LOW = 1.1f;
	constexpr float B295_FACTOR_AT_MIND_HIGH = 1.7f;
	constexpr float B287_FLOODING_HIT_EP_COST = 100000.0f;
	constexpr float B287_FORBIDDEN_SPELL_BASE_DAMAGE = 40.0f;
	constexpr float B287_NO_EFFICIENCY = 0.0f;
	constexpr int32 B287_REQUIRED_MIND = 2;
	constexpr int32 B287_REQUIRED_BODY = 1;
	constexpr int32 B287_REQUIRED_SPIRIT = 3;
}

BEGIN_DEFINE_SPEC(FBrokenDarknessSpec, "WoR.Combat.BrokenDarkness",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	AActor *BDActor = nullptr;
	UCharacterDataComponent *BDChar = nullptr;
	UBrokenDarknessManager *BD = nullptr;

	void SpawnBrokenDarkness()
	{
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		Data->InnateElement = ESpellElement::Darkness;
		Data->bBrokenDarknessInnate = true;
		BDActor = TestWorld->SpawnCombatant(Data);
		BDChar = BDActor ? BDActor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!BDChar)
		{
			return;
		}
		BD = FWoRTestWorld::AddComponent<UBrokenDarknessManager>(BDActor);
		BD->InitializeBornBrokenDarkness();
	}

	void Guard(ESpellElement Element, bool bPerfect, float EPCost)
	{
		FDefenseResult Result;
		Result.bSuccess = true;
		Result.bWasInWindow = true;
		BD->OnDefenseResolved(EDefenseType::Block, Result, Element, EPCost, bPerfect);
	}

	int32 EPFromOneGuard(bool bPerfect)
	{
		BDChar->CurrentEP = 0;
		Guard(ESpellElement::Fire, bPerfect, B287_ED40_GUARDED_HIT_COST);
		return BDChar->CurrentEP;
	}
END_DEFINE_SPEC(FBrokenDarknessSpec)

void FBrokenDarknessSpec::Define()
{
	Describe("The resistance row (ED-39)", [this]()
	{
		It("is -5 to every element, -15 to Reality and 0 on the physical columns", [this]()
		{
			const ClassInnateResistanceTable::FResistanceRow Row =
				ClassInnateResistanceTable::ResolveRow(ECharacterClass::Caster, ESpellElement::Darkness, true);
			const ESpellElement Elements[] = {ESpellElement::Fire, ESpellElement::Water, ESpellElement::Earth,
											  ESpellElement::Wind, ESpellElement::Light, ESpellElement::Darkness,
											  ESpellElement::Lightning, ESpellElement::Void};
			for (const ESpellElement Element : Elements)
			{
				TestEqual(*FString::Printf(TEXT("%s column"), *UEnum::GetValueAsString(Element)),
						  ClassInnateResistanceTable::GetElementColumn(Row, Element), B287_ED39_ELEMENT_RESISTANCE);
			}
			TestEqual(TEXT("Reality column"), ClassInnateResistanceTable::GetElementColumn(Row, ESpellElement::Reality),
					  B287_ED39_REALITY_RESISTANCE);
			const EPhysicalDamageType PhysicalTypes[] = {EPhysicalDamageType::Slash, EPhysicalDamageType::Pierce,
														 EPhysicalDamageType::Impact};
			for (const EPhysicalDamageType PhysicalType : PhysicalTypes)
			{
				TestEqual(*FString::Printf(TEXT("%s column"), *UEnum::GetValueAsString(PhysicalType)),
						  ClassInnateResistanceTable::GetPhysicalColumn(Row, PhysicalType), B287_ED39_PHYSICAL_RESISTANCE);
			}
		});
	});

	Describe("A Broken Darkness character", [this]()
	{
		BeforeEach([this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			TestTrue(TEXT("Test world created"), TestWorld->Create());
			SpawnBrokenDarkness();
			TestTrue(TEXT("Born Broken Darkness"), BD && BDChar && BDChar->IsBrokenDarkness() && BD->IsTransformed());
			TestTrue(TEXT("Has an EP pool"), BDChar && BDChar->MaxEP > 0);
		});

		AfterEach([this]()
		{
			TestWorld.Reset();
			BDActor = nullptr;
			BDChar = nullptr;
			BD = nullptr;
		});

		It("absorbs 25% of a guarded hit's cost, 50% on a Perfect Guard (ED-40, D-299)", [this]()
		{
			if (!BD || !BDChar) return;
			const float EfficiencyFactor = GetScalingFraction(ESubStat::Efficiency, BDChar->GetEffectiveEfficiencyMultiplier());
			if (!TestEqual(TEXT("No Efficiency invested"), EfficiencyFactor, B287_NO_EFFICIENCY)) return;
			if (!TestTrue(TEXT("The hit's full cost fits the EP pool, so overload doesn't clip the Perfect Guard"),
						  BDChar->MaxEP >= B287_ED40_GUARDED_HIT_COST)) return;

			TestEqual(TEXT("Guard: 25% of the cost"), EPFromOneGuard(false),
					  FMath::RoundToInt(B287_ED40_GUARDED_HIT_COST * B287_ED40_GUARD_RATE));
			TestEqual(TEXT("Perfect Guard: 25% x2 of the cost"), EPFromOneGuard(true),
					  FMath::RoundToInt(B287_ED40_GUARDED_HIT_COST * B287_ED40_PERFECT_GUARD_RATE * B287_ED40_PERFECT_MULTIPLIER));
		});

		It("D-295: each live Mind level adds 10% to a guard's absorption (Mind 1 x1.1, Mind 7 x1.7)", [this]()
		{
			if (!BD || !BDChar) return;
			BDChar->LiveWorldMind = B295_MIND_LOW;
			const int32 AtMindLow = EPFromOneGuard(false);
			BDChar->LiveWorldMind = B295_MIND_HIGH;
			const int32 AtMindHigh = EPFromOneGuard(false);
			const float EfficiencyFactor = GetScalingFraction(ESubStat::Efficiency, BDChar->GetEffectiveEfficiencyMultiplier());
			if (!TestEqual(TEXT("Still no Efficiency invested (the gain is Mind's alone)"), EfficiencyFactor, B287_NO_EFFICIENCY)) return;

			const float GuardAtMindZero = B287_ED40_GUARDED_HIT_COST * B287_ED40_GUARD_RATE;
			TestEqual(TEXT("Mind 1: x1.1"), AtMindLow, FMath::RoundToInt(GuardAtMindZero * B295_FACTOR_AT_MIND_LOW));
			TestEqual(TEXT("Mind 7: x1.7"), AtMindHigh, FMath::RoundToInt(GuardAtMindZero * B295_FACTOR_AT_MIND_HIGH));
			TestEqual(TEXT("The factor helper agrees at Mind 7"), UBrokenDarknessManager::GetMindAbsorptionFactor(B295_MIND_HIGH),
					  B295_FACTOR_AT_MIND_HIGH);
		});

		It("absorbs nothing from None, Generic or Reality hits (ED-40)", [this]()
		{
			if (!BD || !BDChar) return;
			const int32 StartEP = BDChar->MaxEP / 2;
			const ESpellElement Unabsorbable[] = {ESpellElement::None, ESpellElement::Generic};
			for (const ESpellElement Element : Unabsorbable)
			{
				BDChar->CurrentEP = StartEP;
				Guard(Element, true, B287_HIT_EP_COST);
				TestEqual(*FString::Printf(TEXT("%s: no EP gained"), *UEnum::GetValueAsString(Element)), BDChar->CurrentEP, StartEP);
			}
			BDChar->CurrentEP = StartEP;
			Guard(ESpellElement::Reality, true, B287_HIT_EP_COST);
			TestTrue(*FString::Printf(TEXT("Reality: no EP gained (%d -> %d)"), StartEP, BDChar->CurrentEP), BDChar->CurrentEP <= StartEP);
		});

		It("at Spirit 0 overfills EP by at most 30% of MaxEP and is then overloaded (ED-40, ET-30)", [this]()
		{
			if (!BD || !BDChar) return;
			BDChar->LiveWorldSpirit = 0;
			TestEqual(TEXT("Spirit 0: overload window is 30% of MaxEP"), BD->GetOverloadCapacity(), BDChar->MaxEP * B287_ED40_OVERLOAD_FRACTION);

			BDChar->CurrentEP = BDChar->MaxEP;
			Guard(ESpellElement::Fire, false, B287_FLOODING_HIT_EP_COST);
			TestEqual(TEXT("Spirit 0: EP stops at MaxEP + 30%"), BDChar->CurrentEP,
					  BDChar->MaxEP + FMath::RoundToInt(BDChar->MaxEP * B287_ED40_OVERLOAD_FRACTION));
			TestTrue(TEXT("Overloaded"), BD->IsOverloaded());
		});

		It("D-299: each live Spirit level adds 5% of MaxEP to the overload room (Spirit 1 35%, Spirit 7 65%)", [this]()
		{
			if (!BD || !BDChar) return;
			BDChar->LiveWorldSpirit = B299_SPIRIT_LOW;
			TestEqual(TEXT("Spirit 1: room is 35% of MaxEP"), BD->GetOverloadCapacity(), BDChar->MaxEP * B299_ROOM_AT_SPIRIT_LOW, KINDA_SMALL_NUMBER);
			BDChar->LiveWorldSpirit = B299_SPIRIT_HIGH;
			TestEqual(TEXT("Spirit 7: room is 65% of MaxEP"), BD->GetOverloadCapacity(), BDChar->MaxEP * B299_ROOM_AT_SPIRIT_HIGH, KINDA_SMALL_NUMBER);

			BDChar->CurrentEP = BDChar->MaxEP;
			Guard(ESpellElement::Fire, false, B287_FLOODING_HIT_EP_COST);
			TestEqual(TEXT("Spirit 7: EP stops at MaxEP + 65%"), BDChar->CurrentEP,
					  BDChar->MaxEP + FMath::RoundToInt(BDChar->MaxEP * B299_ROOM_AT_SPIRIT_HIGH));
		});

		It("pays 25% of a Light spell's base damage x Spell Damage as HP (ED-41)", [this]()
		{
			if (!BD || !BDChar) return;
			const int32 ExpectedDamage =
				FMath::RoundToInt(B287_FORBIDDEN_SPELL_BASE_DAMAGE * B287_ED41_SELF_DAMAGE_FRACTION * BDChar->GetEffectiveSpellDamage());
			if (!TestTrue(TEXT("The cost does not kill"), ExpectedDamage < BDChar->CurrentHP)) return;
			const int32 HPBefore = BDChar->CurrentHP;

			TestTrue(TEXT("Light is forbidden"), BD->ProcessForbiddenCast(ESpellElement::Light, B287_FORBIDDEN_SPELL_BASE_DAMAGE));
			TestEqual(TEXT("HP cost"), HPBefore - BDChar->CurrentHP, ExpectedDamage);
		});

		It("pays for Void too, and nothing for an allowed element (ED-41)", [this]()
		{
			if (!BD || !BDChar) return;
			const int32 HPBefore = BDChar->CurrentHP;
			TestFalse(TEXT("Fire is not forbidden"), BD->ProcessForbiddenCast(ESpellElement::Fire, B287_FORBIDDEN_SPELL_BASE_DAMAGE));
			TestEqual(TEXT("No HP cost for Fire"), BDChar->CurrentHP, HPBefore);

			TestTrue(TEXT("Void is forbidden"), BD->ProcessForbiddenCast(ESpellElement::Void, B287_FORBIDDEN_SPELL_BASE_DAMAGE));
			TestTrue(TEXT("Void costs HP"), BDChar->CurrentHP < HPBefore);
		});

		It("puts 25% of a forbidden spell's base damage on its own bar (SB-06)", [this]()
		{
			if (!BD || !BDChar) return;
			UStatusBuildupManager *Buildup = TestWorld->GetSubsystem<UStatusBuildupManager>();
			if (!TestNotNull(TEXT("StatusBuildupManager"), Buildup)) return;
			const float ExpectedBuildup = WoRBuildupMath::Compute(Buildup->GatherBuildupMathInputs(
				BDActor, BDActor, B287_FORBIDDEN_SPELL_BASE_DAMAGE * B287_SB06_SELF_BUILDUP_FRACTION, ESpellElement::Light,
				EPhysicalDamageType::None, false));
			const float BarBefore = Buildup->GetStatusBarBuildup(BDActor);

			BD->ProcessForbiddenCast(ESpellElement::Light, B287_FORBIDDEN_SPELL_BASE_DAMAGE);
			TestEqual(TEXT("Self-buildup in Light"), Buildup->GetStatusBarBuildup(BDActor) - BarBefore, ExpectedBuildup);
			TestTrue(TEXT("Pending element is Light"), Buildup->GetPendingElement(BDActor) == ESpellElement::Light);
		});

		It("multiplies matching buildup x1 / x1 / x2 / x4 at 0-3 stacks (SB-06)", [this]()
		{
			if (!BD || !BDChar) return;
			UStatusBuildupManager *Buildup = TestWorld->GetSubsystem<UStatusBuildupManager>();
			if (!TestNotNull(TEXT("StatusBuildupManager"), Buildup)) return;
			AActor *Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());

			for (int32 Stacks = 0; Stacks < static_cast<int32>(UE_ARRAY_COUNT(B287_SB06_STACK_MULTIPLIERS)); ++Stacks)
			{
				Guard(ESpellElement::Fire, false, B287_HIT_EP_COST);
				if (!TestEqual(TEXT("Stacks after this absorption"), BD->GetCurrentStackCount(), Stacks)) return;
				TestEqual(*FString::Printf(TEXT("Stack multiplier at %d stacks"), Stacks), BD->GetStackStatusMultiplier(),
						  B287_SB06_STACK_MULTIPLIERS[Stacks]);
				const FBuildupMathInputs Matching =
					Buildup->GatherBuildupMathInputs(BDActor, Foe, B287_HIT_EP_COST, ESpellElement::Fire, EPhysicalDamageType::None, false);
				TestEqual(*FString::Printf(TEXT("A Fire hit's buildup at %d stacks"), Stacks), Matching.StackMultiplier,
						  B287_SB06_STACK_MULTIPLIERS[Stacks]);
				const FBuildupMathInputs Other =
					Buildup->GatherBuildupMathInputs(BDActor, Foe, B287_HIT_EP_COST, ESpellElement::Water, EPhysicalDamageType::None, false);
				TestEqual(*FString::Printf(TEXT("A Water hit's buildup at %d stacks"), Stacks), Other.StackMultiplier,
						  B287_NO_STACK_MULTIPLIER);
			}
		});
	});

	Describe("The forbidden-cast waiver gate (ED-41)", [this]()
	{
		It("applies only when the world levels exactly match the spell's requirements", [this]()
		{
			FWorldStatRequirements Requirements;
			Requirements.RequiredWorldMind = B287_REQUIRED_MIND;
			Requirements.RequiredWorldBody = B287_REQUIRED_BODY;
			Requirements.RequiredWorldSpirit = B287_REQUIRED_SPIRIT;

			FWorldPillarLevels Levels;
			Levels.Mind = B287_REQUIRED_MIND;
			Levels.Body = B287_REQUIRED_BODY;
			Levels.Spirit = B287_REQUIRED_SPIRIT;
			TestTrue(TEXT("Exact match waives"), Requirements.ExactlyMatchedBy(Levels));

			FWorldPillarLevels Above = Levels;
			++Above.Mind;
			TestFalse(TEXT("Above on one pillar pays"), Requirements.ExactlyMatchedBy(Above));

			FWorldPillarLevels Below = Levels;
			--Below.Spirit;
			TestFalse(TEXT("Below on one pillar pays"), Requirements.ExactlyMatchedBy(Below));
		});
	});
}

#endif
