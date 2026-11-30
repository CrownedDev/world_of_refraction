// WoRGameplayEffects.h
// GAS stage 3 (B-042): native GameplayEffect classes, one per effect family
// (docs/analysis/EffectsOverhaul.md §10.2). Every lasting GE is Infinite with no Period: the turn
// tracker (UWoRTurnEffectTracker) counts the holder's turns and removes it by handle, because GAS
// counts seconds. GE components are created in the constructor and added to GEComponents, the
// supported native pattern (UGameplayEffect::PostInitProperties checks it). Each class carries its
// Effect.Family.* asset tag (Q-040b). FWoREffectSpecBuilder picks the class for an effect type.
// The B-042c mirror applies them for every stored effect; B-042k gave every effect type a family.
// Debug: `showdebug abilitysystem`, UWoRTurnEffectTracker::GetDebugString.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "WoRGameplayEffects.generated.h"

class UWoRMMC_ClampedStatTerm;

enum class ESubStat : uint8;
enum class EWorldPillar : uint8;

/** Base for the native family GEs: the constructor helpers that add tag components. */
UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRGameplayEffect : public UGameplayEffect
{
	GENERATED_BODY()

protected:
	void AddAssetTag(const FGameplayTag &Tag);

	void AddGrantedTag(const FGameplayTag &Tag);
};

/** Stun (D-001): grants Status.Stun while it lasts. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Stun : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Stun();
};

/** Silenced: grants Status.Silence while it lasts. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Silence : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Silence();
};

/** Heal Block: grants Status.HealBlock while it lasts. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_HealBlock : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_HealBlock();
};

/** Any Grant*Immunity effect. The Immunity.* tag it grants is added per spec by the builder
 *  (WoRTags::EffectTypeToTag), so one class covers every immunity. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Immunity : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Immunity();
};

/** A stat buff or debuff. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatModifier : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_StatModifier();
};

/** Damage over time, the lasting half: grants Status.DOT. The tracker pays the tick spec
 *  (UWoRGE_HealthTick) at each holder turn start while it lasts (Q-044c). */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_DamageOverTime : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_DamageOverTime();
};

/** Heal over time, the lasting half; the tracker pays its tick spec like a DOT's. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_HealOverTime : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_HealOverTime();
};

/** One DOT payout: Instant, runs UWoRTickExecution (B-042n): the tick request built when the effect
 *  lands (§4.3), with the holder's element resistance read at each payout, as the enum path's tick. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_HealthTick : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_HealthTick();
};

/** One HOT payout: a HealthTick that doesn't land while the holder has Status.HealBlock, so the HOT goes dormant and resumes, as the enum path's per-tick HealBlock check does. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_HealTick : public UWoRGE_HealthTick
{
	GENERATED_BODY()

public:
	UWoRGE_HealTick();
};

// Q-042k

/** Reflect, Reflect Physical, Reflect Spell: a share of a hit sent back. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Reflect : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Reflect();
};

/** One absorber, Barrier / Shield / Ward. (D-092) */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Absorb : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Absorb();
};

/** Last Stand: the holder survives a killing blow once. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_LastStand : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_LastStand();
};

/** A rider on hits dealt or taken: Lifesteal, Absorb (to EP), Apply Burn / Chill / Stun, Retaliation. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_OnHit : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_OnHit();
};

/** Changes how the holder's attacks resolve: Guaranteed Crit, Ignore Defense, Double Hit. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_AttackModifier : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_AttackModifier();
};

/** Changes the holder's turns: Random Skill (Void broken), Skip Turn, Extra Action. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Control : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Control();
};

/** Restores, drains or deals something on its windows: energy / HP restore and drain, Heal, Self Damage, Burst, status buildup up or down. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Periodic : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Periodic();
};

/** A one-shot action held as an effect: the cleanses, Remove * Debuff, Push Back, Pull Forward. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Action : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Action();
};

/** A skill's EP cost, Instant, one Additive modifier on Energy sized by SetByCaller.Cost.Energy (minus the cost UActionExecutor::CalculateActionEnergyCost gives). (Q-043a) */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_EnergyCost : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_EnergyCost();
};

/** An infused skill's HP backlash (D-035), Instant, one Additive modifier on Health sized by SetByCaller.Cost.Health (minus the cost stored at commit). */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_HPBacklash : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_HPBacklash();
};

/** A composed stat's gear, stone and transient layers (FWoRStatLayers) as one Infinite effect of three MultiplyCompound modifiers on its attribute, each magnitude by SetByCaller.Stat.*. (Q-042p) */
UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRGE_StatSources : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	static TSubclassOf<UGameplayEffect> GetClassFor(ESubStat Stat);

	static TSubclassOf<UGameplayEffect> GetClassFor(EWorldPillar Pillar);

protected:
	void AddSourceModifiers(const FGameplayAttribute &Attribute);
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_SpellDamage : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_SpellDamage();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_RawDamage : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_RawDamage();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_ActionSpeed : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_ActionSpeed();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_SpellSpeed : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_SpellSpeed();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_StatusMultiplier : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_StatusMultiplier();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_Defense : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_Defense();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_CritDamage : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_CritDamage();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_Luck : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_Luck();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_Reflex : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_Reflex();
};

/** On the EfficiencyReduction attribute (B-042s); Efficiency derives from it (UWoRGE_DerivedEfficiency). */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_Efficiency : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_Efficiency();
};

/** Turn speed (B-042v): the turn manager's cached base, the attached stone and the net buff; gear stays at 1 (it is inside the cached base). */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_TurnSpeed : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_TurnSpeed();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_Mind : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_Mind();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_Body : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_Body();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_Spirit : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_Spirit();
};

/** General status resistance (B-042w): the capped Spirit stat, gear points and attached stones on
 *  UWoRAttributeSet_Resistance::StatusResistance (WoRResistance::GetGeneralStatusResistanceLayers); transient stays 1. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_StatSources_StatusResistance : public UWoRGE_StatSources
{
	GENERATED_BODY()

public:
	UWoRGE_StatSources_StatusResistance();
};

/** One resistance source as one Infinite effect adding (AddBase) its bucket to every damage type's resistance, each magnitude by SetByCaller keyed by the type's DamageType.* tag (WoRTags::DamageTypeToTag); the buff and boss sources add to StatusResistBonus (SetByCaller.Magnitude). (Q-042w) */
UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRGE_ResistanceSources : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	static TConstArrayView<TSubclassOf<UGameplayEffect>> GetSourceClasses();

	static bool CoversAttribute(const FGameplayAttribute &Attribute);

protected:
	UWoRGE_ResistanceSources();

	void AddTypeModifiers();
	void AddStatusResistBonusModifier();
};

/** #4 typed resistance buffs minus debuffs, and #7 ModifyStatusResist. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_ResistanceSources_Effect : public UWoRGE_ResistanceSources
{
	GENERATED_BODY()

public:
	UWoRGE_ResistanceSources_Effect();
};

/** #5 the class table. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_ResistanceSources_Class : public UWoRGE_ResistanceSources
{
	GENERATED_BODY()

public:
	UWoRGE_ResistanceSources_Class();
};

/** #6 gear rolls. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_ResistanceSources_Gear : public UWoRGE_ResistanceSources
{
	GENERATED_BODY()

public:
	UWoRGE_ResistanceSources_Gear();
};

/** #8 boss rising resistance. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_ResistanceSources_Boss : public UWoRGE_ResistanceSources
{
	GENERATED_BODY()

public:
	UWoRGE_ResistanceSources_Boss();
};

/** A max pool's layers (FWoRPoolLayers) as one Infinite effect on MaxHealth / MaxEnergy over the stat portion: the gear's flat amount added to the base (AddBase, SetByCaller.Stat.Gear), then one multiply (MultiplyCompound, SetByCaller.Stat.Stone: the stone and buff percents summed). (Q-042u) */
UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRGE_PoolSources : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	static TSubclassOf<UGameplayEffect> GetClassFor(const FGameplayAttribute &Attribute);

protected:
	void AddPoolModifiers(const FGameplayAttribute &Attribute);
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_PoolSources_MaxHealth : public UWoRGE_PoolSources
{
	GENERATED_BODY()

public:
	UWoRGE_PoolSources_MaxHealth();
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_PoolSources_MaxEnergy : public UWoRGE_PoolSources
{
	GENERATED_BODY()

public:
	UWoRGE_PoolSources_MaxEnergy();
};

/** A stat derived from other attributes, as one Infinite effect the attribute sync applies once. (Q-042s) */
UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRGE_DerivedStat : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	static TSubclassOf<UGameplayEffect> GetClassFor(const FGameplayAttribute &Attribute);

protected:
	UWoRGE_DerivedStat();

	void AddClampedTerm(const FGameplayAttribute &Target, TSubclassOf<UWoRMMC_ClampedStatTerm> Term);
};

/** Crit chance = (CRIT_CHANCE_BASE + Luck x CRIT_CHANCE_LUCK_BONUS) x the buff layer
 *  (SetByCaller.Stat.Transient, UDamageCalculator::GetCritChanceTransientFactor), clamped [0, 1] by the set. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_DerivedCritChance : public UWoRGE_DerivedStat
{
	GENERATED_BODY()

public:
	UWoRGE_DerivedCritChance();
};

/** Efficiency = 1 - EfficiencyReduction. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_DerivedEfficiency : public UWoRGE_DerivedStat
{
	GENERATED_BODY()

public:
	UWoRGE_DerivedEfficiency();
};
