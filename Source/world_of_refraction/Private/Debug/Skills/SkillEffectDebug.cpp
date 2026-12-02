
#include "Debug/Skills/SkillEffectDebug.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/TurnManager.h"
#include "Combat/WoRFightSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"

namespace
{
    template <typename TEnum>
    FString EnumName(TEnum Value)
    {
        const UEnum *E = StaticEnum<TEnum>();
        return E ? E->GetNameStringByValue(static_cast<int64>(Value)) : TEXT("?");
    }
}

FString SkillEffectDebug::DescribeEffect(const FSkillEffect &Effect)
{
    FString Out = TEXT("FSkillEffect:\n");

    if (!Effect.EffectName.IsEmpty())
    {
        Out += FString::Printf(TEXT("  Name=\"%s\"\n"), *Effect.EffectName);
    }

    Out += FString::Printf(TEXT("  Conditions[%d]:\n"), Effect.Conditions.Num());
    for (int32 i = 0; i < Effect.Conditions.Num(); ++i)
    {
        const FSkillCondition &C = Effect.Conditions[i];
        Out += FString::Printf(
            TEXT("    [%d] Trigger=%s Threshold=%.0f Combine=%s Subject=%s\n"),
            i, *EnumName(C.Trigger), C.Threshold, *EnumName(C.Combine),
            *EnumName(C.Subject));
    }

    Out += FString::Printf(TEXT("  Payloads[%d]:\n"), Effect.Payloads.Num());
    for (int32 i = 0; i < Effect.Payloads.Num(); ++i)
    {
        const FSkillEffectPayload &P = Effect.Payloads[i];
        Out += FString::Printf(
            TEXT("    [%d] EffectType=%s Magnitude=%.3f Value=%d Duration=%d Target=%s TargetCount=%s DrainPercent=%.2f\n"),
            i, *EnumName(P.EffectType), P.Magnitude, P.Value, P.Duration,
            *EnumName(P.Target), *EnumName(P.TargetCount), P.DrainPercent);
    }

    return Out;
}

void SkillEffectDebug::LogEffect(const FSkillEffect &Effect)
{
    UE_LOG(LogTemp, Display, TEXT("%s"), *DescribeEffect(Effect));
}

#if !UE_BUILD_SHIPPING
namespace
{
    constexpr float DEBUG_APPLY_EFFECT_VALUE = 10.0f;
    constexpr int32 DEBUG_APPLY_EFFECT_TURNS = 3;
    constexpr int32 DEBUG_APPLY_EFFECT_ID_BASE = 990000;  // debug range; identity also keys on the source (D-053), so a real effect's copy isn't touched

    // S-30: put one effect kind on a fighter so the editor can screenshot its badge; testing only
    FAutoConsoleCommandWithWorldAndArgs GApplyEffectCmd(
        TEXT("wor.Debug.ApplyEffect"),
        TEXT("DEBUG (S-30 badges): wor.Debug.ApplyEffect <Kind> [target name] puts a 3-turn effect of that ESkillEffectType (e.g. DOT, SpeedDebuff, MindBuff) ")
            TEXT("on a fighter in the current fight (default the acting one; else its character or actor name, or 'enemy' for the first enemy), through USkillEffectManager::ApplyEffect. Testing only."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
        {
            const UEnum *Kinds = StaticEnum<ESkillEffectType>();
            int64 Kind = Args.IsEmpty() ? INDEX_NONE : Kinds->GetValueByNameString(Args[0]);
            Kind = Kind != INDEX_NONE || Args.IsEmpty() ? Kind : Kinds->GetValueByNameString(TEXT("ESkillEffectType::") + Args[0]);
            if (Kind == INDEX_NONE || Kind == static_cast<int64>(ESkillEffectType::None))
            {
                UE_LOG(LogTemp, Warning, TEXT("[SkillEffectDebug] Usage: wor.Debug.ApplyEffect <Kind> [target name]; '%s' is not an ESkillEffectType."),
                       Args.IsEmpty() ? TEXT("") : *Args[0]);
                return;
            }
            USkillEffectManager *Effects = WoRFight::Get<USkillEffectManager>(World);
            UTurnManager *Turns = WoRFight::Get<UTurnManager>(World);
            if (!Effects || !Turns)
            {
                UE_LOG(LogTemp, Warning, TEXT("[SkillEffectDebug] wor.Debug.ApplyEffect: no fight on."));
                return;
            }
            const FString Name = Args.Num() > 1 ? FString::Join(TArray<FString>(Args.GetData() + 1, Args.Num() - 1), TEXT(" ")) : FString();
            AActor *Target = Name.IsEmpty() ? Turns->GetCurrentActor() : nullptr;
            // 5b PIE: "enemy" is the opposing team's first fighter; else a fighter's character name or its actor name
            if (Name.Equals(TEXT("enemy"), ESearchCase::IgnoreCase))
            {
                const TArray<AActor *> Enemies = Turns->GetTeamMembers(TurnManagerTeams::OPPOSING_TEAM_INDEX);
                Target = Enemies.IsEmpty() ? nullptr : Enemies[0];
            }
            for (int32 Team : {TurnManagerTeams::LOCAL_TEAM_INDEX, TurnManagerTeams::OPPOSING_TEAM_INDEX})
            {
                for (AActor *Fighter : Target || Name.IsEmpty() ? TArray<AActor *>() : Turns->GetTeamMembers(Team))
                {
                    const UCharacterDataComponent *Data = Fighter ? Fighter->FindComponentByClass<UCharacterDataComponent>() : nullptr;
                    const bool bNamed = Data && Data->CharacterData && Data->CharacterData->Name.Equals(Name, ESearchCase::IgnoreCase);
                    Target = Target ? Target : bNamed || (Fighter && Fighter->GetName().Equals(Name, ESearchCase::IgnoreCase)) ? Fighter : nullptr;
                }
            }
            if (!Target)
            {
                UE_LOG(LogTemp, Warning, TEXT("[SkillEffectDebug] wor.Debug.ApplyEffect: no fighter '%s' here."), *Name);
                return;
            }
            FActiveSkillEffect Effect;
            // 5b PIE: each kind its own identity, so a second kind is added, not a refresh of the first (FindEffectByIdentity)
            Effect.EffectID = DEBUG_APPLY_EFFECT_ID_BASE + static_cast<int32>(Kind);
            Effect.EffectName = Kinds->GetNameStringByValue(Kind);
            Effect.EffectType = static_cast<ESkillEffectType>(Kind);
            Effect.EffectValue = DEBUG_APPLY_EFFECT_VALUE;
            Effect.RemainingTurns = DEBUG_APPLY_EFFECT_TURNS;
            Effect.InitialDuration = DEBUG_APPLY_EFFECT_TURNS;
            const EEffectApplicationResult Result = Effects->ApplyEffect(Target, Effect, nullptr, TEXT("wor.Debug.ApplyEffect"));
            UE_LOG(LogTemp, Display, TEXT("[SkillEffectDebug] wor.Debug.ApplyEffect: %s on %s: %s"), *Effect.EffectName, *Target->GetName(), *EnumName(Result));
        }));
}
#endif
