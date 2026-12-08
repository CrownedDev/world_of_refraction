
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Balance/BalanceSimTypes.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/TurnManager.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "BalanceSimRecorder.generated.h"

UCLASS(Transient)
class UBalanceSimRecorder : public UObject
{
	GENERATED_BODY()

public:
	FBalanceFightRecord Record;
	TOptional<ECombatState> FinalState;
	/** S-91: the last action started, named in a stall line. */
	FString LastAction;

	void Listen(UActionExecutor *Executor, ACombatOrchestrator *Orchestrator, UTurnManager *Turns, UStatusBuildupManager *Buildup)
	{
		if (Executor)
		{
			Executor->OnDamageDealt.AddUniqueDynamic(this, &UBalanceSimRecorder::RecordDamage);
			Executor->OnTargetKilled.AddUniqueDynamic(this, &UBalanceSimRecorder::RecordKill);
			Executor->OnActionStarted.AddUniqueDynamic(this, &UBalanceSimRecorder::RecordAction);
		}
		if (Orchestrator)
		{
			Orchestrator->OnActorTurnStarted.AddUniqueDynamic(this, &UBalanceSimRecorder::RecordTurn);
			Orchestrator->OnCombatResultReady.AddUniqueDynamic(this, &UBalanceSimRecorder::RecordResult);
		}
		if (Turns)
		{
			Turns->OnRoundAdded.AddUniqueDynamic(this, &UBalanceSimRecorder::RecordRound);
		}
		if (Buildup)
		{
			Buildup->OnStatusTriggered.AddUniqueDynamic(this, &UBalanceSimRecorder::RecordStatusBreak);
		}
	}

	void Begin(FName MatchupId, int32 Seed, const TArray<AActor *> &InParty)
	{
		Record = FBalanceFightRecord();
		Record.MatchupId = MatchupId;
		Record.Seed = Seed;
		Party.Reset();
		for (AActor *Member : InParty)
		{
			Party.Add(Member);
		}
		HitsTaken.Reset();
		FinalState.Reset();
		LastAction.Reset();
	}

	UFUNCTION()
	void RecordDamage(AActor *Attacker, AActor *Target, int32 Damage, bool bCritical)
	{
		if (Damage <= 0)
		{
			return;
		}
		if (Attacker)
		{
			const bool bParty = IsParty(Attacker);
			(bParty ? Record.PartyDamage : Record.EnemyDamage) += Damage;
			if (bParty)
			{
				(bCritical ? Record.PartyCritHits : Record.PartyUncritHits).Add(Damage);
			}
			else
			{
				Record.EnemyHits.Add(Damage);
			}
		}
		++Record.Hits;
		Record.Crits += bCritical ? 1 : 0;
		Record.DamageSequence.Add(Damage);
		++HitsTaken.FindOrAdd(Target);
	}

	UFUNCTION()
	void RecordKill(AActor *Killer, AActor *Victim)
	{
		Record.HitsToKill.Add(HitsTaken.FindRef(Victim));
	}

	UFUNCTION()
	void RecordAction(AActor *Executor, const FAction &Action, int32 EnergyCost)
	{
		Record.SpellCasts += Action.ActionType == EActionType::Spell ? 1 : 0;
		const UCharacterDataComponent *Stats = Executor ? Executor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		const UObject *Skill = Action.SpellData ? static_cast<const UObject *>(Action.SpellData) : Action.SkillData;
		++Record.ActionCounts.FindOrAdd(FString::Printf(TEXT("%s %s"), Stats && Stats->CharacterData ? *Stats->CharacterData->GetName() : *GetNameSafe(Executor),
														  Skill ? *Skill->GetName() : *UEnum::GetValueAsString(Action.ActionType)));  // S-148
		LastAction = FString::Printf(TEXT("%s %s %s"), *GetNameSafe(Executor), *UEnum::GetValueAsString(Action.ActionType),
									 *GetNameSafe(Action.SpellData ? static_cast<const UObject *>(Action.SpellData) : Action.SkillData));
	}

	UFUNCTION()
	void RecordTurn(AActor *Actor, int32 TurnNumber)
	{
		++Record.Turns;
		Record.PartyTurns += IsParty(Actor) ? 1 : 0;
	}

	UFUNCTION()
	void RecordResult(const FCombatResult &Result) { FinalState = Result.FinalState; }

	UFUNCTION()
	void RecordRound() { ++Record.Rounds; }

	UFUNCTION()
	void RecordStatusBreak(AActor *Target, AActor *Source, ESkillEffectType StatusType, ESpellElement Element) { ++Record.StatusBreaks; }

private:
	bool IsParty(const AActor *Actor) const
	{
		return Party.ContainsByPredicate([Actor](const TWeakObjectPtr<AActor> &Member) { return Member.Get() == Actor; });
	}

	TArray<TWeakObjectPtr<AActor>> Party;
	TMap<TWeakObjectPtr<AActor>, int32> HitsTaken;
};
