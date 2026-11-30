// ET-17

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "TurnStartOrderRecorder.generated.h"

enum class ETurnStartStep : uint8
{
	OwnTurnStartEffect,  // ET-17
	AlwaysOnEffect,
	TurnStartTrigger,
	BarDecay,
	OverloadTick,
	TurnStartedBroadcast,
	ActionRequested
};

inline const TCHAR *GetTurnStartStepName(ETurnStartStep Step)
{
	switch (Step)
	{
	case ETurnStartStep::OwnTurnStartEffect: return TEXT("start-of-own-turn effect");
	case ETurnStartStep::AlwaysOnEffect: return TEXT("always-on effect");
	case ETurnStartStep::TurnStartTrigger: return TEXT("on-turn-start trigger");
	case ETurnStartStep::BarDecay: return TEXT("status-bar decay");
	case ETurnStartStep::OverloadTick: return TEXT("Broken Darkness overload tick");
	case ETurnStartStep::TurnStartedBroadcast: return TEXT("turn-started broadcast");
	case ETurnStartStep::ActionRequested: return TEXT("action request");
	default: return TEXT("unknown step");
	}
}

UCLASS(Transient)
class UTurnStartOrderRecorder : public UObject
{
	GENERATED_BODY()

public:
	TArray<ETurnStartStep> Steps;

	bool bSwitchFreeAtOwnTurnStartEffect = false;

	void Listen(AActor *Actor, int32 InOwnTurnStartEffectId, int32 InAlwaysOnEffectId, bool bEnergyIsTrigger,
				ACombatOrchestrator *Orchestrator, USkillEffectManager *Effects, UStatusBuildupManager *Buildup,
				UBrokenDarknessManager *BrokenDarkness)
	{
		Watched = Actor;
		OwnTurnStartEffectId = InOwnTurnStartEffectId;
		AlwaysOnEffectId = InAlwaysOnEffectId;
		WatchedLoadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;

		if (!Effects || !Buildup || !Orchestrator)
		{
			return;
		}
		Effects->OnEffectTriggered.AddDynamic(this, &UTurnStartOrderRecorder::HandleEffectTriggered);
		Buildup->OnStatusBuildupChanged.AddDynamic(this, &UTurnStartOrderRecorder::HandleBuildupChanged);
		Orchestrator->OnActorTurnStarted.AddDynamic(this, &UTurnStartOrderRecorder::HandleActorTurnStarted);
		Orchestrator->OnActionRequested.AddDynamic(this, &UTurnStartOrderRecorder::HandleActionRequested);
		UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (CharComp && bEnergyIsTrigger)
		{
			CharComp->OnEPChanged.AddDynamic(this, &UTurnStartOrderRecorder::HandleEnergyChanged);
		}
		if (BrokenDarkness)
		{
			BrokenDarkness->OnOverloadDamage.AddDynamic(this, &UTurnStartOrderRecorder::HandleOverloadDamage);
		}
	}

	int32 FirstIndexOf(ETurnStartStep Step) const { return Steps.IndexOfByKey(Step); }

	UFUNCTION()
	void HandleEffectTriggered(AActor *Target, const FActiveSkillEffect &Effect)
	{
		if (Target != Watched.Get())
		{
			return;
		}
		if (Effect.EffectID == OwnTurnStartEffectId)
		{
			if (!Steps.Contains(ETurnStartStep::OwnTurnStartEffect))
			{
				const ULoadoutComponent *Loadout = WatchedLoadout.Get();
				bSwitchFreeAtOwnTurnStartEffect = Loadout && Loadout->GetTurnSwitchRefusedReason().IsEmpty();
			}
			Steps.Add(ETurnStartStep::OwnTurnStartEffect);
		}
		else if (Effect.EffectID == AlwaysOnEffectId)
		{
			Steps.Add(ETurnStartStep::AlwaysOnEffect);
		}
	}

	UFUNCTION()
	void HandleEnergyChanged(int32 CurrentEP, int32 MaxEP) { Steps.Add(ETurnStartStep::TurnStartTrigger); }

	UFUNCTION()
	void HandleBuildupChanged(AActor *Target, float CurrentBuildup, float MaxBuildup, ESpellElement PendingElement, AActor *Source)
	{
		if (Target == Watched.Get())
		{
			Steps.Add(ETurnStartStep::BarDecay);
		}
	}

	UFUNCTION()
	void HandleOverloadDamage(AActor *Source, AActor *Target, float Damage)
	{
		if (Source == Watched.Get())
		{
			Steps.Add(ETurnStartStep::OverloadTick);
		}
	}

	UFUNCTION()
	void HandleActorTurnStarted(AActor *Actor, int32 TurnNumber)
	{
		if (Actor == Watched.Get())
		{
			Steps.Add(ETurnStartStep::TurnStartedBroadcast);
		}
	}

	UFUNCTION()
	void HandleActionRequested(AActor *Actor)
	{
		if (Actor == Watched.Get())
		{
			Steps.Add(ETurnStartStep::ActionRequested);
		}
	}

private:
	TWeakObjectPtr<AActor> Watched;
	TWeakObjectPtr<ULoadoutComponent> WatchedLoadout;
	int32 OwnTurnStartEffectId = INDEX_NONE;
	int32 AlwaysOnEffectId = INDEX_NONE;
};
