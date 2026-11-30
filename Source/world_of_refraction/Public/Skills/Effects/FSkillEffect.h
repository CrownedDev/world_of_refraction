
#pragma once

#include "CoreMinimal.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Combat/TargetType.h"
#include "Skills/Effects/ESkillTrigger.h"
#include "Skills/Effects/SkillTriggerUtils.h"
#include "Skills/Effects/FSkillCondition.h"
#include "Skills/Effects/SkillConditionGroup.h"
#include "Skills/Effects/FSkillEffectPayload.h"
#include "WoRGameNames.h"
#include "FSkillEffect.generated.h"

/**
 * FSkillEffect
 * Defines a single effect that an ability, spell, or weapon attack can apply.
 * Skills can have multiple effects (max 5).
 *
 * Examples:
 * - Power Strike: RawDamageBuff to Self OnHit
 * - Drain Strike: EnergyRestore to Self OnHit with DrainPercent
 * - War Cry: RawDamageBuff to Ally (All) Always
 * - Intimidate: RawDamageDebuff to Enemy (Single) Always
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSkillEffect
{
    GENERATED_BODY()

    /** Optional display name for passive-style effects shown in UI. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    FString EffectName = TEXT("");

    /** Condition group: per-entry AND/OR + source/target side (FSkillCondition).
     *  Empty == Always (unconditional). The single source of truth for gating. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
    TArray<FSkillCondition> Conditions;

    /** The condition group in the one vocabulary; the checks read it (SkillConditions::GroupOf). */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Conditions")
    FSkillConditionGroup ConditionGroup;

    bool bConditionGroupMigratedOnLoad = false;

    void MigrateConditionGroup(bool bRebuild = false);

    /** Payload list: one effect may carry several payloads (FSkillEffectPayload).
     *  Each payload is one applied effect (type/value/duration/target). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    TArray<FSkillEffectPayload> Payloads;

    /** Multiple applications stack (up to MaxStacks) instead of refreshing duration.
     *  Per-effect (shared across payloads). Default false = today's behaviour. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stacking")
    bool bStackable = false;

    /** Max stacks when bStackable. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stacking",
              meta = (EditCondition = "bStackable", ClampMin = "1", ClampMax = "99"))
    int32 MaxStacks = 3;

    /** Applies at most once per combat (keyed on the stable EffectID). Re-application
     *  is rejected before stacking/refresh. Default false = today's behaviour. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stacking")
    bool bFiresOncePerMatch = false;

    /** Only one source's copy may be held (D-053, e.g. "revive once per fight"). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stacking")
    bool bDoesNotStack = false;

    FSkillEffect()
    {
    }

    bool IsValid() const
    {
        for (const FSkillEffectPayload &P : Payloads)
        {
            if (P.EffectType != ESkillEffectType::None) return true;
        }
        return false;
    }

    // Q-081
    bool IsLastingPassive() const
    {
        return Payloads.Num() > 0 &&
               !Payloads.ContainsByPredicate([](const FSkillEffectPayload &Payload) { return !Payload.bPermanent; });
    }

    bool IsBuff() const
    {
        for (const FSkillEffectPayload &P : Payloads)
        {
            if (SkillEffectClassification::IsBuff(P.EffectType, P.GetClassifyingMagnitude())) return true;
        }
        return false;
    }

    bool IsDebuff() const
    {
        for (const FSkillEffectPayload &P : Payloads)
        {
            if (SkillEffectClassification::IsDebuff(P.EffectType, P.GetClassifyingMagnitude())) return true;
        }
        return false;
    }

    bool IsRestore() const
    {
        for (const FSkillEffectPayload &P : Payloads)
        {
            if (P.EffectType == ESkillEffectType::HealthRestore ||
                P.EffectType == ESkillEffectType::EnergyRestore) return true;
        }
        return false;
    }

    bool IsDrain() const
    {
        bool bDrainPayload = false;
        for (const FSkillEffectPayload &P : Payloads)
        {
            const bool bRestore = (P.EffectType == ESkillEffectType::HealthRestore ||
                                   P.EffectType == ESkillEffectType::EnergyRestore);
            if (bRestore && P.DrainPercent > 0.0f) { bDrainPayload = true; break; }
        }
        bool bOnHitSource = false;
        for (const FSkillCondition &C : Conditions)
        {
            if (IsOwnerSide(C.Subject) && C.Trigger == ESkillTrigger::OnHit) { bOnHitSource = true; break; }
        }
        return bDrainPayload && bOnHitSource;
    }

    bool IsInstant() const
    {
        for (const FSkillEffectPayload &P : Payloads)
        {
            if (P.Duration != 0) return false;
        }
        return true;
    }

    bool IsConditional() const
    {
        return Conditions.Num() > 0;
    }

    bool HasTargetCondition() const
    {
        for (const FSkillCondition &C : Conditions)
        {
            if (IsTargetSide(C.Subject)) return true;
        }
        return false;
    }

    bool HasSecondaryCondition() const
    {
        int32 SourceConds = 0;
        for (const FSkillCondition &C : Conditions)
        {
            if (IsOwnerSide(C.Subject)) ++SourceConds;
        }
        return SourceConds >= 2;
    }

    bool IsConditionalEffect() const
    {
        for (const FSkillCondition &C : Conditions)
        {
            if (IsTargetSide(C.Subject)) return true;
            if (C.Trigger != ESkillTrigger::Always) return true;
        }
        return false;
    }

    FString GetDescription() const
    {
        FString Desc;
        if (!EffectName.IsEmpty())
        {
            Desc = EffectName + TEXT(": ");
        }

        if (Payloads.Num() == 0)
        {
            Desc += TEXT("(no payload)");
        }
        else
        {
            for (int32 i = 0; i < Payloads.Num(); ++i)
            {
                if (i > 0) Desc += TEXT(", ");
                Desc += DescribePayload(Payloads[i]);
            }
        }

        const UEnum *TriggerEnum = StaticEnum<ESkillTrigger>();
        auto RenderCond = [TriggerEnum](const FSkillCondition &C) -> FString
        {
            FString Name = TriggerEnum ? TriggerEnum->GetDisplayNameTextByValue(static_cast<int64>(C.Trigger)).ToString() : TEXT("Unknown");
            return SkillTriggerUtils::IsThresholdTrigger(C.Trigger)
                       ? FString::Printf(TEXT("%s %.0f%%"), *Name, C.Threshold)
                       : Name;
        };

        FString SourceStr;
        for (const FSkillCondition &C : Conditions)
        {
            if (IsTargetSide(C.Subject) || C.Trigger == ESkillTrigger::Always) continue;
            if (!SourceStr.IsEmpty())
            {
                SourceStr += (C.Combine == ECondCombine::And) ? TEXT(" AND ") : TEXT(" OR ");
            }
            SourceStr += RenderCond(C);
        }
        if (!SourceStr.IsEmpty())
        {
            Desc += FString::Printf(TEXT(" (%s)"), *SourceStr);
        }

        for (const FSkillCondition &C : Conditions)
        {
            if (IsOwnerSide(C.Subject)) continue;
            Desc += FString::Printf(TEXT(" [target: %s]"), *RenderCond(C));
        }

        return Desc;
    }

    FString DescribePayload(const FSkillEffectPayload &P) const
    {
        FString TypeName = WoRGameNames::GetSkillEffectTypeName(P.EffectType).ToString();

        FString S;
        const bool bRestore = (P.EffectType == ESkillEffectType::HealthRestore ||
                               P.EffectType == ESkillEffectType::EnergyRestore);
        if (bRestore && P.DrainPercent > 0.0f)
        {
            S = FString::Printf(TEXT("%.0f%% of damage as %s"), P.DrainPercent * 100.0f, *TypeName);
        }
        else if (P.Value != 0)
        {
            S = FString::Printf(TEXT("%s %d"), *TypeName, P.Value);
        }
        else if (P.Magnitude != 0.0f)
        {
            if (SkillEffectClassification::IsBuff(P.EffectType, P.Magnitude) ||
                SkillEffectClassification::IsDebuff(P.EffectType, P.Magnitude))
            {
                S = FString::Printf(TEXT("%s %.0f%%"), *TypeName, P.Magnitude * 100.0f);
            }
            else
            {
                S = FString::Printf(TEXT("%s %.0f"), *TypeName, P.Magnitude);
            }
        }
        else
        {
            S = TypeName;
        }

        if (P.Duration > 0)
        {
            S += FString::Printf(TEXT(" for %d turn%s"), P.Duration, P.Duration > 1 ? TEXT("s") : TEXT(""));
        }

        const UEnum *TargetEnum = StaticEnum<ETargetType>();
        FString TargetName = TargetEnum ? TargetEnum->GetDisplayNameTextByValue(static_cast<int64>(P.Target)).ToString() : TEXT("Unknown");
        const UEnum *CountEnum = StaticEnum<ETargetCount>();
        FString CountName = CountEnum ? CountEnum->GetDisplayNameTextByValue(static_cast<int64>(P.TargetCount)).ToString() : TEXT("?");
        S += FString::Printf(TEXT(" → %s (%s)"), *TargetName, *CountName);

        return S;
    }

    void SyncThresholdFlags()
    {
        for (FSkillCondition &C : Conditions)
        {
            C.bUsesThreshold = SkillTriggerUtils::IsThresholdTrigger(C.Trigger);
        }
    }

    void PostSerialize(const FArchive &Ar)
    {
        SyncThresholdFlags();
        if (Ar.IsLoading())
        {
            MigrateConditionGroup();
        }
    }
};

template <>
struct TStructOpsTypeTraits<FSkillEffect> : public TStructOpsTypeTraitsBase2<FSkillEffect>
{
    enum
    {
        WithPostSerialize = true,
    };
};
