
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Inventory/ItemTier.h"
#include "Loadout/CarriedGearState.h"
#include "BrokenDarknessManager.generated.h"

namespace BrokenDarknessConstants
{
	constexpr float STRAIN_PER_DEFICIT_POINT   = 3.2f;
	constexpr float STRAIN_THRESHOLD_PER_EP    = 2.0f;
	constexpr int32 STRAIN_INFUSION_DEFICIT_L1 = 2;
	constexpr int32 STRAIN_INFUSION_DEFICIT_L2 = 4;
	constexpr float STRAIN_POWER_FACTOR_MAX    = 3.0f;
	constexpr float STRAIN_CONTROL_FACTOR_MIN  = 0.333f;
}

class USpellData;
class UAbilityData;
class UCharacterData;
class UDefenseSystem;
class UCharacterDataComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBrokenDarknessTransformed, AActor *, Actor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnEnergyAbsorbed, AActor *, Actor, float, AmountAbsorbed, ESpellElement, AbsorbedElement);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnOverloadStateChanged, AActor *, Actor, bool, bIsOverloaded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnStacksChanged, AActor *, Actor, ESpellElement, Element, int32, NewStackCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnAlignmentChanged, AActor *, Actor, ESpellElement, OldElement, ESpellElement, NewElement);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnOverloadDamage, AActor *, Source, AActor *, Target, float, Damage);

/**
 * BrokenDarkness Manager Component
 *
 * Handles the special Caster variant that:
 * - Transforms when pushing beyond stat requirements (3% chance)
 * - Uses absorption energy (from parry/block) instead of normal regen
 * - Gains hybrid spells (Darkness + absorbed elements)
 * - Builds stacks for exponential status effect multipliers
 * - Enters overload state when energy exceeds maximum
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UBrokenDarknessManager : public UActorComponent
{
	GENERATED_BODY()

public:
	UBrokenDarknessManager();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Flip a character-created ("born") BD into BD runtime state: sets bIsFlipped and seeds the base Darkness pool. */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness")
	void InitializeBornBrokenDarkness();

	// Q-115
	FCarriedAbsorptionState SnapshotCarriedAbsorption() const;

	// Q-115
	void ApplyCarriedAbsorption(const FCarriedAbsorptionState &Carried);

	// Q-348b
	void ApplyCarriedStrain(float Strain);

	/** Is this character currently Broken Darkness (the manager's mirror of current-BD state — set by InitializeBornBrokenDarkness + TriggerTransformation). */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness")
	bool IsTransformed() const { return bIsFlipped; }

	static bool IsInBDForm(const AActor *Actor);

	/**
	 * Roll for Broken Darkness transformation. Chance is tier-keyed and
	 * infusion-multiplied:
	 *   Tier base: S=1.5%, A=1.0%, B=0.6%, C=0.3%, D=0.1%, E/F=0%
	 *   L0 = base, L1 = base × 1.5, L2 = base × 2.0
	 * Triggered (via ActionExecutor::CheckBrokenDarknessBreak) when an
	 * innate-Darkness character: casts a spell above its stat requirements;
	 * casts an L1/L2-infused spell; or uses an ability that is both above
	 * requirements and infused from a Darkness source.
	 * @param Tier The tier of the spell/ability that triggered the roll
	 * @param InfusionLevel The infusion level of the cast (0/1/2)
	 * @param TriggerReason Debug string for logging what triggered the roll
	 * @return True if transformation occurred
	 */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness|Break")
	bool RollForBreak(EItemTier Tier, int32 InfusionLevel, const FString &TriggerReason);

	/**
	 * Deterministic strain accrual (deficit model) — supersedes the RNG RollForBreak. The
	 * CALLER computes the per-cast requirement Deficit (spell: spell-req deficit + infusion
	 * bonus; ability: active-weapon-req deficit). AddStrain accrues FLAT strain points
	 * (Deficit × STRAIN_PER_DEFICIT_POINT × PowerFactor × ControlFactor) into AccruedStrain;
	 * transforms when it reaches GetBreakThreshold() (= MaxEP × STRAIN_THRESHOLD_PER_EP, so a
	 * bigger pool is a longer fuse). A luck-skip can negate the whole event. Same trigger site
	 * as RollForBreak (ActionExecutor::CheckBrokenDarknessBreak).
	 * @param Deficit       Total requirement-shortfall points for this cast (incl. any infusion bonus)
	 * @param TriggerReason Debug string for logging what triggered the accrual
	 */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness|Break")
	void AddStrain(int32 Deficit, const FString &TriggerReason);

	/** Current accrued strain in raw points (accrues toward GetBreakThreshold(), not a fixed
	 *  100), for the debug readout / UI. */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Break")
	float GetAccruedStrain() const { return AccruedStrain; }

	/**
	 * Check if spell exceeds character's stat requirements
	 * @param Spell The spell being cast
	 * @param Character The character's data
	 * @return True if any world stat is below spell requirements
	 */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Break")
	static bool DoesSpellExceedRequirements(USpellData *Spell, UCharacterData *Character);

	/**
	 * Check if ability exceeds character's stat requirements
	 * @param Ability The ability being used
	 * @param Character The character's data
	 * @return True if any world stat is below ability requirements
	 */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Break")
	static bool DoesAbilityExceedRequirements(UAbilityData *Ability, UCharacterData *Character);

	/** Debug/test hook — forces an unconditional transformation into Broken Darkness. */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness|Break")
	void ForceTransformation();

	/** Forcibly revert this character from Broken Darkness to Darkness. */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness")
	void RevertTransformation();

	/**
	 * Check if element is forbidden (Light/Void)
	 * Casting these as hybrids deals self-damage
	 */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Forbidden")
	static bool IsForbiddenElement(ESpellElement Element);

	/**
	 * Check if element can be absorbed (excludes Reality and Generic)
	 */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Forbidden")
	static bool CanAbsorbElement(ESpellElement Element);

	/**
	 * Calculate self-damage for casting forbidden element spell
	 * @param SpellBaseDamage The base damage of the spell being cast
	 * @return Self-damage amount to apply
	 */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Forbidden")
	float CalculateForbiddenCastDamage(float SpellBaseDamage) const;

	/**
	 * Process forbidden element cast - apply self-damage
	 * Call this when BD casts a Dark Light or Dark Void hybrid
	 * @param SpellElement The element of the spell being cast
	 * @param SpellBaseDamage The base damage of the spell
	 * @return True if self-damage was applied
	 */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness|Forbidden")
	bool ProcessForbiddenCast(ESpellElement SpellElement, float SpellBaseDamage);

	/** Grant absorption energy + element rotation from a non-defense source (e.g. a crystal used on a BD via ItemExecutor). */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness|Absorption")
	void GrantAbsorptionEnergy(float Amount, ESpellElement Element);

	/** Reality cleanse: drain absorption energy + revert the active pool to base Darkness (unmake the stolen element). */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness|Absorption")
	void DrainAndRevertToBase(float Amount);

	void DebugLogAbsorption(float AttackEnergyCost) const;

	/** D-295: the guard absorption multiplier for a live Mind level, 1 + 10% per level (ED-40). */
	static float GetMindAbsorptionFactor(int32 MindLevel);

	void DebugLogStrain() const;

	/** Check if currently in overload state (Energy > MaxEnergy) */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Overload")
	bool IsOverloaded() const { return bIsOverloaded; }

	/** Get current overload energy (amount over max), returns 0 if not overloaded */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Overload")
	float GetOverloadEnergy() const;

	/** Overload capacity — how far CurrentEP may exceed MaxEP before the hard
	 *  cap. Derived: MaxEP × (30% + 5% per live Spirit level, D-299), so the
	 *  overload window scales with the BD's energy pool and its Spirit. */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Overload")
	float GetOverloadCapacity() const;

	/**
	 * Process the per-turn overload tick. Three channels fire per call:
	 *  - Aura HP damage to NearbyEnemies, scaled by SpellDamage (4.2 convention).
	 *  - Self HP damage on the BD, same SpellDamage scaling.
	 *  - Coupled energy leak: a single `released` quantity drains the absorption
	 *    pool (ServerSpendEnergy) AND becomes self-status in the BD's current
	 *    alignment element (AddStatusBuildup with bSkipBaseStatAmp=true since
	 *    StatusMultiplier is already baked into `released`).
	 * `released = BaseEnergyRelease × StatusMultiplierBonus × EfficiencyMult`
	 * — only the base-stat layer of StatusMultiplier is folded in; transient
	 * skill-effect buff/debuff stays live (step 5b on the status buildup).
	 * @param StatusMultiplierBonus  Multiplier ≥ 1.0 from the BD's base StatusMultiplier stat (Spirit × points × per-point), pre-computed by the caller.
	 * @param EfficiencyMult         Cost-fraction in [1 - EFFICIENCY_MAX, 1.0] from the BD's Mind stat (lower = better efficiency = smaller leak).
	 */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness|Overload")
	void ProcessOverloadTick(const TArray<AActor *> &NearbyEnemies, float StatusMultiplierBonus, float EfficiencyMult);

	/** Get current stack count for the active alignment element */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Stacks")
	int32 GetCurrentStackCount() const { return CurrentAbsorptionStacks; }

	/** Get current alignment element */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Stacks")
	ESpellElement GetCurrentAlignment() const { return CurrentAlignmentElement; }

	/**
	 * Get stack multiplier for status effects
	 * Stack 0: 1.0x, Stack 1: 1.0x, Stack 2: 2.0x, Stack 3: 4.0x
	 */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Stacks")
	float GetStackStatusMultiplier() const;

	/** Element-gated stack multiplier for status-buildup amplification. */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Stacks")
	float GetElementStackStatusMultiplier(ESpellElement Element) const;

	/** Get maximum stacks allowed */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Stacks")
	int32 GetMaxStacks() const { return MaxAbsorptionStacks; }

	/** Check if at max stacks */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Stacks")
	bool IsAtMaxStacks() const { return CurrentAbsorptionStacks >= MaxAbsorptionStacks; }

	/** True if Element is the currently-active absorbed element — the most recent absorption (AbsorbedElements.Last()). */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Hybrid")
	bool HasAbsorbedElement(ESpellElement Element) const;

	/** The single active absorbed pool (Model B) — the most recent absorption (AbsorbedElements.Last()). */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Hybrid")
	ESpellElement GetActivePool() const
	{
		return AbsorbedElements.Num() > 0 ? AbsorbedElements.Last() : ESpellElement::Darkness;
	}

	/**
	 * Element-capability predicate shared by combat (ActionExecutor::ValidateAction)
	 * and loadout (LoadoutComponent::GetValidationErrors) validation.
	 *
	 * Broken Darkness characters can cast Darkness (the BD default element) plus
	 * any element absorbed this session. Non-BD characters can cast their innate
	 * element, or anything if their innate element is itself an any-element
	 * source (Reality / BrokenDarkness).
	 *
	 * In both cases the cast is also unlocked when the character has an equipped
	 * crystal channelling the element — ring, weapon, or primary evolution slot
	 * (ULoadoutComponent::HasEquippedSourceForElement).
	 *
	 * Returns true (castable) when the character cannot be resolved — callers
	 * must not block on missing data.
	 *
	 * @param Actor     Casting actor — used to query equipped crystals (may be null)
	 * @param CharComp  Casting character's data component (may be null)
	 * @param BDManager Character's BrokenDarknessManager (may be null)
	 * @param Element   Spell element being checked
	 */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Hybrid")
	static bool IsElementCastable(AActor *Actor,
								  UCharacterDataComponent *CharComp,
								  UBrokenDarknessManager *BDManager,
								  ESpellElement Element);

	/**
	 * Called by DefenseSystem when a defense window closes
	 * Handles absorption based on defense type and result
	 */
	UFUNCTION(BlueprintCallable, Category = "BrokenDarkness|Defense")
	void OnDefenseResolved(EDefenseType DefenseType, const FDefenseResult &DefenseResult,
						   ESpellElement AttackElement, float AttackEnergyCost, bool bPerfect);

	UPROPERTY(BlueprintAssignable, Category = "BrokenDarkness|Events")
	FOnBrokenDarknessTransformed OnTransformed;

	/** Broadcast when this character is forcibly reverted from Broken Darkness back to Darkness (RevertTransformation). */
	UPROPERTY(BlueprintAssignable, Category = "BrokenDarkness|Events")
	FOnBrokenDarknessTransformed OnReverted;

	UPROPERTY(BlueprintAssignable, Category = "BrokenDarkness|Events")
	FOnEnergyAbsorbed OnEnergyAbsorbed;

	UPROPERTY(BlueprintAssignable, Category = "BrokenDarkness|Events")
	FOnOverloadStateChanged OnOverloadStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "BrokenDarkness|Events")
	FOnStacksChanged OnStacksChanged;

	UPROPERTY(BlueprintAssignable, Category = "BrokenDarkness|Events")
	FOnAlignmentChanged OnAlignmentChanged;

	UPROPERTY(BlueprintAssignable, Category = "BrokenDarkness|Events")
	FOnOverloadDamage OnOverloadDamage;

	/** Calculate current aura range based on MaxEnergy stat investment */
	UFUNCTION(BlueprintPure, Category = "BrokenDarkness|Overload")
	float CalculateAuraRange() const;

private:

	UCharacterDataComponent *GetCharComp() const;

	float ComputeStrainForDeficit(int32 Deficit) const;

	float GetBreakThreshold() const;

	/** Bound to CharacterDataComponent::OnEPChanged. */
	UFUNCTION()
	void HandleOwnerEnergyChanged(int32 InCurrentEP, int32 InMaxEP);

	void AddAbsorptionEnergy(float Amount);

	void RecordAbsorbedElement(ESpellElement Element);

	void SeedBaseElement();

	void UpdateOverloadState();

	void EnterOverload();

	void ExitOverload();

	void ApplyDamageToActor(AActor *Target, float Damage);

	void ProcessElementAbsorption(ESpellElement Element);

	void ResetStacks();

	float CalculateAbsorptionEnergy(EDefenseType DefenseType, float AttackEnergyCost, bool bPerfect) const;

	void TriggerTransformation();

protected:

	/** Currently Broken Darkness ("flipped" — from birth nature under the switch model; for a born-BD it's true at rest, for a transformed Darkness caster it's set on the break). */
	UPROPERTY(BlueprintReadOnly, Category = "BrokenDarkness")
	bool bIsFlipped = false;

	/** Accrued Broken Darkness strain in RAW POINTS (not 0-100). */
	UPROPERTY(BlueprintReadOnly, Category = "BrokenDarkness")
	float AccruedStrain = 0.0f;

	/** Absorbed-element history this combat. */
	UPROPERTY(BlueprintReadOnly, Category = "BrokenDarkness|Elements")
	TArray<ESpellElement> AbsorbedElements;


	/** Is currently in overload state? */
	UPROPERTY(BlueprintReadOnly, Category = "BrokenDarkness|Overload")
	bool bIsOverloaded = false;

	/** Base damage per turn while overloaded (to enemies in aura) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BrokenDarkness|Overload")
	float BaseOverloadAuraDamage = 15.0f;

	/** Base self-damage per turn while overloaded */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BrokenDarkness|Overload")
	float BaseOverloadSelfDamage = 15.0f;

	/** Base energy released per turn while overloaded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BrokenDarkness|Overload")
	float BaseEnergyRelease = 15.0f;

	/** Current alignment element (determines hybrid spell element) */
	UPROPERTY(BlueprintReadOnly, Category = "BrokenDarkness|Stacks")
	ESpellElement CurrentAlignmentElement = ESpellElement::Generic;

	/** Current absorption stacks for the active element (0-3) */
	UPROPERTY(BlueprintReadOnly, Category = "BrokenDarkness|Stacks")
	int32 CurrentAbsorptionStacks = 0;

	/** Maximum absorption stacks */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BrokenDarkness|Stacks")
	int32 MaxAbsorptionStacks = 3;

	/** Consecutive absorptions of current element */
	UPROPERTY(BlueprintReadOnly, Category = "BrokenDarkness|Stacks")
	int32 ConsecutiveAbsorptions = 0;

	/** Self-damage fraction of spell base damage on a forbidden cast. Final
	 *  self-damage = SpellBaseDamage × this × caster's spell-damage multiplier
	 *  (UCharacterDataComponent::GetEvolutionModifiedSpellDamage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BrokenDarkness|Forbidden")
	float ForbiddenCastSelfDamagePercent = 0.25f;

	/** Self-status-buildup fraction of spell base damage on a forbidden cast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BrokenDarkness|Forbidden")
	float ForbiddenCastSelfBuildupPercent = 0.25f;
};
