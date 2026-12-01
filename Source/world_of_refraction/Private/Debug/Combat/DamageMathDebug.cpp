
#include "Debug/Combat/DamageMathDebug.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Damage/DamageCalculator.h"
#include "Combat/Damage/DamageMath.h"
#include "Skills/Definitions/WorldStatRequirements.h"
#include "Combat/WoRFightSubsystem.h"
#include "EngineUtils.h"
#include "GAS/Abilities/WoRSkillAbilities.h"
#include "HAL/IConsoleManager.h"
#include "Skills/Definitions/SpellData.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "WoRLog.h"

namespace
{
	constexpr float DAMAGE_MATH_DEBUG_SCREEN_SECONDS = 8.0f;

	FString ExplainSkill(const UActionExecutor &Executor, const UDamageCalculator &Calculator, AActor *User, USkillDataBase &Skill,
						 const TArray<AActor *> &Foes)
	{
		FAction Action;
		if (USpellData *Spell = Cast<USpellData>(&Skill))
		{
			Action.ActionType = EActionType::Spell;
			Action.SpellData = Spell;
		}
		else
		{
			Action.ActionType = EActionType::Ability;
			Action.SkillData = &Skill;
		}
		const FActionDamagePreview Preview = Executor.PreviewActionDamage(User, Action, FActionStatModifiers());
		FString Out = FString::Printf(TEXT("  %s: skill base %d + amp %d, charge x%.2f, requirement x%.2f -> %d pre-defense, %d hit(s)\n"),
									  *Skill.Name, Preview.BaseDamage, Preview.AmpBonus, Preview.ChargeMultiplier, Preview.WeaponRequirementFactor,
									  Preview.FinalDamage, Preview.HitCount);
		if (Preview.FinalDamage <= 0 || Skill.TargetType == ETargetType::Self || Skill.TargetType == ETargetType::Ally)
		{
			return Out;
		}
		for (AActor *Foe : Foes)
		{
			const UCharacterDataComponent *FoeStats = Foe ? Foe->FindComponentByClass<UCharacterDataComponent>() : nullptr;
			if (!FoeStats || FoeStats->CurrentHP <= 0)
			{
				continue;
			}
			// as ActionExecutor's impact path: an even split per hit, the skill's scaling unless its requirement is unmet
			const int32 Hits = FMath::Max(1, Preview.HitCount);
			FDamageCalculationInput Input;
			Input.BaseDamage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Preview.FinalDamage) / Hits));
			Input.ActionType = Action.ActionType;
			Input.Element = Preview.Element;
			Input.bCanCrit = false;
			Input.IgnoreDefensePercent = Skill.IgnoreDefensePercent;
			if (!WeaponRequirement::IsUnmetFactor(Preview.WeaponRequirementFactor))
			{
				Input.StatScaling = Skill.StatScaling;
			}
			const FDamageMathInputs Inputs = Calculator.GatherDamageMathInputs(User, Foe, Input);
			const FDamageCalculationResult Result = WoRDamageMath::Compute(Inputs);
			const int32 Total = Result.FinalDamage * Hits;
			Out += FString::Printf(TEXT("    -> %s (HP %d/%d): per hit attacker x%.3f, before defense %d, defence %.3f blocks %d, final %d; x%d = %d (%.0f%% of max HP)\n"),
								   *Foe->GetName(), FoeStats->CurrentHP, FoeStats->MaxHP, Result.AttackerDamageMultiplier, Result.DamageBeforeDefense,
								   Inputs.DefenderDefense, Result.DamageBlockedByDefense, Result.FinalDamage, Hits, Total,
								   FoeStats->MaxHP > 0 ? Total * 100.0f / FoeStats->MaxHP : 0.0f);
		}
		return Out;
	}

	void ExplainFight(UWorld *World)
	{
		TActorIterator<ACombatOrchestrator> It(World);
		ACombatOrchestrator *Orchestrator = It ? *It : nullptr;
		const UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(World);
		const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
		const UDamageCalculator *Calculator = GameInstance ? GameInstance->GetSubsystem<UDamageCalculator>() : nullptr;
		if (!Orchestrator || !Executor || !Calculator || Orchestrator->GetLocalParty().IsEmpty())
		{
			UE_LOG(LogWoRCombat, Warning, TEXT("[DamageExplain] no fight running"));
			return;
		}
		FString Out = TEXT("[DamageExplain] each loadout skill against each living foe (uncharged, crit off, no guard)\n");
		for (const bool bParty : {true, false})
		{
			const TArray<AActor *> &Side = bParty ? Orchestrator->GetLocalParty() : Orchestrator->GetOpposingParty();
			const TArray<AActor *> &Foes = bParty ? Orchestrator->GetOpposingParty() : Orchestrator->GetLocalParty();
			for (AActor *User : Side)
			{
				Out += Executor->GetWeaponPartString(User) + TEXT("\n");
				for (USkillDataBase *Skill : WoRSkillAbilities::GetLoadoutSkills(User))
				{
					if (Skill)
					{
						Out += ExplainSkill(*Executor, *Calculator, User, *Skill, Foes);
					}
				}
			}
		}
		UE_LOG(LogWoRCombat, Log, TEXT("%s"), *Out);
	}

	FAutoConsoleCommandWithWorld GExplainCmd(TEXT("wor.Damage.Explain"),
											 TEXT("DEBUG (S-9): in a fight, every combatant's weapon and loadout skills against each living foe: "
												  "pre-defense damage and the hit after defence (crit off). Run again after Defend to see it."),
											 FConsoleCommandWithWorldDelegate::CreateStatic(&ExplainFight));
}

FString UDamageMathDebug::GetDamageMathString(const UObject *WorldContext, AActor *Attacker, AActor *Defender,
											  int32 BaseDamage, bool bIsSpell)
{
	const UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	const UDamageCalculator *Calculator = GameInstance ? GameInstance->GetSubsystem<UDamageCalculator>() : nullptr;
	if (!Calculator)
	{
		return TEXT("ERROR: no DamageCalculator (needs a game world)");
	}

	FDamageCalculationInput Input;
	Input.BaseDamage = BaseDamage;
	Input.ActionType = bIsSpell ? EActionType::Spell : EActionType::Ability;
	Input.bCanCrit = false;
	const FDamageMathInputs Inputs = Calculator->GatherDamageMathInputs(Attacker, Defender, Input);
	const FDamageCalculationResult Result = WoRDamageMath::Compute(Inputs);

	return FString::Printf(TEXT("[DamageMath] %s -> %s\n%sResult: before defense %d, blocked %d, final %d (attacker x%.4f)\n"),
						   Attacker ? *Attacker->GetName() : TEXT("none"), Defender ? *Defender->GetName() : TEXT("none"),
						   *WoRDamageMath::GetInputsString(Inputs), Result.DamageBeforeDefense, Result.DamageBlockedByDefense,
						   Result.FinalDamage, Result.AttackerDamageMultiplier);
}

void UDamageMathDebug::PrintDamageMath(const UObject *WorldContext, AActor *Attacker, AActor *Defender, int32 BaseDamage,
									   bool bIsSpell)
{
	const FString Output = GetDamageMathString(WorldContext, Attacker, Defender, BaseDamage, bIsSpell);
	UE_LOG(LogWoRCombat, Log, TEXT("%s"), *Output);
	if (GEngine)
	{
		TArray<FString> Lines;
		Output.ParseIntoArrayLines(Lines);
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, DAMAGE_MATH_DEBUG_SCREEN_SECONDS, FColor::Cyan,
										 Lines.Num() > 0 ? Lines.Last() : Output);
	}
}
