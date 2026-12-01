// S-13: a heal opens on the ally with the lowest HP %, an EP restore on the lowest EP %

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterDataComponent.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Effects/EffectDefinition.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"

namespace
{
	constexpr int32 HEAL_SPEC_MAX = 100;

	USpellData *MakeRestore(ESkillEffectType Type)
	{
		FSkillEffectPayload Payload;
		Payload.EffectType = Type;
		Payload.Target = ETargetType::Ally;
		FSkillEffect Effect;
		Effect.Payloads.Add(Payload);
		UEffectDefinition *Definition = NewObject<UEffectDefinition>(GetTransientPackage());
		Definition->Effects.Add(Effect);
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->TargetType = ETargetType::Ally;
		Spell->ReferencedEffects.Add(Definition);
		return Spell;
	}
}

BEGIN_DEFINE_SPEC(FHealTargetDefaultSpec, "WoR.UI.HealTargetDefault", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;

	AActor *SpawnAlly(int32 HP, int32 EP)
	{
		AActor *Ally = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		UCharacterDataComponent *Stats = Ally ? Ally->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (Stats)
		{
			Stats->MaxHP = HEAL_SPEC_MAX;
			Stats->CurrentHP = HP;
			Stats->MaxEP = HEAL_SPEC_MAX;
			Stats->CurrentEP = EP;
		}
		return Ally;
	}
END_DEFINE_SPEC(FHealTargetDefaultSpec)

void FHealTargetDefaultSpec::Define()
{
	AfterEach([this]() { TestWorld.Reset(); });

	It("opens a heal on the most hurt ally, an EP restore on the most drained, and leaves other skills alone (S-13)", [this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		if (!TestTrue(TEXT("world"), TestWorld->Create()))
		{
			return;
		}
		AActor *Hero = SpawnAlly(HEAL_SPEC_MAX, 80);
		AActor *Hurt = SpawnAlly(30, 90);
		AActor *Drained = SpawnAlly(70, 10);
		const TArray<TWeakObjectPtr<AActor>> Allies = {Hero, Hurt, Drained};

		TestTrue(TEXT("a heal picks the lowest HP %"), CommandMenuRules::PickMostInNeed(MakeRestore(ESkillEffectType::HealthRestore), Allies) == Hurt);
		TestTrue(TEXT("Heal counts too"), CommandMenuRules::PickMostInNeed(MakeRestore(ESkillEffectType::Heal), Allies) == Hurt);
		TestTrue(TEXT("an EP restore picks the lowest EP %"), CommandMenuRules::PickMostInNeed(MakeRestore(ESkillEffectType::EnergyRestore), Allies) == Drained);
		TestNull(TEXT("a buff keeps the old default"), CommandMenuRules::PickMostInNeed(MakeRestore(ESkillEffectType::DefenseBuff), Allies));
		TestNull(TEXT("an attack keeps the old default"), CommandMenuRules::PickMostInNeed(NewObject<UAbilityData>(GetTransientPackage()), Allies));
		TestTrue(TEXT("a restore is a restore"), CommandMenuRules::IsRestoreAction(MakeRestore(ESkillEffectType::EnergyRestore)));
	});
}

#endif
