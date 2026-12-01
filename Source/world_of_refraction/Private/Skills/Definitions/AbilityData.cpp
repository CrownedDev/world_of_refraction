
#include "Skills/Definitions/AbilityData.h"
#include "Character/CharacterData.h"
#include "Skills/Definitions/SupportSkillRules.h"

void UAbilityData::PostLoad()
{
    Super::PostLoad();

    if (!SkillMontage && ExecutionMontage)
    {
        SkillMontage = ExecutionMontage;
    }
}

int32 UAbilityData::CalculateDamage(UCharacterData *Character, bool bIsInfused) const
{
    if (!Character)
        return 0;

    float Damage = BaseDamage;

    return FMath::RoundToInt(Damage);
}

int32 UAbilityData::CalculateNormalDamage(UCharacterData *Character) const
{
    return CalculateDamage(Character, /*bIsInfused=*/false);
}

int32 UAbilityData::CalculateInfusedDamage(UCharacterData *Character) const
{
    return CalculateDamage(Character, /*bIsInfused=*/true);
}

int32 UAbilityData::CalculateEnergyCost(UCharacterData *Character, bool bIsInfused) const
{
    return bIsInfused ? CalculateInfusedEnergyCost(Character) : CalculateNormalEnergyCost(Character);
}

int32 UAbilityData::CalculateNormalEnergyCost(UCharacterData *Character) const
{
    if (!Character)
        return BaseEnergyCost;

    float Cost = BaseEnergyCost;

    return FMath::RoundToInt(Cost);
}

int32 UAbilityData::CalculateInfusedEnergyCost(UCharacterData *Character) const
{
    if (!Character)
        return BaseEnergyCost;

    float Cost = BaseEnergyCost;

    Cost *= CombatConstants::INFUSION_ENERGY_MULTIPLIER;

    return FMath::RoundToInt(Cost);
}

int32 UAbilityData::CalculateStatusBuildup(UCharacterData *Character) const
{
    if (!Character)
        return 0;

    return FMath::RoundToInt(SupportSkillRules::GetAuthoredStatusBuildup(this) * Character->CalculateStatusMultiplier());
}

#if WITH_EDITOR
EDataValidationResult UAbilityData::IsDataValid(FDataValidationContext &Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    if (BaseDamage > 0 && HitCount < 1)
    {
        Context.AddError(FText::FromString(TEXT("Damage abilities must have at least 1 hit")));
        Result = EDataValidationResult::Invalid;
    }

    if ((bIsAttack || BaseDamage > 0) && PhysicalDamageType == EPhysicalDamageType::None)
    {
        Context.AddError(FText::FromString(TEXT("PhysicalDamageType must be set (not None) for a basic attack or damage-dealing ability.")));
        Result = EDataValidationResult::Invalid;
    }

    const TArray<FSkillEffect> All = GetAllEffects();
    for (int32 i = 0; i < All.Num(); ++i)
    {
        const FSkillEffect &Effect = All[i];

        if (!Effect.IsValid())
        {
            Context.AddWarning(FText::FromString(
                FString::Printf(TEXT("Effect %d has no type set"), i + 1)));
        }

        bool bHasDrainPayload = false;
        for (const FSkillEffectPayload &P : Effect.Payloads)
        {
            const bool bRestore = SkillEffectClassification::IsHealthRestore(P.EffectType) ||
                                  SkillEffectClassification::IsEnergyRestore(P.EffectType);
            if (bRestore && P.DrainPercent > 0.0f)
            {
                bHasDrainPayload = true;
                break;
            }
        }
        bool bHasOnHitSource = false;
        for (const FSkillCondition &C : Effect.Conditions)
        {
            if (IsOwnerSide(C.Subject) && C.Trigger == ESkillTrigger::OnHit)
            {
                bHasOnHitSource = true;
                break;
            }
        }
        if (bHasDrainPayload && !bHasOnHitSource)
        {
            Context.AddWarning(FText::FromString(
                FString::Printf(TEXT("Effect %d has DrainPercent but condition is not OnHit"), i + 1)));
        }

        for (const FSkillEffectPayload &P : Effect.Payloads)
        {
            const bool bBuffDebuff = SkillEffectClassification::IsBuff(P.EffectType, P.Magnitude) ||
                                     SkillEffectClassification::IsDebuff(P.EffectType, P.Magnitude);
            if (bBuffDebuff && P.Duration <= 0 && !P.bPermanent)
            {
                Context.AddWarning(FText::FromString(
                    FString::Printf(TEXT("Effect %d is a buff/debuff but is neither lingering (Duration>0) nor permanent (bPermanent) — it would apply once as instant and not persist"), i + 1)));
                break;
            }
        }
    }

    if (ExecutionType == EAbilityExecutionType::Melee)
    {
        if (ExecutionRange <= 0.0f)
        {
            Context.AddWarning(FText::FromString(TEXT("Melee ability has zero or negative execution range")));
        }
    }

    if (ExecutionType == EAbilityExecutionType::Ranged)
    {
        if (CastArray.Num() > 0)
        {
            for (const FSkillCastEntry &Entry : CastArray)
            {
                if (Entry.ProjectileSpeed < 100.0f)
                {
                    Context.AddWarning(FText::FromString(TEXT("Ranged ability Cast entry has very slow projectile speed")));
                }
            }
        }
        else if (ProjectileSpeed < 100.0f)
        {
            Context.AddWarning(FText::FromString(TEXT("Ranged ability has very slow projectile speed")));
        }
    }

    if (BaseDamage == 0 && All.Num() == 0)
    {
        Context.AddWarning(FText::FromString(TEXT("Ability has no damage and no effects - is this intentional?")));
    }

    if (!SkillMontage)
    {
        Context.AddWarning(FText::FromString(TEXT("No montage assigned (SkillMontage)")));
    }

    return Result;
}
#endif
