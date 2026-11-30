// ActionRulesSpec.cpp
// B-645 (D-282): the action rules beyond Max and the bank (ActionPipsSpec). The Action Stone in the weapon in hand
// gains N actions every M own turns; Second Wind gives +1 at each turn start for its turns, and a second use restarts
// it, never stacks; an S-tier item costs 2; Flee needs a full bank; Gain Action carried on gear fires at turn start
// (ET-15); the perfect-defence EP effects pay on Perfect Guard / Perfect Dodge / Flawless Parry only when gear has them.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionPipsRules.h"
#include "Combat/Defense/EDefenseType.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"

namespace
{
	constexpr int32 RULES_GEAR_DEF_ID = 645;
	constexpr int32 RULES_GEAR_ITEM = 6450;
	/** Authored as a share: the defence path pays Magnitude x 100 as the percent of max EP (10%). */
	constexpr float RULES_EP_SHARE = 0.1f;
	constexpr float RULES_ATTACK_COST = 20.0f;
	constexpr int32 RULES_GAIN_ONE = 1;

	/** Gear carrying one effect on Self: Type, fired on Trigger; bAlwaysOn (permanent) keeps it on the wearer between fires
	 *  (an armed defence effect pays once per defence and needs none). */
	FGatheredEffect RulesGearEffect(ESkillTrigger Trigger, ESkillEffectType Type, float Magnitude, int32 Value, int32 BundleIndex,
									bool bAlwaysOn = false)
	{
		FSkillEffect Effect;
		Effect.EffectName = TEXT("Action rules gear");
		FSkillCondition Condition;
		Condition.Trigger = Trigger;
		Condition.Subject = ECondSubject::Self;
		Effect.Conditions.Add(Condition);
		FSkillEffectPayload Payload;
		Payload.EffectType = Type;
		Payload.Magnitude = Magnitude;
		Payload.Value = Value;
		Payload.bPermanent = bAlwaysOn;
		Payload.Target = ETargetType::Self;
		Payload.TargetCount = ETargetCount::Single;
		Effect.Payloads.Add(Payload);
		return FGatheredEffect(RULES_GEAR_DEF_ID, BundleIndex, Effect, RULES_GEAR_ITEM);
	}
}

BEGIN_DEFINE_SPEC(FActionRulesSpec, "WoR.Combat.ActionRules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	AActor *Hero = nullptr;
	UCharacterDataComponent *HeroData = nullptr;

	/** Puts a stone of Type and Tier in the stone socket of the primary weapon (in hand) or the secondary one. */
	bool SocketStone(bool bPrimary, ECrystalType Type, EItemTier Tier)
	{
		UInventoryComponent *Inventory = Hero ? Hero->FindComponentByClass<UInventoryComponent>() : nullptr;
		if (!Inventory || !Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
		{
			AddError(TEXT("no active loadout"));
			return false;
		}
		FRuntimeAttachedItem Stone;
		Stone.Kind = EAttachedItemKind::AugmentStone;
		Stone.Crystal = FCrystalAttachment(FCrystalId(Type, Tier), 0);
		FCombatLoadout &Loadout = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		(bPrimary ? Loadout.PrimaryWeapon : Loadout.SecondaryWeapon).WeaponEntry.StoneSocket = Stone;
		return true;
	}

	/** A fresh fight's full bank, all spent: the next turn-start gain is all the bank holds. */
	void StartEmpty()
	{
		HeroData->ResetActionsForFight();
		HeroData->SpendActions(HeroData->CurrentActions);
	}

	/** One turn start's stone and Second Wind gains; returns what the bank gained. */
	int32 TurnStartGain()
	{
		const int32 Before = HeroData->CurrentActions;
		HeroData->ApplyTurnStartActionGains();
		return HeroData->CurrentActions - Before;
	}
END_DEFINE_SPEC(FActionRulesSpec)

void FActionRulesSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		const ULoadoutComponent *Loadout =
			TestWorld->SpawnCombatantWithLoadout(FWoRTestWorld::NewCharacterData(), NewObject<UWeaponData>(GetTransientPackage()));
		Hero = Loadout ? Loadout->GetOwner() : nullptr;
		HeroData = Hero ? Hero->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		TestNotNull(TEXT("Hero data"), HeroData);
	});

	AfterEach([this]()
	{
		Hero = nullptr;
		HeroData = nullptr;
		TestWorld.Reset();
	});

	Describe("the Action Stone (D-282)", [this]()
	{
		It("has N actions every M own turns by tier: F 1/4, E 1/3, D 1/2, C 2/3, B 1/1, A 2/2, S 2/1", [this]()
		{
			const TArray<TPair<int32, int32>> Expected = {{1, 4}, {1, 3}, {1, 2}, {2, 3}, {1, 1}, {2, 2}, {2, 1}};
			for (int32 Step = 0; Step < Expected.Num(); ++Step)
			{
				const EItemTier Tier = static_cast<EItemTier>(static_cast<int32>(EItemTier::F_Tier) + Step);
				const CrystalEffectTable::FActionStoneGain Gain = CrystalEffectTable::GetActionStoneGain(Tier);
				TestEqual(FString::Printf(TEXT("tier step %d: actions"), Step), Gain.Actions, Expected[Step].Key);
				TestEqual(FString::Printf(TEXT("tier step %d: every"), Step), Gain.EveryTurns, Expected[Step].Value);
			}
		});

		It("gains at turn start from the weapon in hand: a D stone gives 1 every 2nd turn, and the count shows it", [this]()
		{
			if (!HeroData || !SocketStone(true, ECrystalType::ActionStone, EItemTier::D_Tier))
			{
				return;
			}
			FCrystalId InHand;
			TestTrue(TEXT("the stone is in hand"), HeroData->GetActionStoneInHand(InHand) && InHand.Tier == EItemTier::D_Tier);
			StartEmpty();
			TestEqual(TEXT("fight start: the count is 0"), HeroData->ActionStoneTurnsCounted, 0);
			TestEqual(TEXT("turn 1: nothing yet"), TurnStartGain(), 0);
			TestEqual(TEXT("turn 1: 1/2"), HeroData->ActionStoneTurnsCounted, 1);
			TestEqual(TEXT("turn 2: +1"), TurnStartGain(), RULES_GAIN_ONE);
			TestEqual(TEXT("turn 2: 2/2"), HeroData->ActionStoneTurnsCounted, 2);
			TestEqual(TEXT("turn 3: nothing, the count starts again"), TurnStartGain(), 0);
			TestEqual(TEXT("turn 3: 1/2"), HeroData->ActionStoneTurnsCounted, 1);
		});

		It("may pass Max: an S stone's 2 every turn on a full bank", [this]()
		{
			if (!HeroData || !SocketStone(true, ECrystalType::ActionStone, EItemTier::S_Tier))
			{
				return;
			}
			HeroData->ResetActionsForFight();
			const int32 Max = HeroData->GetMaxActions();
			TestEqual(TEXT("+2 on a full bank"), TurnStartGain(), CrystalEffectTable::GetActionStoneGain(EItemTier::S_Tier).Actions);
			TestTrue(TEXT("above Max for the turn"), HeroData->CurrentActions > Max);
		});

		It("starts the count again when the stone leaves the hand", [this]()
		{
			if (!HeroData || !SocketStone(true, ECrystalType::ActionStone, EItemTier::D_Tier))
			{
				return;
			}
			StartEmpty();
			TurnStartGain();
			TestEqual(TEXT("1/2"), HeroData->ActionStoneTurnsCounted, 1);
			if (SocketStone(true, ECrystalType::SpellDamageStone, EItemTier::D_Tier))
			{
				TurnStartGain();
				TestEqual(TEXT("out of hand: the count is 0"), HeroData->ActionStoneTurnsCounted, 0);
			}
		});

		It("gives nothing from the weapon not in hand, or from another stone in hand", [this]()
		{
			if (!HeroData || !SocketStone(false, ECrystalType::ActionStone, EItemTier::S_Tier))
			{
				return;
			}
			FCrystalId InHand;
			TestFalse(TEXT("the second weapon's stone is not in hand"), HeroData->GetActionStoneInHand(InHand));
			StartEmpty();
			TestEqual(TEXT("no gain"), TurnStartGain(), 0);
			TestEqual(TEXT("no count"), HeroData->ActionStoneTurnsCounted, 0);
			if (SocketStone(true, ECrystalType::SpellDamageStone, EItemTier::S_Tier))
			{
				TestEqual(TEXT("a stat stone in hand: no gain"), TurnStartGain(), 0);
			}
		});
	});

	Describe("Second Wind, the Action Stone used in a fight (D-282)", [this]()
	{
		It("lasts F 2 to S 8 turns, and the stone is used as a Second Wind item", [this]()
		{
			for (int32 Step = 0; Step <= static_cast<int32>(EItemTier::S_Tier) - static_cast<int32>(EItemTier::F_Tier); ++Step)
			{
				const EItemTier Tier = static_cast<EItemTier>(static_cast<int32>(EItemTier::F_Tier) + Step);
				TestEqual(FString::Printf(TEXT("tier step %d"), Step), CrystalEffectTable::GetSecondWindTurns(Tier),
						  CrystalEffectTable::SECOND_WIND_TURNS_AT_F + Step);
			}
			TestTrue(TEXT("its use is Second Wind"),
					 ItemIdentity::GetItemEffectType(FCrystalId(ECrystalType::ActionStone, EItemTier::F_Tier)) == EItemEffectType::SecondWind);
			TestEqual(TEXT("an F stone costs 1 to use"), CrystalEffectTable::GetActionCost(FCrystalId(ECrystalType::ActionStone, EItemTier::F_Tier)),
					  ActionPipsConstants::ITEM_COST);
			TestEqual(TEXT("an S stone costs 2"), CrystalEffectTable::GetActionCost(FCrystalId(ECrystalType::ActionStone, EItemTier::S_Tier)),
					  ActionPipsConstants::ITEM_COST_S_TIER);
		});

		It("gives +1 at each turn start for its turns; a second use restarts the count and never stacks", [this]()
		{
			if (!HeroData)
			{
				return;
			}
			StartEmpty();
			const int32 Turns = CrystalEffectTable::GetSecondWindTurns(EItemTier::F_Tier);
			HeroData->StartSecondWind(Turns);
			TestEqual(TEXT("first turn: +1"), TurnStartGain(), CrystalEffectTable::SECOND_WIND_ACTIONS);
			TestEqual(TEXT("one turn left"), HeroData->SecondWindTurnsLeft, Turns - 1);
			HeroData->StartSecondWind(Turns);
			TestEqual(TEXT("used again: restarted, not stacked"), HeroData->SecondWindTurnsLeft, Turns);
			HeroData->SpendActions(HeroData->CurrentActions);
			TestEqual(TEXT("still +1 a turn, never +2"), TurnStartGain(), CrystalEffectTable::SECOND_WIND_ACTIONS);
			HeroData->SpendActions(HeroData->CurrentActions);
			TestEqual(TEXT("its last turn: +1"), TurnStartGain(), CrystalEffectTable::SECOND_WIND_ACTIONS);
			TestEqual(TEXT("then nothing"), TurnStartGain(), 0);
			TestEqual(TEXT("no turns left"), HeroData->SecondWindTurnsLeft, 0);
		});

		It("ends with the fight", [this]()
		{
			if (!HeroData)
			{
				return;
			}
			HeroData->StartSecondWind(CrystalEffectTable::GetSecondWindTurns(EItemTier::S_Tier));
			HeroData->ResetActionsForFight();
			TestEqual(TEXT("a new fight: no Second Wind"), HeroData->SecondWindTurnsLeft, 0);
		});
	});

	Describe("costs and Flee (D-282)", [this]()
	{
		It("charges an S-tier item 2 actions and any other item 1", [this]()
		{
			TestEqual(TEXT("F potion"), CrystalEffectTable::GetActionCost(FCrystalId(ECrystalType::HealthPotion, EItemTier::F_Tier)),
					  ActionPipsConstants::ITEM_COST);
			TestEqual(TEXT("A potion"), CrystalEffectTable::GetActionCost(FCrystalId(ECrystalType::HealthPotion, EItemTier::A_Tier)),
					  ActionPipsConstants::ITEM_COST);
			TestEqual(TEXT("S potion"), CrystalEffectTable::GetActionCost(FCrystalId(ECrystalType::HealthPotion, EItemTier::S_Tier)),
					  ActionPipsConstants::ITEM_COST_S_TIER);
		});

		It("lets Flee go only at a full bank", [this]()
		{
			TestTrue(TEXT("2 of 2"), ActionPipsRules::CanFlee(ActionPipsConstants::MAX_ACTIONS_LOW, ActionPipsConstants::MAX_ACTIONS_LOW));
			TestFalse(TEXT("1 of 2"), ActionPipsRules::CanFlee(ActionPipsConstants::MAX_ACTIONS_LOW - 1, ActionPipsConstants::MAX_ACTIONS_LOW));
			TestFalse(TEXT("an empty bank never"), ActionPipsRules::CanFlee(0, 0));
		});
	});

	Describe("effects carried on gear (D-282)", [this]()
	{
		It("fires Gain Action at each turn start, as an always-on gear effect (ET-15 on gear)", [this]()
		{
			USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
			if (!TestNotNull(TEXT("Effects"), Effects) || !HeroData)
			{
				return;
			}
			Effects->ResetForNewCombat();
			StartEmpty();
			Effects->ApplyEquipmentEffects(Hero, {RulesGearEffect(ESkillTrigger::OnTurnStart, ESkillEffectType::GainActions, 0.0f, RULES_GAIN_ONE, 0, /*bAlwaysOn=*/true)});
			TestEqual(TEXT("worn: nothing yet"), HeroData->CurrentActions, 0);
			TestTrue(TEXT("it lives on the wearer"), Effects->HasEffectOfType(Hero, ESkillEffectType::GainActions));
			Effects->ProcessTriggerEffects(Hero, ESkillTrigger::OnTurnStart);
			TestEqual(TEXT("+1 at turn start"), HeroData->CurrentActions, RULES_GAIN_ONE);
			Effects->ProcessTriggerEffects(Hero, ESkillTrigger::OnTurnStart);
			TestEqual(TEXT("+1 again at the next"), HeroData->CurrentActions, RULES_GAIN_ONE + RULES_GAIN_ONE);
		});

		It("pays EP on Perfect Guard, Perfect Dodge and Flawless Parry only when gear carries it", [this]()
		{
			USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
			AActor *Attacker = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData(), true);
			if (!TestNotNull(TEXT("Effects"), Effects) || !TestNotNull(TEXT("Attacker"), Attacker) || !HeroData ||
				!TestTrue(TEXT("Hero has EP"), HeroData->MaxEP > 0))
			{
				return;
			}
			const int32 Expected = FMath::RoundToInt(HeroData->MaxEP * RULES_EP_SHARE);
			Effects->ResetForNewCombat();
			HeroData->CurrentEP = 0;
			Effects->OnDefenseResolvedHandler(Hero, Attacker, EDefenseType::Block, /*bPerfect=*/true, 0, RULES_ATTACK_COST);
			TestEqual(TEXT("no gear: no EP for anyone"), HeroData->CurrentEP, 0);

			Effects->ArmConditionalEffects(Hero, {RulesGearEffect(ESkillTrigger::OnPerfectGuard, ESkillEffectType::RestoreEnergyPercent, RULES_EP_SHARE, 0, 0),
												  RulesGearEffect(ESkillTrigger::OnPerfectDodge, ESkillEffectType::RestoreEnergyPercent, RULES_EP_SHARE, 0, 1),
												  RulesGearEffect(ESkillTrigger::OnFlawlessParry, ESkillEffectType::RestoreEnergyPercent, RULES_EP_SHARE, 0, 2)});
			Effects->OnDefenseResolvedHandler(Hero, Attacker, EDefenseType::Block, /*bPerfect=*/false, 0, RULES_ATTACK_COST);
			TestEqual(TEXT("a plain guard: nothing"), HeroData->CurrentEP, 0);
			Effects->OnDefenseResolvedHandler(Hero, Attacker, EDefenseType::Block, /*bPerfect=*/true, 0, RULES_ATTACK_COST);
			TestEqual(TEXT("Perfect Guard: 10% of max EP"), HeroData->CurrentEP, Expected);
			HeroData->CurrentEP = 0;
			Effects->OnDefenseResolvedHandler(Hero, Attacker, EDefenseType::Dodge, /*bPerfect=*/true, 0, RULES_ATTACK_COST);
			TestEqual(TEXT("Perfect Dodge: 10% of max EP"), HeroData->CurrentEP, Expected);
			HeroData->CurrentEP = 0;
			Effects->OnFlawlessParryHandler(Hero, Attacker);
			TestEqual(TEXT("Flawless Parry: 10% of max EP"), HeroData->CurrentEP, Expected);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
