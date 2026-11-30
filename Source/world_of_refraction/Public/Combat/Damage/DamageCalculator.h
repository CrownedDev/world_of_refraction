
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Combat/Actions/EActionType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Damage/WoRHitKind.h"
#include "Infusion/EInfusionSourceOption.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Skills/Definitions/EScalingTier.h"
#include "DamageCalculator.generated.h"

class UCharacterData;
class USkillDataBase;
class USkillEffectManager;
class UBrokenDarknessManager;
class UCombatGridSubsystem;
namespace DamageConstants
{
	constexpr float BASE_CRIT_CHANCE = 0.05f;

	constexpr float MAX_RESISTANCE = 0.50f;
	constexpr int32 MIN_DAMAGE = 1;
	// Q-293d
	constexpr float HIT_DAMAGE_FLOOR_SHARE = 0.1f;

}

/**
 * Input data for damage calculation
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDamageCalculationInput
{
	GENERATED_BODY()

	/** Base damage before any modifiers */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	int32 BaseDamage = 0;

	/** Action category — drives damage-stat selection.
	 *  Spell → SpellDamage, Ability/Attack → RawDamage. None defaults to RawDamage branch. */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	EActionType ActionType = EActionType::None;

	/** Element type (if elemental); None = non-elemental damage instance */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	ESpellElement Element = ESpellElement::None;

	// Q-145b
	EWoRDamageType DealtTypeOverride = EWoRDamageType::None;

	FWoRHitKind GetHitKind() const { return FWoRHitKind::FromPair(Element, EPhysicalDamageType::None, DealtTypeOverride); }

	/** Can this attack critically hit? */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	bool bCanCrit = true;

	/** Was this attack infused? */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	bool bWasInfused = false;

	/** Infusion level (0-2) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	int32 InfusionLevel = 0;

	/** Per-action stat modifiers accumulated from all active sources (Reality innate/slotted/infused, Evolution slotted/infused, future buffs). */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	FActionStatModifiers ActionMods;

	/** Number of hits (for multi-hit) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	int32 HitCount = 1;

	/** Override crit chance (negative = use default) */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	float OverrideCritChance = -1.0f;

	/** Skip defense calculation? The same as IgnoreDefensePercent 100 (D-086). */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	bool bIgnoreDefense = false;

	float GuardFactor = 1.0f;

	/** The skill's Ignore Defense amount, 0-100 (D-086): Defense and positive element resistance are
	 *  cut by this share (Q-146b A). Adds to the attacker's IgnoreDefense effects, capped at 100. */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	float IgnoreDefensePercent = 0.0f;

	/** Skip resistance calculation? */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	bool bIgnoreResistance = false;

	/** Authored per-skill stat-scaling tiers (stage b2). */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	TArray<FStatScaling> StatScaling;
};

/**
 * Result of damage calculation
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDamageCalculationResult
{
	GENERATED_BODY()

	/** Final damage after all modifiers */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 FinalDamage = 0;

	/** Damage before defense/resistance */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 DamageBeforeDefense = 0;

	/** Was this a critical hit? */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	bool bWasCritical = false;

	/** HP removed by the Defense % reduction (DamageBeforeDefense − post-reduction damage). */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 DamageBlockedByDefense = 0;

	/** Element multiplier applied (weakness/resistance) */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	float ElementMultiplier = 1.0f;

	/** Status buildup to apply */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	int32 StatusBuildup = 0;

	/** Effective element of the attack; None = non-elemental */
	UPROPERTY(BlueprintReadOnly, Category = "Result")
	ESpellElement EffectiveElement = ESpellElement::None;

	// Breakdown for debugging
	UPROPERTY(BlueprintReadOnly, Category = "Result|Debug")
	float AttackerDamageMultiplier = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Result|Debug")
	float CritMultiplier = 1.0f;

	/** Defense REDUCTION fraction applied [0, 0.5] (cluster 4: was the flat-int blocked amount). */
	UPROPERTY(BlueprintReadOnly, Category = "Result|Debug")
	float DefenderFlatDefense = 0.0f;

	/** Selected infusion source - determines if weapon stats apply */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	EInfusionSourceOption SelectedSource = EInfusionSourceOption::None;
};

struct FDamageMathInputs;

/**
 * Centralized damage calculation subsystem
 * All damage should flow through this for consistency
 */
UCLASS()
class WORLD_OF_REFRACTION_API UDamageCalculator : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;

	/**
	 * Calculate damage with full input struct
	 * Most flexible - use for complex scenarios
	 */
	UFUNCTION(BlueprintCallable, Category = "Damage Calculator")
	FDamageCalculationResult CalculateDamage(
		AActor *Attacker,
		AActor *Defender,
		const FDamageCalculationInput &Input);

	FDamageMathInputs GatherDamageMathInputs(AActor *Attacker, AActor *Defender, const FDamageCalculationInput &Input) const;

	/**
	 * Calculate weapon attack damage
	 * Convenience wrapper for basic attacks
	 */
	UFUNCTION(BlueprintCallable, Category = "Damage Calculator|Attack")
	FDamageCalculationResult CalculateAttackDamage(
		AActor *Attacker,
		AActor *Target,
		USkillDataBase *Attack,
		bool bIsInfused = false);

	/**
	 * Get attacker's damage multiplier
	 * Includes Effect Damage (elemental) or Raw Damage (physical)
	 */
	UFUNCTION(BlueprintPure, Category = "Damage Calculator|Components")
	float GetAttackerDamageMultiplier(AActor *Attacker, EActionType ActionType) const;

	/**
	 * Get defender's defense REDUCTION fraction [0, 0.5] (cluster 4: flat-int -> capped %).
	 * TODO: rename to GetDefenderDefenseReduction in a Blueprint-aware pass.
	 */
	UFUNCTION(BlueprintPure, Category = "Damage Calculator|Components")
	float GetDefenderFlatDefense(AActor *Defender) const;

	// D-166
	float GetDefenderDefenseForHit(AActor *Defender, ESpellElement HitElement, bool bHitIsSpell, float *OutScopeDelta = nullptr) const;

	bool GetDefenseLayersForHit(AActor *Defender, ESpellElement HitElement, bool bHitIsSpell, float &OutAll, float &OutForHit) const;

	float GetScopedTransientDamageFactor(AActor *Attacker, bool bIsSpell, ESpellElement HitElement) const;

	// D-167
	float GetAllDamagePercent(AActor *Attacker, EActionType ActionType, ESpellElement HitElement) const;

	// D-086
	float GetIgnoreDefenseFraction(AActor *Attacker, const FDamageCalculationInput &Input) const;

	/**
	 * Get critical hit chance for attacker
	 */
	UFUNCTION(BlueprintPure, Category = "Damage Calculator|Components")
	float GetCriticalChance(AActor *Attacker) const;

	float GetCritChanceTransientFactor(AActor *Attacker) const;

	/** Get the attacker's full crit-DAMAGE multiplier (CRIT_DMG_BASE x1.25 + CritDamage stat ramp to x1.5, then BonusCritDamage gear + ModifyCritDamage transient toward x2.5, D-034). */
	UFUNCTION(BlueprintPure, Category = "Damage Calculator|Components")
	float GetCritDamageMultiplier(AActor *Attacker) const;

	/**
	 * Roll for critical hit
	 */
	UFUNCTION(BlueprintCallable, Category = "Damage Calculator|Components")
	bool RollCriticalHit(AActor *Attacker, float OverrideChance = -1.0f) const;

	// No CallInEditor — a UGameInstanceSubsystem has no Details panel, AND this takes a Result argument (it formats a calculation the caller already holds; it is not a zero-arg snapshot), so there is no live state to expose as a wor.* console command.
	UFUNCTION(BlueprintCallable, Category = "Damage Calculator|Debug")
	void DebugPrintCalculation(const FDamageCalculationResult &Result) const;

	static float GetDamageTakenFactor(float ReduceDamageTakenPercent, float IncreaseDamageTakenPercent);

private:
	UCharacterData *GetCharacterData(AActor *Actor) const;

	USkillEffectManager *GetSkillEffectManager() const;

	UBrokenDarknessManager *GetBrokenDarknessManager(AActor *Actor) const;

	// Q-164b, D-167
	// OBSOLETE multiplied path, wor.Damage.FoldAllDamage 0).
	float GetStatusEffectDamageModifier(AActor *Attacker, AActor *Defender, EActionType ActionType, ESpellElement HitElement,
									   bool bFoldAllDamage) const;

	float GetEffectiveStatForScaling(AActor *Attacker, ESubStat Stat) const;

	UCombatGridSubsystem *GetCombatGridSubsystem() const;
};