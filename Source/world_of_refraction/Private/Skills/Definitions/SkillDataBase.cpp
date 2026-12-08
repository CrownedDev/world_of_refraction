
#include "Skills/Definitions/SkillDataBase.h"
#include "Animation/AnimMontage.h"
#include "WoRLog.h"
#include "Skills/Definitions/SkillCastEntry.h"
#include "Skills/Effects/SkillTriggerUtils.h"
#include "Skills/Effects/EffectDefinition.h"
#include "Character/CharacterData.h"
#include "Combat/CombatConstants.h"
#include "Combat/Presentation/SkillSounds.h"
#include "Combat/Damage/TierGapConstants.h"

TArray<float> ResolveDamageSplit(int32 HitCount, const TArray<FDamageSplitEntry> &Split)
{
    const int32 N = FMath::Max(1, HitCount);

    TArray<float> Table;
    if (Split.Num() == 0)
    {
        Table.Init(100.0f / N, N);
        return Table;
    }

    Table.Init(0.0f, N);
    TArray<bool> bAuthored;
    bAuthored.Init(false, N);
    float AuthoredSum = 0.0f;
    int32 AuthoredCount = 0;

    for (const FDamageSplitEntry &Entry : Split)
    {
        if (Entry.HitNumber < 1 || Entry.HitNumber > N)
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[ResolveDamageSplit] HitNumber %d out of range [1,%d] — entry skipped"),
                   Entry.HitNumber, N);
            continue;
        }
        if (Entry.Percent <= 0.0f)
        {
            UE_LOG(LogTemp, Verbose,
                   TEXT("[ResolveDamageSplit] Hit %d Percent %.1f <= 0 — treated as unauthored (remainder split evenly among unassigned hits), not lost"),
                   Entry.HitNumber, Entry.Percent);
            continue;
        }
        if (bAuthored[Entry.HitNumber - 1])
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[ResolveDamageSplit] Duplicate entry for hit %d — entry skipped (first wins)"),
                   Entry.HitNumber);
            continue;
        }

        Table[Entry.HitNumber - 1] = Entry.Percent;
        bAuthored[Entry.HitNumber - 1] = true;
        AuthoredSum += Entry.Percent;
        ++AuthoredCount;
    }

    const int32 UnassignedCount = N - AuthoredCount;
    if (UnassignedCount > 0)
    {
        const float PerUnassigned = FMath::Max(0.0f, 100.0f - AuthoredSum) / UnassignedCount;
        for (int32 i = 0; i < N; ++i)
        {
            if (!bAuthored[i])
            {
                Table[i] = PerUnassigned;
            }
        }
    }

    float Total = 0.0f;
    for (const float Pct : Table)
    {
        Total += Pct;
    }
    if (!FMath::IsNearlyEqual(Total, 100.0f, 0.01f) && Total > 0.0f)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[ResolveDamageSplit] Authored split sums to %.1f%% — normalizing to 100%% (ratios preserved)"),
               Total);
        const float Scale = 100.0f / Total;
        for (float &Pct : Table)
        {
            Pct *= Scale;
        }
    }

    return Table;
}

TArray<FDefenseDifficultyTriple> ResolveImpactDifficulty(
    int32 HitCount, const TArray<FDamageSplitEntry> &Split, const FDefenseDifficultyTriple &Default)
{
    const int32 N = FMath::Max(1, HitCount);

    TArray<FDefenseDifficultyTriple> Table;
    Table.Init(Default, N);
    TArray<bool> bAuthored;
    bAuthored.Init(false, N);

    for (const FDamageSplitEntry &Entry : Split)
    {
        if (Entry.HitNumber < 1 || Entry.HitNumber > N)
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[ResolveImpactDifficulty] HitNumber %d out of range [1,%d] — entry skipped"),
                   Entry.HitNumber, N);
            continue;
        }
        if (bAuthored[Entry.HitNumber - 1])
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[ResolveImpactDifficulty] Duplicate entry for impact %d — entry skipped (first wins)"),
                   Entry.HitNumber);
            continue;
        }

        Table[Entry.HitNumber - 1] = Entry.Difficulty;
        bAuthored[Entry.HitNumber - 1] = true;
    }

    for (FDefenseDifficultyTriple &Triple : Table)
    {
        Triple.Parry = ResolveInheritedDifficulty(Triple.Parry, Default.Parry);
        Triple.Dodge = ResolveInheritedDifficulty(Triple.Dodge, Default.Dodge);
        Triple.Block = ResolveInheritedDifficulty(Triple.Block, Default.Block);
    }

    return Table;
}

TArray<FDefenseDifficultyTriple> ResolveCastDifficulty(
    const TArray<FSkillCastEntry> &CastArray, const FDefenseDifficultyTriple &Default)
{
    TArray<FDefenseDifficultyTriple> Table;
    Table.Reserve(CastArray.Num());
    for (const FSkillCastEntry &E : CastArray)
    {
        FDefenseDifficultyTriple T;
        T.Parry = ResolveInheritedDifficulty(E.Difficulty.Parry, Default.Parry);
        T.Dodge = ResolveInheritedDifficulty(E.Difficulty.Dodge, Default.Dodge);
        T.Block = ResolveInheritedDifficulty(E.Difficulty.Block, Default.Block);
        Table.Add(T);
    }
    return Table;
}

TArray<FSkillEffect> USkillDataBase::GetAllEffects() const
{
    TArray<FSkillEffect> Result;
    for (const TObjectPtr<UEffectDefinition> &Def : ReferencedEffects)
    {
        if (Def)
        {
            Result.Append(Def->Effects);
        }
    }
    return Result;
}

TArray<FGatheredEffect> USkillDataBase::GetAllEffectsGathered() const
{
    TArray<FGatheredEffect> Result;
    for (const TObjectPtr<UEffectDefinition> &Def : ReferencedEffects)
    {
        if (!Def)
        {
            continue;
        }
        const int32 DefID = static_cast<int32>(Def->GetUniqueID());
        for (int32 b = 0; b < Def->Effects.Num(); ++b)
        {
            Result.Emplace(DefID, b, Def->Effects[b], /*SourceKey*/ 0, Def->DisplayName);  // S-131
        }
    }
    return Result;
}

bool USkillDataBase::HasDrainEffect() const
{
    for (const FSkillEffect &Effect : GetAllEffects())
    {
        if (Effect.IsDrain())
        {
            return true;
        }
    }
    return false;
}

bool USkillDataBase::HasBuffEffects() const
{
    for (const FSkillEffect &Effect : GetAllEffects())
    {
        if (Effect.IsBuff())
        {
            return true;
        }
    }
    return false;
}

bool USkillDataBase::HasDebuffEffects() const
{
    for (const FSkillEffect &Effect : GetAllEffects())
    {
        if (Effect.IsDebuff())
        {
            return true;
        }
    }
    return false;
}

bool USkillDataBase::MeetsRequirements(const UCharacterData *Character) const
{
    if (!Character)
    {
        return false;
    }
    return Requirements.MeetsRequirements(Character);
}

int32 USkillDataBase::GetTotalDeficit(const UCharacterData *Character) const
{
    if (!Character)
    {
        return 0;
    }
    return Requirements.GetTotalDeficit(Character);
}

float USkillDataBase::CalculateRequirementPenalty(const UCharacterData *Character) const
{
    if (!Character)
    {
        return 0.0f;
    }
    return Requirements.CalculatePenalty(Character);
}

void USkillDataBase::GetRequirementGapPillarPercents(const UCharacterData *Character,
    float &OutMindPct, float &OutBodyPct, float &OutSpiritPct) const
{
    OutMindPct = 0.0f;
    OutBodyPct = 0.0f;
    OutSpiritPct = 0.0f;
    if (!Character)
    {
        return;
    }

    Requirements.GetRequirementGapPillarPercents(FWorldPillarLevels::FromAsset(*Character), OutMindPct, OutBodyPct,
                                                 OutSpiritPct);
}

int32 USkillDataBase::CalculateDamage(const UCharacterData *Character, bool bIsInfused) const
{
    if (!Character)
    {
        return 0;
    }

    float Damage = BaseDamage;
    return FMath::RoundToInt(Damage);
}

int32 USkillDataBase::CalculateEnergyCost(const UCharacterData *Character, bool bIsInfused) const
{
    if (!Character)
    {
        return BaseEnergyCost;
    }

    float Cost = BaseEnergyCost;
    if (bIsInfused)
    {
        Cost *= CombatConstants::INFUSION_ENERGY_MULTIPLIER;
    }
    return FMath::RoundToInt(Cost);
}

FString USkillDataBase::GetTierString() const
{
    return TierHelpers::GetTierDisplayString(Tier);
}

FString USkillDataBase::GetAttackSummary() const
{
    FString Summary;

    if (HitCount == 1)
    {
        Summary = TEXT("Single Hit");
    }
    else
    {
        Summary = FString::Printf(TEXT("%d Hits"), HitCount);
    }

    Summary += FString::Printf(TEXT(" | Buildup: %d"), StatusBuildup);
    Summary += FString::Printf(TEXT(" | Energy: %d"), BaseEnergyCost);
    Summary += FString::Printf(TEXT(" | Speed: %.2fx"), BaseAnimSpeed);

    return Summary;
}

FString USkillDataBase::GetSkillDataString() const
{
    FString Output = FString::Printf(TEXT("SKILL: %s (%s, %s)\n"), *Name, *GetName(), *GetClass()->GetName());
    Output += FString::Printf(TEXT("  Tier: %s | %s\n"), *GetTierString(), *GetAttackSummary());
    Output += FString::Printf(TEXT("  Execution: %s, range %.0f | Target: %s\n"), *UEnum::GetValueAsString(ExecutionType),
                              ExecutionRange, *UEnum::GetValueAsString(TargetType));
    Output += FString::Printf(TEXT("  Base damage: %d | Activation delay: %d | Action cost: %d\n"), BaseDamage, ActivationDelay, ActionCost);
    Output += FString::Printf(TEXT("  Montage: %s\n"), SkillMontage ? *SkillMontage->GetName() : TEXT("(none)"));
    Output += FString::Printf(TEXT("  %s\n"), *SkillSounds::GetSoundsString(this));
    return Output;
}

void USkillDataBase::PrintSkillData() const
{
    UE_LOG(LogWoR, Log, TEXT("%s"), *GetSkillDataString());
}

void USkillDataBase::PostLoad()
{
    Super::PostLoad();

    // S-84: a value saved under a retired name (ETargetType::AllEnemies) loads out of range, so the skill finds no target
    if (static_cast<uint8>(TargetType) > static_cast<uint8>(ETargetType::Anyone))
    {
        UE_LOG(LogWoR, Warning, TEXT("%s: TargetType was saved under a retired name; read as Enemy. Set it in the editor and re-save (S-84)"),
               *GetPathName());
        TargetType = ETargetType::Enemy;
    }

    if (bTargetAxisMigrated)
    {
        if (TargetType == ETargetType::Enemy)
        {
            switch (LegacyTargetType)
            {
            case ETargetType_Legacy::Self:
                TargetType = ETargetType::Self; break;
            case ETargetType_Legacy::SingleAlly:
            case ETargetType_Legacy::AllAllies:
                TargetType = ETargetType::Ally; break;
            case ETargetType_Legacy::SingleAnyone:
            case ETargetType_Legacy::Everyone:
                TargetType = ETargetType::Anyone; break;
            case ETargetType_Legacy::SingleEnemy:
            case ETargetType_Legacy::AllEnemies:
                break;
            }
            if (TargetType != ETargetType::Enemy)
            {
                UE_LOG(LogWoR, Warning, TEXT("%s: TargetType taken back from the legacy field (%s), re-save the asset to keep it (B-621)"),
                       *GetPathName(), *UEnum::GetDisplayValueAsText(TargetType).ToString());
            }
        }
        LegacyTargetType = ETargetType_Legacy::SingleEnemy;
        return;
    }

    switch (LegacyTargetType)
    {
    case ETargetType_Legacy::Self:
        TargetType = ETargetType::Self;   TargetCount = ETargetCount::Single; break;
    case ETargetType_Legacy::SingleEnemy:
        TargetType = ETargetType::Enemy;  TargetCount = ETargetCount::Single; break;
    case ETargetType_Legacy::AllEnemies:
        TargetType = ETargetType::Enemy;  TargetCount = ETargetCount::All;    break;
    case ETargetType_Legacy::SingleAlly:
        TargetType = ETargetType::Ally;   TargetCount = ETargetCount::Single; break;
    case ETargetType_Legacy::AllAllies:
        TargetType = ETargetType::Ally;   TargetCount = ETargetCount::All;    break;
    case ETargetType_Legacy::SingleAnyone:
        TargetType = ETargetType::Anyone; TargetCount = ETargetCount::Single; break;
    case ETargetType_Legacy::Everyone:
        TargetType = ETargetType::Anyone; TargetCount = ETargetCount::All;    break;
    }
    bTargetAxisMigrated = true;
}

#if WITH_EDITOR
EDataValidationResult USkillDataBase::IsDataValid(FDataValidationContext &Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    if (Name.IsEmpty())
    {
        Context.AddWarning(FText::FromString(TEXT("Skill has empty Name")));
    }

    if (BaseDamage < 0)
    {
        Context.AddError(FText::FromString(TEXT("BaseDamage cannot be negative")));
        Result = EDataValidationResult::Invalid;
    }

    if (BaseEnergyCost < 0)
    {
        Context.AddError(FText::FromString(TEXT("BaseEnergyCost cannot be negative")));
        Result = EDataValidationResult::Invalid;
    }

    // Q-170j
    if (ActionCost > ActionPipsConstants::ACTION_COST_MAX)
    {
        Context.AddError(FText::FromString(FString::Printf(TEXT("ActionCost %d is above the largest cost (%d): it plays as %d"),
                                                           ActionCost, ActionPipsConstants::ACTION_COST_MAX, ActionPipsConstants::ACTION_COST_MAX)));
        Result = EDataValidationResult::Invalid;
    }

    // Q-170h
    for (const FStatScaling &Scaling : StatScaling)
    {
        if (Scaling.Stat == ESubStat::TurnSpeed)
        {
            Context.AddWarning(FText::FromString(
                TEXT("StatScaling uses Turn Speed, which is retired with action pips (B-170): pick another stat")));
        }
    }

    return Result;
}
#endif
