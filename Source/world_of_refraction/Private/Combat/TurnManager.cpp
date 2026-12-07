// Copyright Epic Games, Inc. All Rights Reserved.
// CORRECTED VERSION - Turn debt accumulates per ROUND, not per TURN

#include "Combat/TurnManager.h"
#include "Combat/CombatConstants.h"
#include "GAS/WoRAttributeSets.h"
#include "GAS/WoRAttributeSyncComponent.h"
#include "WoRLog.h"
#include "Engine/Engine.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "HAL/PlatformTime.h"
#include "Trial/TrialRunSubsystem.h"

template <class TComponent>
static TComponent *TurnManagerComponentOf(const AActor *Actor)
{
	return IsValid(Actor) ? Actor->FindComponentByClass<TComponent>() : nullptr;
}

static constexpr int32 TURN_SPEED_FALLBACK = 5;

static const TCHAR *TurnTypeToString(ETurnType Type)
{
	switch (Type)
	{
	case ETurnType::Execution:
		return TEXT("Execution");
	case ETurnType::Bonus:
		return TEXT("Bonus");
	default:
		return TEXT("Normal");
	}
}

UTurnManager::UTurnManager()
{
	bCombatActive = false;
	GlobalTurnCount = 0;
	CurrentActor = nullptr;
	PreviousActor = nullptr;
}

void UTurnManager::InitializeCombat(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty, int32 OpeningTeam)
{
	if (bCombatActive)
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[TurnManager] Combat already active, ending previous combat"));
		EndCombat();
	}

	Combatants.Empty();
	PendingTurns.Empty();
	GlobalTurnCount = 0;
	CurrentActor = nullptr;
	PreviousActor = nullptr;
	bCurrentTurnIsBonus = false;
	CurrentTurnType = ETurnType::Normal;
	CurrentTurnPayloadId = INDEX_NONE;

	for (int32 i = 0; i < LocalParty.Num(); i++)
	{
		if (LocalParty[i])
		{
			FCombatantTurnDebt NewCombatant;
			NewCombatant.Actor = LocalParty[i];
			NewCombatant.TeamIndex = 0;
			NewCombatant.PositionInTeam = i;
			NewCombatant.TurnsTaken = 0;
			CacheActorStats(NewCombatant);
			Combatants.Add(NewCombatant);
		}
	}

	for (int32 i = 0; i < OpposingParty.Num(); i++)
	{
		if (OpposingParty[i])
		{
			FCombatantTurnDebt NewCombatant;
			NewCombatant.Actor = OpposingParty[i];
			NewCombatant.TeamIndex = 1;
			NewCombatant.PositionInTeam = i;
			NewCombatant.TurnsTaken = 0;
			CacheActorStats(NewCombatant);
			Combatants.Add(NewCombatant);
		}
	}

	if (Combatants.Num() == 0)
	{
		UE_LOG(LogWoRCombat, Error, TEXT("[TurnManager] No valid combatants provided"));
		return;
	}

	bCombatActive = true;

	Rotation.Reset(OpeningTeam);
	UE_LOG(LogWoRCombat, Log, TEXT("[TurnManager] Fixed rotation: lead team %d"), Rotation.LeadTeam);

	for (const FCombatantTurnDebt &Combatant : Combatants)
	{
		if (UCharacterDataComponent *CharComp = TurnManagerComponentOf<UCharacterDataComponent>(Combatant.Actor))
		{
			CharComp->OnDied.AddUniqueDynamic(this, &UTurnManager::OnActorDied);
			CharComp->OnResurrected.AddUniqueDynamic(this, &UTurnManager::OnActorResurrected);
		}
	}

	if (OpeningTeam != INDEX_NONE)
	{
		for (FCombatantTurnDebt &Combatant : Combatants)
		{
			Combatant.bWaitsForOpening = Combatant.TeamIndex != OpeningTeam;
		}
		UE_LOG(LogWoRCombat, Log, TEXT("[TurnManager] First strike: team %d takes the opening round"), OpeningTeam);
	}

	UE_LOG(LogWoRCombat, Log, TEXT("[TurnManager] Combat initialized with %d combatants"), Combatants.Num());
	WoRFightPerf::BeginFight(GetWorld());  // S-94
	FightClockStart = FPlatformTime::Seconds();  // S-98

	AdvanceToNextTurn();
}

void UTurnManager::RecordFightClock(bool bFinished)
{
	if (FightClockStart <= 0.0)
	{
		return;
	}
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr)
	{
		Run->RecordFightTime(FPlatformTime::Seconds() - FightClockStart, GlobalTurnCount, bFinished);
	}
	FightClockStart = 0.0;
}

void UTurnManager::RecordUnfinishedFightTime()
{
	if (bCombatActive)
	{
		RecordFightClock(false);
	}
}

void UTurnManager::Deinitialize()
{
	RecordUnfinishedFightTime();  // S-102: a reload or quit closes the world mid-fight
	Super::Deinitialize();
}

void UTurnManager::EndCombat()
{
	if (!bCombatActive)
		return;

	UE_LOG(LogWoRCombat, Log, TEXT("[TurnManager] Combat ended at turn %d"), GlobalTurnCount);
	WoRFightPerf::EndFight();  // S-94
	RecordFightClock(true);  // S-98

	OnCombatEnded.Broadcast(GlobalTurnCount);

	for (const FCombatantTurnDebt &Combatant : Combatants)
	{
		if (!IsValid(Combatant.Actor))
		{
			continue;
		}
		if (UCharacterDataComponent *CharComp = TurnManagerComponentOf<UCharacterDataComponent>(Combatant.Actor))
		{
			CharComp->OnDied.RemoveDynamic(this, &UTurnManager::OnActorDied);
			CharComp->OnResurrected.RemoveDynamic(this, &UTurnManager::OnActorResurrected);
		}
	}

	bCombatActive = false;
	Combatants.Empty();
	PendingTurns.Empty();
	TurnBelt.Empty();
	CurrentActor = nullptr;
	PreviousActor = nullptr;
	GlobalTurnCount = 0;
	bCurrentTurnIsBonus = false;
	CurrentTurnType = ETurnType::Normal;
	CurrentTurnPayloadId = INDEX_NONE;
	Rotation.Reset(INDEX_NONE);
}

void UTurnManager::AdvanceToNextTurn()
{
	if (!bCombatActive)
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[TurnManager] AdvanceToNextTurn called but combat not active"));
		return;
	}

	PreviousActor = CurrentActor;

	FPreviewTurnEntry Picked;
	bool bRoundAdded = false;
	if (!AdvanceSimState(Combatants, PendingTurns, Rotation, Picked, &bRoundAdded))
	{
		UE_LOG(LogWoRCombat, Error, TEXT("[TurnManager] No valid combatant found for next turn"));
		EndCombat();
		return;
	}
	if (bRoundAdded)
	{
		OnRoundAdded.Broadcast();
	}

	CurrentActor = Picked.Actor;
	bCurrentTurnIsBonus = Picked.bIsBonusTurn;
	CurrentTurnType = Picked.Type;
	CurrentTurnPayloadId = Picked.PayloadId;
	GlobalTurnCount++;

	UE_LOG(LogWoRCombat, Verbose, TEXT("[TurnManager] Turn %d: %s (Team %d)"),
		   GlobalTurnCount,
		   *CurrentActor->GetName(),
		   GetActorTeam(CurrentActor));

	RebuildBelt();

	OnTurnStarted.Broadcast(CurrentActor, GlobalTurnCount);
}

bool UTurnManager::BuildTurnSpeedLayers(const AActor *Actor, int32 CachedSpeed, FWoRStatLayers &OutLayers) const
{
	USkillEffectManager *SEM = GetSkillEffectManager();
	if (!Actor || CachedSpeed <= 0 || !SEM)
	{
		return false;
	}
	OutLayers = FWoRStatLayers::ForTurnSpeed(CachedSpeed);
	OutLayers.TransientFactor =
		1.0f + SEM->GetNetStatModifier(const_cast<AActor *>(Actor), ESubStat::TurnSpeed) / CombatConstants::STAT_PERCENT_DIVISOR;

	if (ULoadoutComponent *Loadout = TurnManagerComponentOf<ULoadoutComponent>(Actor))
	{
		OutLayers.StoneFactor = 1.0f + Loadout->GetAttachedStonePercent(ESubStat::TurnSpeed) / CombatConstants::STAT_PERCENT_DIVISOR;
	}
	return true;
}

int32 UTurnManager::EffectiveTurnSpeedOf(const AActor *Actor, int32 CachedSpeed) const
{
	FWoRStatLayers Layers;
	if (!BuildTurnSpeedLayers(Actor, CachedSpeed, Layers))
	{
		return (!Actor || CachedSpeed <= 0) ? FMath::Max(1, CachedSpeed) : CachedSpeed;
	}
	return FMath::Max(1, FMath::RoundToInt(Layers.StatBase * Layers.TransientFactor * Layers.StoneFactor));
}

const FCombatantTurnDebt *UTurnManager::FindCombatantEntry(const AActor *Actor) const
{
	return Combatants.FindByPredicate([Actor](const FCombatantTurnDebt &Combatant) { return Combatant.Actor == Actor; });
}

int32 UTurnManager::GetEffectiveTurnSpeed(const AActor *Actor) const
{
	float OnGAS = 0.0f;
	if (UWoRAttributeSyncComponent::ReadComposedOnGAS(Actor, UWoRAttributeSet_Stats::GetTurnSpeedAttribute(), OnGAS))
	{
		return FMath::RoundToInt(OnGAS);
	}
	const FCombatantTurnDebt *Entry = FindCombatantEntry(Actor);
	return EffectiveTurnSpeedOf(Actor, Entry ? Entry->CachedSpeed : ComputeCachedTurnSpeed(Actor));
}

bool UTurnManager::GetTurnSpeedLayers(const AActor *Actor, FWoRStatLayers &OutLayers) const
{
	const FCombatantTurnDebt *Entry = FindCombatantEntry(Actor);
	return BuildTurnSpeedLayers(Actor, Entry ? Entry->CachedSpeed : ComputeCachedTurnSpeed(Actor), OutLayers);
}

USkillEffectManager *UTurnManager::GetSkillEffectManager() const
{
	if (!SkillEffectManagerRef)
	{
		if (UGameInstance *GI = GetGameInstance())
		{
			const_cast<UTurnManager *>(this)->SkillEffectManagerRef =
				WoRFight::Get<USkillEffectManager>(GI);
		}
	}
	return SkillEffectManagerRef;
}

void UTurnManager::RequestExtraTurn(AActor *Actor, bool bIsBonusTurn)
{
	// OBSOLETE (B-341, B-170h2): the turn debt this credited went with the speed timeline; GrantBonusTurn grants.
	UE_LOG(LogWoRCombat, Warning, TEXT("[TurnManager] RequestExtraTurn(%s, %s) ignored: use GrantBonusTurn"), *GetNameSafe(Actor),
		   bIsBonusTurn ? TEXT("bonus") : TEXT("normal"));
}

void UTurnManager::DelayNextTurn(AActor *Actor, int32 Places)
{
	// OBSOLETE (B-170h2): no place delays in the fixed rotation (ActionPips.md §3.2); Wind's break takes an action instead (B-170d).
	UE_LOG(LogWoRCombat, Verbose, TEXT("[TurnManager] DelayNextTurn(%s, %d) ignored: fixed rotation"), *GetNameSafe(Actor), Places);
}

void UTurnManager::ScheduleBonusTurn(AActor *Actor, int32 DelayTurns, int32 Count)
{
	if (!Actor)
	{
		return;
	}

	FScheduledTurn Entry;
	Entry.Actor = Actor;
	Entry.TurnsRemaining = DelayTurns;
	Entry.Count = FMath::Max(1, Count);
	PendingTurns.Add(Entry);

	UE_LOG(LogWoRCombat, Verbose, TEXT("[TurnManager] Scheduled %d pinned bonus turn(s) for %s after %d normal turn(s)"),
		   Entry.Count, *Actor->GetName(), DelayTurns);
}

bool UTurnManager::CountsTurnOf(const FScheduledTurn &Entry, const AActor *TurnTaker)
{
	// Q-624c
	return Entry.Type != ETurnType::Execution || Entry.Actor == TurnTaker;
}

void UTurnManager::ScheduleExecutionTurn(AActor *Caster, int32 DelayTurns, int32 PayloadId, float SpellSpeed)
{
	if (!Caster)
	{
		return;
	}

	FScheduledTurn Entry;
	Entry.Actor = Caster;
	Entry.TurnsRemaining = DelayTurns;
	Entry.Count = 1;
	Entry.Type = ETurnType::Execution;
	Entry.PayloadId = PayloadId;
	Entry.SortKey = SpellSpeed;
	PendingTurns.Add(Entry);

	UE_LOG(LogWoRCombat, Verbose, TEXT("[TurnManager] Scheduled Execution Turn for %s after %d normal turn(s) (payload %d, spellspeed %.2f)"),
		   *Caster->GetName(), DelayTurns, PayloadId, SpellSpeed);
	RebuildBelt();
	OnSpeedChanged.Broadcast(Caster);
}

void UTurnManager::GrantBonusTurn(AActor *Actor, int32 Count)
{
	UCharacterDataComponent *CharComp = TurnManagerComponentOf<UCharacterDataComponent>(Actor);
	if (!bCombatActive || !CharComp || !CharComp->bIsAlive || !FindCombatantEntry(Actor))
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[TurnManager] GrantBonusTurn: %s is not a living combatant in this fight"), *GetNameSafe(Actor));
		return;
	}

	FScheduledTurn Entry;
	Entry.Actor = Actor;
	Entry.TurnsRemaining = 0;
	Entry.Count = FMath::Max(1, Count);
	Entry.Type = ETurnType::Bonus;
	Entry.bLandsNext = true;

	int32 InsertAt = 0;
	while (InsertAt < PendingTurns.Num() && PendingTurns[InsertAt].bLandsNext)
	{
		++InsertAt;
	}
	PendingTurns.Insert(Entry, InsertAt);

	UE_LOG(LogWoRCombat, Verbose, TEXT("[TurnManager] %s gets %d bonus turn(s), landing next"), *Actor->GetName(), Entry.Count);
	RebuildBelt();
	OnSpeedChanged.Broadcast(Actor);
}

void UTurnManager::SkipNextTurn(AActor *Actor, int32 Count)
{
	const UCharacterDataComponent *CharComp = TurnManagerComponentOf<UCharacterDataComponent>(Actor);
	if (!bCombatActive || Count <= 0 || !CharComp || !CharComp->bIsAlive)
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[TurnManager] SkipNextTurn: %s is not a living combatant in this fight"), *GetNameSafe(Actor));
		return;
	}
	for (FCombatantTurnDebt &Combatant : Combatants)
	{
		if (Combatant.Actor == Actor)
		{
			Combatant.TurnsToSkip += Count;
			UE_LOG(LogWoRCombat, Verbose, TEXT("[TurnManager] %s's next %d turn(s) are removed"), *Actor->GetName(), Count);
			RebuildBelt();
			OnSpeedChanged.Broadcast(Actor);
			return;
		}
	}
	UE_LOG(LogWoRCombat, Warning, TEXT("[TurnManager] SkipNextTurn: %s not in current combat"), *GetNameSafe(Actor));
}

int32 UTurnManager::GetTurnsToSkip(const AActor *Actor) const
{
	const FCombatantTurnDebt *Entry = FindCombatantEntry(Actor);
	return Entry ? Entry->TurnsToSkip : 0;
}

int32 UTurnManager::ComputeCachedTurnSpeed(const AActor *Actor) const
{
	UCharacterDataComponent *CharComp = TurnManagerComponentOf<UCharacterDataComponent>(Actor);
	if (!CharComp || !CharComp->CharacterData)
	{
		return TURN_SPEED_FALLBACK;
	}
	float StatTurn = CharComp->CharacterData->CalculateTurnSpeedWithSpirit(CharComp->GetEvolutionModifiedSpirit());

	if (ULoadoutComponent *LoadoutComp = TurnManagerComponentOf<ULoadoutComponent>(Actor))
	{
		const FEquipmentStatBonus Bonus = LoadoutComp->GetActiveStatBonus(const_cast<AActor *>(Actor));
		StatTurn *= (1.0f + Bonus.BonusTurnSpeed * CombatConstants::TURN_SPEED_PER_POINT);
	}
	StatTurn = FMath::Min(StatTurn, CombatConstants::TURN_SPEED_GEAR_CEILING);
	return FMath::RoundToInt(StatTurn);
}

void UTurnManager::CacheActorStats(FCombatantTurnDebt &Combatant)
{
	UCharacterDataComponent *CharComp = TurnManagerComponentOf<UCharacterDataComponent>(Combatant.Actor);

	if (CharComp && CharComp->CharacterData)
	{
		UCharacterData *CharData = CharComp->CharacterData;
		Combatant.CachedSpeed = ComputeCachedTurnSpeed(Combatant.Actor);
	}
	else
	{
		Combatant.CachedSpeed = TURN_SPEED_FALLBACK;
	}
}

void UTurnManager::OnActorSpeedChanged(AActor *Actor)
{
	for (FCombatantTurnDebt &Combatant : Combatants)
	{
		if (Combatant.Actor == Actor)
		{
			CacheActorStats(Combatant);
			OnSpeedChanged.Broadcast(Actor);
			return;
		}
	}
}

void UTurnManager::OnActorDied(AActor *Actor)
{
	UE_LOG(LogWoRCombat, Log, TEXT("[TurnManager] %s died"), *GetNameSafe(Actor));
	// D-133, ET-16
	for (FCombatantTurnDebt &Combatant : Combatants)
	{
		if (Combatant.Actor == Actor)
		{
			Combatant.TurnsToSkip = 0;
		}
	}
	Rotation.OnCombatantDied(Combatants, Combatants.IndexOfByPredicate([Actor](const FCombatantTurnDebt &Combatant)
																	   { return Combatant.Actor == Actor; }));
	const int32 Purged = PendingTurns.RemoveAll([Actor](const FScheduledTurn &Entry)
												{ return Entry.Actor == Actor && Entry.Type == ETurnType::Bonus; });
	if (Purged > 0)
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[TurnManager] %s's %d bonus turn(s) purged by death"), *GetNameSafe(Actor), Purged);
	}
	if (bCombatActive)
	{
		RebuildBelt();
	}
}

void UTurnManager::OnActorResurrected(AActor *Actor)
{
	UE_LOG(LogWoRCombat, Log, TEXT("[TurnManager] %s resurrected"), *GetNameSafe(Actor));
	// D-133, Q-341d
	for (FCombatantTurnDebt &Combatant : Combatants)
	{
		if (Combatant.Actor == Actor)
		{
			Combatant.TurnsToSkip = 0;
		}
	}
	if (bCombatActive)
	{
		RebuildBelt();
	}
}

AActor *UTurnManager::GetCurrentActor() const
{
	return CurrentActor;
}

TArray<FPreviewTurnEntry> UTurnManager::PreviewTurnOrder(int32 NumTurns) const
{
	TArray<FPreviewTurnEntry> Out;
	const int32 Count = FMath::Min(NumTurns, TurnBelt.Num());
	for (int32 i = 0; i < Count; ++i)
	{
		Out.Add(TurnBelt[i]);
	}
	return Out;
}

bool UTurnManager::AdvanceSimState(TArray<FCombatantTurnDebt> &State,
								   TArray<FScheduledTurn> &Pending,
								   FTurnRotation &RotationState,
								   FPreviewTurnEntry &OutEntry,
								   bool *bOutRoundAdded) const
{

	for (int32 p = 0; p < Pending.Num();)
	{
		if (Pending[p].TurnsRemaining <= 0 || Pending[p].Type == ETurnType::Execution)
		{
			bool bGranteeAlive = false;
			if (IsValid(Pending[p].Actor))
			{
				UCharacterDataComponent *GranteeComp = TurnManagerComponentOf<UCharacterDataComponent>(Pending[p].Actor);
				bGranteeAlive = GranteeComp && GranteeComp->bIsAlive;
			}
			if (!bGranteeAlive)
			{
				Pending.RemoveAt(p);
				continue;
			}
		}
		++p;
	}

	auto WaitsForOpening = [&State](const AActor *Actor)
	{
		const FCombatantTurnDebt *Debt = State.FindByPredicate([Actor](const FCombatantTurnDebt &C) { return C.Actor == Actor; });
		return Debt && Debt->bWaitsForOpening;
	};

	int32 WinnerIdx = INDEX_NONE;
	for (int32 p = 0; p < Pending.Num(); ++p)
	{
		if (Pending[p].TurnsRemaining <= 0 && !WaitsForOpening(Pending[p].Actor))
		{
			WinnerIdx = p;
			break;
		}
	}

	if (WinnerIdx != INDEX_NONE && Pending[WinnerIdx].Type == ETurnType::Execution)
	{
		for (int32 p = WinnerIdx + 1; p < Pending.Num(); ++p)
		{
			if (Pending[p].TurnsRemaining <= 0 && !WaitsForOpening(Pending[p].Actor) &&
				Pending[p].Type == ETurnType::Execution &&
				Pending[p].SortKey > Pending[WinnerIdx].SortKey)
			{
				WinnerIdx = p;
			}
		}
	}

	if (WinnerIdx != INDEX_NONE)
	{
		FScheduledTurn &Winner = Pending[WinnerIdx];
		AActor *PinnedActor = Winner.Actor;

		if (Winner.Type == ETurnType::Bonus)
		{
			FCombatantTurnDebt *Holder = State.FindByPredicate([PinnedActor](const FCombatantTurnDebt &C) { return C.Actor == PinnedActor; });
			if (Holder && Holder->TurnsToSkip > 0)
			{
				Holder->TurnsToSkip--;
				if (--Winner.Count <= 0)
				{
					Pending.RemoveAt(WinnerIdx);
				}
				return AdvanceSimState(State, Pending, RotationState, OutEntry, bOutRoundAdded);
			}
		}

		OutEntry.Actor = PinnedActor;
		OutEntry.Type = Winner.Type;
		OutEntry.bIsBonusTurn = (Winner.Type == ETurnType::Bonus);
		OutEntry.bIsForced = false;
		OutEntry.PayloadId = Winner.PayloadId;

		const bool bWinnerRemoved = (--Winner.Count <= 0);
		if (bWinnerRemoved)
		{
			Pending.RemoveAt(WinnerIdx);
		}

		// D-052
		if (OutEntry.Type != ETurnType::Bonus)
		{
			for (FCombatantTurnDebt &Combatant : State)
			{
				if (Combatant.Actor == PinnedActor)
				{
					Combatant.TurnsTaken++;
					break;
				}
			}
		}

		for (int32 p = 0; p < Pending.Num(); ++p)
		{
			if (!bWinnerRemoved && p == WinnerIdx)
			{
				continue;
			}
			if (CountsTurnOf(Pending[p], PinnedActor))
			{
				Pending[p].TurnsRemaining--;
			}
		}
		return true;
	}

	// Q-170d
	const int32 PickedIndex = RotationState.PickNext(State, bOutRoundAdded);
	if (PickedIndex == INDEX_NONE)
	{
		return false;
	}
	FCombatantTurnDebt &Picked = State[PickedIndex];
	OutEntry.Actor = Picked.Actor;
	OutEntry.bIsBonusTurn = false;
	OutEntry.bIsForced = false;
	OutEntry.Type = ETurnType::Normal;
	OutEntry.PayloadId = INDEX_NONE;
	Picked.TurnsTaken++;
	for (FScheduledTurn &Entry : Pending)
	{
		if (CountsTurnOf(Entry, Picked.Actor))
		{
			Entry.TurnsRemaining--;
		}
	}
	return true;
}

void UTurnManager::RebuildBelt()
{
	TArray<FCombatantTurnDebt> Scratch = Combatants;
	TArray<FScheduledTurn> ScratchPending = PendingTurns;
	FTurnRotation ScratchRotation = Rotation;

	TurnBelt.Reset();
	for (int32 i = 0; i < CombatConstants::TURN_BELT_HORIZON; ++i)
	{
		FPreviewTurnEntry Entry;
		if (!AdvanceSimState(Scratch, ScratchPending, ScratchRotation, Entry))
		{
			break;
		}
		TurnBelt.Add(Entry);
	}
}

void UTurnManager::DebugPrintTurnOrder()
{
	UE_LOG(LogWoRCombat, Display, TEXT("=== TURN ORDER DEBUG ==="));
	UE_LOG(LogWoRCombat, Display, TEXT("Current Turn: %d"), GlobalTurnCount);
	UE_LOG(LogWoRCombat, Display, TEXT("%s"), *GetTurnModeString());

	if (CurrentActor)
	{
		UE_LOG(LogWoRCombat, Display, TEXT("Current Actor: %s"), *CurrentActor->GetName());
	}

	UE_LOG(LogWoRCombat, Display, TEXT("\nCombatants:"));
	for (const FCombatantTurnDebt &Combatant : Combatants)
	{
		UE_LOG(LogWoRCombat, Display, TEXT("  %s: Team=%d, Slot=%d, Taken=%d, Skips=%d%s"),
			   *GetNameSafe(Combatant.Actor),
			   Combatant.TeamIndex,
			   Combatant.PositionInTeam,
			   Combatant.TurnsTaken,
			   Combatant.TurnsToSkip,
			   Combatant.bWaitsForOpening ? TEXT(" [WAITS: first strike]") : TEXT(""));
	}

	TArray<FPreviewTurnEntry> Preview = PreviewTurnOrder(10);
	UE_LOG(LogWoRCombat, Display, TEXT("\nNext 10 turns:"));
	for (int32 i = 0; i < Preview.Num(); i++)
	{
		UE_LOG(LogWoRCombat, Display, TEXT("  %d. %s%s"), i + 1,
			   Preview[i].Actor ? *Preview[i].Actor->GetName() : TEXT("<none>"),
			   Preview[i].bIsBonusTurn ? TEXT(" [BONUS]") : TEXT(""));
	}

	UE_LOG(LogWoRCombat, Display, TEXT("======================"));
}

FString UTurnManager::GetTurnModeString() const
{
	return FString::Printf(TEXT("Mode: fixed rotation. %s"), *Rotation.ToString(Combatants));
}

FString UTurnManager::GetPendingTurnsString() const
{
	if (PendingTurns.Num() == 0)
	{
		return TEXT("PendingTurns: (none).");
	}

	FString Out = FString::Printf(TEXT("PendingTurns (%d pinned):"), PendingTurns.Num());
	for (const FScheduledTurn &Entry : PendingTurns)
	{
		const FString Name = Entry.Actor ? Entry.Actor->GetName() : TEXT("<invalid>");
		Out += FString::Printf(TEXT("\n  %s [%s] - %s, count %d, sortkey %.2f"),
							   *Name, TurnTypeToString(Entry.Type),
							   *(Entry.bLandsNext ? FString(TEXT("lands next")) : FString::Printf(TEXT("fires after %d turn(s)"), Entry.TurnsRemaining)),
							   Entry.Count, Entry.SortKey);
	}
	return Out;
}

void UTurnManager::DebugPrintPendingTurns()
{
	const FString Str = GetPendingTurnsString();
	UE_LOG(LogWoRCombat, Display, TEXT("=== SCHEDULED BONUS TURNS ===\n%s\n============================="), *Str);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Cyan, Str);
	}
}

void UTurnManager::DebugPrintBelt()
{
	UE_LOG(LogWoRCombat, Display, TEXT("=== TURN BELT (%d entries) ==="), TurnBelt.Num());
	UE_LOG(LogWoRCombat, Display, TEXT("%s"), *GetTurnModeString());
	for (int32 i = 0; i < TurnBelt.Num(); i++)
	{
		UE_LOG(LogWoRCombat, Display, TEXT("  %d. %s [%s]"), i + 1,
			   TurnBelt[i].Actor ? *TurnBelt[i].Actor->GetName() : TEXT("<none>"),
			   TurnTypeToString(TurnBelt[i].Type));
	}
	UE_LOG(LogWoRCombat, Display, TEXT("======================"));
}

#if !UE_BUILD_SHIPPING
namespace
{
	static FAutoConsoleCommandWithWorld GPrintBeltCmd(
		TEXT("wor.Turns.PrintBelt"),
		TEXT("Log the turn belt in DebugPrintTurnOrder's slot format (PIE debug)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
				UTurnManager *Mgr = WoRFight::Get<UTurnManager>(GI);
				if (Mgr)
				{
					Mgr->DebugPrintBelt();
				}
				else
				{
					UE_LOG(LogWoRCombat, Warning, TEXT("[TurnManager] wor.Turns.PrintBelt: no subsystem (no PIE world?)."));
				}
			}));

	UTurnManager *TurnManagerInCombat(UWorld *World, const TCHAR *Command)
	{
		UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		UTurnManager *Mgr = WoRFight::Get<UTurnManager>(GI);
		if (!Mgr || !Mgr->IsCombatActive() || !Mgr->GetCurrentActor())
		{
			UE_LOG(LogWoRCombat, Warning, TEXT("[TurnManager] %s: no fight running."), Command);
			return nullptr;
		}
		return Mgr;
	}

	static FAutoConsoleCommandWithWorld GGrantBonusCmd(
		TEXT("wor.Turns.GrantBonus"),
		TEXT("B-341: give the current actor a bonus turn that lands right after this one, then log the belt (PIE debug)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				if (UTurnManager *Mgr = TurnManagerInCombat(World, TEXT("wor.Turns.GrantBonus")))
				{
					Mgr->GrantBonusTurn(Mgr->GetCurrentActor());
					Mgr->DebugPrintBelt();
				}
			}));

	static FAutoConsoleCommandWithWorld GSkipNextCmd(
		TEXT("wor.Turns.SkipNext"),
		TEXT("B-341: remove the next turn of whoever is next on the belt, then log the belt (PIE debug)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				UTurnManager *Mgr = TurnManagerInCombat(World, TEXT("wor.Turns.SkipNext"));
				const TArray<FPreviewTurnEntry> Next = Mgr ? Mgr->PreviewTurnOrder(1) : TArray<FPreviewTurnEntry>();
				if (Next.Num() > 0 && Next[0].Actor)
				{
					Mgr->SkipNextTurn(Next[0].Actor);
					Mgr->DebugPrintBelt();
				}
			}));
}
#endif