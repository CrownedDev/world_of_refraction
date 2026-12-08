// Q-032d

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "UObject/StrongObjectPtr.h"
#include "AbilitySystemComponent.h"
#include "Components/SceneComponent.h"
#include "WoRTestWorld.h"
#include "DefenseOutcomeRecorder.h"
#include "ElementDamageRecorder.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Actions/SpellImpactPlan.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/GuardRules.h"
#include "Combat/Projectile/SkillProjectile.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GAS/Abilities/WoRGameplayAbility.h"
#include "GAS/Abilities/WoRSkillAbilities.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"

namespace
{
	constexpr int32 PER_IMPACT_SPEC_SPELL_DAMAGE = 40;
	constexpr int32 PER_IMPACT_SPEC_SPELL_EP = 5;
	constexpr int32 PER_IMPACT_SPEC_STRIKE_DAMAGE = 30;
	constexpr int32 PER_IMPACT_SPEC_STRIKE_EP = 6;
	constexpr int32 PER_IMPACT_SPEC_START_EP = 40;
	constexpr int32 PER_IMPACT_SPEC_TWO_IMPACTS = 2;
	constexpr int32 PER_IMPACT_SPEC_BURST_OF_THREE = 3;
	constexpr int32 PER_IMPACT_SPEC_AOE_AND_INSTANT = 2;
	constexpr int32 PER_IMPACT_SPEC_THREE_HITS = 3;
	constexpr float PER_IMPACT_SPEC_BURST_INTERVAL = 0.05f;
	constexpr int32 PER_IMPACT_SPEC_TOUGH_HP = 10000;
	constexpr float PER_IMPACT_SPEC_FULL_DEBUFF_PERCENT = 100.0f;
	constexpr int32 PER_IMPACT_SPEC_EFFECT_TURNS = 3;
	constexpr int32 PER_IMPACT_SPEC_NO_CRIT_ID = 0;
	constexpr int32 PER_IMPACT_SPEC_NO_LUCK_ID = 1;
	constexpr int32 PER_IMPACT_SPEC_BATTLE_SEED = 3204;
	constexpr float PER_IMPACT_SPEC_DUEL_RANGE = 500.0f;
	constexpr float PER_IMPACT_SPEC_CLOSE_RANGE = 150.0f;
	constexpr float PER_IMPACT_SPEC_SAME_SPOT = 0.0f;
	constexpr int32 PER_IMPACT_SPEC_SETTLE_FRAMES = 1100;
	constexpr int32 PER_IMPACT_SPEC_WINDOW_WAIT_FRAMES = 3;
	constexpr int32 PER_IMPACT_SPEC_SHOOT_DOWN_FRAMES = 20;
	constexpr float PER_IMPACT_SPEC_NO_FAILSAFE_SECONDS = 100.0f;
	constexpr int32 PER_IMPACT_SPEC_ACTION_FRAMES = 10;
	constexpr float PER_IMPACT_SPEC_HALF_PERCENT = 50.0f;
	constexpr int32 PER_IMPACT_SPEC_ODD_BASE = 41;
	constexpr int32 PER_IMPACT_SPEC_THIRDS_BASE = 50;
	constexpr float PER_IMPACT_SPEC_WELL_BEFORE_FAILSAFE = 0.5f;
	constexpr float PER_IMPACT_SPEC_RECOVERY_SLACK_SECONDS = 0.1f;  // S-123: a frame or two either side of the cut
	constexpr int32 PER_IMPACT_SPEC_LATE_GRACE_FRAMES = 30;  // S-128: past DEFENSE_TOO_LATE_SECONDS, so a miss is named

	void SetPerImpactSpecCVar(const TCHAR *Name, int32 Value)
	{
		if (IConsoleVariable *CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			CVar->Set(Value, ECVF_SetByCode);
		}
	}

	FSkillCastEntry MakeCastEntry(ESpellDeliveryType Delivery, int32 Count = 1)
	{
		FSkillCastEntry Entry;
		Entry.DeliveryType = Delivery;
		Entry.Count = Count;
		Entry.BurstInterval = PER_IMPACT_SPEC_BURST_INTERVAL;
		return Entry;
	}
}

BEGIN_DEFINE_SPEC(FPerImpactDefenseSpec, "WoR.Combat.PerImpactDefense",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
	UAbilityData *Strike = nullptr;
	USpellData *Spell = nullptr;

	struct FCastOutcome
	{
		bool bRan = false;
		FString Refusal;
		int32 FoeDamage = 0;
		TArray<int32> Hits;
		TArray<int32> DefendedImpacts;
		TArray<EDefenseType> Defenses;
		bool bTurnMovedOn = false;
		int32 AbilityArrivals = 0;
		int32 WindowsOpened = 0;
		float SecondsFromLastHitToTurnEnd = -1.0f;  // S-123
	};

	enum class ECastTwist : uint8
	{
		None,
		GuardAtCast,
		ShootDown,
		AnimationEndsInFlight,
		CastAnimationPlays,  // S-123: headless plays no montages, so the executor is told its cast animation runs on
	};

	USpellData *MakeSpell(const TArray<FSkillCastEntry> &Entries, int32 HitCount)
	{
		USpellData *NewSpell = NewObject<USpellData>(GetTransientPackage());
		NewSpell->Name = TEXT("Montage-less Per-Impact Spell");
		NewSpell->BaseDamage = PER_IMPACT_SPEC_SPELL_DAMAGE;
		NewSpell->BaseEnergyCost = PER_IMPACT_SPEC_SPELL_EP;
		NewSpell->ExecutionType = EAbilityExecutionType::Ranged;
		NewSpell->TargetType = ETargetType::Enemy;
		NewSpell->Element = ESpellElement::Generic;
		NewSpell->HitCount = HitCount;
		NewSpell->CastArray = Entries;
		if (Entries.Num() > 0)
		{
			NewSpell->DeliveryType = Entries[0].DeliveryType;
		}
		NewSpell->AddToRoot();
		return NewSpell;
	}

	USpellData *MakeTwoHitSpell()
	{
		return MakeSpell({MakeCastEntry(ESpellDeliveryType::Projectile, PER_IMPACT_SPEC_TWO_IMPACTS)}, PER_IMPACT_SPEC_TWO_IMPACTS);
	}

	AActor *SpawnArmed()
	{
		UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
		Weapon->WeaponAttack = Strike;
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(FWoRTestWorld::NewCharacterData(), Weapon, /*bAIControlled*/ false);
		AActor *Actor = Loadout ? Loadout->GetOwner() : nullptr;
		if (UInventoryComponent *Inventory = Actor ? Actor->FindComponentByClass<UInventoryComponent>() : nullptr)
		{
			FWeaponInventoryEntry Owned;
			Owned.Weapon = Weapon;
			Inventory->Weapons.Add(Owned);
		}
		return Actor;
	}

	static UCharacterDataComponent *StatsOf(const AActor *Actor)
	{
		return Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	}

	static int32 CurrentHPOf(const AActor *Actor)
	{
		const UCharacterDataComponent *Stats = StatsOf(Actor);
		return Stats ? Stats->CurrentHP : 0;
	}

	static void PlaceAt(AActor *Actor, const FVector &Location)
	{
		if (!Actor->GetRootComponent())
		{
			USceneComponent *Root = NewObject<USceneComponent>(Actor);
			Actor->SetRootComponent(Root);
			Root->RegisterComponent();
		}
		Actor->SetActorLocation(Location);
	}

	template <typename CountType>
	static int32 SumOverInstances(AActor *Actor, const USkillDataBase *Skill, CountType Count)
	{
		int32 Total = 0;
		if (FGameplayAbilitySpec *Spec = WoRSkillAbilities::FindSkillSpec(Actor, Skill))
		{
			for (UGameplayAbility *Instance : Spec->GetAbilityInstances())
			{
				if (const UWoRGameplayAbility *Ability = Cast<UWoRGameplayAbility>(Instance))
				{
					Total += Count(*Ability);
				}
			}
		}
		return Total;
	}

	bool StartDuel(float Range, AActor *&OutHero, AActor *&OutFoe, bool bThroughAbility = false)
	{
		if (Orchestrator && Orchestrator->GetCombatState() != ECombatState::Idle)
		{
			Orchestrator->ForceEndCombat();
		}
		Orchestrator = nullptr;
		TestWorld = MakeUnique<FWoRTestWorld>();
		if (!TestWorld->Create() || !TestWorld->GetWorld())
		{
			return false;
		}
		Orchestrator = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
		WoRSkillAbilities::SetUsesAbilities(bThroughAbility);
		OutHero = SpawnArmed();
		OutFoe = SpawnArmed();
		if (bThroughAbility && OutHero)
		{
			FWoRTestWorld::AddComponent<UAbilitySystemComponent>(OutHero)->InitAbilityActorInfo(OutHero, OutHero);
		}
		UCharacterDataComponent *HeroStats = StatsOf(OutHero);
		UCharacterDataComponent *FoeStats = StatsOf(OutFoe);
		USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
		if (!Orchestrator || !HeroStats || !FoeStats || !Effects)
		{
			return false;
		}
		Orchestrator->StartCombat({OutHero}, {OutFoe});
		if (Orchestrator->GetCurrentActor() != OutHero)
		{
			return false;
		}
		HeroStats->MaxEP = PER_IMPACT_SPEC_START_EP;
		HeroStats->CurrentEP = PER_IMPACT_SPEC_START_EP;
		FoeStats->MaxHP = PER_IMPACT_SPEC_TOUGH_HP;
		FoeStats->CurrentHP = PER_IMPACT_SPEC_TOUGH_HP;
		Effects->ApplyEffect(OutHero, FActiveSkillEffect::CreateBuff(TEXT("No crit"), PER_IMPACT_SPEC_NO_CRIT_ID, ESkillEffectType::CritChanceDebuff,
																	  PER_IMPACT_SPEC_FULL_DEBUFF_PERCENT, PER_IMPACT_SPEC_EFFECT_TURNS), OutHero);
		Effects->ApplyEffect(OutFoe, FActiveSkillEffect::CreateBuff(TEXT("No luck"), PER_IMPACT_SPEC_NO_LUCK_ID, ESkillEffectType::LuckDebuff,
																	 PER_IMPACT_SPEC_FULL_DEBUFF_PERCENT, PER_IMPACT_SPEC_EFFECT_TURNS), OutFoe);
		PlaceAt(OutHero, FVector::ZeroVector);
		PlaceAt(OutFoe, FVector(Range, 0.0f, 0.0f));
		return true;
	}

	FCastOutcome RunCast(USkillDataBase *Skill, ECastTwist Twist = ECastTwist::None, float Range = PER_IMPACT_SPEC_DUEL_RANGE,
						 bool bThroughAbility = false)
	{
		FCastOutcome Outcome;
		AActor *Hero = nullptr;
		AActor *Foe = nullptr;
		if (!Skill || !StartDuel(Range, Hero, Foe, bThroughAbility))
		{
			return Outcome;
		}
		UDefenseSystem *Defense = TestWorld->GetSubsystem<UDefenseSystem>();
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		if (!Defense || !Executor)
		{
			return Outcome;
		}
		if (Twist == ECastTwist::ShootDown)
		{
			Defense->MaxWindowDuration = PER_IMPACT_SPEC_NO_FAILSAFE_SECONDS;
		}
		TStrongObjectPtr<UDefenseOutcomeRecorder> Defenses(NewObject<UDefenseOutcomeRecorder>());
		Defenses->Listen(Defense, Foe);
		TStrongObjectPtr<UElementDamageRecorder> Hits(NewObject<UElementDamageRecorder>());
		Hits->Listen(Executor);

		FAction Action;
		if (USpellData *AsSpell = Cast<USpellData>(Skill))
		{
			Action.ActionType = EActionType::Spell;
			Action.SpellData = AsSpell;
		}
		else
		{
			Action.ActionType = EActionType::Ability;
			Action.SkillData = Skill;
		}
		Action.Targets.Add(Foe);
		Outcome.Refusal = Executor->ValidateAction(Hero, Action).ErrorMessage;
		const int32 FoeHPBefore = CurrentHPOf(Foe);
		Orchestrator->SubmitActionAsync(Action);

		if (Twist == ECastTwist::GuardAtCast)
		{
			for (int32 Frame = 0; Frame < PER_IMPACT_SPEC_WINDOW_WAIT_FRAMES && !Defense->IsDefenseWindowOpen(Foe); ++Frame)
			{
				TestWorld->Tick();
			}
			Defense->SubmitDefenseInput(Foe, EDefenseType::Block);
		}
		if (Twist == ECastTwist::AnimationEndsInFlight)
		{
			Executor->ReconcileDefenseWindowsAtAnimationEnd();
		}
		if (Twist == ECastTwist::CastAnimationPlays)
		{
			Executor->bWaitingForAnimationEnd = true;
			Executor->MontagePhase = EMontagePhase::Skill;
			Executor->ChainActor = Hero;
			Executor->ChainSkill = Skill;
		}
		const UWorld *World = TestWorld->GetWorld();
		int32 HitsSeen = 0;
		double LastHitAt = -1.0;
		for (int32 Frame = 0; Frame < PER_IMPACT_SPEC_SETTLE_FRAMES && Orchestrator->GetCurrentActor() == Hero; ++Frame)
		{
			if (Twist == ECastTwist::ShootDown && Frame < PER_IMPACT_SPEC_SHOOT_DOWN_FRAMES)
			{
				for (TActorIterator<ASkillProjectile> It(TestWorld->GetWorld()); It; ++It)
				{
					It->Destroy();
				}
			}
			TestWorld->Tick();
			if (Hits->Entries.Num() > HitsSeen)
			{
				HitsSeen = Hits->Entries.Num();
				LastHitAt = World->GetTimeSeconds();
			}
		}

		Outcome.bRan = true;
		Outcome.FoeDamage = FoeHPBefore - CurrentHPOf(Foe);
		for (const UElementDamageRecorder::FEntry &Entry : Hits->Entries)
		{
			Outcome.Hits.Add(Entry.Damage);
		}
		Outcome.DefendedImpacts = Defenses->ImpactIndices;
		Outcome.Defenses = Defenses->DefenseTypes;
		Outcome.WindowsOpened = Defenses->WindowsOpened;
		Outcome.bTurnMovedOn = Orchestrator->GetCurrentActor() != Hero;
		if (Outcome.bTurnMovedOn && LastHitAt >= 0.0)
		{
			Outcome.SecondsFromLastHitToTurnEnd = static_cast<float>(World->GetTimeSeconds() - LastHitAt);
		}
		Outcome.AbilityArrivals = SumOverInstances(Hero, Skill, [](const UWoRGameplayAbility &Ability)
		{
			return Ability.GetAOEResolves() + Ability.GetProjectileEventsResolved();
		});
		return Outcome;
	}

	struct FMontagelessOutcome
	{
		bool bRan = false;
		float SecondsToFirstDefense = 0.0f;
		TArray<EDefenseType> Defenses;
		int32 WindowsOpened = 0;
		bool bTurnMovedOn = false;
		float FailsafeSeconds = 0.0f;
	};

	// S-80: a montage-less skill with wor.Combat.InstantImpacts 0, the foe pressing guard every frame its window is open
	FMontagelessOutcome RunMontageless(USkillDataBase *Skill, float Range)
	{
		FMontagelessOutcome Outcome;
		SetPerImpactSpecCVar(TEXT("wor.Combat.InstantImpacts"), 0);
		AActor *Hero = nullptr;
		AActor *Foe = nullptr;
		if (!Skill || !StartDuel(Range, Hero, Foe))
		{
			return Outcome;
		}
		UDefenseSystem *Defense = TestWorld->GetSubsystem<UDefenseSystem>();
		UWorld *World = TestWorld->GetWorld();
		if (!Defense || !World)
		{
			return Outcome;
		}
		TStrongObjectPtr<UDefenseOutcomeRecorder> Defenses(NewObject<UDefenseOutcomeRecorder>());
		Defenses->Listen(Defense, Foe);
		FAction Action;
		if (USpellData *AsSpell = Cast<USpellData>(Skill))
		{
			Action.ActionType = EActionType::Spell;
			Action.SpellData = AsSpell;
		}
		else
		{
			Action.ActionType = EActionType::Ability;
			Action.SkillData = Skill;
		}
		Action.Targets.Add(Foe);
		const double SubmittedAt = World->GetTimeSeconds();
		Orchestrator->SubmitActionAsync(Action);
		bool bPressed = false;
		for (int32 Frame = 0; Frame < PER_IMPACT_SPEC_SETTLE_FRAMES && Defenses->DefenseTypes.IsEmpty(); ++Frame)
		{
			// S-132: one press, on the guard shield's flash, as a player would; mashing would be Too early
			if (!bPressed && Defenses->CuesSeen > 0 && Defense->IsDefenseWindowOpen(Foe))
			{
				Defense->SubmitDefenseInput(Foe, EDefenseType::Block);
				bPressed = true;
			}
			TestWorld->Tick();
		}
		Outcome.SecondsToFirstDefense = static_cast<float>(World->GetTimeSeconds() - SubmittedAt);
		for (int32 Frame = 0; Frame < PER_IMPACT_SPEC_SETTLE_FRAMES && Orchestrator->GetCurrentActor() == Hero; ++Frame)
		{
			TestWorld->Tick();
		}
		Outcome.bRan = true;
		Outcome.Defenses = Defenses->DefenseTypes;
		Outcome.WindowsOpened = Defenses->WindowsOpened;
		Outcome.bTurnMovedOn = Orchestrator->GetCurrentActor() != Hero;
		Outcome.FailsafeSeconds = Defense->MaxWindowDuration;
		return Outcome;
	}

	void TestMontagelessGuarded(const TCHAR *What, const FMontagelessOutcome &Outcome)
	{
		if (!TestTrue(FString::Printf(TEXT("%s: ran and its hit resolved"), What), Outcome.bRan && Outcome.Defenses.Num() > 0))
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("%s: the guard counted (%d)"), What, static_cast<int32>(Outcome.Defenses[0])), GuardRules::IsGuard(Outcome.Defenses[0]));
		TestTrue(FString::Printf(TEXT("%s: landed after a swing (%.2fs), not at once"), What, Outcome.SecondsToFirstDefense), Outcome.SecondsToFirstDefense > 0.0f);
		TestTrue(FString::Printf(TEXT("%s: landed well before the %.0fs failsafe (%.2fs)"), What, Outcome.FailsafeSeconds, Outcome.SecondsToFirstDefense),
				 Outcome.SecondsToFirstDefense < Outcome.FailsafeSeconds * PER_IMPACT_SPEC_WELL_BEFORE_FAILSAFE);
		TestEqual(FString::Printf(TEXT("%s: one guard window"), What), Outcome.WindowsOpened, 1);
		TestTrue(FString::Printf(TEXT("%s: the turn moved on"), What), Outcome.bTurnMovedOn);
	}

	struct FShockwaveOutcome
	{
		bool bRan = false;
		bool bWindowOpenAfterSwing = false;
		int32 DamageBeforeArrival = 0;
		int32 FoeDamage = 0;
		TArray<int32> DefendedImpacts;
		TArray<EDefenseAttemptResult> Attempts;
		bool bTurnMovedOn = false;
	};

	// S-128: a weapon ability whose Cast notify fires a projectile (OverheadChopShockwave's shape); its animation ends
	// with the wave still flying. The montage-less stand-in swing is 1 s away, the arrival well before it.
	FShockwaveOutcome RunShockwave(bool bGuard, int32 HitCount = 1)
	{
		FShockwaveOutcome Outcome;
		SetPerImpactSpecCVar(TEXT("wor.Combat.InstantImpacts"), 0);
		Strike->HitCount = HitCount;
		Strike->ExecutionType = EAbilityExecutionType::Ranged;
		Strike->CastArray = {MakeCastEntry(ESpellDeliveryType::Projectile)};
		AActor *Hero = nullptr;
		AActor *Foe = nullptr;
		if (!StartDuel(PER_IMPACT_SPEC_CLOSE_RANGE, Hero, Foe))
		{
			return Outcome;
		}
		UDefenseSystem *Defense = TestWorld->GetSubsystem<UDefenseSystem>();
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		if (!Defense || !Executor)
		{
			return Outcome;
		}
		TStrongObjectPtr<UDefenseOutcomeRecorder> Defenses(NewObject<UDefenseOutcomeRecorder>());
		Defenses->Listen(Defense, Foe);
		FAction Action;
		Action.ActionType = EActionType::Ability;
		Action.SkillData = Strike;
		Action.Targets.Add(Foe);
		const int32 FoeHPBefore = CurrentHPOf(Foe);
		Orchestrator->SubmitActionAsync(Action);
		Executor->OnCombatNotifyReceived(ECombatNotifyFamily::Cast, 0);
		Executor->ReconcileDefenseWindowsAtAnimationEnd();
		Outcome.bWindowOpenAfterSwing = Defense->IsDefenseWindowOpen(Foe);
		Outcome.DamageBeforeArrival = FoeHPBefore - CurrentHPOf(Foe);
		if (bGuard)
		{
			Defense->SubmitDefenseInput(Foe, EDefenseType::Block);
		}
		for (int32 Frame = 0; Frame < PER_IMPACT_SPEC_SETTLE_FRAMES && Orchestrator->GetCurrentActor() == Hero; ++Frame)
		{
			TestWorld->Tick();
		}
		TestWorld->Tick(PER_IMPACT_SPEC_LATE_GRACE_FRAMES);
		Outcome.bRan = true;
		Outcome.FoeDamage = FoeHPBefore - CurrentHPOf(Foe);
		Outcome.DefendedImpacts = Defenses->ImpactIndices;
		Outcome.Attempts = Defenses->Attempts;
		Outcome.bTurnMovedOn = Orchestrator->GetCurrentActor() != Hero;
		return Outcome;
	}

	bool TestCastLanded(const TCHAR *What, const FCastOutcome &Outcome)
	{
		return TestTrue(FString::Printf(TEXT("%s: cast and dealt damage (hits %d; refusal: %s)"), What, Outcome.Hits.Num(), *Outcome.Refusal),
						Outcome.bRan && Outcome.FoeDamage > 0);
	}
END_DEFINE_SPEC(FPerImpactDefenseSpec)

void FPerImpactDefenseSpec::Define()
{
	BeforeEach([this]()
	{
		Strike = NewObject<UAbilityData>(GetTransientPackage());
		Strike->Name = TEXT("Montage-less Strike");
		Strike->BaseDamage = PER_IMPACT_SPEC_STRIKE_DAMAGE;
		Strike->BaseEnergyCost = PER_IMPACT_SPEC_STRIKE_EP;
		Strike->ExecutionType = EAbilityExecutionType::Melee;
		Strike->bIsAttack = true;
		Strike->AddToRoot();
		SetPerImpactSpecCVar(TEXT("wor.Combat.InstantImpacts"), 1);
		SetPerImpactSpecCVar(TEXT("wor.Battle.Seed"), PER_IMPACT_SPEC_BATTLE_SEED);
	});

	AfterEach([this]()
	{
		WoRSkillAbilities::SetUsesAbilities(false);
		SetPerImpactSpecCVar(TEXT("wor.Combat.InstantImpacts"), 0);
		SetPerImpactSpecCVar(TEXT("wor.Battle.Seed"), 0);
		if (Orchestrator && Orchestrator->GetCombatState() != ECombatState::Idle)
		{
			Orchestrator->ForceEndCombat();
		}
		Orchestrator = nullptr;
		TestWorld.Reset();
		if (Strike)
		{
			Strike->RemoveFromRoot();
			Strike = nullptr;
		}
		if (Spell)
		{
			Spell->RemoveFromRoot();
			Spell = nullptr;
		}
	});

	Describe("the impact plan", [this]()
	{
		It("counts one impact per arrival, summed over the cast entries", [this]()
		{
			Spell = MakeSpell({MakeCastEntry(ESpellDeliveryType::Projectile, PER_IMPACT_SPEC_BURST_OF_THREE),
							   MakeCastEntry(ESpellDeliveryType::AOE), MakeCastEntry(ESpellDeliveryType::Instant)},
							  /*HitCount*/ 1);
			TestEqual(TEXT("A burst of 3, an AOE and an Instant"), SpellImpactPlan::Make(*Spell).ImpactsPerTarget,
					  PER_IMPACT_SPEC_BURST_OF_THREE + PER_IMPACT_SPEC_AOE_AND_INSTANT);
			TestEqual(TEXT("A projectile entry with Count 0 still lands once"),
					  SpellImpactPlan::ArrivalsOf(MakeCastEntry(ESpellDeliveryType::Projectile, 0)), 1);
			Spell->CastArray.Reset();
			TestEqual(TEXT("No cast entries: one arrival (the loose path)"), SpellImpactPlan::Make(*Spell).ImpactsPerTarget, 1);
		});

		It("finds the cast entry each impact belongs to, in arrival order", [this]()
		{
			Spell = MakeSpell({MakeCastEntry(ESpellDeliveryType::Projectile, PER_IMPACT_SPEC_TWO_IMPACTS), MakeCastEntry(ESpellDeliveryType::AOE)},
							  /*HitCount*/ 1);
			TestEqual(TEXT("Burst arrival 1: entry 0"), SpellImpactPlan::CastEntryOfImpact(*Spell, 0), 0);
			TestEqual(TEXT("Burst arrival 2: entry 0"), SpellImpactPlan::CastEntryOfImpact(*Spell, 1), 0);
			TestEqual(TEXT("The AOE: entry 1"), SpellImpactPlan::CastEntryOfImpact(*Spell, PER_IMPACT_SPEC_TWO_IMPACTS), 1);
			TestEqual(TEXT("Past the plan: none"), SpellImpactPlan::CastEntryOfImpact(*Spell, PER_IMPACT_SPEC_BURST_OF_THREE), INDEX_NONE);
		});

		It("uses the DamageSplit only when HitCount equals the impacts", [this]()
		{
			Spell = MakeTwoHitSpell();
			TestTrue(TEXT("HitCount 2, two arrivals"), SpellImpactPlan::Make(*Spell).bUsesDamageSplit);
			Spell->HitCount = PER_IMPACT_SPEC_THREE_HITS;
			TestFalse(TEXT("HitCount 3, two arrivals: even split"), SpellImpactPlan::Make(*Spell).bUsesDamageSplit);
		});

		It("widens offensive shapes only, and leaves B-032's shape where it was", [this]()
		{
			Spell = MakeSpell({MakeCastEntry(ESpellDeliveryType::AOE)}, /*HitCount*/ 1);
			TestTrue(TEXT("One entry, HitCount 1: B-032's shape"), SpellImpactPlan::IsSingleEntrySingleHit(*Spell));
			TestFalse(TEXT("... not widened"), SpellImpactPlan::IsWidened(*Spell));
			Spell->CastArray.Add(MakeCastEntry(ESpellDeliveryType::AOE));
			TestTrue(TEXT("Two entries at an enemy: widened"), SpellImpactPlan::IsWidened(*Spell));
			Spell->TargetType = ETargetType::Ally;
			TestFalse(TEXT("A support spell: not widened"), SpellImpactPlan::IsWidened(*Spell));
		});

		It("cuts the lumped path's slices when the table fits, and an exact even split otherwise", [this]()
		{
			const TArray<float> Halves = {PER_IMPACT_SPEC_HALF_PERCENT, PER_IMPACT_SPEC_HALF_PERCENT};
			const int32 LumpedHalf = PER_IMPACT_SPEC_ODD_BASE / PER_IMPACT_SPEC_TWO_IMPACTS;
			TestEqual(TEXT("Table, impact 0"), SpellImpactPlan::ImpactBaseSlice(PER_IMPACT_SPEC_ODD_BASE, PER_IMPACT_SPEC_TWO_IMPACTS, Halves, 0), LumpedHalf);
			TestEqual(TEXT("Table, impact 1"), SpellImpactPlan::ImpactBaseSlice(PER_IMPACT_SPEC_ODD_BASE, PER_IMPACT_SPEC_TWO_IMPACTS, Halves, 1), LumpedHalf);
			int32 Sum = 0;
			for (int32 Index = 0; Index < PER_IMPACT_SPEC_THREE_HITS; ++Index)
			{
				Sum += SpellImpactPlan::ImpactBaseSlice(PER_IMPACT_SPEC_THIRDS_BASE, PER_IMPACT_SPEC_THREE_HITS, Halves, Index);
			}
			TestEqual(TEXT("An even split sums to the base"), Sum, PER_IMPACT_SPEC_THIRDS_BASE);
			TestEqual(TEXT("The remainder goes to the first impact"),
					  SpellImpactPlan::ImpactBaseSlice(PER_IMPACT_SPEC_THIRDS_BASE, PER_IMPACT_SPEC_THREE_HITS, Halves, 0),
					  PER_IMPACT_SPEC_THIRDS_BASE / PER_IMPACT_SPEC_THREE_HITS + 1);
		});
	});

	Describe("casts", [this]()
	{
		It("opens one defense per impact for a 2-hit spell", [this]()
		{
			Spell = MakeTwoHitSpell();
			const FCastOutcome PerImpact = RunCast(Spell);
			if (!TestCastLanded(TEXT("Per impact"), PerImpact))
			{
				return;
			}
			TestEqual(TEXT("Two impacts defended, in order"), PerImpact.DefendedImpacts, TArray<int32>({0, 1}));
			TestEqual(TEXT("Two hits"), PerImpact.Hits.Num(), PER_IMPACT_SPEC_TWO_IMPACTS);
			TestEqual(TEXT("One guard window for the cast, not a second on the reopen (S-80)"), PerImpact.WindowsOpened, 1);
			TestTrue(TEXT("The turn moved on"), PerImpact.bTurnMovedOn);
		});

		It("opens one defense per impact for a 2-entry spell", [this]()
		{
			Spell = MakeSpell({MakeCastEntry(ESpellDeliveryType::AOE), MakeCastEntry(ESpellDeliveryType::AOE)}, /*HitCount*/ 1);
			const FCastOutcome PerImpact = RunCast(Spell);
			if (!TestCastLanded(TEXT("Per impact"), PerImpact))
			{
				return;
			}
			TestEqual(TEXT("One impact per entry, in order"), PerImpact.DefendedImpacts, TArray<int32>({0, 1}));
			TestEqual(TEXT("Two hits"), PerImpact.Hits.Num(), PER_IMPACT_SPEC_TWO_IMPACTS);
			TestEqual(TEXT("One guard window for the cast (S-80)"), PerImpact.WindowsOpened, 1);
			TestTrue(TEXT("The turn moved on"), PerImpact.bTurnMovedOn);
		});

		It("opens one guard window for a one-hit spell (S-80: the reopen made two)", [this]()
		{
			Spell = MakeSpell({MakeCastEntry(ESpellDeliveryType::AOE)}, /*HitCount*/ 1);
			const FCastOutcome OneHit = RunCast(Spell);
			if (!TestCastLanded(TEXT("One hit"), OneHit))
			{
				return;
			}
			TestEqual(TEXT("One window"), OneHit.WindowsOpened, 1);
			TestEqual(TEXT("Its impact defended at the arrival"), OneHit.DefendedImpacts, TArray<int32>({0}));
		});

		It("lets a guard on impact 1 leave impact 2 untouched", [this]()
		{
			Spell = MakeTwoHitSpell();
			const FCastOutcome Plain = RunCast(Spell, ECastTwist::None, PER_IMPACT_SPEC_CLOSE_RANGE);
			const FCastOutcome Guarded = RunCast(Spell, ECastTwist::GuardAtCast, PER_IMPACT_SPEC_CLOSE_RANGE);
			if (!TestCastLanded(TEXT("Plain"), Plain) || !TestCastLanded(TEXT("Guarded"), Guarded) ||
				!TestEqual(TEXT("Two impacts resolved"), Guarded.Defenses.Num(), PER_IMPACT_SPEC_TWO_IMPACTS))
			{
				return;
			}
			TestTrue(TEXT("Impact 1 was guarded"), GuardRules::IsGuard(Guarded.Defenses[0]));
			TestEqual(TEXT("Impact 2 was not (the press was used)"), Guarded.Defenses[1], EDefenseType::None);
			TestTrue(TEXT("The guard took damage off"), Guarded.FoeDamage < Plain.FoeDamage);
			if (TestTrue(TEXT("Both runs landed impact 2"), Plain.Hits.Num() > 0 && Guarded.Hits.Num() > 0))
			{
				TestEqual(TEXT("Impact 2 dealt what it does unguarded"), Guarded.Hits.Last(), Plain.Hits.Last());
			}
		});

		It("lands each impact when the action times out", [this]()
		{
			Spell = MakeTwoHitSpell();
			const FCastOutcome Arrived = RunCast(Spell);
			const FCastOutcome TimedOut = RunCast(Spell, ECastTwist::ShootDown);
			if (!TestCastLanded(TEXT("Arrived"), Arrived) || !TestCastLanded(TEXT("Timed out"), TimedOut))
			{
				return;
			}
			TestEqual(TEXT("No impact resolved at an arrival"), TimedOut.DefendedImpacts.Num(), 0);
			TestEqual(TEXT("Both impacts landed, one by one"), TimedOut.Hits, Arrived.Hits);
			TestEqual(TEXT("The same damage as when they arrive"), TimedOut.FoeDamage, Arrived.FoeDamage);
			TestTrue(TEXT("The turn moved on"), TimedOut.bTurnMovedOn);
		});

		It("keeps a spell's window open past the cast animation for projectiles still flying", [this]()
		{
			Spell = MakeTwoHitSpell();
			const FCastOutcome Arrived = RunCast(Spell);
			const FCastOutcome EndedEarly = RunCast(Spell, ECastTwist::AnimationEndsInFlight);
			if (!TestCastLanded(TEXT("Arrived"), Arrived) || !TestCastLanded(TEXT("Animation ended in flight"), EndedEarly))
			{
				return;
			}
			TestEqual(TEXT("Both impacts still resolved at their arrivals"), EndedEarly.DefendedImpacts, TArray<int32>({0, 1}));
			TestEqual(TEXT("The same hits"), EndedEarly.Hits, Arrived.Hits);
			TestTrue(TEXT("The turn moved on"), EndedEarly.bTurnMovedOn);
		});

		It("S-123: cuts a spell's cast animation a moment after its last hit, so the turn doesn't wait out the rest", [this]()
		{
			Spell = MakeTwoHitSpell();
			const FCastOutcome Playing = RunCast(Spell, ECastTwist::CastAnimationPlays);
			if (!TestCastLanded(TEXT("Cast animation still playing"), Playing))
			{
				return;
			}
			const float Recovery = UActionExecutor::SPELL_RECOVERY_AFTER_LAST_HIT_SECONDS;
			TestTrue(TEXT("The turn moved on"), Playing.bTurnMovedOn);
			TestTrue(FString::Printf(TEXT("It moved on %.2f s after the last hit (the recovery %.2f s)"), Playing.SecondsFromLastHitToTurnEnd, Recovery),
					 FMath::Abs(Playing.SecondsFromLastHitToTurnEnd - Recovery) <= PER_IMPACT_SPEC_RECOVERY_SLACK_SECONDS);
			TestEqual(TEXT("Both hits landed"), Playing.Hits.Num(), PER_IMPACT_SPEC_TWO_IMPACTS);
		});

		// S-149b: Healing Spring's one cast entry is a Projectile with no class; nothing flies for a no-hit cast, so it cuts too
		It("S-149: cuts a no-hit cast's animation a moment after its last Cast notify (a heal held its pose 6 s)", [this]()
		{
			for (const ESpellDeliveryType Delivery : {ESpellDeliveryType::Instant, ESpellDeliveryType::Projectile})
			{
				const FString Shape = UEnum::GetValueAsString(Delivery);
				AActor *Hero = nullptr;
				AActor *Foe = nullptr;
				UActionExecutor *Executor = nullptr;
				if (!TestTrue(TEXT("duel started"), StartDuel(PER_IMPACT_SPEC_DUEL_RANGE, Hero, Foe)) ||
					!TestNotNull(TEXT("executor"), Executor = TestWorld->GetSubsystem<UActionExecutor>()))
				{
					return;
				}
				if (Spell)
				{
					Spell->RemoveFromRoot();
				}
				Spell = MakeSpell({MakeCastEntry(Delivery)}, 1);
				Spell->BaseDamage = 0;
				Spell->TargetType = ETargetType::Self;
				FAction Action;
				Action.ActionType = EActionType::Spell;
				Action.SpellData = Spell;
				Action.Targets.Add(Hero);
				const auto CastAnimationPlays = [Executor, Hero, this]()  // headless plays no montage: the executor is told its cast animation runs on
				{
					Executor->bWaitingForAnimationEnd = true;
					Executor->MontagePhase = EMontagePhase::Skill;
					Executor->ChainActor = Hero;
					Executor->ChainSkill = Spell;
				};
				CastAnimationPlays();  // before the submit too: a no-hit cast has no window to hold its turn
				Orchestrator->SubmitActionAsync(Action);
				CastAnimationPlays();  // the submit lets go of the (absent) animation, as BindActionAnimationEnd would hold it in PIE
				TestWorld->Tick(PER_IMPACT_SPEC_LATE_GRACE_FRAMES);
				if (!TestEqual(FString::Printf(TEXT("%s: its cast animation still holds the turn before the Cast notify"), *Shape),
							   Orchestrator->GetCurrentActor(), Hero))
				{
					continue;
				}
				const UWorld *World = TestWorld->GetWorld();
				const double CastAt = World->GetTimeSeconds();
				Executor->OnCombatNotifyReceived(ECombatNotifyFamily::Cast, 0);
				for (int32 Frame = 0; Frame < PER_IMPACT_SPEC_SETTLE_FRAMES && Orchestrator->GetCurrentActor() == Hero; ++Frame)
				{
					TestWorld->Tick();
				}
				const float Recovery = UActionExecutor::SPELL_RECOVERY_AFTER_LAST_HIT_SECONDS;
				const float Waited = static_cast<float>(World->GetTimeSeconds() - CastAt);
				TestNotEqual(FString::Printf(TEXT("%s: the turn moved on"), *Shape), Orchestrator->GetCurrentActor(), Hero);
				TestTrue(FString::Printf(TEXT("%s: it moved on %.2f s after the Cast notify (the recovery %.2f s)"), *Shape, Waited, Recovery),
						 FMath::Abs(Waited - Recovery) <= PER_IMPACT_SPEC_RECOVERY_SLACK_SECONDS);
			}
		});

		It("takes each arrival exactly once through the running ability (wor.Abilities.UseGAS 1)", [this]()
		{
			for (const bool bTwoEntries : {false, true})
			{
				Spell = bTwoEntries ? MakeSpell({MakeCastEntry(ESpellDeliveryType::AOE), MakeCastEntry(ESpellDeliveryType::AOE)}, /*HitCount*/ 1)
									: MakeTwoHitSpell();
				const TCHAR *Shape = bTwoEntries ? TEXT("2-entry AOE") : TEXT("2-hit burst");
				const FCastOutcome OldPath = RunCast(Spell);
				const FCastOutcome ThroughAbility = RunCast(Spell, ECastTwist::None, PER_IMPACT_SPEC_DUEL_RANGE, /*bThroughAbility*/ true);
				Spell->RemoveFromRoot();
				Spell = nullptr;
				if (!TestCastLanded(Shape, OldPath) || !TestCastLanded(Shape, ThroughAbility))
				{
					continue;
				}
				TestEqual(FString::Printf(TEXT("%s: every arrival through the ability, once"), Shape), ThroughAbility.AbilityArrivals, PER_IMPACT_SPEC_TWO_IMPACTS);
				TestEqual(FString::Printf(TEXT("%s: none through an ability on the old path"), Shape), OldPath.AbilityArrivals, 0);
				TestEqual(FString::Printf(TEXT("%s: the same hits"), Shape), ThroughAbility.Hits, OldPath.Hits);
				TestEqual(FString::Printf(TEXT("%s: two impacts defended"), Shape), ThroughAbility.DefendedImpacts, TArray<int32>({0, 1}));
			}
		});

		It("lands a 2-hit support spell's hits at its window's close, the same hits as the per-impact cast (B-032b)", [this]()
		{
			Spell = MakeTwoHitSpell();
			const FCastOutcome PerImpact = RunCast(Spell);
			Spell->TargetType = ETargetType::Ally;
			const FCastOutcome AtClose = RunCast(Spell);
			if (!TestCastLanded(TEXT("Per impact"), PerImpact) || !TestCastLanded(TEXT("At the close"), AtClose))
			{
				return;
			}
			TestEqual(TEXT("No impact resolved on its own"), AtClose.DefendedImpacts.Num(), 0);
			TestEqual(TEXT("Same hits, one by one"), AtClose.Hits, PerImpact.Hits);
			TestEqual(TEXT("Same total"), AtClose.FoeDamage, PerImpact.FoeDamage);
		});
	});

	Describe("abilities", [this]()
	{
		It("lands an ability's impacts that no Impact notify landed when its animation ends", [this]()
		{
			Strike->HitCount = PER_IMPACT_SPEC_TWO_IMPACTS;
			const FCastOutcome Notified = RunCast(Strike, ECastTwist::None, PER_IMPACT_SPEC_SAME_SPOT);

			SetPerImpactSpecCVar(TEXT("wor.Combat.InstantImpacts"), 0);
			AActor *Hero = nullptr;
			AActor *Foe = nullptr;
			if (!TestTrue(TEXT("Duel started"), StartDuel(PER_IMPACT_SPEC_SAME_SPOT, Hero, Foe)))
			{
				return;
			}
			UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
			UDefenseSystem *Defense = TestWorld->GetSubsystem<UDefenseSystem>();
			if (!TestTrue(TEXT("Subsystems"), Executor && Defense))
			{
				return;
			}
			TStrongObjectPtr<UDefenseOutcomeRecorder> Defenses(NewObject<UDefenseOutcomeRecorder>());
			Defenses->Listen(Defense, Foe);
			FAction Action;
			Action.ActionType = EActionType::Ability;
			Action.SkillData = Strike;
			Action.Targets.Add(Foe);
			const int32 FoeHPBefore = CurrentHPOf(Foe);
			Orchestrator->SubmitActionAsync(Action);
			TestWorld->Tick();
			TestEqual(TEXT("Nothing landed before the animation's end"), CurrentHPOf(Foe), FoeHPBefore);

			Executor->ReconcileDefenseWindowsAtAnimationEnd();
			TestWorld->Tick(PER_IMPACT_SPEC_ACTION_FRAMES);

			TestCastLanded(TEXT("Notified"), Notified);
			TestEqual(TEXT("Both impacts resolved as fallback impacts, in order"), Defenses->ImpactIndices, TArray<int32>({0, 1}));
			TestEqual(TEXT("The same damage as impact frames"), FoeHPBefore - CurrentHPOf(Foe), Notified.FoeDamage);
			TestTrue(TEXT("The action finished (the turn moved on)"), Orchestrator->GetCurrentActor() != Hero);
		});

		It("S-128: keeps a weapon projectile's window open past the swing, and lands it on arrival with its word", [this]()
		{
			const FShockwaveOutcome Unguarded = RunShockwave(/*bGuard*/ false);
			const FShockwaveOutcome Guarded = RunShockwave(/*bGuard*/ true);
			for (const FShockwaveOutcome *Run : {&Unguarded, &Guarded})
			{
				const TCHAR *What = Run == &Guarded ? TEXT("Guarded") : TEXT("Unguarded");
				if (!TestTrue(FString::Printf(TEXT("%s: ran and moved on"), What), Run->bRan && Run->bTurnMovedOn))
				{
					return;
				}
				TestTrue(FString::Printf(TEXT("%s: the window is still open when the swing ends"), What), Run->bWindowOpenAfterSwing);
				TestEqual(FString::Printf(TEXT("%s: no damage while the wave flies"), What), Run->DamageBeforeArrival, 0);
				TestEqual(FString::Printf(TEXT("%s: its impact resolved at the arrival"), What), Run->DefendedImpacts, TArray<int32>({0}));
				TestEqual(FString::Printf(TEXT("%s: one word"), What), Run->Attempts.Num(), 1);
			}
			if (Unguarded.Attempts.Num() == 1 && Guarded.Attempts.Num() == 1)
			{
				TestEqual(TEXT("Unguarded: No defence"), Unguarded.Attempts[0], EDefenseAttemptResult::NoDefence);
				TestTrue(TEXT("Guarded: a Guard word"), Guarded.Attempts[0] == EDefenseAttemptResult::Guard ||
															Guarded.Attempts[0] == EDefenseAttemptResult::PerfectGuard);
			}
			TestTrue(TEXT("Unguarded: the wave hit"), Unguarded.FoeDamage > 0);
			TestTrue(TEXT("The guard took damage off"), Guarded.FoeDamage < Unguarded.FoeDamage);
		});

		It("S-128: lands a weapon skill's hits at the swing's end, with their words, when it has more hits than projectiles", [this]()
		{
			const FShockwaveOutcome MoreHits = RunShockwave(/*bGuard*/ false, PER_IMPACT_SPEC_TWO_IMPACTS);
			if (!TestTrue(TEXT("Ran and moved on, not held to the action timeout"), MoreHits.bRan && MoreHits.bTurnMovedOn))
			{
				return;
			}
			TestFalse(TEXT("The window closed with the swing"), MoreHits.bWindowOpenAfterSwing);
			TestTrue(TEXT("Both hits landed at the swing's end"), MoreHits.DamageBeforeArrival > 0 && MoreHits.DamageBeforeArrival == MoreHits.FoeDamage);
			TestEqual(TEXT("A word for each hit"), MoreHits.Attempts, TArray<EDefenseAttemptResult>({EDefenseAttemptResult::NoDefence, EDefenseAttemptResult::NoDefence}));
		});
	});

	Describe("with no montage and wor.Combat.InstantImpacts 0 (S-80)", [this]()
	{
		It("lands a strike after a short swing a guard can meet, not at the 8s failsafe", [this]()
		{
			TestMontagelessGuarded(TEXT("Strike"), RunMontageless(Strike, PER_IMPACT_SPEC_SAME_SPOT));
		});

		It("lands a one-hit spell (Immolation's shape) after a short swing a guard can meet, not at the 8s failsafe", [this]()
		{
			Spell = MakeSpell({MakeCastEntry(ESpellDeliveryType::AOE)}, /*HitCount*/ 1);
			TestMontagelessGuarded(TEXT("Spell"), RunMontageless(Spell, PER_IMPACT_SPEC_DUEL_RANGE));
		});
	});
}

#endif
