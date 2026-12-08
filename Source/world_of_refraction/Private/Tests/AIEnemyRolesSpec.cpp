// S-108 (Q-S108): the enemy AI the milestone-3 basic enemies need: support, wind-ups, variety, Easy's weapon attacks.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "AI/AIDecisionManager.h"
#include "AI/AIDecisionConstants.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Combat/Tuning/CombatTuningData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Effects/EffectDefinition.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr float ROLES_HEAL_AMOUNT = 25.0f;
	constexpr float ROLES_BUFF_AMOUNT = 0.2f;
	constexpr int32 ROLES_BUFF_TURNS = 3;
	constexpr int32 ROLES_REAL_RALLY_TURNS = 2;  // S-108b: DA_Sword_Ability_Rally lasts 2 turns
	constexpr int32 ROLES_BUFF_SOURCE_ID = 10801;
	constexpr float ROLES_HURT_SHARE = 0.4f;
	constexpr float ROLES_MOST_HURT_SHARE = 0.3f;
	constexpr float ROLES_HEALTHY_SHARE = 0.6f;
	constexpr int32 ROLES_DAMAGE = 40;
	constexpr int32 ROLES_BIG_DAMAGE = 200;
	constexpr int32 ROLES_SMALL_DAMAGE = 20;
	constexpr int32 ROLES_WINDUP_TURNS = 2;
	constexpr float ROLES_TOP_SCORE = 100.0f;
	constexpr float ROLES_NEAR_SCORE = 90.0f;
	constexpr float ROLES_OUTSIDE_SCORE = 80.0f;
	constexpr float ROLES_FAR_SCORE = 50.0f;
	constexpr int32 ROLES_ROLLS = 200;
	constexpr int32 ROLES_REPLAY_ROLLS = 20;
	constexpr int32 ROLES_SEED = 108;
	constexpr int32 ROLES_EASY_TURNS = 60;
	constexpr int32 ROLES_COSTLY_ATTACK_EP = 5;
	constexpr int32 ROLES_ENERGY_TURNS = 30;
	constexpr int32 ROLES_CAST_TURN = 10;  // S-142: any turn number; the rest counts the caster's later turns from it
}

BEGIN_DEFINE_SPEC(FAIEnemyRolesSpec, "WoR.AI.EnemyRoles", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
	UAIDecisionManager *AI = nullptr;
	TArray<TStrongObjectPtr<UObject>> Held;  // the test's skills, weapons and effect definitions live through the test

	ULoadoutComponent *SpawnEnemy(ECharacterClass Class) const
	{
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = Class;
		return TestWorld->SpawnCombatantWithLoadout(Data, nullptr, /*bAIControlled=*/true);
	}

	static FCombatLoadout *ActiveLoadoutOf(AActor *Actor)
	{
		UInventoryComponent *Inventory = Actor ? Actor->FindComponentByClass<UInventoryComponent>() : nullptr;
		return Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)
				   ? &Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex]
				   : nullptr;
	}

	static void SetHPShare(AActor *Actor, float Share)
	{
		UCharacterDataComponent *Char = Actor->FindComponentByClass<UCharacterDataComponent>();
		Char->CurrentHP = FMath::Max(1, FMath::RoundToInt(Char->MaxHP * Share));
	}

	static void FillActions(AActor *Actor)
	{
		UCharacterDataComponent *Char = Actor->FindComponentByClass<UCharacterDataComponent>();
		Char->CurrentActions = Char->GetMaxActions();
	}

	USpellData *NewSupportSpell(ESkillEffectType Type, float Magnitude, int32 Duration)
	{
		FSkillEffectPayload Payload;
		Payload.EffectType = Type;
		Payload.Magnitude = Magnitude;
		Payload.Duration = Duration;
		FSkillEffect Effect;
		Effect.Payloads.Add(Payload);
		UEffectDefinition *Definition = NewObject<UEffectDefinition>(GetTransientPackage());
		Definition->Effects.Add(Effect);
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Held.Emplace(Definition);
		Held.Emplace(Spell);
		Spell->Element = ESpellElement::Generic;
		Spell->TargetType = ETargetType::Ally;
		Spell->ReferencedEffects.Add(Definition);
		return Spell;
	}

	UAbilityData *NewAttack(int32 BaseDamage, int32 ActivationDelay = 0)
	{
		UAbilityData *Ability = NewObject<UAbilityData>(GetTransientPackage());
		Held.Emplace(Ability);
		Ability->BaseDamage = BaseDamage;
		Ability->ActivationDelay = ActivationDelay;
		return Ability;
	}

	// S-107b: an enemy with no EP and two weapon attacks, the stronger one costing EP, never picks the one it cannot pay for
	void ExpectOnlyAffordableAttacks(EAIDifficulty Difficulty)
	{
		ULoadoutComponent *Duelist = SpawnEnemy(ECharacterClass::Generic);
		AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("orchestrator, AI, duelist, hero"), Orchestrator && AI && Duelist && Hero))
		{
			return;
		}
		AActor *Self = Duelist->GetOwner();
		Orchestrator->StartCombat({Hero}, {Self}, Difficulty);
		FCombatLoadout *Kit = ActiveLoadoutOf(Self);
		if (!TestNotNull(TEXT("the duelist's loadout"), Kit))
		{
			return;
		}
		UAbilityData *Jab = NewAttack(ROLES_SMALL_DAMAGE);
		UAbilityData *Costly = NewAttack(ROLES_BIG_DAMAGE);
		Costly->BaseEnergyCost = ROLES_COSTLY_ATTACK_EP;
		UWeaponData *Main = NewObject<UWeaponData>(GetTransientPackage());
		UWeaponData *Off = NewObject<UWeaponData>(GetTransientPackage());
		Held.Emplace(Main);
		Held.Emplace(Off);
		Main->WeaponAttack = Jab;
		Off->WeaponAttack = Costly;
		Kit->PrimarySlotType = EPrimarySlotType::Weapon;
		Kit->PrimaryWeapon.WeaponEntry.Weapon = Main;
		Kit->SecondarySlotType = ESecondarySlotType::Weapon;
		Kit->SecondaryWeapon.WeaponEntry.Weapon = Off;
		Duelist->NotifyActiveWeaponChanged();
		Self->FindComponentByClass<UCharacterDataComponent>()->CurrentEP = 0;
		FillActions(Self);
		if (!TestEqual(TEXT("both weapons' attacks are listed"), Duelist->GetAllWeaponAttacks().Num(), 2) ||
			!TestTrue(TEXT("the costly attack really costs EP"), TestWorld->GetSubsystem<UActionExecutor>()->ValidateAction(Self, [&]()
			{
				FAction Probe;
				Probe.ActionType = EActionType::Ability;
				Probe.SkillData = Costly;
				Probe.Targets = {Hero};
				return Probe;
			}()).ErrorMessage == TEXT("Not enough energy")))
		{
			return;
		}

		int32 JabCount = 0;
		int32 CostlyCount = 0;
		for (int32 Turn = 0; Turn < ROLES_ENERGY_TURNS; ++Turn)
		{
			const FAction Action = AI->BuildAction(Self);
			JabCount += Action.SkillData == Jab;
			CostlyCount += Action.SkillData == Costly;
		}
		TestEqual(TEXT("never the attack it cannot pay for"), CostlyCount, 0);
		TestTrue(TEXT("the one it can pay for instead"), JabCount > 0);
	}
END_DEFINE_SPEC(FAIEnemyRolesSpec)

void FAIEnemyRolesSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Orchestrator = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>() : nullptr;
		AI = TestWorld->GetSubsystem<UAIDecisionManager>();
	});

	AfterEach([this]()
	{
		if (Orchestrator && Orchestrator->GetCombatState() != ECombatState::Idle)
		{
			Orchestrator->ForceEndCombat();
		}
		Orchestrator = nullptr;
		AI = nullptr;
		Held.Reset();
		TestWorld.Reset();
	});

	Describe("(a) support", [this]()
	{
		It("heals the most-hurt ally at or under half HP, and leaves allies over half alone", [this]()
		{
			ULoadoutComponent *Healer = SpawnEnemy(ECharacterClass::Caster);
			ULoadoutComponent *First = SpawnEnemy(ECharacterClass::Generic);
			ULoadoutComponent *Second = SpawnEnemy(ECharacterClass::Generic);
			AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			if (!TestTrue(TEXT("orchestrator, AI, healer, allies, hero"), Orchestrator && AI && Healer && First && Second && Hero))
			{
				return;
			}
			Orchestrator->StartCombat({Hero}, {Healer->GetOwner(), First->GetOwner(), Second->GetOwner()});
			FCombatLoadout *Kit = ActiveLoadoutOf(Healer->GetOwner());
			if (!TestNotNull(TEXT("the healer's loadout"), Kit))
			{
				return;
			}
			USpellData *Mend = NewSupportSpell(ESkillEffectType::HealthRestore, ROLES_HEAL_AMOUNT, 0);
			Kit->InnateSpells = {Mend};  // after the start, which may build the enemy's kit
			FillActions(Healer->GetOwner());

			SetHPShare(First->GetOwner(), ROLES_HEALTHY_SHARE);
			SetHPShare(Second->GetOwner(), ROLES_HEALTHY_SHARE);
			FAction None;
			TestFalse(TEXT("no ally at or under half HP: no support"), AI->TrySupportBranch(Healer->GetOwner(), Healer, None));

			SetHPShare(First->GetOwner(), ROLES_HURT_SHARE);
			SetHPShare(Second->GetOwner(), ROLES_MOST_HURT_SHARE);
			FAction Heal;
			TestTrue(TEXT("an ally under half HP: it heals"), AI->TrySupportBranch(Healer->GetOwner(), Healer, Heal));
			TestTrue(TEXT("with the heal"), Heal.ActionType == EActionType::Spell && Heal.SpellData == Mend);
			TestTrue(TEXT("on the most-hurt ally"), Heal.Targets.Num() == 1 && Heal.Targets[0] == Second->GetOwner());
			TestTrue(TEXT("the heal is a valid action"), Orchestrator->ValidateAction(Heal).bIsValid);
		});

		It("buffs an ally lacking the buff, never one holding it, and recasts only once it runs out (S-108b)", [this]()
		{
			ULoadoutComponent *Warden = SpawnEnemy(ECharacterClass::Caster);
			ULoadoutComponent *First = SpawnEnemy(ECharacterClass::Generic);
			ULoadoutComponent *Second = SpawnEnemy(ECharacterClass::Generic);
			AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
			if (!TestTrue(TEXT("orchestrator, AI, effects, warden, allies, hero"), Orchestrator && AI && Effects && Warden && First && Second && Hero))
			{
				return;
			}
			Orchestrator->StartCombat({Hero}, {Warden->GetOwner(), First->GetOwner(), Second->GetOwner()});
			FCombatLoadout *Kit = ActiveLoadoutOf(Warden->GetOwner());
			if (!TestNotNull(TEXT("the warden's loadout"), Kit))
			{
				return;
			}
			USpellData *Rally = NewSupportSpell(ESkillEffectType::DamageBuff, ROLES_BUFF_AMOUNT, ROLES_BUFF_TURNS);
			Kit->InnateSpells = {Rally};
			FillActions(Warden->GetOwner());
			TestTrue(TEXT("Rally counts as an ally buff"), UAIDecisionManager::IsAllyBuffSkill(*Rally));
			TestFalse(TEXT("a heal does not"), UAIDecisionManager::IsAllyBuffSkill(*NewSupportSpell(ESkillEffectType::HealthRestore, ROLES_HEAL_AMOUNT, 0)));

			auto GiveRally = [Effects](AActor *Ally, int32 TurnsLeft)
			{
				Effects->ApplyEffect(Ally, FActiveSkillEffect::CreateBuff(TEXT("Rally"), ROLES_BUFF_SOURCE_ID, ESkillEffectType::DamageBuff,
																		   ROLES_BUFF_AMOUNT, TurnsLeft));
			};
			GiveRally(First->GetOwner(), ROLES_BUFF_TURNS);
			FAction Buff;
			TestTrue(TEXT("one ally lacks Rally: it buffs"), AI->TrySupportBranch(Warden->GetOwner(), Warden, Buff));
			TestTrue(TEXT("with Rally"), Buff.SpellData == Rally);
			TestTrue(TEXT("the ally without it"), Buff.Targets.Num() == 1 && Buff.Targets[0] == Second->GetOwner());

			GiveRally(Second->GetOwner(), ROLES_BUFF_TURNS);
			FAction None;
			TestFalse(TEXT("both hold Rally with turns left: no recast"), AI->TrySupportBranch(Warden->GetOwner(), Warden, None));

			ULoadoutComponent *Third = SpawnEnemy(ECharacterClass::Generic);
			if (!TestNotNull(TEXT("a third ally"), Third))
			{
				return;
			}
			// S-108b: a real 2-turn Rally, ticked at the end of the turn it was cast (as the Warden's): held with 1 turn left, needed once gone
			GiveRally(Third->GetOwner(), ROLES_REAL_RALLY_TURNS);
			Effects->ProcessEndOfTurnEffects(Third->GetOwner());
			TestTrue(TEXT("S-108b: a 2-turn Rally after its cast turn's tick (1 left) is still held"), AI->AllyHasBuff(Third->GetOwner(), *Rally));
			Effects->ProcessEndOfTurnEffects(Third->GetOwner());
			TestFalse(TEXT("S-108b: after the next tick it has run out: needed again"), AI->AllyHasBuff(Third->GetOwner(), *Rally));
			TestTrue(TEXT("one with 3 turns left does not"), AI->AllyHasBuff(First->GetOwner(), *Rally));
		});

		It("S-107b: casts a self-target buff on itself when it lacks it, never on an ally", [this]()
		{
			ULoadoutComponent *Warden = SpawnEnemy(ECharacterClass::Caster);
			ULoadoutComponent *Ally = SpawnEnemy(ECharacterClass::Generic);
			AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
			if (!TestTrue(TEXT("orchestrator, AI, effects, warden, ally, hero"), Orchestrator && AI && Effects && Warden && Ally && Hero))
			{
				return;
			}
			AActor *Self = Warden->GetOwner();
			Orchestrator->StartCombat({Hero}, {Self, Ally->GetOwner()});
			FCombatLoadout *Kit = ActiveLoadoutOf(Self);
			if (!TestNotNull(TEXT("the warden's loadout"), Kit))
			{
				return;
			}
			USpellData *SelfRally = NewSupportSpell(ESkillEffectType::DamageBuff, ROLES_BUFF_AMOUNT, ROLES_BUFF_TURNS);
			SelfRally->TargetType = ETargetType::Self;  // as DA_Sword_Ability_Rally
			Kit->InnateSpells = {SelfRally};
			FillActions(Self);
			TestTrue(TEXT("a self-target Rally counts as a buff"), UAIDecisionManager::IsAllyBuffSkill(*SelfRally));

			FAction Buff;
			TestTrue(TEXT("it lacks Rally: it buffs"), AI->TrySupportBranch(Self, Warden, Buff));
			TestTrue(TEXT("with Rally"), Buff.SpellData == SelfRally);
			TestTrue(TEXT("on itself"), Buff.Targets.Num() == 1 && Buff.Targets[0] == Self);

			Effects->ApplyEffect(Self, FActiveSkillEffect::CreateBuff(TEXT("Rally"), ROLES_BUFF_SOURCE_ID, ESkillEffectType::DamageBuff,
																		  ROLES_BUFF_AMOUNT, ROLES_BUFF_TURNS));
			FAction None;
			TestFalse(TEXT("it holds Rally: no recast, and not on the ally who lacks it"), AI->TrySupportBranch(Self, Warden, None));
		});

		It("S-142: after a buff cast it casts no buff for as many of its turns as the buff lasts; heals still go out", [this]()
		{
			ULoadoutComponent *Warden = SpawnEnemy(ECharacterClass::Caster);
			ULoadoutComponent *Ally = SpawnEnemy(ECharacterClass::Generic);
			AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			if (!TestTrue(TEXT("orchestrator, AI, warden, ally, hero"), Orchestrator && AI && Warden && Ally && Hero))
			{
				return;
			}
			AActor *Self = Warden->GetOwner();
			Orchestrator->StartCombat({Hero}, {Self, Ally->GetOwner()});
			FCombatLoadout *Kit = ActiveLoadoutOf(Self);
			if (!TestNotNull(TEXT("the warden's loadout"), Kit))
			{
				return;
			}
			USpellData *Rally = NewSupportSpell(ESkillEffectType::DamageBuff, ROLES_BUFF_AMOUNT, ROLES_BUFF_TURNS);
			USpellData *Mend = NewSupportSpell(ESkillEffectType::HealthRestore, ROLES_HEAL_AMOUNT, 0);
			Kit->InnateSpells = {Rally, Mend};
			FillActions(Self);
			SetHPShare(Ally->GetOwner(), ROLES_HEALTHY_SHARE);

			FAction Buff;
			TestTrue(TEXT("the ally lacks Rally: it buffs"), AI->TrySupportBranch(Self, Warden, Buff) && Buff.SpellData == Rally);
			AI->NoteSupportCast(Self, Buff, ROLES_CAST_TURN);
			AI->CountDownBuffRest(Self, ROLES_CAST_TURN);  // the cast turn's own end counts nothing
			for (int32 Turn = 1; Turn <= ROLES_BUFF_TURNS; ++Turn)
			{
				FAction Rest;
				TestFalse(*FString::Printf(TEXT("own turn %d after the cast: no buff (Rally lasts %d)"), Turn, ROLES_BUFF_TURNS),
						  AI->TrySupportBranch(Self, Warden, Rest));
				AI->CountDownBuffRest(Self, ROLES_CAST_TURN + Turn);
				AI->CountDownBuffRest(Self, ROLES_CAST_TURN + Turn);  // a second action in the same turn counts once
			}
			FAction Again;
			TestTrue(TEXT("the turn after the rest: it buffs again"), AI->TrySupportBranch(Self, Warden, Again) && Again.SpellData == Rally);

			FAction HealCast;
			HealCast.ActionType = EActionType::Spell;
			HealCast.SpellData = Mend;
			AI->NoteSupportCast(Self, HealCast, ROLES_CAST_TURN + ROLES_BUFF_TURNS + 1);
			TestFalse(TEXT("a heal starts no rest"), AI->IsBuffResting(Self));

			AI->NoteSupportCast(Self, Buff, ROLES_CAST_TURN + ROLES_BUFF_TURNS + 1);
			SetHPShare(Ally->GetOwner(), ROLES_HURT_SHARE);
			FAction Heal;
			TestTrue(TEXT("resting, it still heals a hurt ally"), AI->IsBuffResting(Self) && AI->TrySupportBranch(Self, Warden, Heal));
			TestTrue(TEXT("with the heal"), Heal.SpellData == Mend && Heal.Targets.Num() == 1 && Heal.Targets[0] == Ally->GetOwner());

			AI->SetCombatOrchestrator(Orchestrator);
			TestFalse(TEXT("a new fight starts with no rest (turn numbers restart)"), AI->IsBuffResting(Self));
		});
	});

	Describe("(b) wind-ups", [this]()
	{
		It("values a wind-up by when it lands, and arms none while one is armed or at the survival gate", [this]()
		{
			ULoadoutComponent *Breaker = SpawnEnemy(ECharacterClass::Generic);
			AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			UActionExecutor *Exec = TestWorld->GetSubsystem<UActionExecutor>();
			if (!TestTrue(TEXT("orchestrator, AI, executor, breaker, hero"), Orchestrator && AI && Exec && Breaker && Hero))
			{
				return;
			}
			AActor *Self = Breaker->GetOwner();
			Orchestrator->StartCombat({Hero}, {Self});
			FillActions(Self);
			UAbilityData *Quick = NewAttack(ROLES_DAMAGE);
			UAbilityData *Heavy = NewAttack(ROLES_DAMAGE, ROLES_WINDUP_TURNS);

			const float Now = AI->ScoreSkill(Self, Hero, Quick);
			const float Later = AI->ScoreSkill(Self, Hero, Heavy);
			TestTrue(TEXT("the instant one scores above 0"), Now > 0.0f);
			TestEqual(TEXT("the same hit two turns away is worth less, by the Emerald's delay decay"), Later,
					  Now / (1.0f + WoRTuning::Get().AIDelayDecay * ROLES_WINDUP_TURNS), KINDA_SMALL_NUMBER * Now);

			TestTrue(TEXT("a healthy unarmed enemy may arm"), AI->MayArm(Self, Heavy));
			SetHPShare(Self, WoRTuning::Get().AILastStandHPThreshold);
			TestFalse(TEXT("at the survival gate it does not arm"), AI->MayArm(Self, Heavy));
			TestTrue(TEXT("an instant skill is never held back"), AI->MayArm(Self, Quick));
			SetHPShare(Self, 1.0f);

			FAction Armed = AI->MakeSkillAction(Self, Hero, Heavy);
			Exec->OnActionDeferredArmed.Broadcast(Self, Armed, ROLES_WINDUP_TURNS);
			TestTrue(TEXT("the fight records the armed wind-up"), Orchestrator->HasArmedSkill(Self));
			TestFalse(TEXT("with one armed it arms no second"), AI->MayArm(Self, Heavy));

			UAbilityData *BigHeavy = NewAttack(ROLES_BIG_DAMAGE, ROLES_WINDUP_TURNS);
			UAbilityData *Small = NewAttack(ROLES_SMALL_DAMAGE);
			float Score = 0.0f;
			float UnaffordableBest = 0.0f;
			int32 UnaffordableCost = 0;
			TArray<USkillDataBase *> Candidates;
			Candidates.Add(BigHeavy);
			Candidates.Add(Small);
			TestTrue(TEXT("the pick skips the wind-up it may not arm"),
					 AI->ChooseBestSkill(Self, Hero, Candidates, Score, UnaffordableBest, UnaffordableCost) == Small);
		});
	});

	Describe("(c) near-best roll", [this]()
	{
		It("takes the one pick within 15% of the top without a draw, rolls among several by weight, never a far one, and replays", [this]()
		{
			UBattleRandomSubsystem *Random = UBattleRandomSubsystem::Get(TestWorld->GetWorld());
			if (!TestTrue(TEXT("AI and battle random"), AI && Random))
			{
				return;
			}
			USkillDataBase *Top = NewAttack(ROLES_DAMAGE);
			USkillDataBase *Near = NewAttack(ROLES_DAMAGE);
			USkillDataBase *Outside = NewAttack(ROLES_DAMAGE);
			USkillDataBase *Far = NewAttack(ROLES_DAMAGE);

			const TArray<FAIScoredSkill> Alone = {{Top, ROLES_TOP_SCORE, true}, {Outside, ROLES_OUTSIDE_SCORE, false}};
			Random->SeedStream(ROLES_SEED);
			const USkillDataBase *Single = AI->RollNearBest(Alone);
			const float NextAfterRoll = UBattleRandomSubsystem::FRand(TestWorld->GetWorld());
			Random->SeedStream(ROLES_SEED);
			TestTrue(TEXT("only the top is within 15%: it is taken"), Single == Top);
			TestEqual(TEXT("and no random number was drawn"), NextAfterRoll, UBattleRandomSubsystem::FRand(TestWorld->GetWorld()));
			TestNull(TEXT("nothing above 0: no pick"), AI->RollNearBest({{Top, 0.0f, true}}));

			const TArray<FAIScoredSkill> Mixed = {{Top, ROLES_TOP_SCORE, true}, {Near, ROLES_NEAR_SCORE, false}, {Far, ROLES_FAR_SCORE, false}};
			int32 TopCount = 0;
			int32 NearCount = 0;
			int32 FarCount = 0;
			for (int32 Roll = 0; Roll < ROLES_ROLLS; ++Roll)
			{
				const USkillDataBase *Pick = AI->RollNearBest(Mixed);
				TopCount += Pick == Top;
				NearCount += Pick == Near;
				FarCount += Pick == Far;
			}
			TestTrue(TEXT("the top is rolled"), TopCount > 0);
			TestTrue(TEXT("the near one is rolled too"), NearCount > 0);
			TestTrue(TEXT("the top more often, by weight"), TopCount > NearCount);
			TestEqual(TEXT("the far one never"), FarCount, 0);

			TArray<const USkillDataBase *> FirstRun;
			TArray<const USkillDataBase *> SecondRun;
			Random->SeedStream(ROLES_SEED);
			for (int32 Roll = 0; Roll < ROLES_REPLAY_ROLLS; ++Roll)
			{
				FirstRun.Add(AI->RollNearBest(Mixed));
			}
			Random->SeedStream(ROLES_SEED);
			for (int32 Roll = 0; Roll < ROLES_REPLAY_ROLLS; ++Roll)
			{
				SecondRun.Add(AI->RollNearBest(Mixed));
			}
			TestTrue(TEXT("the same seed replays the same picks"), FirstRun == SecondRun);
		});
	});

	Describe("(d) Easy", [this]()
	{
		It("picks from every weapon's attack, not only the current one", [this]()
		{
			ULoadoutComponent *Duelist = SpawnEnemy(ECharacterClass::Generic);
			AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			if (!TestTrue(TEXT("orchestrator, AI, duelist, hero"), Orchestrator && AI && Duelist && Hero))
			{
				return;
			}
			AActor *Self = Duelist->GetOwner();
			Orchestrator->StartCombat({Hero}, {Self}, EAIDifficulty::Easy);
			FCombatLoadout *Kit = ActiveLoadoutOf(Self);
			if (!TestNotNull(TEXT("the duelist's loadout"), Kit))
			{
				return;
			}
			UAbilityData *QuickStrike = NewAttack(ROLES_SMALL_DAMAGE);
			UAbilityData *OverUnder = NewAttack(ROLES_DAMAGE);
			UWeaponData *Main = NewObject<UWeaponData>(GetTransientPackage());
			UWeaponData *Off = NewObject<UWeaponData>(GetTransientPackage());
			Held.Emplace(Main);
			Held.Emplace(Off);
			Main->WeaponAttack = QuickStrike;
			Off->WeaponAttack = OverUnder;
			Kit->PrimarySlotType = EPrimarySlotType::Weapon;
			Kit->PrimaryWeapon.WeaponEntry.Weapon = Main;
			Kit->SecondarySlotType = ESecondarySlotType::Weapon;
			Kit->SecondaryWeapon.WeaponEntry.Weapon = Off;
			Duelist->NotifyActiveWeaponChanged();
			if (!TestEqual(TEXT("both weapons' attacks are listed"), Duelist->GetAllWeaponAttacks().Num(), 2))
			{
				return;
			}

			int32 QuickCount = 0;
			int32 OverUnderCount = 0;
			for (int32 Turn = 0; Turn < ROLES_EASY_TURNS; ++Turn)
			{
				const FAction Action = AI->BuildAction(Self);
				QuickCount += Action.SkillData == QuickStrike;
				OverUnderCount += Action.SkillData == OverUnder;
			}
			TestTrue(TEXT("the current weapon's attack is used"), QuickCount > 0);
			TestTrue(TEXT("the other weapon's attack is used too"), OverUnderCount > 0);
		});

		It("S-145: arms no second wind-up while one is armed (the Tidecaller stacked Tidal Waves)", [this]()
		{
			ULoadoutComponent *Tidecaller = SpawnEnemy(ECharacterClass::Generic);
			AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			UActionExecutor *Exec = TestWorld->GetSubsystem<UActionExecutor>();
			if (!TestTrue(TEXT("orchestrator, AI, executor, tidecaller, hero"), Orchestrator && AI && Exec && Tidecaller && Hero))
			{
				return;
			}
			AActor *Self = Tidecaller->GetOwner();
			Orchestrator->StartCombat({Hero}, {Self}, EAIDifficulty::Easy);
			FCombatLoadout *Kit = ActiveLoadoutOf(Self);
			if (!TestNotNull(TEXT("the tidecaller's loadout"), Kit))
			{
				return;
			}
			FillActions(Self);
			UAbilityData *Quick = NewAttack(ROLES_SMALL_DAMAGE);
			UAbilityData *Wave = NewAttack(ROLES_DAMAGE, ROLES_WINDUP_TURNS);
			UWeaponData *Main = NewObject<UWeaponData>(GetTransientPackage());
			UWeaponData *Off = NewObject<UWeaponData>(GetTransientPackage());
			Held.Emplace(Main);
			Held.Emplace(Off);
			Main->WeaponAttack = Quick;
			Off->WeaponAttack = Wave;
			Kit->PrimarySlotType = EPrimarySlotType::Weapon;
			Kit->PrimaryWeapon.WeaponEntry.Weapon = Main;
			Kit->SecondarySlotType = ESecondarySlotType::Weapon;
			Kit->SecondaryWeapon.WeaponEntry.Weapon = Off;
			Tidecaller->NotifyActiveWeaponChanged();
			if (!TestEqual(TEXT("both attacks are listed"), Tidecaller->GetAllWeaponAttacks().Num(), 2))
			{
				return;
			}

			Exec->OnActionDeferredArmed.Broadcast(Self, AI->MakeSkillAction(Self, Hero, Wave), ROLES_WINDUP_TURNS);
			int32 WaveCount = 0;
			int32 QuickCount = 0;
			for (int32 Turn = 0; Turn < ROLES_EASY_TURNS; ++Turn)
			{
				const FAction Action = AI->BuildAction(Self);
				WaveCount += Action.SkillData == Wave;
				QuickCount += Action.SkillData == Quick;
			}
			TestEqual(TEXT("with one armed, Easy picks no second"), WaveCount, 0);
			TestEqual(TEXT("it takes its instant attack every time"), QuickCount, ROLES_EASY_TURNS);
		});

		It("S-125: a Self or Ally buff goes on its own side, never at the hero (the Fire Lord's Heart of Fire)", [this]()
		{
			ULoadoutComponent *Caster = SpawnEnemy(ECharacterClass::Caster);
			ULoadoutComponent *MateLoadout = SpawnEnemy(ECharacterClass::Generic);
			AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
			if (!TestTrue(TEXT("orchestrator, AI, caster, mate, hero"), Orchestrator && AI && Caster && MateLoadout && Hero))
			{
				return;
			}
			AActor *Self = Caster->GetOwner();
			AActor *Mate = MateLoadout->GetOwner();
			Orchestrator->StartCombat({Hero}, {Self, Mate}, EAIDifficulty::Easy);
			FCombatLoadout *Kit = ActiveLoadoutOf(Self);
			if (!TestNotNull(TEXT("the caster's loadout"), Kit))
			{
				return;
			}
			USpellData *SelfBuff = NewSupportSpell(ESkillEffectType::DamageBuff, ROLES_BUFF_AMOUNT, ROLES_BUFF_TURNS);
			SelfBuff->TargetType = ETargetType::Self;
			USpellData *AllyBuff = NewSupportSpell(ESkillEffectType::DamageBuff, ROLES_BUFF_AMOUNT, ROLES_BUFF_TURNS);
			Kit->InnateSpells = {SelfBuff, AllyBuff};

			int32 BuffPicks = 0;
			int32 PickedAtHero = 0;
			int32 AimedAtHero = 0;
			int32 SelfBuffOffCaster = 0;
			const TArray<AActor *> Allies = Orchestrator->GetLivingAllies(Self);
			for (int32 Turn = 0; Turn < ROLES_EASY_TURNS; ++Turn)
			{
				const FAction Picked = AI->BuildAction(Self);
				if (Picked.ActionType != EActionType::Spell)
				{
					continue;
				}
				++BuffPicks;
				PickedAtHero += Picked.Targets.Contains(Hero);
				bool bForced = false;
				const FAction Action = AI->BuildTurnAction(Self, /*bStunned=*/false, /*bRandomAction=*/false, bForced);  // what ExecuteDecision submits
				AimedAtHero += Action.ActionType == EActionType::Spell && Action.Targets.Contains(Hero);  // its kit's spells are all buffs
				SelfBuffOffCaster += Action.SpellData == SelfBuff && Action.Targets != TArray<AActor *>{Self};
			}
			TestTrue(TEXT("Easy casts the buffs"), BuffPicks > 0);
			TestTrue(TEXT("its random pick aims them at the hero (the bug's source)"), PickedAtHero > 0);
			TestEqual(TEXT("none goes at the hero once aimed"), AimedAtHero, 0);
			TestEqual(TEXT("the Self buff always goes on the caster"), SelfBuffOffCaster, 0);

			FAction OnMate;
			OnMate.ActionType = EActionType::Spell;
			OnMate.SpellData = AllyBuff;
			OnMate.Targets = {Mate};
			TestFalse(TEXT("an Ally buff already on a teammate keeps it"), UAIDecisionManager::AimOwnSideSkill(Self, OnMate, Allies));
			TestTrue(TEXT("on the teammate"), OnMate.Targets.Num() == 1 && OnMate.Targets[0] == Mate);
			FAction Strike;
			Strike.ActionType = EActionType::Spell;
			Strike.SpellData = NewSupportSpell(ESkillEffectType::DamageBuff, ROLES_BUFF_AMOUNT, ROLES_BUFF_TURNS);
			Strike.SpellData->TargetType = ETargetType::Enemy;
			Strike.Targets = {Hero};
			TestFalse(TEXT("an Enemy-target spell keeps its enemy"), UAIDecisionManager::AimOwnSideSkill(Self, Strike, Allies));
			FAction AnyoneBuff = Strike;
			AnyoneBuff.SpellData = NewSupportSpell(ESkillEffectType::DamageBuff, ROLES_BUFF_AMOUNT, ROLES_BUFF_TURNS);
			AnyoneBuff.SpellData->TargetType = ETargetType::Anyone;
			TestTrue(TEXT("an Anyone buff (no damage, buildup or debuff) aimed at the hero"), UAIDecisionManager::AimOwnSideSkill(Self, AnyoneBuff, Allies));
			TestTrue(TEXT("goes on the caster"), AnyoneBuff.Targets.Num() == 1 && AnyoneBuff.Targets[0] == Self);
			FAction AnyoneStrike = AnyoneBuff;
			AnyoneStrike.Targets = {Hero};
			AnyoneStrike.SpellData->BaseDamage = ROLES_DAMAGE;
			TestFalse(TEXT("an Anyone spell that deals damage keeps its enemy"), UAIDecisionManager::AimOwnSideSkill(Self, AnyoneStrike, Allies));
			FAction Mixed = OnMate;
			Mixed.Targets = {Mate, Hero};
			TestTrue(TEXT("a mixed list drops the enemy"), UAIDecisionManager::AimOwnSideSkill(Self, Mixed, Allies));
			TestTrue(TEXT("and keeps the teammate"), Mixed.Targets.Num() == 1 && Mixed.Targets[0] == Mate);
		});
	});

	Describe("S-107b energy", [this]()
	{
		It("Medium never scores or rolls a weapon attack it cannot pay for", [this]() { ExpectOnlyAffordableAttacks(EAIDifficulty::Medium); });
		It("Easy never picks a weapon attack it cannot pay for", [this]() { ExpectOnlyAffordableAttacks(EAIDifficulty::Easy); });
	});
}

#endif
