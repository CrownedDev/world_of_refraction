// S-13: a heal opens on the ally with the lowest HP %, an EP restore on the lowest EP %

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterDataComponent.h"
#include "Inventory/ItemEffectType.h"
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

		using CommandMenuRules::GetRestoreNeed;
		using CommandMenuRules::PickMostInNeed;
		TestTrue(TEXT("a heal picks the lowest HP %"), PickMostInNeed(GetRestoreNeed(MakeRestore(ESkillEffectType::HealthRestore)), Allies) == Hurt);
		TestTrue(TEXT("Heal counts too"), PickMostInNeed(GetRestoreNeed(MakeRestore(ESkillEffectType::Heal)), Allies) == Hurt);
		TestTrue(TEXT("S-14: a % heal (Mend) counts too"), PickMostInNeed(GetRestoreNeed(MakeRestore(ESkillEffectType::RestoreHPPercent)), Allies) == Hurt);
		TestTrue(TEXT("S-14: a % EP restore counts too"), PickMostInNeed(GetRestoreNeed(MakeRestore(ESkillEffectType::RestoreEnergyPercent)), Allies) == Drained);
		TestTrue(TEXT("S-14: a % heal is a heal for the AI too (IsHealingSpell)"), SkillEffectClassification::IsHealthRestore(ESkillEffectType::RestoreHPPercent));
		TestFalse(TEXT("S-14: a % EP restore is not a heal"), SkillEffectClassification::IsHealthRestore(ESkillEffectType::RestoreEnergyPercent));
		TestTrue(TEXT("an EP restore picks the lowest EP %"), PickMostInNeed(GetRestoreNeed(MakeRestore(ESkillEffectType::EnergyRestore)), Allies) == Drained);
		TestNull(TEXT("a buff keeps the old default"), PickMostInNeed(GetRestoreNeed(MakeRestore(ESkillEffectType::DefenseBuff)), Allies));
		TestNull(TEXT("an attack keeps the old default"), PickMostInNeed(GetRestoreNeed(NewObject<UAbilityData>(GetTransientPackage())), Allies));
	});

	It("opens a health potion on the most hurt ally and an EP potion on the most drained (S-13b)", [this]()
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

		using CommandMenuRules::GetRestoreNeed;
		using CommandMenuRules::PickMostInNeed;
		TestTrue(TEXT("a health potion picks the lowest HP %"), PickMostInNeed(GetRestoreNeed(EItemEffectType::RestoreHealth), Allies) == Hurt);
		TestTrue(TEXT("an EP potion picks the lowest EP %"), PickMostInNeed(GetRestoreNeed(EItemEffectType::EnergyRestore), Allies) == Drained);
		TestNull(TEXT("a healing-boost stone keeps the old default"), PickMostInNeed(GetRestoreNeed(EItemEffectType::HealingBoost), Allies));
	});

	It("opens an Anyone restore (every fight item) on the allies, other Anyone picks on the enemies (S-83, Q-S13, Q-436d)", [this]()
	{
		using CommandMenuRules::DefaultAnyoneSide;
		constexpr bool Restore = true;
		TestEqual(TEXT("a health potion opens on the allies"), DefaultAnyoneSide(true, true, Restore), ETargetType::Ally);
		TestEqual(TEXT("a restore with no ally to pick: the enemies"), DefaultAnyoneSide(true, false, Restore), ETargetType::Enemy);
		TestEqual(TEXT("a non-restore keeps the enemies first"), DefaultAnyoneSide(true, true, !Restore), ETargetType::Enemy);
	});

	It("S-149: orders a pick's targets left to right as the view shows them, so A / D's first step goes the way it points", [this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		if (!TestTrue(TEXT("world"), TestWorld->Create()))
		{
			return;
		}
		AActor *Middle = SpawnAlly(HEAL_SPEC_MAX, HEAL_SPEC_MAX);
		AActor *Right = SpawnAlly(HEAL_SPEC_MAX, HEAL_SPEC_MAX);
		AActor *Left = SpawnAlly(HEAL_SPEC_MAX, HEAL_SPEC_MAX);
		constexpr float SPACING = 300.0f;
		const auto PlaceAt = [](AActor *Actor, const FVector &Location)  // a spawned combatant has no root to move
		{
			USceneComponent *Root = NewObject<USceneComponent>(Actor);
			Actor->SetRootComponent(Root);
			Root->RegisterComponent();
			Actor->SetActorLocation(Location);
		};
		PlaceAt(Middle, FVector::ZeroVector);
		PlaceAt(Right, FVector(0.0f, SPACING, 0.0f));
		PlaceAt(Left, FVector(0.0f, -SPACING, 0.0f));
		TArray<TWeakObjectPtr<AActor>> Targets = {Middle, Right, Left};  // team order
		CommandMenuRules::SortLeftToRight(Targets, FVector::RightVector);
		TestTrue(TEXT("left first"), Targets[0] == Left);
		TestTrue(TEXT("then the middle"), Targets[1] == Middle);
		TestTrue(TEXT("right last"), Targets[2] == Right);
		CommandMenuRules::SortLeftToRight(Targets, -FVector::RightVector);
		TestTrue(TEXT("seen from the other side, the order turns round"), Targets[0] == Right && Targets[2] == Left);
	});
}

#endif
