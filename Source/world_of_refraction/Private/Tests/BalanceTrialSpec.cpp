// S-134: how long the slice trial's fights run, on the real V roster and Fire Lord, for a solo hero

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Balance/BalanceArchetypes.h"
#include "Balance/BalanceSimRunner.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/PlayerPicks.h"
#include "Combat/Mechanics/TurnStartEnergy.h"
#include "Inventory/InventoryData.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"

namespace
{
	constexpr int32 TRIAL_SIM_FIGHTS = 10;
	constexpr int32 TRIAL_SIM_BASE_SEED = 13400;
	const TCHAR *TRIAL_SIM_SKIP_MESSAGE = TEXT("SKIPPED: the trial sim runs only with -WoRBalance=<preset> (WOR_BALANCE=quick; D-140)");
	const FName TRIAL_SIM_HERO(TEXT("P-EarlyGenericF"));
	const TCHAR *TRIAL_SIM_DUELIST = TEXT("/Game/Data/Enemy/DA_Enemy_V_Duelist.DA_Enemy_V_Duelist");
	const TCHAR *TRIAL_SIM_BREAKER = TEXT("/Game/Data/Enemy/DA_Enemy_V_Breaker.DA_Enemy_V_Breaker");
	const TCHAR *TRIAL_SIM_WARDEN = TEXT("/Game/Data/Enemy/DA_Enemy_V_Warden.DA_Enemy_V_Warden");
	const TCHAR *TRIAL_SIM_EMBER = TEXT("/Game/Data/Enemy/DA_Enemy_V_Ember.DA_Enemy_V_Ember");
	const TCHAR *TRIAL_SIM_REAVER = TEXT("/Game/Data/Enemy/DA_Enemy_V_Reaver.DA_Enemy_V_Reaver");
	constexpr float TRIAL_SIM_MEDIAN = 0.5f;
	constexpr float TRIAL_SIM_P90 = 0.9f;
	const TCHAR *TRIAL_SIM_HATCHET = TEXT("/Game/Data/Enemy/DA_Enemy_V_Hatchet.DA_Enemy_V_Hatchet");
	const TCHAR *TRIAL_SIM_HEADSMAN = TEXT("/Game/Data/Enemy/DA_Enemy_V_Headsman.DA_Enemy_V_Headsman");
	const TCHAR *TRIAL_SIM_TIDECALLER = TEXT("/Game/Data/Enemy/DA_Enemy_V_Tidecaller.DA_Enemy_V_Tidecaller");

	FBalanceMatchup TrialFight(const TCHAR *Id, EEncounterRank Rank, const FString &First, TArray<FString> More = {})
	{
		FBalanceMatchup Matchup;
		Matchup.Id = FName(Id);
		Matchup.Party = {TRIAL_SIM_HERO};
		Matchup.Rank = Rank;
		Matchup.Difficulty = EAIDifficulty::Medium;
		Matchup.TrialDifficulty = ETrialDifficulty::Medium;
		Matchup.EnemyAsset = First;
		Matchup.MoreEnemyAssets = MoveTemp(More);
		Matchup.bRollKit = true;
		return Matchup;
	}

	/** S-143: a fight with its enemies raised to at least Tier E (their own gear kept), to read how many Tier E hits the starter takes;
	 *  a mini-boss pair ranks its first enemy only (S-141's MiniBossMember). */
	FBalanceMatchup TierEFight(const TCHAR *Id, EEncounterRank Rank, const FString &First, TArray<FString> More = {})
	{
		FBalanceMatchup Matchup = TrialFight(Id, Rank, First, MoveTemp(More));
		Matchup.EnemyMinTier = EItemTier::E_Tier;
		Matchup.bRankOnFirstOnly = true;
		return Matchup;
	}

	/** S-148: a hub recruit's picks (UClassDefaultLoadoutData::MakeDefaultRecruits), by class and, for a Caster, element. */
	FPlayerPicks FindRecruit(ECharacterClass Class, ESpellElement Element = ESpellElement::None)
	{
		for (const FPlayerPicks &Row : UClassDefaultLoadoutData::MakeDefaultRecruits())
		{
			if (Row.Class == Class && !Row.bBrokenDarkness && (Class != ECharacterClass::Caster || Row.Element == Element))
			{
				return Row;
			}
		}
		return FPlayerPicks();
	}

	/** S-148: a Tier E fight for hub-built members (the class table's numbers and starting gear, 0 pillars) in place of the archetype hero. */
	FBalanceMatchup SpiritFight(const TCHAR *Id, TArray<FPlayerPicks> Members, EEncounterRank Rank, const FString &First, TArray<FString> More = {})
	{
		FBalanceMatchup Matchup = TierEFight(Id, Rank, First, MoveTemp(More));
		Matchup.Party.Reset();
		Matchup.PartyPicks = MoveTemp(Members);
		return Matchup;
	}
}

BEGIN_DEFINE_SPEC(FBalanceTrialSpec, "WoR.Balance.Sim.Trial", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FBalanceTrialSpec)

void FBalanceTrialSpec::Define()
{
	It("plays the slice trial's five fights for a solo F-tier Generic on Medium and reports turns, rounds and wins (and the slice roster at Tier E, S-143)", [this]()
	{
		FString Preset;
		if (!FParse::Value(FCommandLine::Get(), TEXT("WoRBalance="), Preset))
		{
			AddWarning(TRIAL_SIM_SKIP_MESSAGE);
			return;
		}
		FBalanceMatchup Boss = BalanceArchetypes::FireLordMatchup();
		Boss.Id = TEXT("Trial5-FireLord");
		Boss.Party = {TRIAL_SIM_HERO};
		Boss.Difficulty = EAIDifficulty::Medium;
		Boss.TrialDifficulty = ETrialDifficulty::Medium;
		Boss.bRollKit = true;
		const FPlayerPicks Starter = FindRecruit(ECharacterClass::Generic);
		for (const ESpellElement Element : {ESpellElement::Fire, ESpellElement::Light, ESpellElement::Water})
		{
			TestEqual(TEXT("the hub has that Caster Spirit"), FindRecruit(ECharacterClass::Caster, Element).Element, Element);
		}
		TestTrue(TEXT("the hub has a Generic Spirit"), Starter.IsSet() && Starter.Class == ECharacterClass::Generic);
		const TArray<FPlayerPicks> Solo = {Starter};
		const TArray<FPlayerPicks> Trio = {Starter, FindRecruit(ECharacterClass::Caster, ESpellElement::Fire), FindRecruit(ECharacterClass::Caster, ESpellElement::Light)};
		const TArray<FPlayerPicks> BossTrio = {Starter, Starter, FindRecruit(ECharacterClass::Caster, ESpellElement::Water)};  // the PIE boss party: starter, Generic and Water Spirits
		FBalanceMatchup SpiritBoss = Boss;
		SpiritBoss.Id = TEXT("Spirit1-FireLord");
		SpiritBoss.Party.Reset();
		SpiritBoss.PartyPicks = Solo;
		FBalanceMatchup SpiritBossTrio = SpiritBoss;
		SpiritBossTrio.Id = TEXT("Spirit3-FireLord");
		SpiritBossTrio.PartyPicks = BossTrio;
		const TArray<FBalanceMatchup> Fights = {
			TrialFight(TEXT("Trial1-Duelist"), EEncounterRank::Normal, TRIAL_SIM_DUELIST),
			TrialFight(TEXT("Trial2-BreakerDuelist"), EEncounterRank::Normal, TRIAL_SIM_BREAKER, {TRIAL_SIM_DUELIST}),
			TrialFight(TEXT("Trial3-WardenEmber"), EEncounterRank::MiniBoss, TRIAL_SIM_WARDEN, {TRIAL_SIM_EMBER}),
			TrialFight(TEXT("Trial4-Reaver"), EEncounterRank::Normal, TRIAL_SIM_REAVER),
			Boss,
			TierEFight(TEXT("TierE-Duelist"), EEncounterRank::Normal, TRIAL_SIM_DUELIST),
			TierEFight(TEXT("TierE-Breaker"), EEncounterRank::Normal, TRIAL_SIM_BREAKER),
			TierEFight(TEXT("TierE-Reaver"), EEncounterRank::Normal, TRIAL_SIM_REAVER),
			TierEFight(TEXT("TierE-Hatchet"), EEncounterRank::Normal, TRIAL_SIM_HATCHET),
			TierEFight(TEXT("TierE-Ember"), EEncounterRank::Normal, TRIAL_SIM_EMBER),
			TierEFight(TEXT("TierE-M1-WardenEmber"), EEncounterRank::MiniBoss, TRIAL_SIM_WARDEN, {TRIAL_SIM_EMBER}),
			TierEFight(TEXT("TierE-M2-HeadsmanDuelist"), EEncounterRank::MiniBoss, TRIAL_SIM_HEADSMAN, {TRIAL_SIM_DUELIST}),
			TierEFight(TEXT("TierE-M3-TidecallerBreaker"), EEncounterRank::MiniBoss, TRIAL_SIM_TIDECALLER, {TRIAL_SIM_BREAKER}),
			SpiritFight(TEXT("Spirit1-M1-WardenEmber"), Solo, EEncounterRank::MiniBoss, TRIAL_SIM_WARDEN, {TRIAL_SIM_EMBER}),
			SpiritFight(TEXT("Spirit1-M2-HeadsmanDuelist"), Solo, EEncounterRank::MiniBoss, TRIAL_SIM_HEADSMAN, {TRIAL_SIM_DUELIST}),
			SpiritFight(TEXT("Spirit1-M3-TidecallerBreaker"), Solo, EEncounterRank::MiniBoss, TRIAL_SIM_TIDECALLER, {TRIAL_SIM_BREAKER}),
			SpiritFight(TEXT("Spirit3-M1-WardenEmber"), Trio, EEncounterRank::MiniBoss, TRIAL_SIM_WARDEN, {TRIAL_SIM_EMBER}),
			SpiritFight(TEXT("Spirit3-M2-HeadsmanDuelist"), Trio, EEncounterRank::MiniBoss, TRIAL_SIM_HEADSMAN, {TRIAL_SIM_DUELIST}),
			SpiritFight(TEXT("Spirit3-M3-TidecallerBreaker"), Trio, EEncounterRank::MiniBoss, TRIAL_SIM_TIDECALLER, {TRIAL_SIM_BREAKER}),
			SpiritBoss,
			SpiritBossTrio};

		FBalanceSimRunner Runner;
		if (!TestTrue(TEXT("runner started"), Runner.Begin())) return;
		for (const FBalanceMatchup &Fight : Fights)
		{
			TArray<FString> Assets = {Fight.EnemyAsset};
			Assets.Append(Fight.MoreEnemyAssets);
			for (const FString &Asset : Assets)
			{
				const UCharacterData *Data = LoadObject<UCharacterData>(nullptr, *Asset);
				if (TestNotNull(*FString::Printf(TEXT("%s loads"), *Asset), Data))
				{
					AddInfo(FString::Printf(TEXT("%s: %s MaxHealth %d (before rank and tier)"), *Fight.Id.ToString(), *Data->Name, Data->MaxHealth));
				}
			}
			const TArray<FBalanceFightRecord> Records = Runner.RunMatchup(Fight, TRIAL_SIM_FIGHTS, TRIAL_SIM_BASE_SEED);
			int32 Wins = 0, Turns = 0, PartyTurns = 0, Rounds = 0, NoEnemyTurn = 0;
			TArray<int32> EnemyHits;  // S-143
			TMap<FString, int32> Actions;  // S-148
			for (const FBalanceFightRecord &Record : Records)
			{
				AddInfo(Record.ToString());
				for (int32 Enemy = 0; Enemy < Record.EnemyMaxEP.Num(); ++Enemy)
				{
					AddInfo(FString::Printf(TEXT("  enemy %d EP: max %d, lowest %d, end %d; HP max %d, got back %d"), Enemy, Record.EnemyMaxEP[Enemy],
											Record.EnemyLowestEP[Enemy], Record.EnemyEndEP[Enemy], Record.EnemyMaxHP.IsValidIndex(Enemy) ? Record.EnemyMaxHP[Enemy] : 0,
											Record.EnemyHealed.IsValidIndex(Enemy) ? Record.EnemyHealed[Enemy] : 0));  // S-148
				}
				TestNotEqual(*Record.ToString(), Record.Outcome, EBalanceFightOutcome::Stalled);
				Wins += Record.Outcome == EBalanceFightOutcome::PartyWon ? 1 : 0;
				Turns += Record.Turns;
				PartyTurns += Record.PartyTurns;
				Rounds += Record.Rounds;
				NoEnemyTurn += Record.Turns == Record.PartyTurns ? 1 : 0;
				EnemyHits.Append(Record.EnemyHits);
				for (const TPair<FString, int32> &Used : Record.ActionCounts)
				{
					Actions.FindOrAdd(Used.Key) += Used.Value;
				}
			}
			const float N = FMath::Max(1, Records.Num());
			if (!Records.IsEmpty())  // S-148
			{
				AddInfo(FString::Printf(TEXT("%s: party max HP %s"), *Fight.Id.ToString(),
										*FString::JoinBy(Records[0].PartyMaxHP, TEXT(", "), [](int32 HP) { return FString::FromInt(HP); })));
			}
			AddInfo(FString::Printf(TEXT("%s: won %d of %d; mean turns %.1f (hero %.1f, enemies %.1f), rounds %.1f; %d ended before any enemy turn"),
									*Fight.Id.ToString(), Wins, Records.Num(), Turns / N, PartyTurns / N, (Turns - PartyTurns) / N, Rounds / N, NoEnemyTurn));
			for (int32 Enemy = 0; !Records.IsEmpty() && Enemy < Records[0].EnemyCombatTiers.Num(); ++Enemy)
			{
				const EItemTier Own = Records[0].EnemyCombatTiers[Enemy];
				const EItemTier Tier = TierHelpers::GetTierValue(Own) < TierHelpers::GetTierValue(Fight.EnemyMinTier) ? Fight.EnemyMinTier : Own;
				AddInfo(FString::Printf(TEXT("%s: enemy %d Combat Tier %s, tier damage x%.2f"), *Fight.Id.ToString(), Enemy, *TierHelpers::GetTierName(Tier),
										TrialGate::GetEnemyTierDamageMultiplier(Tier)));
			}
			Actions.KeySort(TLess<FString>());
			for (const TPair<FString, int32> &Used : Actions)
			{
				AddInfo(FString::Printf(TEXT("%s: used %s x%d"), *Fight.Id.ToString(), *Used.Key, Used.Value));
			}
			if (!EnemyHits.IsEmpty())
			{
				AddInfo(FString::Printf(TEXT("%s: enemy hits %d, median %.0f, p90 %.0f, max %d"), *Fight.Id.ToString(), EnemyHits.Num(),
										FBalanceAggregate::Percentile(EnemyHits, TRIAL_SIM_MEDIAN), FBalanceAggregate::Percentile(EnemyHits, TRIAL_SIM_P90), FMath::Max(EnemyHits)));
			}
		}
		Runner.End();
	});

	It("reports the Fire Lord's EP pool, turn-start refill and kit costs", [this]()
	{
		const FString Asset = BalanceArchetypes::FireLordMatchup().EnemyAsset;
		UCharacterData *Data = LoadObject<UCharacterData>(nullptr, *Asset);
		if (!TestNotNull(TEXT("the Fire Lord loads"), Data) || !TestNotNull(TEXT("it has an inventory"), Data->Inventory)) return;
		const int32 MaxEP = Data->CalculateMaxEnergy();
		UCharacterDataComponent *Char = NewObject<UCharacterDataComponent>(GetTransientPackage());
		Char->CharacterData = Data;
		AddInfo(FString::Printf(TEXT("Fire Lord: class %s, MaxEnergy sub-stat %d, max EP %d (asset, before rank and tier), turn-start refill %.0f%%"),
								*UEnum::GetValueAsString(Data->CharacterClass), Data->MaxEnergy, MaxEP, TurnStartEnergy::GetShareOfMax(Char) * 100.0f));  // S-134b: the class share (a Caster 20%, D-292)
		for (USpellData *Spell : Data->Inventory->Spells)
		{
			if (Spell) AddInfo(FString::Printf(TEXT("  spell %s: %d EP"), *Spell->GetName(), Spell->CalculateEnergyCost(Data)));
		}
		for (UAbilityData *Ability : Data->Inventory->Abilities)
		{
			if (Ability) AddInfo(FString::Printf(TEXT("  ability %s: %d EP"), *Ability->GetName(), Ability->CalculateEnergyCost(Data, false)));
		}
	});
}

#endif
