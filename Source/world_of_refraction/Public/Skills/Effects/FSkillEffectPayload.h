
#pragma once

#include "CoreMinimal.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Effects/ESkillEffectTiming.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/EDamageScope.h"
#include "Combat/TargetType.h"
#include "FSkillEffectPayload.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSkillEffectPayload
{
    GENERATED_BODY()

    /** What effect to apply (buff, debuff, restore, etc.) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    ESkillEffectType EffectType = ESkillEffectType::None;

    /** Element this effect is keyed to. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    ESpellElement Element = ESpellElement::None;

    /** B-064c (D-029, the deckbuilder's Ice key, Q-064c): keyed Ice. Only with a Water element (the payload's or the
     *  cast's); elsewhere ignored with a warning. A resistance buff / debuff or a Ward keyed Ice covers Ice **and**
     *  Water hits; one keyed plain Water covers Water only. Default false: existing data plays as before. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    bool bKeyedIce = false;

    /** Which hits a damage or defence boost counts for (DamageBuff / Debuff, ModifyDamageDealt, Raw / SpellDamageBuff / Debuff, DefenseBuff / Debuff, Reduce / IncreaseDamageTaken; other types ignore it). (D-166) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    EDamageScope DamageScope = EDamageScope::All;

    /** Effect strength. Buffs/debuffs: decimal percent (0.2 = 20%). Restore/drain: flat or DrainPercent. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect",
              meta = (ClampMin = "0.0"))
    float Magnitude = 0.0f;

    /** Flat value for absolute amounts (e.g. 30 = 30 HP/turn DOT). Don't set with Magnitude. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
    int32 Value = 0;

    /** Duration in turns (0 = instant effect like heal/damage). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect",
              meta = (ClampMin = "0"))
    int32 Duration = 0;

    /** Charge count — SEPARATE governor from Duration. 0 = unlimited (no charge system,
     *  existing effects untouched). >0 = the effect fires N times then is removed via its own
     *  charge-expiry path (ConsumeCharge), independent of turn-expiry. ⚠️ A charged effect MUST
     *  be bPermanent OR Duration > 0 — a duration-0 non-permanent effect takes the instant lane
     *  (never stored) so its charges would never fire. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
    int32 Charges = 0;

    /** When this effect ticks during its life (authored). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    ESkillEffectTiming ProcessTiming = ESkillEffectTiming::Persistent;

    /** Explicit "never expires" toggle — author permanent gear/aura effects by ticking THIS, not by setting Duration to 0. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    bool bPermanent = false;

    /** Opt out of fire-on-application. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
    bool bDelayFirstExecution = false;

    /** Who receives this effect. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting")
    ETargetType Target = ETargetType::Enemy;

    /** How many recipients of the Target role this payload hits. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Targeting")
    ETargetCount TargetCount = ETargetCount::Single;

    /** For drain payloads: fraction of damage dealt converted to restore (0.3 = 30%). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drain",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float DrainPercent = 0.0f;

    /** Attack-scaled value source for reactive defense effects. >0 = this payload's granted value is a FRACTION of the triggering attack's BASE energy cost (pre-efficiency inherent worth, threaded through OnDefenseResolved) — e.g. 0.05 = "gain 5% of the parried attack's cost". 0 = OFF: use the authored Value/Magnitude (default, byte-identical). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
    float AttackCostScale = 0.0f;

    // D-054, Q-267
    float GetClassifyingMagnitude() const
    {
        if (EffectType != ESkillEffectType::ModifyTurnSpeed && EffectType != ESkillEffectType::ModifyEnergyCost)
        {
            return Magnitude;
        }
        const float Size = Value != 0 ? static_cast<float>(Value) : Magnitude;
        return Target == ETargetType::Enemy ? -FMath::Abs(Size) : Size;
    }
};
