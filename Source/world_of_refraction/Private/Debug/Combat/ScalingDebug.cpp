
#include "Debug/Combat/ScalingDebug.h"
#include "Combat/Damage/DamageCalculator.h"
#include "Combat/Actions/EActionType.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Combat/CombatOrchestrator.h"
#include "Loadout/LoadoutComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"

namespace
{
    FDamageCalculationInput BuildSnapshotInput(const USkillDataBase *Skill)
    {
        FDamageCalculationInput Input;
        Input.BaseDamage = Skill->BaseDamage;
        Input.ActionType = Cast<USpellData>(Skill) ? EActionType::Spell : EActionType::Ability;
        Input.Element = ESpellElement::None;
        Input.bCanCrit = false;
        Input.bIgnoreDefense = true;
        Input.bIgnoreResistance = true;
        Input.HitCount = Skill->HitCount;
        // TODO: B-326 (D-119) — no attacker levels here, so this assumes the skill's requirement is met; an unmet skill gets no StatScaling in ApplyHit and the snapshot overstates it.
        Input.StatScaling = Skill->StatScaling;
        return Input;
    }

    UDamageCalculator *ResolveDamageCalculator(const AActor *Actor)
    {
        if (!Actor || !Actor->GetWorld() || !Actor->GetWorld()->GetGameInstance())
        {
            return nullptr;
        }
        return Actor->GetWorld()->GetGameInstance()->GetSubsystem<UDamageCalculator>();
    }
}

void UScalingDebug::CompareScalingSnapshot(AActor *Attacker, AActor *Defender, const USkillDataBase *Skill)
{
    if (!Attacker || !Defender || !Skill)
    {
        UE_LOG(LogTemp, Warning, TEXT("[ScalingDebug] CompareScalingSnapshot: null attacker/defender/skill"));
        return;
    }

    UDamageCalculator *DamageCalc = ResolveDamageCalculator(Attacker);
    if (!DamageCalc)
    {
        UE_LOG(LogTemp, Warning, TEXT("[ScalingDebug] CompareScalingSnapshot: no DamageCalculator subsystem"));
        return;
    }

    const FDamageCalculationInput Input = BuildSnapshotInput(Skill);
    const FDamageCalculationResult Result = DamageCalc->CalculateDamage(Attacker, Defender, Input);

    UE_LOG(LogTemp, Display, TEXT("=== ScalingSnapshot: %s (%s) ==="),
           *Skill->Name,
           Input.ActionType == EActionType::Spell ? TEXT("Spell/SpellDamage") : TEXT("Ability/RawDamage"));
    UE_LOG(LogTemp, Display, TEXT("  StatScaling entries: %d (empty = no tier scaling)"), Skill->StatScaling.Num());
    UE_LOG(LogTemp, Display, TEXT("  BaseDamage in: %d"), Input.BaseDamage);
    UE_LOG(LogTemp, Display, TEXT("  AttackerMultiplier: %.4fx"), Result.AttackerDamageMultiplier);
    UE_LOG(LogTemp, Display, TEXT("  FINAL DAMAGE: %d"), Result.FinalDamage);
    UE_LOG(LogTemp, Display, TEXT("==============================="));
}

FString UScalingDebug::GetScalingSnapshotString(AActor *Attacker, AActor *Defender, const USkillDataBase *Skill)
{
    if (!Attacker || !Defender || !Skill)
    {
        return TEXT("(null attacker/defender/skill)");
    }

    UDamageCalculator *DamageCalc = ResolveDamageCalculator(Attacker);
    if (!DamageCalc)
    {
        return TEXT("(no DamageCalculator subsystem)");
    }

    const FDamageCalculationInput Input = BuildSnapshotInput(Skill);
    const FDamageCalculationResult Result = DamageCalc->CalculateDamage(Attacker, Defender, Input);

    return FString::Printf(TEXT("%s [%s] base %d x %.4f = %d (scaling entries %d)"),
                           *Skill->Name,
                           Input.ActionType == EActionType::Spell ? TEXT("Spell") : TEXT("Ability"),
                           Input.BaseDamage,
                           Result.AttackerDamageMultiplier,
                           Result.FinalDamage,
                           Skill->StatScaling.Num());
}

#if !UE_BUILD_SHIPPING
namespace
{
    void RunScalingSnapshotCommand(UWorld *World)
    {
        if (!World)
        {
            UE_LOG(LogTemp, Warning, TEXT("[ScalingDebug] wor.Scaling.Print: no world"));
            return;
        }

        ACombatOrchestrator *Orchestrator =
            Cast<ACombatOrchestrator>(UGameplayStatics::GetActorOfClass(World, ACombatOrchestrator::StaticClass()));
        if (!Orchestrator)
        {
            UE_LOG(LogTemp, Warning, TEXT("[ScalingDebug] wor.Scaling.Print: no CombatOrchestrator (run during a PIE combat)"));
            return;
        }

        AActor *Attacker = Orchestrator->GetCurrentActor();
        if (!Attacker)
        {
            UE_LOG(LogTemp, Warning, TEXT("[ScalingDebug] wor.Scaling.Print: no current-turn actor"));
            return;
        }

        const TArray<AActor *> Enemies = Orchestrator->GetLivingEnemies(Attacker);
        AActor *Defender = Enemies.Num() > 0 ? Enemies[0] : nullptr;
        if (!Defender)
        {
            UE_LOG(LogTemp, Warning, TEXT("[ScalingDebug] wor.Scaling.Print: no living enemy for %s"), *Attacker->GetName());
            return;
        }

        ULoadoutComponent *Loadout = Attacker->FindComponentByClass<ULoadoutComponent>();
        if (!Loadout)
        {
            UE_LOG(LogTemp, Warning, TEXT("[ScalingDebug] wor.Scaling.Print: %s has no LoadoutComponent"), *Attacker->GetName());
            return;
        }

        const TArray<UAbilityData *> Abilities = Loadout->GetAvailableAbilities();
        UE_LOG(LogTemp, Display, TEXT("[ScalingDebug] wor.Scaling.Print: %s vs %s — %d abilit%s"),
               *Attacker->GetName(), *Defender->GetName(), Abilities.Num(),
               Abilities.Num() == 1 ? TEXT("y") : TEXT("ies"));

        for (UAbilityData *Ability : Abilities)
        {
            if (Ability)
            {
                UScalingDebug::CompareScalingSnapshot(Attacker, Defender, Ability);
            }
        }
    }
}

static FAutoConsoleCommandWithWorld GScalingSnapshotCommand(
    TEXT("wor.Scaling.Print"),
    TEXT("Snapshot the attacker-side scaling (AttackerMultiplier + FinalDamage) for the current-turn actor's ")
    TEXT("available abilities vs the first living enemy. Baseline-capture for the unified-scaling-tiers arc — ")
    TEXT("run before stage b2, re-run after with empty StatScaling to verify byte-identical."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&RunScalingSnapshotCommand));
#endif
