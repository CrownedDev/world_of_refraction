
#pragma once

#include "CoreMinimal.h"
#include "AI/EAIDifficulty.h"
#include "Character/ECharacterClass.h"
#include "Character/PlayerPicks.h"
#include "Character/EWorldPillar.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/EScalingTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Trial/TrialGate.h"

struct FBalanceArchetype
{
	FName Id;
	ECharacterClass Class = ECharacterClass::Generic;
	int32 Mind = 0;
	int32 Body = 0;
	int32 Spirit = 0;
	int32 RawDamage = 0;
	int32 Defense = 0;
	int32 MaxHealth = 0;
	int32 Luck = 0;
	int32 SpellDamage = 0;
	EItemTier WeaponTier = EItemTier::F_Tier;
	int32 WeaponPower = 0;
	EWorldPillar ScalingPillar = EWorldPillar::Body;
	EScalingTier ScalingTier = EScalingTier::C;
	int32 RequiredLevel = 0;
	int32 AttackBase = 0;
	int32 AbilityBase = 0;
	int32 SpellBase = 0;
	ESpellElement SpellElement = ESpellElement::Fire;
	int32 StatusBuildup = 0;
};

struct FBalanceMatchup
{
	FName Id;
	TArray<FName> Party;
	FName Enemy;
	int32 EnemyCount = 1;
	EEncounterRank Rank = EEncounterRank::Normal;
	EAIDifficulty Difficulty = EAIDifficulty::Medium;
	int32 ZoneTier = 0;
	ETrialDifficulty TrialDifficulty = ETrialDifficulty::Medium;
	/** S-91: a real enemy's CharacterData path (its loadout and boss phases); empty fights the Enemy archetype. */
	FString EnemyAsset;
	/** S-134: more real enemies (CharacterData paths) fought beside EnemyAsset's, as a mixed encounter. */
	TArray<FString> MoreEnemyAssets;
	/** S-134: each real enemy wears its rolled kit (its always-has pieces; empty pool) as the battle stage does (BattleGameMode). */
	bool bRollKit = false;
	/** S-143: each enemy's Combat Tier is raised to at least this for its tier HP and damage factor (TrialGate tier steps); its gear is unchanged. */
	EItemTier EnemyMinTier = EItemTier::F_Tier;
	/** S-143: the rank lands on the first enemy only and the others are Normal, as a mini-boss team with UEncounterData::MiniBossMember (S-141). */
	bool bRankOnFirstOnly = false;
	/** S-148: party members built as the hub builds its recruits (WoRPlayerBuild::Build: the class table's numbers and starting gear),
	 *  after Party's archetypes. */
	TArray<FPlayerPicks> PartyPicks;
};

enum class EBalanceFightOutcome : uint8
{
	PartyWon,
	EnemiesWon,
	Draw,
	Stalled
};

struct FBalanceFightRecord
{
	FName MatchupId;
	int32 Seed = 0;
	bool bGAS = false;
	EBalanceFightOutcome Outcome = EBalanceFightOutcome::Stalled;
	int32 Ticks = 0;
	int32 Turns = 0;
	int32 PartyTurns = 0;
	int32 Rounds = 0;
	int32 PartyDamage = 0;
	int32 EnemyDamage = 0;
	int32 Hits = 0;
	int32 Crits = 0;
	int32 StatusBreaks = 0;
	int32 SpellCasts = 0;
	TArray<int32> HitsToKill;
	TArray<int32> DamageSequence;
	TArray<int32> PartyUncritHits;
	TArray<int32> PartyCritHits;
	/** S-143: every enemy hit that landed, in order (crits included), to read how many hits a starter takes. */
	TArray<int32> EnemyHits;
	/** S-134: per enemy, in spawn order: max EP, the lowest EP it reached, and its EP at the end. */
	TArray<int32> EnemyMaxEP;
	TArray<int32> EnemyLowestEP;
	TArray<int32> EnemyEndEP;
	/** S-143: per enemy, in spawn order: the Combat Tier its damage factor reads (TrialGate::GetEnemyTierDamageMultiplier). */
	TArray<EItemTier> EnemyCombatTiers;
	/** S-148: per enemy, in spawn order: max HP after rank and tier, and the HP it got back over the fight (heals, drains). */
	TArray<int32> EnemyMaxHP;
	TArray<int32> EnemyHealed;
	/** S-148: per party member, in spawn order: max HP. */
	TArray<int32> PartyMaxHP;
	/** S-148: "<character data> <skill>" to how many times it was used, both sides (a deferred fire counts again). */
	TMap<FString, int32> ActionCounts;

	bool operator==(const FBalanceFightRecord &Other) const
	{
		return MatchupId == Other.MatchupId && Seed == Other.Seed && Outcome == Other.Outcome && Turns == Other.Turns &&
			   PartyTurns == Other.PartyTurns && Rounds == Other.Rounds && PartyDamage == Other.PartyDamage &&
			   EnemyDamage == Other.EnemyDamage && Hits == Other.Hits && Crits == Other.Crits &&
			   StatusBreaks == Other.StatusBreaks && SpellCasts == Other.SpellCasts && HitsToKill == Other.HitsToKill && DamageSequence == Other.DamageSequence &&
			   PartyUncritHits == Other.PartyUncritHits && PartyCritHits == Other.PartyCritHits && EnemyHits == Other.EnemyHits;
	}

	FString ToString() const
	{
		static const TCHAR *OutcomeNames[] = {TEXT("PartyWon"), TEXT("EnemiesWon"), TEXT("Draw"), TEXT("Stalled")};
		return FString::Printf(TEXT("%s seed %d%s: %s, %d turns (%d party), %d rounds, %d ticks, dmg %d / %d, hits %d (crits %d), breaks %d, hits-to-kill [%s]"),
							   *MatchupId.ToString(), Seed, bGAS ? TEXT(" (GAS)") : TEXT(""), OutcomeNames[static_cast<int32>(Outcome)], Turns, PartyTurns, Rounds,
							   Ticks, PartyDamage, EnemyDamage, Hits, Crits, StatusBreaks,
							   *FString::JoinBy(HitsToKill, TEXT(","), [](int32 Value) { return FString::FromInt(Value); }));
	}
};

struct FBalanceAggregate
{
	FName MatchupId;
	int32 Fights = 0;
	int32 Stalled = 0;
	float PartyWinRate = 0.0f;
	float MeanTurns = 0.0f;
	float MeanPartyTurns = 0.0f;
	float MeanRounds = 0.0f;
	float MeanHitsToKill = 0.0f;
	float P90PartyTurns = 0.0f;
	float P90Rounds = 0.0f;
	float MedianUncritHit = 0.0f;
	float MedianCritHit = 0.0f;
	float CritRate = 0.0f;

	static float Percentile(TArray<int32> Values, float Share)
	{
		if (Values.IsEmpty())
		{
			return 0.0f;
		}
		Values.Sort();
		const int32 Index = FMath::Clamp(FMath::CeilToInt(Share * Values.Num()) - 1, 0, Values.Num() - 1);
		return static_cast<float>(Values[Index]);
	}

	static FBalanceAggregate From(const TArray<FBalanceFightRecord> &Records)
	{
		FBalanceAggregate Out;
		int32 Finished = 0;
		int32 Wins = 0;
		int32 Kills = 0;
		TArray<int32> PartyTurnsList;
		TArray<int32> RoundsList;
		TArray<int32> UncritHits;
		TArray<int32> CritHits;
		for (const FBalanceFightRecord &Record : Records)
		{
			Out.MatchupId = Record.MatchupId;
			++Out.Fights;
			if (Record.Outcome == EBalanceFightOutcome::Stalled)
			{
				++Out.Stalled;
				continue;
			}
			++Finished;
			Wins += Record.Outcome == EBalanceFightOutcome::PartyWon ? 1 : 0;
			PartyTurnsList.Add(Record.PartyTurns);
			RoundsList.Add(Record.Rounds);
			UncritHits.Append(Record.PartyUncritHits);
			CritHits.Append(Record.PartyCritHits);
			Out.MeanTurns += Record.Turns;
			Out.MeanPartyTurns += Record.PartyTurns;
			Out.MeanRounds += Record.Rounds;
			for (const int32 Hits : Record.HitsToKill)
			{
				Out.MeanHitsToKill += Hits;
				++Kills;
			}
		}
		if (Finished > 0)
		{
			Out.PartyWinRate = static_cast<float>(Wins) / Finished;
			Out.MeanTurns /= Finished;
			Out.MeanPartyTurns /= Finished;
			Out.MeanRounds /= Finished;
		}
		Out.MeanHitsToKill = Kills > 0 ? Out.MeanHitsToKill / Kills : 0.0f;
		constexpr float P90 = 0.9f;
		constexpr float MEDIAN = 0.5f;
		Out.P90PartyTurns = Percentile(PartyTurnsList, P90);
		Out.P90Rounds = Percentile(RoundsList, P90);
		Out.MedianUncritHit = Percentile(UncritHits, MEDIAN);
		Out.MedianCritHit = Percentile(CritHits, MEDIAN);
		const int32 PartyHits = UncritHits.Num() + CritHits.Num();
		Out.CritRate = PartyHits > 0 ? static_cast<float>(CritHits.Num()) / PartyHits : 0.0f;
		return Out;
	}

	FString ToString() const
	{
		return FString::Printf(TEXT("%s: %d fights (%d stalled), party wins %.0f%%, turns %.1f (party %.1f, p90 %.0f), rounds %.1f (p90 %.0f), hits-to-kill %.1f, party hit median %.0f (crit %.0f, rate %.0f%%)"),
							   *MatchupId.ToString(), Fights, Stalled, PartyWinRate * 100.0f, MeanTurns, MeanPartyTurns, P90PartyTurns,
							   MeanRounds, P90Rounds, MeanHitsToKill, MedianUncritHit, MedianCritHit, CritRate * 100.0f);
	}
};
