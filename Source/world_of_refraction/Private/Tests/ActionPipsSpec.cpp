// ActionPipsSpec.cpp
// B-170a (ActionPips.md §2, §3.1; Q-170, Q-170g, Q-170h): the banked actions on the character. Max Actions
// = 2 + one per whole 100 action points (progress shown), Reflex sets the regain (B-170i, Q-170i: 1 + one per
// whole step of Reflex value, Body levels cancel, Body boosts count), the regain never fills past Max, a gain may pass
// Max when it says so and the extra is lost at turn end (Q-170f2), a fight
// starts with 1 action whatever the regain (D-274), and OnActionsChanged reports each change. Nothing reads the bank
// for turns yet (B-170b / B-170c).
// B-645 (D-282, Crown 2026-11-29): Max Actions comes from Reflex only, in three bands (2 / 4 / 6); the regain is +1; a
// fight starts at full Max; Skills 2 and Utility 2 a turn, Defend and Position once. The action-point Max and the Reflex
// regain stay as OBSOLETE functions, checked below until they are removed.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "ActionsChangedRecorder.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionPipsRules.h"
#include "Combat/CombatConstants.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "UObject/UnrealType.h"

namespace
{
	constexpr int32 ACTION_PIPS_GEAR_SMALL = 25;
	constexpr int32 ACTION_PIPS_GEAR_LARGE = 50;
	constexpr int32 ACTION_PIPS_ONE_AND_THREE_QUARTERS = 175;
	constexpr int32 ACTION_PIPS_THREE_QUARTERS = 75;
	constexpr int32 ACTION_PIPS_FAR_PAST_CAP = 10000;
	/** Far past every regain step, so the regain is at the cap. */
	constexpr int32 ACTION_PIPS_HUGE_REFLEX = 100000;
	constexpr float ACTION_PIPS_JUST_UNDER = 0.01f;
	/** B-170i: a light Reflex build (one step and a bit) and a focused one (two steps and a bit), at Body level 0. */
	constexpr int32 ACTION_PIPS_LIGHT_REFLEX = 16;
	constexpr int32 ACTION_PIPS_FOCUSED_REFLEX = 31;
	constexpr int32 ACTION_PIPS_HIGH_BODY_LEVEL = 7;
	/** "Regain 2 (Reflex 18.0 / 30.0)": value 18 with a step of 15. */
	constexpr float ACTION_PIPS_REGAIN_PROGRESS_VALUE = 18.0f;
	constexpr float ACTION_PIPS_REGAIN_STEP_SHOWN = 15.0f;
	/** A regain of 3, for the bank rules (a plain number, not a Reflex threshold). */
	constexpr int32 ACTION_PIPS_REGAIN_THREE = 3;
	/** B-170i: Reflex points under one step alone, and a +50% Body buff that lifts them past it (11 x 1.5 = 16.5). */
	constexpr int32 ACTION_PIPS_REFLEX_UNDER_STEP = 11;
	constexpr float ACTION_PIPS_BODY_BUFF_PERCENT = 50.0f;
	constexpr int32 ACTION_PIPS_BODY_BUFF_ID = 17001;
	constexpr int32 ACTION_PIPS_BODY_BUFF_TURNS = 3;
}

BEGIN_DEFINE_SPEC(FActionPipsSpec, "WoR.Combat.ActionPips",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UCharacterData *Data = nullptr;
	UCharacterDataComponent *Char = nullptr;
END_DEFINE_SPEC(FActionPipsSpec)

void FActionPipsSpec::Define()
{
	using namespace ActionPipsConstants;

	Describe("Max Actions from Reflex (B-645, D-282)", [this]()
	{
		It("is low 2 under one step, medium 4 from one step, high 6 from two (Q-645)", [this]()
		{
			TestEqual(TEXT("No Reflex"), ActionPipsRules::MaxActionsForReflexValue(0.0f, REGAIN_STEP), MAX_ACTIONS_LOW);
			TestEqual(TEXT("Just under one step"),
					  ActionPipsRules::MaxActionsForReflexValue(REGAIN_STEP - ACTION_PIPS_JUST_UNDER, REGAIN_STEP), MAX_ACTIONS_LOW);
			TestEqual(TEXT("One step"), ActionPipsRules::MaxActionsForReflexValue(REGAIN_STEP, REGAIN_STEP), MAX_ACTIONS_MEDIUM);
			TestEqual(TEXT("Just under two steps"),
					  ActionPipsRules::MaxActionsForReflexValue(2.0f * REGAIN_STEP - ACTION_PIPS_JUST_UNDER, REGAIN_STEP), MAX_ACTIONS_MEDIUM);
			TestEqual(TEXT("Two steps"), ActionPipsRules::MaxActionsForReflexValue(2.0f * REGAIN_STEP, REGAIN_STEP), MAX_ACTIONS_HIGH);
			TestEqual(TEXT("Huge Reflex stays high"), ActionPipsRules::MaxActionsForReflexValue(ACTION_PIPS_HUGE_REFLEX, REGAIN_STEP),
					  MAX_ACTIONS_HIGH);
			TestEqual(TEXT("A negative value is low"), ActionPipsRules::MaxActionsForReflexValue(-REGAIN_STEP, REGAIN_STEP), MAX_ACTIONS_LOW);
			TestEqual(TEXT("A step of 0 is low"), ActionPipsRules::MaxActionsForReflexValue(REGAIN_STEP, 0.0f), MAX_ACTIONS_LOW);
			TestEqual(TEXT("The cap is the high band"), MAX_ACTIONS_CAP, MAX_ACTIONS_HIGH);
		});

		It("keeps Skills 2 and Utility 2 a turn, Defend and Position once, Flee only at a full bank", [this]()
		{
			FWoRTurnActionUse Use;
			TestTrue(TEXT("A fresh turn: a skill"), ActionPipsRules::CanUseCategory(EWoRActionCategory::Skill, Use));
			Use.Skills = SKILLS_PER_TURN_MAX - 1;
			TestTrue(TEXT("One skill used: one more"), ActionPipsRules::CanUseCategory(EWoRActionCategory::Skill, Use));
			Use.Skills = SKILLS_PER_TURN_MAX;
			TestEqual(TEXT("Two skills a turn"), SKILLS_PER_TURN_MAX, 2);
			TestFalse(TEXT("Two used: no third"), ActionPipsRules::CanUseCategory(EWoRActionCategory::Skill, Use));
			TestTrue(TEXT("Utility is its own limit"), ActionPipsRules::CanUseCategory(EWoRActionCategory::Utility, Use));
			TestTrue(TEXT("So the turn can go on"), ActionPipsRules::CanActMore(1, Use));
			Use.Utility = UTILITY_PER_TURN_MAX;
			TestEqual(TEXT("Two Utility a turn"), UTILITY_PER_TURN_MAX, 2);
			TestFalse(TEXT("Two Utility used: no third"), ActionPipsRules::CanUseCategory(EWoRActionCategory::Utility, Use));
			TestFalse(TEXT("Nor a Position"), ActionPipsRules::CanUsePosition(Use));
			TestTrue(TEXT("Defend is left"), ActionPipsRules::CanActMore(1, Use));
			Use.bDefended = true;
			TestFalse(TEXT("Defend once a turn"), ActionPipsRules::CanUseCategory(EWoRActionCategory::Defend, Use));
			TestFalse(TEXT("Every category used: the turn ends"), ActionPipsRules::CanActMore(1, Use));
			TestTrue(TEXT("Free is never limited"), ActionPipsRules::CanUseCategory(EWoRActionCategory::Free, Use));
			FWoRTurnActionUse Moved;
			Moved.bMoved = true;
			TestFalse(TEXT("Position once a turn"), ActionPipsRules::CanUsePosition(Moved));
			TestFalse(TEXT("No actions: the turn ends"), ActionPipsRules::CanActMore(0, FWoRTurnActionUse()));
			TestTrue(TEXT("Flee at a full bank"), ActionPipsRules::CanFlee(MAX_ACTIONS_MEDIUM, MAX_ACTIONS_MEDIUM));
			TestFalse(TEXT("No Flee below it"), ActionPipsRules::CanFlee(MAX_ACTIONS_MEDIUM - 1, MAX_ACTIONS_MEDIUM));
			TestEqual(TEXT("An item costs 1"), ActionPipsRules::ItemCostForTier(false), 1);
			TestEqual(TEXT("An S-tier item costs 2"), ActionPipsRules::ItemCostForTier(true), 2);
			TestEqual(TEXT("Defend costs 1"), DEFEND_COST, 1);
			TestEqual(TEXT("Position costs 1"), POSITION_COST, 1);
		});
	});

	Describe("OBSOLETE (B-645): Max Actions from action points", [this]()
	{
		It("is the base with no action points", [this]()
		{
			TestEqual(TEXT("Max"), ActionPipsRules::MaxActionsForPoints(0), MAX_ACTIONS_BASE);
			TestEqual(TEXT("Progress"), ActionPipsRules::ActionPointProgress(0), 0);
		});

		It("adds the layers up and counts only whole actions (+25 +50 = 75: Max 2, +75/100)", [this]()
		{
			FWoRActionPointLayers Layers;
			Layers.Gear = ACTION_PIPS_GEAR_SMALL;
			Layers.Evolution = ACTION_PIPS_GEAR_LARGE;
			TestEqual(TEXT("Points"), Layers.Compose(), ACTION_PIPS_THREE_QUARTERS);
			TestEqual(TEXT("Max"), ActionPipsRules::MaxActionsForPoints(Layers.Compose()), MAX_ACTIONS_BASE);
			TestEqual(TEXT("Progress"), ActionPipsRules::ActionPointProgress(Layers.Compose()), ACTION_PIPS_THREE_QUARTERS);
			TestEqual(TEXT("Line"), ActionPipsRules::MaxActionsString(Layers.Compose()), FString(TEXT("Max 2 (+75/100)")));
		});

		It("gives Max 3 at 175 points, with 75 toward the next", [this]()
		{
			TestEqual(TEXT("Max"), ActionPipsRules::MaxActionsForPoints(ACTION_PIPS_ONE_AND_THREE_QUARTERS), MAX_ACTIONS_BASE + 1);
			TestEqual(TEXT("Progress"), ActionPipsRules::ActionPointProgress(ACTION_PIPS_ONE_AND_THREE_QUARTERS), ACTION_PIPS_THREE_QUARTERS);
			TestEqual(TEXT("Line"), ActionPipsRules::MaxActionsString(ACTION_PIPS_ONE_AND_THREE_QUARTERS), FString(TEXT("Max 3 (+75/100)")));
		});

		It("stops at the safety cap and never composes below 0", [this]()
		{
			TestEqual(TEXT("Capped"), ActionPipsRules::MaxActionsForPoints(ACTION_PIPS_FAR_PAST_CAP), MAX_ACTIONS_CAP);
			FWoRActionPointLayers Layers;
			Layers.Transient = -ACTION_PIPS_GEAR_LARGE;
			TestEqual(TEXT("Floored"), Layers.Compose(), 0);
		});
	});

	Describe("Regain from Reflex", [this]()
	{
		It("is 1 + one per whole step of Reflex value, at most the Max Actions cap (B-170i)", [this]()
		{
			TestEqual(TEXT("No Reflex"), ActionPipsRules::RegainForReflexValue(0.0f, REGAIN_STEP), ACTIONS_REGAIN_BASE);
			TestEqual(TEXT("Just under one step"),
					  ActionPipsRules::RegainForReflexValue(REGAIN_STEP - ACTION_PIPS_JUST_UNDER, REGAIN_STEP), ACTIONS_REGAIN_BASE);
			TestEqual(TEXT("One step"), ActionPipsRules::RegainForReflexValue(REGAIN_STEP, REGAIN_STEP), ACTIONS_REGAIN_BASE + 1);
			TestEqual(TEXT("Just under two steps"),
					  ActionPipsRules::RegainForReflexValue(2.0f * REGAIN_STEP - ACTION_PIPS_JUST_UNDER, REGAIN_STEP), ACTIONS_REGAIN_BASE + 1);
			TestEqual(TEXT("Two steps"), ActionPipsRules::RegainForReflexValue(2.0f * REGAIN_STEP, REGAIN_STEP), ACTIONS_REGAIN_BASE + 2);
			TestEqual(TEXT("Huge Reflex stops at the cap"), ActionPipsRules::RegainForReflexValue(ACTION_PIPS_HUGE_REFLEX, REGAIN_STEP),
					  MAX_ACTIONS_CAP);
			TestEqual(TEXT("A negative value is the base"), ActionPipsRules::RegainForReflexValue(-REGAIN_STEP, REGAIN_STEP),
					  ACTIONS_REGAIN_BASE);
			TestEqual(TEXT("A step of 0 is the base"), ActionPipsRules::RegainForReflexValue(REGAIN_STEP, 0.0f), ACTIONS_REGAIN_BASE);
		});

		It("shows the progress to the next regain, and none at the cap", [this]()
		{
			TestEqual(TEXT("Progress"), ActionPipsRules::RegainString(ACTION_PIPS_REGAIN_PROGRESS_VALUE, ACTION_PIPS_REGAIN_STEP_SHOWN),
					  FString(TEXT("Regain 2 (Reflex 18.0 / 30.0)")));
			TestEqual(TEXT("At the cap"), ActionPipsRules::RegainString(ACTION_PIPS_HUGE_REFLEX, REGAIN_STEP),
					  FString::Printf(TEXT("Regain %d"), MAX_ACTIONS_CAP));
		});

		It("never fills past Max, and adds nothing at or above it", [this]()
		{
			TestEqual(TEXT("1 + 3 stops at Max 2"), ActionPipsRules::BankAfterRegain(1, ACTION_PIPS_REGAIN_THREE, MAX_ACTIONS_BASE),
					  MAX_ACTIONS_BASE);
			TestEqual(TEXT("At Max"), ActionPipsRules::BankAfterRegain(MAX_ACTIONS_BASE, ACTIONS_REGAIN_BASE, MAX_ACTIONS_BASE), MAX_ACTIONS_BASE);
			TestEqual(TEXT("Over Max: the regain adds nothing"), ActionPipsRules::BankAfterRegain(MAX_ACTIONS_BASE + 2, ACTIONS_REGAIN_BASE, MAX_ACTIONS_BASE),
					  MAX_ACTIONS_BASE + 2);
		});

		It("loses bonus actions above Max at turn end and keeps the bank up to Max (Q-170f2)", [this]()
		{
			TestEqual(TEXT("Above Max: trimmed to Max"), ActionPipsRules::BankAtTurnEnd(MAX_ACTIONS_BASE + 2, MAX_ACTIONS_BASE), MAX_ACTIONS_BASE);
			TestEqual(TEXT("At Max: kept"), ActionPipsRules::BankAtTurnEnd(MAX_ACTIONS_BASE, MAX_ACTIONS_BASE), MAX_ACTIONS_BASE);
			TestEqual(TEXT("Below Max: carries over"), ActionPipsRules::BankAtTurnEnd(ACTIONS_REGAIN_BASE, MAX_ACTIONS_BASE), ACTIONS_REGAIN_BASE);
		});

		It("caps bonus actions MAX_BONUS_ACTIONS past Max, and never trims a bank already over it (Q-170j, Crown)", [this]()
		{
			TestEqual(TEXT("A big gain stops 4 past Max"), ActionPipsRules::BankAfterGain(MAX_ACTIONS_CAP, MAX_ACTIONS_CAP, MAX_ACTIONS_CAP, /*bMayPassMax=*/true),
					  MAX_ACTIONS_CAP + MAX_BONUS_ACTIONS);
			// B-645: the old "at most 9 = three large skills" pairing ended with Max 6 and two skills a turn.
			TestEqual(TEXT("At most 10 actions"), MAX_ACTIONS_CAP + MAX_BONUS_ACTIONS, MAX_ACTIONS_HIGH + MAX_BONUS_ACTIONS);
			TestEqual(TEXT("A bank already past the ceiling keeps what it has"),
					  ActionPipsRules::BankAfterGain(MAX_ACTIONS_BASE + MAX_BONUS_ACTIONS + 1, 1, MAX_ACTIONS_BASE, /*bMayPassMax=*/true),
					  MAX_ACTIONS_BASE + MAX_BONUS_ACTIONS + 1);
		});

		It("keeps an action cost within 1..3 and allows two skills a turn (Q-170j; B-645: two)", [this]()
		{
			TestEqual(TEXT("A large skill costs 3"), ActionPipsRules::ClampActionCost(ACTION_COST_MAX + 2), ACTION_COST_MAX);
			TestEqual(TEXT("At least 1"), ActionPipsRules::ClampActionCost(0), ACTION_COST_MIN);
			TestEqual(TEXT("A medium skill stays 2"), ActionPipsRules::ClampActionCost(ACTION_COST_MIN + 1), ACTION_COST_MIN + 1);
			TestTrue(TEXT("One used: one more"), ActionPipsRules::HasSkillsLeftThisTurn(SKILLS_PER_TURN_MAX - 1));
			TestFalse(TEXT("Two used: no more skills"), ActionPipsRules::HasSkillsLeftThisTurn(SKILLS_PER_TURN_MAX));
		});

		It("starts a fight with a full bank, Max (B-645, D-282; replaces D-274's 1)", [this]()
		{
			TestEqual(TEXT("Max 2"), ActionPipsRules::ActionsAtFightStart(MAX_ACTIONS_LOW), MAX_ACTIONS_LOW);
			TestEqual(TEXT("Max 4"), ActionPipsRules::ActionsAtFightStart(MAX_ACTIONS_MEDIUM), MAX_ACTIONS_MEDIUM);
			TestEqual(TEXT("Max 6"), ActionPipsRules::ActionsAtFightStart(MAX_ACTIONS_HIGH), MAX_ACTIONS_HIGH);
			TestEqual(TEXT("A Max of 0"), ActionPipsRules::ActionsAtFightStart(0), 0);
		});
	});

	Describe("On the character", [this]()
	{
		BeforeEach([this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			TestTrue(TEXT("Test world created"), TestWorld->Create());
			Data = FWoRTestWorld::NewCharacterData();
			AActor *Hero = TestWorld->SpawnCombatant(Data);
			Char = Hero ? Hero->FindComponentByClass<UCharacterDataComponent>() : nullptr;
			TestNotNull(TEXT("Character data component"), Char);
		});

		AfterEach([this]()
		{
			Char = nullptr;
			Data = nullptr;
			TestWorld.Reset();
		});

		It("replicates the bank", [this]()
		{
			const FProperty *Property = FindFProperty<FProperty>(UCharacterDataComponent::StaticClass(), TEXT("CurrentActions"));
			TestTrue(TEXT("CurrentActions replicates"), Property && Property->HasAnyPropertyFlags(CPF_Net));
		});

		It("has Max 2 with no Reflex, 4 with a light Reflex build and 6 with a focused one; action points add nothing (B-645)", [this]()
		{
			if (!Char) return;
			TestEqual(TEXT("No Reflex"), Char->GetMaxActions(), MAX_ACTIONS_LOW);
			Char->DebugActionPoints = ACTION_PIPS_ONE_AND_THREE_QUARTERS;
			TestEqual(TEXT("Action points no longer raise Max"), Char->GetMaxActions(), MAX_ACTIONS_LOW);
			Data->Reflex = ACTION_PIPS_LIGHT_REFLEX;
			TestEqual(TEXT("Light Reflex"), Char->GetMaxActions(), MAX_ACTIONS_MEDIUM);
			Data->Reflex = ACTION_PIPS_FOCUSED_REFLEX;
			TestEqual(TEXT("Focused Reflex"), Char->GetMaxActions(), MAX_ACTIONS_HIGH);
		});

		It("regains 1 whatever the Reflex (B-645, D-282)", [this]()
		{
			if (!Char) return;
			for (const int32 Points : {0, ACTION_PIPS_LIGHT_REFLEX, ACTION_PIPS_FOCUSED_REFLEX})
			{
				Data->Reflex = Points;
				TestEqual(FString::Printf(TEXT("%d Reflex"), Points), Char->GetActionRegain(), ACTIONS_REGAIN_PER_TURN);
			}
		});

		It("gives the same Max for the same Reflex points at any Body level (levelling Body cancels out)", [this]()
		{
			if (!Char) return;
			for (const int32 Points : {ACTION_PIPS_LIGHT_REFLEX - 2, ACTION_PIPS_LIGHT_REFLEX, ACTION_PIPS_FOCUSED_REFLEX})
			{
				Data->Reflex = Points;
				Char->LiveWorldBody = 0;
				const int32 AtBodyZero = Char->GetMaxActions();
				Char->LiveWorldBody = ACTION_PIPS_HIGH_BODY_LEVEL;
				TestTrue(TEXT("The step grows with Body"), Char->GetRegainReflexStep() > REGAIN_STEP);
				TestEqual(FString::Printf(TEXT("%d points"), Points), Char->GetMaxActions(), AtBodyZero);
			}
		});

		It("counts an external Body boost in the Reflex value but not in the step", [this]()
		{
			// The pillar layers sit behind the loadout (ApplyEvolutionPillarModifier), so this combatant carries one.
			UCharacterData *GearedData = FWoRTestWorld::NewCharacterData();
			ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(GearedData, NewObject<UWeaponData>(GetTransientPackage()));
			AActor *Geared = Loadout ? Loadout->GetOwner() : nullptr;
			UCharacterDataComponent *GearedChar = Geared ? Geared->FindComponentByClass<UCharacterDataComponent>() : nullptr;
			USkillEffectManager *SEM = TestWorld->GetSubsystem<USkillEffectManager>();
			if (!TestNotNull(TEXT("Geared combatant"), GearedChar) || !TestNotNull(TEXT("Skill effect manager"), SEM)) return;
			GearedData->Reflex = ACTION_PIPS_REFLEX_UNDER_STEP;
			const float StepBefore = GearedChar->GetRegainReflexStep();
			TestEqual(TEXT("Under one step alone"), GearedChar->GetMaxActions(), MAX_ACTIONS_LOW);

			SEM->ApplyEffect(Geared,
							 FActiveSkillEffect::CreateBuff(TEXT("Regain Body buff"), ACTION_PIPS_BODY_BUFF_ID, ESkillEffectType::BodyBuff,
															ACTION_PIPS_BODY_BUFF_PERCENT, ACTION_PIPS_BODY_BUFF_TURNS),
							 Geared);
			TestEqual(TEXT("The step is unchanged"), GearedChar->GetRegainReflexStep(), StepBefore);
			TestEqual(TEXT("The Body buff lifts it past one step"), GearedChar->GetMaxActions(), MAX_ACTIONS_MEDIUM);
		});

		It("starts a fight with a full bank (B-645, D-282), regains 1 a turn, and up to Max only", [this]()
		{
			if (!Char) return;
			Data->Reflex = ACTION_PIPS_HUGE_REFLEX;
			Char->ResetActionsForFight();
			TestEqual(TEXT("Full Max 6 at fight start"), Char->CurrentActions, MAX_ACTIONS_HIGH);
			TestTrue(TEXT("Spent all"), Char->SpendActions(MAX_ACTIONS_HIGH));
			Char->RegainActions();
			TestEqual(TEXT("The next turn regains 1"), Char->CurrentActions, ACTIONS_REGAIN_PER_TURN);

			Data->Reflex = 0;
			Char->RegainActions();
			Char->RegainActions();
			TestEqual(TEXT("Never past Max 2"), Char->CurrentActions, MAX_ACTIONS_LOW);
		});

		It("spends only what is banked, and loses never below 0", [this]()
		{
			if (!Char) return;
			Char->ResetActionsForFight();
			TestEqual(TEXT("Fight start: full Max"), Char->CurrentActions, MAX_ACTIONS_LOW);
			TestFalse(TEXT("A cost above the bank is refused"), Char->SpendActions(MAX_ACTIONS_LOW + 1));
			TestEqual(TEXT("Nothing spent"), Char->CurrentActions, MAX_ACTIONS_LOW);
			TestFalse(TEXT("A cost of 0 is refused"), Char->SpendActions(0));
			Char->LoseActions(MAX_ACTIONS_LOW + 1);
			TestEqual(TEXT("Never below 0"), Char->CurrentActions, 0);
		});

		It("gains up to Max, or past it when the gain may pass, and loses the extra at turn end", [this]()
		{
			if (!Char) return;
			Char->GainActions(MAX_ACTIONS_CAP, /*bMayPassMax=*/false);
			TestEqual(TEXT("Stops at Max"), Char->CurrentActions, MAX_ACTIONS_BASE);
			Char->GainActions(1, /*bMayPassMax=*/true);
			TestEqual(TEXT("Passes Max"), Char->CurrentActions, MAX_ACTIONS_BASE + 1);
			Char->GainActions(1, /*bMayPassMax=*/false);
			TestEqual(TEXT("A capped gain never trims"), Char->CurrentActions, MAX_ACTIONS_BASE + 1);
			Char->RegainActions();
			TestEqual(TEXT("Regain adds nothing over Max"), Char->CurrentActions, MAX_ACTIONS_BASE + 1);
			Char->ExpireActionsAboveMax();
			TestEqual(TEXT("Turn end: the bonus above Max is lost"), Char->CurrentActions, MAX_ACTIONS_BASE);
			Char->SpendActions(1);
			Char->ExpireActionsAboveMax();
			TestEqual(TEXT("Turn end: a bank below Max carries over"), Char->CurrentActions, MAX_ACTIONS_BASE - 1);
		});

		It("broadcasts OnActionsChanged with the bank and Max on each change, and not when nothing changes", [this]()
		{
			if (!Char) return;
			UActionsChangedRecorder *Recorder = NewObject<UActionsChangedRecorder>();
			Char->OnActionsChanged.AddDynamic(Recorder, &UActionsChangedRecorder::Record);

			Char->ResetActionsForFight();
			Char->SpendActions(MAX_ACTIONS_LOW);
			Char->LoseActions(1); // already 0: no change
			Char->SpendActions(1); // refused: no change

			if (TestEqual(TEXT("Two broadcasts"), Recorder->Broadcasts.Num(), 2))
			{
				TestEqual(TEXT("Fight start: current, a full bank"), Recorder->Broadcasts[0].Key, MAX_ACTIONS_LOW);
				TestEqual(TEXT("Fight start: max"), Recorder->Broadcasts[0].Value, MAX_ACTIONS_LOW);
				TestEqual(TEXT("Spent: current"), Recorder->Broadcasts[1].Key, 0);
			}
			Char->OnActionsChanged.RemoveAll(Recorder);
		});
	});
}

#endif
