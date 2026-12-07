
#include "Combat/Boss/BossPhaseComponent.h"

#include "Character/CharacterDataComponent.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Conditions/WoRConditions.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "Reaction/ReactionTrigger.h"
#include "Combat/Mechanics/WeatherStateManager.h"
#include "Combat/TurnManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "HAL/IConsoleManager.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/EffectDefinition.h"
#include "Skills/Effects/EffectIdentity.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "WoRLog.h"

namespace BossPhaseConstants
{
	// TODO: tune.
	constexpr float STATUS_RESIST_STEP_PER_BREAK = 0.1f;
	constexpr float PERCENT_SCALE = 100.0f;
	constexpr int32 PHASE_EFFECT_SOURCE_ID_BASE = 193000;
	constexpr int32 MAX_RULE_FIRINGS_PER_EVALUATION = 64;
}

UBossPhaseComponent::UBossPhaseComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBossPhaseComponent::Setup(UBossData *Data)
{
	BossData = Data;
	Phases = Data ? Data->GetPhasesToUse() : TArray<FBossPhase>();
	ReachedPhaseCount = 0;
	OwnTurnsTaken = 0;
	StatusBreakCount = 0;
	RuleState = FBossFightState();
	AuthoredRules.Reset();
	for (const FBossRule &Rule : Data ? Data->Rules : TArray<FBossRule>())
	{
		if (Rule.When == EBossRuleWhen::StateChange)
		{
			AuthoredRules.Add(Rule);
		}
	}
	AuthoredRuleFired.Init(false, AuthoredRules.Num());
	RebuildPhaseRules();
	UnbindAll();

	if (UCharacterDataComponent *CharComp = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr)
	{
		CharComp->OnHPChanged.AddDynamic(this, &UBossPhaseComponent::HandleHPChanged);
	}
	const UGameInstance *GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(GameInstance))
	{
		TurnManager->OnTurnStarted.AddDynamic(this, &UBossPhaseComponent::HandleTurnStarted);
	}
	UE_LOG(LogWoR, Log, TEXT("[BossPhase] %s: %d phase(s) from %s"), *GetNameSafe(GetOwner()), Phases.Num(), *GetNameSafe(Data));
}

void UBossPhaseComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindAll();
	Super::EndPlay(EndPlayReason);
}

void UBossPhaseComponent::UnbindAll()
{
	if (UCharacterDataComponent *CharComp = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr)
	{
		CharComp->OnHPChanged.RemoveDynamic(this, &UBossPhaseComponent::HandleHPChanged);
	}
	const UGameInstance *GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(GameInstance))
	{
		TurnManager->OnTurnStarted.RemoveDynamic(this, &UBossPhaseComponent::HandleTurnStarted);
	}
}

void UBossPhaseComponent::HandleHPChanged(int32 /*CurrentHP*/, int32 /*MaxHP*/)
{
	EvaluatePhases();
}

void UBossPhaseComponent::HandleTurnStarted(AActor *Actor, int32 /*TurnNumber*/)
{
	if (Actor == GetOwner())
	{
		++OwnTurnsTaken;
	}
	EvaluatePhases();
}

void UBossPhaseComponent::RecordStatusBreak()
{
	++StatusBreakCount;
	UE_LOG(LogWoR, Log, TEXT("[BossPhase] %s status break %d: status resistance +%.0f%%"), *GetNameSafe(GetOwner()),
		   StatusBreakCount, GetStatusResistanceBonus() * BossPhaseConstants::PERCENT_SCALE);
	EvaluatePhases();
}

float UBossPhaseComponent::GetStatusResistanceBonus() const
{
	return StatusBreakCount * BossPhaseConstants::STATUS_RESIST_STEP_PER_BREAK;
}

int32 UBossPhaseComponent::GetAggressionSteps() const
{
	int32 Steps = 0;
	for (int32 Index = 0; Index < ReachedPhaseCount && Index < Phases.Num(); ++Index)
	{
		Steps += Phases[Index].AggressionSteps;
	}
	return Steps;
}

float UBossPhaseComponent::GetWeatherIntensity() const
{
	float Intensity = 0.0f;
	for (int32 Index = 0; Index < ReachedPhaseCount && Index < Phases.Num(); ++Index)
	{
		Intensity = FMath::Max(Intensity, Phases[Index].WeatherIntensity);
	}
	return Intensity;
}

bool UBossPhaseComponent::IsConditionMet(const FBossPhaseCondition &Condition) const
{
	const AActor *Owner = GetOwner();
	const UCharacterDataComponent *CharComp = Owner ? Owner->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	switch (Condition.Kind)
	{
	case EBossPhaseConditionKind::HPBelowPercent:
		return CharComp && CharComp->MaxHP > 0 &&
			   CharComp->CurrentHP * BossPhaseConstants::PERCENT_SCALE <= Condition.Value * CharComp->MaxHP;
	case EBossPhaseConditionKind::TurnCount:
		return OwnTurnsTaken >= Condition.Value;
	case EBossPhaseConditionKind::AbsorptionMaxed:
	{
		const UBrokenDarknessManager *BrokenDarkness = Owner ? Owner->FindComponentByClass<UBrokenDarknessManager>() : nullptr;
		return BrokenDarkness && BrokenDarkness->IsAtMaxStacks();
	}
	case EBossPhaseConditionKind::CrystalBroken:
	{
		const ULoadoutComponent *Loadout = Owner ? Owner->FindComponentByClass<ULoadoutComponent>() : nullptr;
		const FRuntimeAttachedItem *Attachment = Loadout ? Loadout->GetActiveWeaponAttachment() : nullptr;
		return Attachment && Attachment->IsBroken();
	}
	case EBossPhaseConditionKind::StatusBreaks:
		return StatusBreakCount >= Condition.Value;
	case EBossPhaseConditionKind::InfusionHits:
	default:
		return false;
	}
}

void UBossPhaseComponent::EvaluatePhases()
{
	if (bEvaluating)
	{
		return;
	}
	TGuardValue<bool> Guard(bEvaluating, true);
	const UCharacterDataComponent *CharComp = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (CharComp && (!CharComp->bIsAlive || CharComp->CurrentHP <= 0))
	{
		return;
	}
	// D-098
	for (int32 Firing = 0; Firing < BossPhaseConstants::MAX_RULE_FIRINGS_PER_EVALUATION; ++Firing)
	{
		const FWoRBossState BossState = MakeBossState();
		// Q-337b
		const FWoRFighterState BossSelf{BossState.CurrentHP, BossState.MaxHP};
		FWoRConditionContext Context;
		Context.Boss = &BossState;
		Context.Self = &BossSelf;
		const FBossRule *Fired = nullptr;
		for (int32 Index = 0; Index < AuthoredRules.Num() && !Fired; ++Index)
		{
			if (!AuthoredRuleFired[Index] && BossRules::Fires(AuthoredRules[Index], Context))
			{
				AuthoredRuleFired[Index] = true;
				Fired = &AuthoredRules[Index];
			}
		}
		for (int32 Index = 0; Index < PhaseRules.Num() && !Fired; ++Index)
		{
			if (BossRules::Fires(PhaseRules[Index], Context))
			{
				Fired = &PhaseRules[Index];
			}
		}
		if (!Fired)
		{
			return;
		}
		const FBossRule Rule = *Fired;
		if (BossRules::ApplyResults(GetOwner(), Rule, RuleState))
		{
			ReactionTriggers::ApplyBossSteps(GetOwner(), RuleState.NetSteps, /*bBeforeFight=*/false);
		}
	}
	UE_LOG(LogWoR, Warning, TEXT("[BossPhase] %s: rule firings stopped at %d in one check"), *GetNameSafe(GetOwner()),
		   BossPhaseConstants::MAX_RULE_FIRINGS_PER_EVALUATION);
}

void UBossPhaseComponent::EnterNextPhase()
{
	if (Phases.IsValidIndex(ReachedPhaseCount))
	{
		EnterPhase(ReachedPhaseCount);
	}
}

FWoRBossState UBossPhaseComponent::MakeBossState() const
{
	FWoRBossState State;
	const AActor *Owner = GetOwner();
	if (const UCharacterDataComponent *CharComp = Owner ? Owner->FindComponentByClass<UCharacterDataComponent>() : nullptr)
	{
		State.CurrentHP = CharComp->CurrentHP;
		State.MaxHP = CharComp->MaxHP;
	}
	State.TurnsTaken = OwnTurnsTaken;
	State.StatusBreaks = StatusBreakCount;
	State.PhasesReached = ReachedPhaseCount;
	const UBrokenDarknessManager *BrokenDarkness = Owner ? Owner->FindComponentByClass<UBrokenDarknessManager>() : nullptr;
	State.bAbsorptionMaxed = BrokenDarkness && BrokenDarkness->IsAtMaxStacks();
	const ULoadoutComponent *Loadout = Owner ? Owner->FindComponentByClass<ULoadoutComponent>() : nullptr;
	const FRuntimeAttachedItem *Attachment = Loadout ? Loadout->GetActiveWeaponAttachment() : nullptr;
	State.bCrystalBroken = Attachment && Attachment->IsBroken();
	return State;
}

void UBossPhaseComponent::RebuildPhaseRules()
{
	PhaseRules.Reset();
	for (int32 Index = 0; Index < Phases.Num(); ++Index)
	{
		FBossRule Rule;
		if (BossRules::MakePhaseRule(Phases[Index], Index, Rule))
		{
			PhaseRules.Add(Rule);
		}
	}
}

void UBossPhaseComponent::EnterPhase(int32 PhaseIndex)
{
	const FBossPhase Phase = Phases[PhaseIndex];
	ReachedPhaseCount = PhaseIndex + 1;
	AActor *Owner = GetOwner();
	if (WoRHitchLog::IsOn())
	{
		WoRHitchLog::Note(FString::Printf(TEXT("boss phase %s (%d added skills)"), *Phase.PhaseId.ToString(), Phase.AddedSkills.Num()));
	}

	const UGameInstance *GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (USkillEffectManager *Effects = WoRFight::Get<USkillEffectManager>(GameInstance))
	{
		const int32 SourceId = BossPhaseConstants::PHASE_EFFECT_SOURCE_ID_BASE + PhaseIndex;
		int32 EffectIndex = 0;
		for (const UEffectDefinition *Definition : Phase.PhaseEffects)
		{
			if (EffectIndex > EffectIdentity::EFFECT_ID_SUBBAND_MAX)
			{
				break;
			}
			for (const FSkillEffect &Effect : Definition ? Definition->Effects : TArray<FSkillEffect>())
			{
				if (EffectIndex > EffectIdentity::EFFECT_ID_SUBBAND_MAX)
				{
					UE_LOG(LogWoR, Warning, TEXT("[BossPhase] %s: more than %d phase effects, the rest are skipped"),
						   *Phase.PhaseId.ToString(), EffectIdentity::EFFECT_ID_SUBBAND_MAX + 1);
					break;
				}
				// TODO: payload targets (the party, allies) - phase effects go on the boss for now.
				for (FActiveSkillEffect Runtime :
					 FActiveSkillEffect::CreateAllFromSkillEffect(Phase.PhaseId.ToString(), SourceId, Effect, EffectIndex))
				{
					Runtime.bFromGear = true;
					Effects->ApplyEffect(Owner, Runtime);
				}
				++EffectIndex;
			}
		}
	}
	if (UCharacterDataComponent *CharComp = Owner ? Owner->FindComponentByClass<UCharacterDataComponent>() : nullptr)
	{
		CharComp->RecomputeMaxPools();
		if (CharComp->CurrentHP > CharComp->MaxHP)
		{
			CharComp->ServerSetHP(CharComp->MaxHP);
		}
		// S-79
		if (Phase.bChangeElement)
		{
			CharComp->SetFightElement(Phase.Element);
			UE_LOG(LogWoR, Log, TEXT("[BossPhase] %s %s: element now %s%s"), *GetNameSafe(Owner), *Phase.PhaseId.ToString(),
				   *UEnum::GetValueAsString(Phase.Element),
				   CharComp->CharacterData && CharComp->CharacterData->IsCaster() ? TEXT("") : TEXT(" (not a Caster: only its innate-source reads change)"));
		}
	}
	if (ULoadoutComponent *Loadout = Owner ? Owner->FindComponentByClass<ULoadoutComponent>() : nullptr)
	{
		for (USkillDataBase *Skill : Phase.AddedSkills)
		{
			Loadout->AddFightSkill(Skill);
		}
	}
	else if (!Phase.AddedSkills.IsEmpty())
	{
		UE_LOG(LogWoR, Warning, TEXT("[BossPhase] %s %s: no loadout, %d added skill(s) not given"), *GetNameSafe(Owner),
			   *Phase.PhaseId.ToString(), Phase.AddedSkills.Num());
	}
	UE_LOG(LogWoR, Log, TEXT("[BossPhase] %s reached phase %d/%d (%s): AI +%d, weather %.2f, dialogue %s"), *GetNameSafe(Owner),
		   ReachedPhaseCount, Phases.Num(), *Phase.PhaseId.ToString(), GetAggressionSteps(), GetWeatherIntensity(),
		   *Phase.DialogueId.ToString());

	if (UWeatherStateManager *Weather = WoRFight::Get<UWeatherStateManager>(GameInstance))
	{
		Weather->RefreshWeather();
	}
	OnBossPhaseReached.Broadcast(Owner, PhaseIndex);
}

void UBossPhaseComponent::SkipNextPhase()
{
	if (Phases.IsValidIndex(ReachedPhaseCount))
	{
		UE_LOG(LogWoR, Log, TEXT("[BossPhase] %s: phase %s skipped"), *GetNameSafe(GetOwner()), *Phases[ReachedPhaseCount].PhaseId.ToString());
		Phases.RemoveAt(ReachedPhaseCount);
		RebuildPhaseRules();
	}
}

void UBossPhaseComponent::AddPhase(const FBossPhase &Phase)
{
	Phases.Add(Phase);
	RebuildPhaseRules();
	UE_LOG(LogWoR, Log, TEXT("[BossPhase] %s: phase %s added"), *GetNameSafe(GetOwner()), *Phase.PhaseId.ToString());
}

FString UBossPhaseComponent::GetBossPhaseString() const
{
	TArray<FString> Names;
	for (int32 Index = 0; Index < Phases.Num(); ++Index)
	{
		Names.Add(FString::Printf(TEXT("%s%s"), *Phases[Index].PhaseId.ToString(), Index < ReachedPhaseCount ? TEXT(" (reached)") : TEXT("")));
	}
	FString Out = FString::Printf(TEXT("Boss %s: phase %d/%d [%s] | own turns %d | status breaks %d (resist +%.0f%%) | AI +%d | weather %.2f"),
								  *GetNameSafe(GetOwner()), ReachedPhaseCount, Phases.Num(), *FString::Join(Names, TEXT(", ")),
								  OwnTurnsTaken, StatusBreakCount, GetStatusResistanceBonus() * BossPhaseConstants::PERCENT_SCALE,
								  GetAggressionSteps(), GetWeatherIntensity());
	for (int32 Index = 0; Index < AuthoredRules.Num(); ++Index)
	{
		Out += FString::Printf(TEXT("\n  rule %s%s"), *BossRules::GetRuleString(AuthoredRules[Index]), AuthoredRuleFired[Index] ? TEXT(" (fired)") : TEXT(""));
	}
	for (const FBossRule &Rule : PhaseRules)
	{
		Out += FString::Printf(TEXT("\n  rule %s"), *BossRules::GetRuleString(Rule));
	}
	if (BossData)
	{
		for (const FBossRule &Rule : BossRules::GetRules(*BossData))
		{
			if (Rule.When != EBossRuleWhen::StateChange)
			{
				Out += FString::Printf(TEXT("\n  %s rule %s"), Rule.When == EBossRuleWhen::FightStart ? TEXT("fight-start") : TEXT("moment"),
									   *BossRules::GetRuleString(Rule));
			}
		}
	}
	return Out;
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GBossPrintCommand(
	TEXT("wor.Boss.Print"),
	TEXT("Print every boss in the fight: its phases (reached or not), turns, status breaks, AI steps, weather (B-193) and its rules (B-355b)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		int32 Bosses = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (const UBossPhaseComponent *Boss = It->FindComponentByClass<UBossPhaseComponent>())
			{
				UE_LOG(LogWoR, Display, TEXT("%s"), *Boss->GetBossPhaseString());
				++Bosses;
			}
		}
		if (Bosses == 0)
		{
			UE_LOG(LogWoR, Display, TEXT("wor.Boss.Print: no boss in this level."));
		}
	}));
#endif
