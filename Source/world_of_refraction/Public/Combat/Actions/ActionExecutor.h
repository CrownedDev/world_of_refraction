// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/WoRFightSubsystem.h"
#include "Combat/Actions/ActionStructs.h"
#include "Combat/Actions/EActionType.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Character/ECharacterClass.h"
#include "Infusion/InfusionConstants.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Damage/DamageCalculator.h"
#include "Combat/Projectile/SkillProjectile.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Infusion/EInfusionSourceOption.h"
#include "Infusion/EInfusionMode.h"
#include "Combat/Actions/EAbilityExecutionType.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Infusion/InfusionCostHelper.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Inventory/ItemTier.h"
#include "Combat/CombatNotify.h"
#include "Skills/Definitions/SkillVFXEntry.h"
#include "Skills/Definitions/SkillCastEntry.h"
#include "ActionExecutor.generated.h"

class UCharacterDataComponent;
class ULoadoutComponent;
class URingData;
class UCharacterData;
class USkillEffectManager;
class USkillDataBase;
class USpellData;
class UAbilityData;
class UEvolutionItemData;
class UItemExecutor;
class UDefenseSystem;
class UBrokenDarknessManager;
struct FHybridSpellColorData;
struct FDefenseResult;
struct FActionExecutionContext;
struct FPendingDefenseContext;
struct FWeaponInventoryEntry;
class UCombatAnimInstance;
class USkillDataBase;
class UMotionWarpingComponent;

/** B-043e (Q-043e): which flightless spell resolution an FWoRSpellResolve is. */
enum class EWoRSpellResolveKind : uint8
{
	AOE,	 // SpawnAOEEffect: one defender's area hit, at the Cast notify
	Instant, // ResolveInstantSpell: one defender's instant hit, at the Cast notify
	Support	 // SpawnSupportSpellEffect: a support (self / ally) cast's effect on all its targets
};

/** B-043e (Q-043e): one AOE / Instant / Support resolution, as the executor's dispatch made it. The executor routes
 *  it to the caster's running skill ability as Event.Combat.SpellResolve.AOE / .Instant / .Support, else resolves it
 *  itself; either way UActionExecutor::ResolveRoutedSpell resolves it, once. Lives only for the synchronous route
 *  (the event is handled inside it, no GC between), so the raw pointers never outlive the dispatch that made them. */
struct FWoRSpellResolve
{
	EWoRSpellResolveKind Kind = EWoRSpellResolveKind::AOE;
	AActor *Caster = nullptr;
	/** AOE / Instant: the defender. */
	AActor *Target = nullptr;
	/** Support: every target. */
	TArray<AActor *> Targets;
	USkillDataBase *Skill = nullptr;
	ESpellElement Element = ESpellElement::None;
	float ImpactRadius = 0.0f;
	float VisualScale = 0.0f;
	int32 Damage = 0;
	bool bIsBrokenDarkness = false;
	/** The cast entry (DispatchSpellCast), or null on the loose-field path (SpawnSpellDelivery). */
	const FSkillCastEntry *Entry = nullptr;
	int32 CastEntryIndex = INDEX_NONE;

	/** The event's Target: the defender, or a support cast's first target (null when it has none). */
	AActor *GetEventTarget() const
	{
		if (Kind != EWoRSpellResolveKind::Support)
		{
			return Target;
		}
		return Targets.Num() > 0 ? Targets[0] : nullptr;
	}
};

// ========================================
// MONTAGE CHAIN
// ========================================

/** Leg of the explicit execution montage chain (Option B):
 *  [Ritual] → Skill → [Return] → Done. None = no chain active. Internal
 *  runner state, not Blueprint-exposed. */
enum class EMontagePhase : uint8
{
	None,
	Ritual,
	Approach,  // S-115
	Skill,
	Return,
	Done
};

// ========================================
// DELEGATES
// ========================================

/** B-307 (D-110, CL-24): everything an infusion source gives, from one resolver (UActionExecutor::ResolveInfusionSource). */
struct FInfusionSourceView
{
	/** The crystal or evolution the source channels (a copy; empty for Raw / Innate / none). */
	FRuntimeAttachedItem Attached;
	/** The element pushed: None when the attachment is missing or broken, on every path (CL-24). */
	ESpellElement Element = ESpellElement::None;
	/** How the infused action splits its charge bonus. */
	EInfusionMode Mode = EInfusionMode::Balanced;
	/** The source can be chosen right now (a broken adapter crystal can't, Q-163 = B). */
	bool bUsable = false;
};

/** Broadcast when action execution starts (for animations/VFX) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnActionStarted, AActor *, Executor, const FAction &, Action, int32, EnergyCost);

/** Broadcast when action execution completes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActionCompleted, AActor *, Executor, const FActionResult &, Result);

/** Broadcast when damage is dealt (for floating numbers, hit effects) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnDamageDealt, AActor *, Attacker, AActor *, Target, int32, Damage, bool, bCritical);

/** OnDamageDealt plus the hit's element (B-064), so damage numbers can tint by element. Fires right
 *  after OnDamageDealt for the same hit; None = non-elemental. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FOnElementDamageDealt, AActor *, Attacker, AActor *, Target, int32, Damage,
											  bool, bCritical, ESpellElement, Element);

/** Broadcast when healing is done */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnHealingDone, AActor *, Healer, AActor *, Target, int32, Amount);

/** Broadcast when a target dies from action */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTargetKilled, AActor *, Killer, AActor *, Victim);

/** Broadcast when a skill with ActivationDelay > 0 ARMS instead of executing
 *  (D8). The orchestrator registers the deferred activation; firing is 8c. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnActionDeferredArmed, AActor *, Caster, const FAction &, Action, int32, DelayTurns);

/** Broadcast at each melee impact frame (Impact-family Combat Notify). ImpactIndex is
 *  the per-impact ordinal (0..HitCount-1). Stage 0: fires into the void (logged);
 *  Stage 2's per-impact resolver binds this. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnImpactFrame, AActor *, Executor, int32, ImpactIndex);

/** B-371: a skill's projectile has just launched (the camera's Cast shot can follow it). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnProjectileLaunched, AActor *, Caster, AActor *, Projectile);

/** B-600d: a skill's return leg has started (its ReturnMontage: the attacker heads home). B-600e: Home is where it
 *  lands (its grid slot; its own spot when it returns in place). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReturnStarted, AActor *, Actor, FVector, Home);

/** Callback for async action completion */
DECLARE_DELEGATE_OneParam(FOnActionComplete, const FActionResult &);

/** A spell's or ability's damage before the target's defense (UActionExecutor::PreviewActionDamage):
 *  what execution sends into the defense window and the AI estimate feeds the damage calculator. */
struct FActionDamagePreview
{
	/** Attacker-side base from the skill asset. */
	int32 BaseDamage = 0;
	/** B-382 (Q-164b): the user's Amp total for the action's resolved element, added to BaseDamage before the
	 *  charge multiplier (once per action). */
	int32 AmpBonus = 0;
	/** Charge (infusion level) damage multiplier applied to BaseDamage + AmpBonus. */
	float ChargeMultiplier = 1.0f;
	/** Weapon requirement factor (B-162): 1.0 for spells, unarmed, or a met requirement. */
	float WeaponRequirementFactor = 1.0f;
	/** (BaseDamage + AmpBonus) x charge x tier-gap x tier-power x skill requirement, plus the weapon part, each step
	 *  rounded as execution does. */
	int32 FinalDamage = 0;
	/** The element the hit carries (a Generic spell resolved to its source; infused abilities carry
	 *  the user's innate element; never Generic). */
	ESpellElement Element = ESpellElement::None;
	int32 HitCount = 1;
};

/** B-592b: an action's cost before it commits (UActionExecutor::PreviewActionCost), for the target step's HP ghost. */
struct FInfusionCostPreview
{
	/** The EP the action spends (CalculateActionEnergyCost). */
	int32 EP = 0;
	/** The L2 HP backlash summed over the picked and stacked sources, as ApplyCommitCosts defers it. */
	int32 HP = 0;
	/** The HP backlash would take the caster to 0 HP. */
	bool bWouldKill = false;
};

/**
 * UActionExecutor
 *
 * Per-fight world subsystem (B-336) that handles all combat action execution.
 * Validates actions, calculates damage/effects, applies results.
 *
 * Usage:
 *   UActionExecutor* Executor = WoRFight::Get<UActionExecutor>(this);
 *   FActionValidationResult Validation = Executor->ValidateAction(Actor, Action);
 *   if (Validation.bIsValid)
 *       FActionResult Result = Executor->ExecuteAction(Actor, Action);
 *
 * Integrations:
 *   - SkillEffectManager: Apply status effects, check stun/silence
 *   - CharacterDataComponent: HP/EP changes
 *   - Data Assets: SpellData, AbilityData, etc.
 */
UCLASS()
class WORLD_OF_REFRACTION_API UActionExecutor : public UWoRFightSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	// ========================================
	// VALIDATION
	// ========================================

	/** Validate if an action can be executed */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Validation")
	FActionValidationResult ValidateAction(AActor *Actor, const FAction &Action) const;

	/** Calculate action's energy cost (including infusion multipliers) */
	UFUNCTION(BlueprintPure, Category = "Action Executor|Validation")
	int32 CalculateActionEnergyCost(AActor *Actor, const FAction &Action) const;

	/** B-592b: what Action would cost Actor if committed now (EP spend, the L2 HP backlash summed over the picked and
	 *  stacked sources), with no side effects: no wear, no spend, no context change. Same helpers as ApplyCommitCosts. */
	FInfusionCostPreview PreviewActionCost(AActor *Actor, const FAction &Action) const;

	/** Check if actor can perform any action (not stunned/dead) */
	UFUNCTION(BlueprintPure, Category = "Action Executor|Validation")
	bool CanActorAct(AActor *Actor) const;

	/** D-001: a stunned actor may only Defend or use its loadout's current basic attack
	 *  (CurrentAttack = ULoadoutComponent::GetCurrentAttack), un-infused (D-023 A). Spells,
	 *  abilities, items, infused attacks, weapon switch and flee are blocked. Pure, so the
	 *  rule is testable without a loadout. */
	static bool IsActionAllowedWhileStunned(const FAction &Action, const USkillDataBase *CurrentAttack);

	/** OBSOLETE (B-148): Silenced no longer blocks spells; it seals EP (D-038). Use GetSpendableEP. */
	UFUNCTION(BlueprintPure, Category = "Action Executor|Validation")
	bool CanActorCastSpells(AActor *Actor) const;

	/** EP the actor can spend now (current EP minus what Silenced seals, D-038). */
	UFUNCTION(BlueprintPure, Category = "Action Executor|Validation")
	int32 GetSpendableEP(AActor *Actor) const;

	// ========================================
	// EXECUTION - MAIN ENTRY POINTS
	// ========================================

	void ExecuteActionAsync(AActor *Actor, const FAction &Action, FOnActionComplete OnComplete);
	/** Execute a combat action synchronously */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Execute")
	FActionResult ExecuteAction(AActor *Actor, const FAction &Action);

	// ========================================
	// INFUSION SYSTEM
	// ========================================

	/** Spell infusion size multiplier — 1.0 / 1.5 / 2.0 for infusion L0 / L1 / L2. */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Infusion")
	static float GetSpellInfusionSizeMultiplier(int32 InfusionLevel);

	/** OBSOLETE (B-334, D-126; delete in the D-124 sweep): the old spell charge tax, 1.0 / 1.5 / 2.0 for L0 / L1 / L2.
	 *  No C++ caller; the cost reads InfusionConstants::ChargeLevelCostMultiplier (Blueprint check before deleting). */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Infusion")
	static float GetSpellInfusionCostMultiplier(int32 InfusionLevel);

	/** Get available infusion sources for character based on class and loadout */
	UFUNCTION(BlueprintPure, Category = "Action Executor|Infusion")
	TArray<EInfusionSourceOption> GetAvailableInfusionSources(AActor *Actor) const;

	/** The allowed infusion source(s) for a SPELL, by its origin (1:1 via ResolveSpellSource),
	 *  with the BD/Reality exception that any spell may ALSO use Innate (their own element; B-435b, it was the
	 *  Evolution origin only). The origin comes first. Single source of
	 *  truth for the spell origin->source binding (consumed by the AI and, later, validation).
	 *  SPELL-only — abilities are not origin-bound. Item-origin / null / unresolvable -> empty
	 *  (not infusable). Plain C++ (not BlueprintPure): a rule helper for AI + validation. */
	TArray<EInfusionSourceOption> GetAllowedInfusionSourcesForSpell(AActor *Actor, const USpellData *Spell) const;

	/** Get element for selected source option (B-307: ResolveInfusionSource's element) */
	UFUNCTION(BlueprintPure, Category = "Action Executor|Infusion")
	ESpellElement GetElementForSourceOption(AActor *Actor, EInfusionSourceOption Option) const;

	/** D-271 (B-593): Action is an Ice infusion that takes: bIceInfusion, infused (level 1+), resolving to Water. */
	static bool IsIceInfusion(const FAction &Action, ESpellElement Element);

	/** What Action's hits deal instead of Element's own type: Ice for a spell marked Deals Ice cast as Water (B-064a)
	 *  or for an Ice infusion (B-593); None otherwise. Every hit-kind reader goes through this. */
	static EWoRDamageType GetActionDealtTypeOverride(const FAction &Action, ESpellElement Element);

	/** D-271: an Ice infusion's cost factor (EP, the HP basis and crystal wear), ICE_INFUSION_COST_MULTIPLIER; x1 on a
	 *  spell marked Deals Ice, on a spell with no damage and no status buildup (B-593b), or when Action is no Ice
	 *  infusion. */
	static float GetIceInfusionCostMultiplier(const FAction &Action, ESpellElement Element);

	/** The element Action's infused hit resolves to: a spell's cast element (Generic resolved, a BD / Reality caster's
	 *  Innate override, B-435b), else the selected source's element. The cost reads it so cost and hit agree (B-593). */
	ESpellElement GetActionHitElement(AActor *User, const FAction &Action) const;

	/** B-307: the one infusion-source resolver. The adapter options (ActiveRing / PrimaryRing) both mean "the adapter
	 *  in use" (GetActiveSlot); WeaponCrystal the weapon in hand; Evolution the primary seat. The element, mode,
	 *  attachment readers read it, and availability for the adapter and the weapon, so the broken rule is stated once. */
	FInfusionSourceView ResolveInfusionSource(AActor *Actor, EInfusionSourceOption Option) const;

	/** B-435 (D-174, ED-51): every source an infused ability or attack uses: the picked source first, then each other
	 *  available source of the character's that shares its element (a Generic source counts as the character's innate
	 *  element, none when that is Generic too; a broken source has no element, CL-24, so it never counts). Empty when
	 *  the action is uninfused or its source pushes no element (None / Raw). B-435b (Q-435 B, Q-435b): an infused spell
	 *  stacks on its cast element, the origin first (or Innate when a BD / Reality caster picked their own element); a
	 *  non-elemental spell doesn't. While the action executes, the stack resolved at commit is returned (FActionExecutionContext). The count
	 *  drives the buildup bonus and the battle UI's element xN. */
	TArray<EInfusionSourceOption> GetSameElementInfusionSources(AActor *Actor, const FAction &Action) const;

	/** B-435: how many sources an infused action (ability, attack or, B-435b, spell) uses; 0 when uninfused. */
	UFUNCTION(BlueprintPure, Category = "Action Executor|Infusion")
	int32 GetSameElementSourceCount(AActor *Actor, const FAction &Action) const;

	/** B-435: how many of the action's sources pay the L2 HP backlash (Raw, Innate on a spell, Evolution), the picked
	 *  one and every stacked one; for the AI's lethal check (each pays the same HP, ApplyCommitCosts sums them). */
	int32 CountHPPayingInfusionSources(AActor *Actor, const FAction &Action) const;

	/** B-435 debug: the action's same-element stack, e.g. "Fire x2: Innate, WeaponCrystal (buildup x1.25)". */
	FString GetSameElementStackString(AActor *Actor, const FAction &Action) const;

	/**
	 *  Resolve a spell's effective CAST element (Cluster 3 — the Generic-inherit step).
	 *  - Non-Generic spells (incl. None) pass through unchanged — only Generic is polymorphic.
	 *  - A Generic spell adopts the element of the SOURCE/POOL it is slotted into:
	 *      * Broken Darkness: the spell's pool element — Darkness if in InnateSpells,
	 *        else the matching BDSpellPools entry's Element (a dedicated walk, because
	 *        ResolveSpellSource collapses every BD pool to Innate and loses the pool).
	 *      * Otherwise: the spell's ORIGIN (innate / ring / weapon / evolution) via
	 *        ResolveSpellSource -> GetElementForSourceOption. A Reality source yields
	 *        Reality here (valid — Reality is NOT rejected by the resolver).
	 *  - Unresolvable (no source found, or the origin carries no element) -> None + warning.
	 *  The source is the spell's ORIGIN (where it is slotted), derived via
	 *  ResolveSpellSource — NOT a player infusion pick (Action.SelectedSource), so no
	 *  explicit infusion selection is needed to resolve a slotted Generic spell.
	 *  Pure read-only rule helper. NOT yet wired into the cast path — Cluster 3c
	 *  substitutes this at the cast boundary (and feeds the display-name prefix).
	 */
	ESpellElement ResolveSpellCastElement(AActor *Caster, const USpellData *Spell, ESpellElement PickedBDPool = ESpellElement::None) const;

	// ==================== MOVEMENT ====================
	/** Set arena center for movement calculations */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Movement")
	void SetArenaCenter(const FVector &ArenaCenter) { CachedArenaCenter = ArenaCenter; }

	/** The battle's arena center (grid world positions are laid out around it). */
	const FVector &GetArenaCenter() const { return CachedArenaCenter; }

	// ========================================
	// EXECUTION - SPECIFIC ACTIONS
	// ========================================

	/** Default projectile class to spawn (set to BP_Projectile1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell Delivery")
	TSubclassOf<ASkillProjectile> DefaultProjectileClass;

	/** Execute an item */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Execute")
	FActionResult ExecuteItem(
		AActor *User,
		FCrystalId Id,
		const TArray<AActor *> &Targets);

	/** Execute defend action */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Execute")
	FActionResult ExecuteDefend(AActor *Defender);

	// ========================================
	// COMMIT-TIME COST APPLICATION
	// ========================================

	/**
	 * Apply costs based on the action's infusion source.
	 * Called early in ExecuteAction / ExecuteActionAsync, after validation but
	 * before the action actually fires. Source routing:
	 *   None / Item       → no cost
	 *   Raw / Innate      → HP cost via UInfusionCostHelper
	 *   ActiveRing/Secondary → ring crystal wear
	 *   WeaponCrystal     → TODO Phase 4d
	 *   Evolution         → TODO Phase 6 (HP + self-status)
	 *
	 * Mutates actor state directly (HP, crystal durability). Does not return
	 * success/failure — costs always apply. Modal warnings (Phase 5) intercept
	 * before ExecuteAction is called, not here.
	 */
	void ApplyCommitCosts(AActor *Actor, const FAction &Action);

	/** B-245 (DRY audit A3): a ring source's durability wear on the ring's slotted crystal, by the action's
	 *  own tier (ResolveActionTier, Q-245). Nothing when the ring holds no attachment. */
	void ApplyCrystalWearOn(AActor *Actor, URingData *Ring, const FAction &Action, int32 Level);

	/** Deduct the deferred infusion HP cost stashed at commit
	 *  (FActionExecutionContext::PendingInfusionHPCost). Called from
	 *  FinalizeAsyncAction, AFTER the infused effect resolves. No clamp — a
	 *  lethal cost routes through ServerTakeDamage -> CheckDeath -> OnDied. */
	void ApplyPendingInfusionHPCost(AActor *Actor);

	/** B-357d (D-147, Q-357b A): an action charged to L2 gets the lasting passives of the gear evolutions in the items
	 *  that power it (ULoadoutComponent::GetGearEvolutionPassivesForAction), put on Actor through the gear-swap path
	 *  (USkillEffectManager::SwapEquipmentEffects, both effect paths). Returns what went on, for TakeOff. */
	TArray<FGatheredEffect> PutOnGearEvolutionPassives(AActor *Actor, const FAction &Action);

	/** B-357d: takes Passives (PutOnGearEvolutionPassives' list) off Actor when the action is done. */
	void TakeOffGearEvolutionPassives(AActor *Actor, const TArray<FGatheredEffect> &Passives);

	/** Compute the full per-action stat modifier accumulator for an action.
	 *  Walks Reality innate, Reality slotted, Reality infused, Evolution slotted,
	 *  and Evolution-infused (stub). Returns a populated FActionStatModifiers. */
	FActionStatModifiers ComputeActionStatModifiers(const FAction &Action, AActor *Actor) const;

	// ========================================
	// POST-CAST PROCESSING
	// ========================================

	/**
	 * Process post-cast logic based on spell source.
	 * Phase 4c: Ring crystal wear MOVED to ApplyCommitCosts (commit-time).
	 * This function now handles only post-success consumption (e.g. Item).
	 */
	void ProcessPostCastBySource(AActor *Caster, USpellData *Spell, ESpellSource Source, int32 InfusionLevel);

	// ========================================
	// DAMAGE APPLICATION
	// ========================================

	/**
	 * Apply a damage-only hit to target: a thin wrapper over ApplyHit (B-032), so it gets the same
	 * damage maths, absorb, reflect and DoubleHit (no status buildup). Blueprint and test entry point.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Damage")
	FCombatHitResult ApplyDamage(
		AActor *Attacker,
		AActor *Target,
		int32 BaseDamage,
		ESpellElement Element,
		bool bCanCrit);

	/** Apply damage with defaults (no element, can crit) */
	FCombatHitResult ApplyDamage(
		AActor *Attacker,
		AActor *Target,
		int32 BaseDamage)
	{
		return ApplyDamage(Attacker, Target, BaseDamage, ESpellElement::None, true);
	}

	/**
	 * ApplyHit — unified single-hit applicator. Phase A of the ApplyHit
	 * consolidation; see docs/analysis/Codebase_Analysis_Pass2_ApplyConsolidation.md
	 * Section 8 for the migration plan.
	 *
	 * Status: production applicator for all async damage (Phase B) and for spell
	 * + async-attack buildup (Phase C1, C3). Sync Spell/Ability/Attack paths and
	 * ApplySpellStatusBuildup were removed in Phase D. ApplyDamage wraps it (B-032).
	 *
	 * Single-hit by contract — multi-hit looping stays in the per-impact
	 * defense path (ResolveImpactDefense -> ApplyOneImpact). Routes damage through UDamageCalculator and buildup through
	 * USkillEffectManager::AddStatusBuildup; both are unchanged primitives.
	 */
	FCombatHitResult ApplyHit(const FActionHitInput &Input);

	// ========================================
	// UTILITY
	// ========================================

	/** Get the SkillEffectManager */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Utility")
	USkillEffectManager *GetSkillEffectManager() const;

	/** Get the DamageCalculator subsystem */
	UDamageCalculator *GetDamageCalculator() const;

	/** Tier-gap damage multiplier for an action (D9): the action's own tier vs
	 *  the channel it is used through. 1.0 when no channel resolves (innate/item
	 *  spells, unarmed). Non-logging — safe for per-candidate AI scoring; the
	 *  execution path logs via its private wrapper. Single source of truth for
	 *  both real damage (B2 assembly points) and AI damage previews. */
	float GetTierGapDamageMultiplier(AActor *Actor, const FAction &Action) const;

	/** D-224 (AssetOverhaulPlan §4.1): the tier-gap multiplier of an action's ELEMENTAL side, against
	 *  ResolveElementalChannelTier. A spell's is GetTierGapDamageMultiplier's; an attack's or ability's reads the
	 *  weapon's built tier (the weapon and its socket averaged), its physical side stays on the weapon's own. */
	float GetElementalTierGapDamageMultiplier(AActor *Actor, const FAction &Action) const;

	/** Damage factor from the active weapon's requirement (D-082, B-162) for attacks and abilities;
	 *  1.0 for spells and unarmed. See FWorldStatRequirements::GetWeaponRequirementFactor. */
	float GetWeaponRequirementFactor(AActor *Actor, const FAction &Action) const;

	/** B-326 (D-119): the skill's own requirement factor (1.0 met, else the flat unmet factor; still castable).
	 *  1.0 with no skill or no character. An unmet skill also loses its pillar and stat scaling. */
	float GetSkillRequirementFactor(AActor *Actor, const USkillDataBase *Skill) const;

	/** B-220 (D-101): the active weapon's part of an attack or ability (WoRWeaponPower::GetWeaponPart at the copy's
	 *  tier, the live pillar levels and the requirement factor); 0 for spells, unarmed and a weapon with Power 0. */
	float GetWeaponPart(AActor *Actor, const FAction &Action) const;

	/** B-382 (Q-164b A): Actor's Amp total for an action of ResolvedElement: the worn gear's Amp lines
	 *  (ULoadoutComponent::GetActiveStatBonus), All + Spell or Physical (B-383) + that element. 0 with no loadout (enemies). */
	int32 GetActionAmp(AActor *Actor, ESpellElement ResolvedElement, bool bIsSpell) const;

	/** B-220: the active weapon's Power, grades, requirement factor and part for Actor (`wor.Weapon.Print`). */
	FString GetWeaponPartString(AActor *Actor) const;

	/** S-139: what an action in progress waits on (montage phase and leg, the arm ritual, animation end, defences), and what Actor's anim plays. */
	FString GetWaitString(AActor *Actor) const;

	/** Pre-defense damage and element of a spell or ability action (B-029): the one calculation both
	 *  execution (ExecuteSpellAsync / ExecuteSkillAsync) and the AI damage estimate use. bLog adds the
	 *  execution-path log lines (tier gap, unresolved Generic spell); AI scoring leaves it off. */
	FActionDamagePreview PreviewActionDamage(AActor *User, const FAction &Action, const FActionStatModifiers &ActionMods,
											 bool bLog = false) const;

	/** Tier-gap COST multiplier for an action (Cluster 3a): reciprocal of the
	 *  damage gap — its own ladder (TierGapConstants COST_*). 1.0 when no channel
	 *  resolves. Applied at the cost sites (CalculateActionEnergyCost) and the
	 *  HP-infusion basis (ApplyCommitCosts). Does NOT reuse the damage multiplier. */
	float GetTierGapCostMultiplier(AActor *Actor, const FAction &Action) const;

	/** Check if target is alive */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Utility")
	bool IsTargetAlive(AActor *Target) const;

	/** D-253: the one use that may target the dead: a Sapphire (a DefyDeath item) on a dead ally of User. */
	bool IsReviveOfDeadAlly(AActor *User, EActionType ActionType, const FCrystalId &Item, AActor *Target) const;

	/** Get all valid targets for an action */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Utility")
	TArray<AActor *> FilterValidTargets(const TArray<AActor *> &Targets) const;

	// ========================================
	// EVENTS
	// ========================================

	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnActionStarted OnActionStarted;

	/** D8: a delayed skill armed (costs paid, queued on the orchestrator). */
	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnActionDeferredArmed OnActionDeferredArmed;

	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnActionCompleted OnActionCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnDamageDealt OnDamageDealt;

	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnElementDamageDealt OnElementDamageDealt;

	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnHealingDone OnHealingDone;

	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnTargetKilled OnTargetKilled;

	/** Fires at each melee impact frame (Impact-family Combat Notify), once per impact. */
	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnImpactFrame OnImpactFrame;

	/** B-371: fires when a skill's projectile launches, once per projectile. */
	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnProjectileLaunched OnProjectileLaunched;

	/** B-600d: fires when a skill's ReturnMontage starts (PlayReturnStep), once per return. */
	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnReturnStarted OnReturnStarted;

	/** Broadcast when async action fully completes (after all defense windows) */
	UPROPERTY(BlueprintAssignable, Category = "Action Executor|Events")
	FOnActionCompleted OnAsyncActionCompleted;

	// ========================================
	// ANIMATION/VFX STUBS (Override in subclass or bind via events)
	// ========================================

	/** Called when spell animation should play. Override or bind OnActionStarted for custom handling.
	 *  Play rate = CalculateSpellSpeed() × ActionMods.SpellSpeed contribution. */
	virtual void PlaySpellAnimation(AActor *Caster, USpellData *Spell, float SpellSize, const FActionStatModifiers &ActionMods = FActionStatModifiers());

	/** Called when spell VFX should spawn. Override or bind OnActionStarted for custom handling. */
	void SpawnSpellVFX(AActor *Caster, USpellData *Spell, float SpellSize, const TArray<AActor *> &ExplicitTargets, int32 Damage = 0);

	/** Merged skill-animation play (Cluster 2): takes the unified base pointer (attacks + abilities).
	 *  Play rate = BaseAnimSpeed × CalculateAnimationSpeed() × ActionMods.ActionSpeed contribution.
	 *  (BaseAnimSpeed + SkillMontage are uniform on USkillDataBase since D7.) */
	virtual void PlaySkillAnimation(AActor *User, USkillDataBase *Ability, const FActionStatModifiers &ActionMods = FActionStatModifiers());

	// ========================================
	// DEBUG
	// ========================================

	// No CallInEditor — a subsystem has no Details panel, AND this takes a Result
	// argument (it formats a result the caller already holds; it is not a zero-arg snapshot), so
	// there is no live state to expose as a wor.* console command. Kept BlueprintCallable for
	// callers that already hold an FActionResult.
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Debug")
	void DebugPrintActionResult(const FActionResult &Result) const;

	UFUNCTION(BlueprintCallable, Category = "Debug")
	void DebugAsyncState();

	// Console trigger is wor.Combat.ForceReset (in the .cpp) — a subsystem
	// is not on the engine's Exec dispatch chain.
	void DebugForceResetAsync();

private:
	// ==================== SAME-ELEMENT STACKING COSTS (B-435, D-174) ====================

	/** The EP one source pays for Action (CalculateActionEnergyCost's body, before same-element stacking). */
	int32 CalculateSourceEnergyCost(AActor *Actor, const FAction &Action) const;

	/** B-435: the stack resolved fresh from the loadout (GetSameElementInfusionSources reads the commit-time copy first). */
	TArray<EInfusionSourceOption> ResolveSameElementInfusionSources(AActor *Actor, const FAction &Action) const;

	/** The EP a stacked (not picked) same-element source adds: Innate and Evolution pay the ability's EP as if it
	 *  were routed through them; crystal sources pay wear at commit instead, so 0. */
	int32 CalculateStackedSourceEnergyCost(AActor *Actor, const FAction &Action, EInfusionSourceOption Source) const;

	/** B-435b: the EP a spell costs cast from Source (Innate / Evolution pay the spell's EP; a ring or weapon crystal is
	 *  free; a Broken Darkness evolution is free at the EP layer, as when it is the origin), for each source in a spell's
	 *  same-element stack. */
	int32 CalculateSpellSourceEnergyCost(AActor *Actor, const FAction &Action, EInfusionSourceOption Source) const;

	/** One source's commit cost (wear, or the L2 HP backlash returned for the caller to defer). */
	int32 ApplySourceCommitCost(AActor *Actor, const FAction &Action, EInfusionSourceOption Source, int32 Level,
								int32 PreEffInfusedEP);

	/** The HP backlash basis: the pre-Efficiency infused EP at Level (shared by the commit and PreviewActionCost). */
	int32 ComputePreEffInfusedEP(AActor *Actor, const FAction &Action, int32 Level) const;

	/** One source's L2 HP backlash, 0 for a source that pays wear or nothing (shared by the commit and the preview). */
	int32 ComputeSourceHPCost(AActor *Actor, const FAction &Action, EInfusionSourceOption Source, int32 Level,
							  int32 PreEffInfusedEP) const;

	// ==================== TIER-GAP RESOLUTION (D9) ====================

	/** The action's own tier: a spell's, an ability's or attack's own (the skill's), the weapon's only when no
	 *  skill resolves (F_Tier unarmed). The one tier for tier-gap damage and every crystal wear path
	 *  (B-245, Q-245; basic attacks included). */
	EItemTier ResolveActionTier(AActor *Actor, const FAction &Action) const;
	friend class FActionTierSpec;
	friend class FInfusionCostSpec; // B-334: reads PendingInfusionHPCost after ApplyCommitCosts
	friend class FInfusionSameElementStackSpec; // B-435: reads PendingInfusionHPCost after ApplyCommitCosts
	friend class FInterruptAbortSpec; // B-431: builds the pending defenses and drives the interrupt abort

	/** The tier of the channel the action is used THROUGH: attack/ability →
	 *  active weapon; spell → the catalyst crystal per Action.SpellSource
	 *  (ring/weapon slotted crystal, fusion gem half, or evolution item). Unset =
	 *  no channel (innate/item spells, unarmed) — callers skip scaling (1.0).
	 *  Broken crystals still report their tier: breaks land at turn end, so the
	 *  channel is intact for the cast being assembled. */
	TOptional<EItemTier> ResolveChannelTier(AActor *Actor, const FAction &Action) const;

	/** D-224 (§4.1): the channel of an action's elemental side. A spell: ResolveChannelTier. An attack or ability: the
	 *  active weapon's built tier (CrystalEffectTable::GetBuiltTier); unarmed or no entry, ResolveChannelTier. */
	TOptional<EItemTier> ResolveElementalChannelTier(AActor *Actor, const FAction &Action) const;

	/** The active weapon's INVENTORY ENTRY (carries instance .Tier), resolved via
	 *  LoadoutComponent::GetActiveWeaponLoadout() — which mirrors GetActiveWeapon's
	 *  active-weapon rules exactly (Generic dual-weapon bShowPrimary toggle, ring/
	 *  evolution-primary fallbacks). Returns nullptr when there is no active weapon
	 *  (evolution-primary, unarmed): callers fall back to asset tier or skip, matching
	 *  the prior GetActiveWeapon(Actor) null-handling. Use this to read combat weapon
	 *  tier so leveled weapons hit/wear at their instance tier, not the base asset. */
	const FWeaponInventoryEntry *ResolveActiveWeaponEntry(AActor *Actor) const;

	/** Execution-path wrapper around GetTierGapDamageMultiplier: same value
	 *  (delegates for the math — real damage and AI previews share one source),
	 *  plus the [TierGap] log line. Applied at the three assembly points as the
	 *  FINAL multiplicative factor (B2). No channel → 1.0, damage unchanged. */
	float ResolveTierGapMultiplier(AActor *Actor, const FAction &Action, const FString &ActionName) const;

	// ==================== DEFERRED ACTIVATION (D8) ====================

	/** The skill's ActivationDelay for this action (spell/ability/attack data).
	 *  0 for non-castable action types. An attack with null AttackData resolves
	 *  the effective attack read-only (active weapon's OverrideAttack/default —
	 *  the same resolver ExecuteAttackAsync uses) so basic attacks can defer. */
	int32 GetActionActivationDelay(AActor *Actor, const FAction &Action) const;

	/** Stage 8b arm interception: pay costs now, broadcast OnActionDeferredArmed
	 *  (orchestrator queues it), complete the turn WITHOUT executing the skill.
	 *  Returns true if the action armed (caller returns immediately). */
	bool TryArmDeferredActivation(AActor *Actor, const FAction &Action, FOnActionComplete &OnComplete);

	// ==================== SPELL VFX NOTIFY STATE ====================

	/** Cached spell data for notify-triggered VFX */
	UPROPERTY()
	AActor *PendingSpellCaster = nullptr;

	UPROPERTY()
	USpellData *PendingSpellData = nullptr;

	UPROPERTY()
	TArray<AActor *> PendingSpellTargets;

	float PendingSpellSize = 1.0f;
	int32 PendingSpellDamage = 0;
	bool bPendingSpellIsBrokenDarkness = false;

	/** Cluster 3c: the cast's resolved element (Generic -> source/pool), cached for the
	 *  deferred notify-triggered VFX (muzzle + delivery colours). Mirrors
	 *  bPendingSpellIsBrokenDarkness — set in ExecuteSpellAsync, reset in ClearPendingSpellData. */
	ESpellElement PendingResolvedElement = ESpellElement::None;

	/** Handle animation notify for spell VFX timing */
	UFUNCTION()
	void OnSpellAnimNotify(FName NotifyName);

	/** Bind to CombatAnimInstance notify delegate */
	void BindSpellNotify(AActor *Actor);

	/** Unbind from notify delegate */
	void UnbindSpellNotify(AActor *Actor);

	/** Clear cached spell data */
	void ClearPendingSpellData();

	// ==================== FUSED-MONTAGE RUNNER (Stage 12) ====================

	/** Runner notify spine: receives UCombatNotify (Family, Index) from the
	 *  actor's UCombatAnimInstance and routes by family. VFX → VFXArray[Index]
	 *  spawn; Hit (SC4) / Cast (SC3) / SFX (deferred) are log-only stubs this
	 *  sub-cluster. Coexists with the name-based OnSpellAnimNotify path until
	 *  montages carry UCombatNotify instances (content-gated retirement). */
	UFUNCTION()
	void OnCombatNotifyReceived(ECombatNotifyFamily Family, int32 Index);

	/** One Impact frame (defense resolve + damage slice per defender, interrupt check, count-based close). The
	 *  Impact notify calls it; so does ResolveMontagelessAction for a skill with no montage (B-291). */
	void ResolveImpactFrame(int32 Index);
	/** B-043c (Q-043c): an action running through its skill's ability takes its impacts as Event.Combat.Impact,
	 *  and the ability's WaitGameplayEvent task calls ResolveImpactFrame. */
	friend class UWoRGameplayAbility;

	/** B-043c: where an impact goes. To the executing actor's skill ability when one is running the action and
	 *  waiting for impacts (WoRSkillAbilities::SendImpactEvent), else straight to ResolveImpactFrame. The Impact
	 *  notify and ResolveMontagelessAction both call it. */
	void RouteImpactFrame(int32 Index);

	/** B-291 (wor.Combat.InstantImpacts 1): a skill with no montage resolves now, the way a montage would. A
	 *  spell releases its primary cast; an ability lands each expected impact, defended, then its windows close.
	 *  With the switch off it does the same after a stand-in swing (S-80: it waited for the failsafe, undefended). */
	void ResolveMontagelessAction(const FAction &Action);

	// S-80: a montage-less action resolves after the stand-in swing, with a defense cue; FinishMontagelessAction is the
	// resolve and finalize, a no-op once the action ActionSerial began with is gone
	void ScheduleMontagelessResolve(AActor *Actor, int32 ActionSerial);
	void FinishMontagelessAction(AActor *Actor, int32 ActionSerial);

	void BindCombatNotify(AActor *Actor);
	void UnbindCombatNotify(AActor *Actor);

	/** The executing action's skill data (spell/ability/attack); null for
	 *  items or outside an action. */
	USkillDataBase *GetCurrentSkillData() const;

	/** First VFXArray entry of the given role with a non-null asset, or null
	 *  (callers fall back to the loose VFX fields — D5 reader switch, SC5). */
	static const FSkillVFXEntry *GetVFXEntryByRole(const USkillDataBase *Skill, EVFXRole Role);

	/** Find-or-create the actor's Motion Warping component (W1, the spike's
	 *  pattern): a persistent component authored on the character BP is
	 *  found; characters without one get a runtime "CombatWarp" fallback. */
	UMotionWarpingComponent *GetOrCreateWarpComponent(AActor *Actor) const;

	/** Family=VFX: spawn VFXArray[Index] honoring Attach/tint/Scale — the
	 *  spike's VFX spawn productionized (socket attach follows the hand). */
	void SpawnVFXArrayEntry(const FSkillVFXEntry &Entry, int32 Index);

	/** Resolve a non-attached spawn location for a VFX entry. False = skip
	 *  (warned) — e.g. Target attach with no valid target. */
	bool ResolveVFXAttachLocation(EVFXAttach Attach, FName SocketName, int32 Index, FVector &OutLoc) const;

	/** Current leg of the explicit montage chain (Option B). OnActionAnimationEnded
	 *  reads this to advance Ritual → Skill → Return → Done; finalize
	 *  runs only on the Done transition (FinishMontageChain). Replaces the old
	 *  bPlayingRitualLeadIn / bPlayingReturnMontage flag pair. */
	EMontagePhase MontagePhase = EMontagePhase::None;

	/** The montage the active chain leg is actually playing — set by each
	 *  Play{Ritual,Skill,Return}Step just before it plays. OnActionAnimationEnded
	 *  compares the ended montage against this and ignores ends for ANY other
	 *  montage (a blended-out residual/leftover action interrupt), so a spurious
	 *  bInterrupted end can't run FinishMontageChain mid-chain (return-skip fix). */
	UPROPERTY()
	UAnimMontage *CurrentChainMontage = nullptr;

	/** Actor whose montage chain is live; the chain advances off THIS, never
	 *  PendingExecutionActor (which finalize nulls mid-Skill on a deferred fire).
	 *  Set in BeginMontageChain, cleared in FinishMontageChain / CancelAsyncAction
	 *  (return-skip fix A — the chain survives the null and still reaches Return). */
	TWeakObjectPtr<AActor> ChainActor;

	/** Skill the live chain is playing; replaces GetCurrentSkillData() reads in the
	 *  chain path so the chain advances off its own handle, not pending context. */
	UPROPERTY()
	USkillDataBase *ChainSkill = nullptr;

	/** True while a deferred ARM turn's ritual-cast montage plays (2b). The arm
	 *  plays ONLY RitualCastMontage — no approach/skill/return, no skill effects,
	 *  no damage — and completes via FinishArmTurn (OnActionAnimationEnded routes
	 *  here before the chain dispatch). A terminal one-leg flow, not part of the
	 *  linear chain, so it's a flag rather than an EMontagePhase value. */
	bool bArmingRitual = false;

	/** Play-rate carried across the chain — ritual + skill play at this rate; the
	 *  return leg plays at 1.0. Set by BeginMontageChain. */
	float PendingMontagePlayRate = 1.0f;

	/** Explicit montage chain (Option B): [RitualCastMontage] → SkillMontage →
	 *  [ReturnMontage], each step named + logged, advanced by the montage-end
	 *  dispatcher. Presence-driven — null ritual/return legs skip to the next
	 *  step. BeginMontageChain is the entry (replaces PlaySkillMontageChain). */
	void BeginMontageChain(AActor *Actor, USkillDataBase *Skill, float PlayRate);
	void PlayRitualStep(AActor *Actor, USkillDataBase *Skill);
	void PlayApproachStep(AActor *Actor, USkillDataBase *Skill);
	void PlaySkillStep(AActor *Actor, USkillDataBase *Skill);
	void PlayReturnStep(AActor *Actor, USkillDataBase *Skill);
	/** S-109b: an item's use animation plays as the chain's one and last leg, so its end finishes the action (the chain's
	 *  montage guard ignored it before: the action waited for the 5 s failsafe). */
	void PlayItemMontage(AActor *Actor, UAnimMontage *Montage);
	void FinishMontageChain(AActor *Actor);

	/** Complete a deferred ARM turn (2b): the ritual-cast montage ended (or was
	 *  interrupted). Unbinds the anim/notify spine, settles the held execution
	 *  context, and fires the stashed armed-success callback ONCE (ends the turn).
	 *  NO skill effects / damage / defense — costs were paid and the ritual queued
	 *  at arm; the montage was only the visible channel. */
	void FinishArmTurn(AActor *Actor);

	// ==================== SKILL EFFECT APPLICATION ====================

	/** Apply all effects from an action's Effects[] array.
	 *  Walks the array, gates each effect on its Condition, routes to
	 *  SkillEffectManager. Drain effects heal/restore the User (attacker),
	 *  not the target. Called from FinalizeAsyncAction post-defense for
	 *  abilities, spells, and weapon attacks.
	 *
	 *  SourceName is the display string used for effect log lines and
	 *  the FActiveSkillEffect.EffectName ("<SourceName> Effect"). Passed as
	 *  FString so the caller picks the right name from whichever data
	 *  asset it's iterating (Ability->Name, Spell->Name, etc).
	 *
	 *  Authored-DoT routing (feature/authored-skill-dots): a SPELL's DOT-type
	 *  effect inherits ResolvedCastElement; an ABILITY/ATTACK's DOT-type effect
	 *  routes through the physical-type mapping (Slash->Bleed, Pierce->ArmorBreak,
	 *  Impact->Stun) using PhysicalType — the wielded weapon's declared type,
	 *  resolved by the caller; None falls back to the legacy Generic shape.
	 */
	void ApplySkillEffects(
		AActor *User,
		const TArray<AActor *> &Targets,
		const TArray<FGatheredEffect> &Effects,
		const FString &SourceName,
		FActionResult &Result,
		bool bCausedDeath,
		ESpellElement ResolvedCastElement = ESpellElement::Generic,
		EActionType ActionKind = EActionType::Ability,
		EPhysicalDamageType PhysicalType = EPhysicalDamageType::None);

public:
	/** Get targets for an effect based on ETargetType + ETargetCount.
	 *  Public (Decision B): USkillEffectManager's defense-trigger fire (C3c) reuses this
	 *  resolver per-payload instead of duplicating the ETargetType/ETargetCount logic. The
	 *  GetAll* helpers below stay private — the resolver calls them in-class. */
	void GetEffectTargets(
		AActor *User,
		const TArray<AActor *> &ActionTargets,
		ETargetType TargetType,
		ETargetCount TargetCount,
		int32 UserTeam,
		TArray<AActor *> &OutTargets);

private:
	/** Get all enemies for targeting */
	TArray<AActor *> GetAllEnemies(AActor *User, int32 UserTeam);

	/** Get all allies for targeting */
	TArray<AActor *> GetAllAllies(AActor *User, int32 UserTeam);

	/** Get all combatants */
	TArray<AActor *> GetAllCombatants();

	/** Generate unique effect ID for status effects */
	int32 GetUniqueEffectID();

	/** Unique effect ID counter */
	int32 EffectIDCounter = 0;

	// ========================================
	// INTERNAL HELPERS
	// ========================================

	UCombatAnimInstance *GetCombatAnimInstance(AActor *Actor) const;
	/** S-17b: Burst, when the hop is slowed to it (StretchHop), moves the guard cue and telegraph timers to the real impact. */
	void PlayActionMontageOnActor(AActor *Actor, UAnimMontage *Montage, float PlayRate = 1.0f, const struct FApproachBurst *Burst = nullptr);

	/** S-17b, S-17c: when each guarded impact of the playing montage is due (world seconds, by impact index), to log against the real one. */
	TMap<int32, double> PredictedImpacts;
	/** S-136: the skill leg's first this-many seconds of hits were cued during its approach leg (0: none), so its start does not cue them again. */
	float SkillCuesGivenUntil = 0.0f;
	/** S-17c: when each projectile is due at its target (world seconds), logged on arrival. shortcut: one per target; a second volley at the same target replaces it. */
	TMap<TWeakObjectPtr<const AActor>, double> PredictedProjectileHits;
	void LogPredictedProjectileHit(const AActor *Target);

	ULoadoutComponent *GetLoadoutComponent(AActor *Actor) const;

	/** Resolve the source attachment (FRuntimeAttachedItem snapshot) for the
	 *  given action's infusion source. Mirrors GetElementForSourceOption's
	 *  dispatch shape — returns the attachment rather than its element.
	 *  Returns a default (empty) attachment for non-crystal sources
	 *  (None/Raw/Innate) or when the resolver lookup fails (no equipped
	 *  ring etc.). */
	FRuntimeAttachedItem ResolveInfusionAttachment(AActor *Actor, const FAction &Action) const;

	/** Combined efficiency multiplier for spell/ability energy costs — character
	 *  CalculateEfficiencyMultiplier × an equipment BonusEfficiency multiplier
	 *  (same clamp shape). Returns 1.0f (no reduction) when CharData / Loadout
	 *  resolution fails. Does NOT apply to attacks (Efficiency explicitly excludes
	 *  attacks per CombatConstants comment). */
	float GetEffectiveEnergyCostEfficiencyMultiplier(AActor *Actor) const;

	// New validation method
	bool CanUseAbility(AActor *Actor, UAbilityData *Ability) const;
	bool CanUseSpell(AActor *Actor, USpellData *Spell) const;

	/** Get CharacterDataComponent from actor */
	UCharacterDataComponent *GetCharacterDataComponent(AActor *Actor) const;

	/** Get CharacterData template from actor */
	UCharacterData *GetCharacterData(AActor *Actor) const;

	/** Apply damage after defense resolution: the impacts [ImpactsLanded, HitCount) not yet landed at their own
	 *  moments, one by one (ApplyRemainingImpacts). */
	void ApplyDamageAfterDefense(
		AActor *Attacker,
		AActor *Target,
		const FPendingDefenseContext &Context,
		const FDefenseResult &DefenseResult);

	/** Stage 3: resolve ONE impact's defense for a defender. Split-then-reduce — slice
	 *  BaseDamage by ResolvedDamageSplit[ImpactIndex] FIRST, then CalculateDefenseResult on
	 *  that slice against the impact's match-and-consumed input (MatchAndConsumeInput at
	 *  ImpactTime). Stashes the per-impact result (ResolvedFinalDamage now holds the reduced
	 *  SLICE, not the full total) + bResolvedPerfect onto the context, reflects a parried
	 *  slice (ApplyParryReflect), and broadcasts OnDefenseResolved / OnDefensePerfect. */
	void ResolveImpactDefense(AActor *Defender, int32 ImpactIndex, double ImpactTime, const FDefenseDifficultyTriple &ImpactDifficulty);

	/** D-085 (B-169): rolls the defender's luck dodge on the battle random stream; logs and shows
	 *  "Lucky dodge!" when it fires. Call only for a hit that would land. */
	bool TryLuckDodge(AActor *Defender) const;

	/** Apply ONE impact's damage (Context.ResolvedFinalDamage, already this impact's reduced slice) and accumulate
	 *  into PartialResult. Shared by the impact moments and the close's remaining impacts (ApplyRemainingImpacts).
	 *  B-369: bProjectileArrival: the projectile already played the skill's Impact entry (ImpactVisuals). */
	void ApplyOneImpact(AActor *Attacker, AActor *Target, const FPendingDefenseContext &Context, int32 ImpactIndex,
						bool bProjectileArrival = false);

	/** One spell arrival (an AOE or Instant cast moment, or a projectile landing) on Target's count-based
	 *  window: resolve its defense per-impact, apply it, run the choke tally, and close after the last
	 *  arrival. False when Target has no count-based window (a support spell's hits land at its window's
	 *  close). Interrupts use InterruptCaster / InterruptSkill, or the window's attacker and the running
	 *  skill when null (B-032). */
	bool ResolveSpellArrival(AActor *Target, int32 CastEntryIndex, AActor *InterruptCaster,
							 USkillDataBase *InterruptSkill, const TCHAR *ArrivalLabel, bool bProjectileArrival = false);

	/** B-032d (Q-032d): a window closed (its last impact, the animation's end, the 8s failsafe, the action timeout,
	 *  or a timer-close window's timer) with impacts [ImpactsLanded, HitCount) still to land: each lands on its own,
	 *  its slice (SpellImpactPlan::ImpactBaseSlice) reduced by the close's outcome share (B-032b: the only tail).
	 *  Ctx is the caller's copy. */
	void ApplyRemainingImpacts(AActor *Attacker, AActor *Target, FPendingDefenseContext &Ctx, const FDefenseResult &CloseResult);

	/** B-032d: the skill animation ended. Lands an ability's missing impacts (LandFallbackImpacts), then closes the
	 *  count-based windows (ReconcileCountBasedDefenseWindows). Called at Skill-end. */
	void ReconcileDefenseWindowsAtAnimationEnd();

	/** B-032d: an ability whose montage carried fewer Impact notifies than its HitCount (or none) lands each missing
	 *  impact now through RouteImpactFrame: its own defense resolve, AI press and interrupt check, as a notify would. */
	void LandFallbackImpacts();
	friend class FPerImpactDefenseSpec; // B-032d: drives the animation-end fallback headless
	friend class FFallenAttackerHomeSpec; // S-22: drives PlayReturnStep for a fallen attacker
	friend class FDefenseCueLeadSpec; // S-136: drives an approach + skill chain headless
	friend class FDeferredArmSpec; // S-139: arms a wind-up skill with a ritual clip and no combat anim
	friend class FFriendlyNoDamageSkillSpec; // B-621: the same fallback, for a no-damage Self / Ally ability

	/** Spend energy from actor */
	bool SpendEnergy(AActor *Actor, int32 Amount);

	/** B-043f (Q-043f): an action's EP at its pay point. The skill ability running Action commits and pays it
	 *  (WoRSkillAbilities::CommitCostThroughAbility, wor.Abilities.UseGAS 1); else SpendEnergy, as before. */
	bool PayActionEnergy(AActor *Actor, const FAction &Action, int32 Amount);

public:
	/** S-123: how long Actor's quick move back to its slot (StartHomeDash) still runs; 0 when it isn't moving home. */
	float GetHomeDashSecondsLeft(const AActor *Actor) const;

	// ========================================
	// CHARGE INFUSION HELPERS (NEW)
	// ========================================
	// Pure const queries — public so the AI prediction/guard (and the 6-5-d mirror
	// reconcile) can reuse the real combat math instead of duplicating it.

	/** Charge DAMAGE multiplier: per-mode base (focus / off-focus / balanced by EInfusionMode) ×
	 *  upside-only stat surcharge (1 + max(0, stat-1)). Damage stat = bIsSpell ? SpellDamage :
	 *  RawDamage. L0 (or null Comp) → 1.0. Shared by ability + spell (bIsSpell picks the stat). */
	float GetChargeDamageMultiplier(int32 Level, EInfusionMode Mode, bool bIsSpell, const UCharacterDataComponent *Comp) const;

	/** Charge STATUS multiplier: per-mode base (status is the focus in Status mode) × the same
	 *  upside-only surcharge over GetEffectiveStatusMultiplier. L0 (or null Comp) → 1.0.
	 *  AddStatusBuildup applies the Status Multiplier again when the buildup lands; that is the
	 *  stat-scaled band design, like damage (Q-113), so callers pass bSkipBaseStatAmp = false. */
	float GetChargeStatusMultiplier(int32 Level, EInfusionMode Mode, const UCharacterDataComponent *Comp) const;

	/** Resolve which equipment/character's InfusionMode applies for an action's infusion source:
	 *  Raw/WeaponCrystal → weapon, Innate → character data, ActiveRing/PrimaryRing → ring,
	 *  Evolution → primary-slot evolution. Null-safe → Balanced. */
	EInfusionMode ResolveInfusionMode(EInfusionSourceOption Source, AActor *Actor) const;
	/** OBSOLETE (B-334, D-126; delete in the D-124 sweep): the old ability charge tax (L1 = 1.5, L2 = 2.0). */
	float GetAbilityChargeCostMultiplier(int32 Level) const;

	/** Infused energy-cost multiplier: the charge level (x1 at L0 / L1, x2 at L2; D-126, B-334). An infused
	 *  ability's base already carries INFUSION_ENERGY_MULTIPLIER (D-035). bIsSpell and Comp are unused since
	 *  the stat surcharge retired (Q-334). Shared by the spell cost, ability spend and preview, the commit-time
	 *  HP basis and the AI's lethal check, so all agree. */
	float ComputeInfusionCostMultiplier(int32 Level, bool bIsSpell, const UCharacterDataComponent *Comp) const;

	/** The fight is over (B-030): drop the completion callback so nothing advances a turn, cancel any
	 *  action in flight without resolving its defense windows (UDefenseSystem::ResetForCombat drops
	 *  them), and clear the burst, pending-spell and grid-position state. */
	void ResetForCombat();


private:
	// ========================================
	// CACHED REFERENCES
	// ========================================

	/** Cached reference to SkillEffectManager */
	UPROPERTY()
	USkillEffectManager *SkillEffectManagerRef = nullptr;

	/** Cached reference to ItemExecutor */
	UPROPERTY()
	UItemExecutor *ItemExecutorRef = nullptr;

	/** Get ItemExecutor subsystem */
	UItemExecutor *GetItemExecutor() const;

	// ========================================
	// ASYNC EXECUTION SYSTEM
	// ========================================

	/**
	 * Execute a combat action asynchronously with full defense window integration.
	 * Damage is NOT applied until all defense windows resolve.
	 *
	 * Flow:
	 * 1. Validate action, spend energy
	 * 2. Open defense window for each target
	 * 3. Wait for DefenseSystem to resolve all windows
	 * 4. Apply damage based on FDefenseResult (reduced by Block/Parry, 0 if Dodge)
	 * 5. Fire OnComplete callback with final result
	 *
	 * @param Actor The actor performing the action
	 * @param Action The action to execute
	 * @param OnComplete Callback fired when ALL defense windows resolve
	 */

	/**
	 * Check if any async action is currently in progress
	 */
	UFUNCTION(BlueprintPure, Category = "Action Executor|Async")
	bool IsAsyncActionInProgress() const;

public:
	/**
	 * Get the current async execution context (if any). Public, read-only: the weapon trail reads the running action's infusion.
	 */
	const FActionExecutionContext *GetCurrentExecutionContext() const;

private:

	/**
	 * Cancel current async action (applies full damage, fires callback)
	 * Use for combat end, actor death, etc.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Executor|Async")
	void CancelAsyncAction();

	/** B2 interrupt — true iff EVERY currently-pending defender has resolved the current interruptable hit
	 *  AND parried/dodged it (the all-targets abort gate). Empty set → false. Single-target (N=1) degenerates
	 *  to the one defender's outcome. Read between the melee resolve and close loops (contexts still present). */
	bool AllInterruptSucceeded() const;

	/** B2 spell tally — record a target's choke outcome (Perfect Guarded, B-367b) for the current interruptable cast
	 *  entry; returns true once EVERY target has resolved AND all parried/dodged (→ caller aborts). Survives
	 *  the per-defender close that removes contexts (vs AllInterruptSucceeded's live-context iteration). */
	bool RecordChokeAndShouldAbort(AActor *Target, bool bDefended);

	/** B2 interrupt — abort the rest of the action after an interruptable hit was Perfect Guarded by all
	 *  targets: stop pending spawns/timers, clear+close the pending defense windows (no tail apply), mark the
	 *  result interrupted, then play the ReturnMontage (warp back to origin) if authored, else hard-stop the
	 *  montage and finalize. Skill is the chain skill (UWeaponAttackData / spell — both USkillDataBase). */
	void InterruptAsyncAction(AActor *Attacker, USkillDataBase *Skill);

private:
	// ========================================
	// ASYNC EXECUTION - INTERNAL STATE
	// ========================================

	/** Current async execution context */
	TOptional<FActionExecutionContext> CurrentExecutionContext;

	/** Callback for current async action */
	FOnActionComplete AsyncActionCallback;

	/** Cached DefenseSystem reference */
	UPROPERTY()
	UDefenseSystem *DefenseSystemRef = nullptr;

	/** True once OnDefenseWindowClosed has been bound to DefenseSystem. Idempotent guard. */
	bool bDefenseEventsBound = false;

	/** Handle for timeout timer */
	FTimerHandle AsyncTimeoutHandle;

	// ========================================
	// ASYNC EXECUTION STATE
	// ========================================

	/** Cached actor for the in-flight async action. */
	UPROPERTY()
	AActor *PendingExecutionActor = nullptr;

	/** Cached character data for the in-flight async action. */
	UPROPERTY()
	UCharacterData *PendingExecutionCharData = nullptr;

	/** Execution begins (W3): start-facing (nearest living enemy), approach-warp
	 *  target, notify/anim-end binding, dispatch to the three Execute*Async
	 *  paths, failsafe timer. ALL action types enter here directly from
	 *  ExecuteActionAsync — there is no separate approach leg. */
	void BeginSkillExecution(AActor *Actor);

private:
	// ==================== ACTION ANIMATION BINDING ====================

	/** Bind to CombatAnimInstance for action completion */
	void BindActionAnimationEnd(AActor *Actor);

	/** Unbind from CombatAnimInstance */
	void UnbindActionAnimationEnd(AActor *Actor);

	/** Called when action animation completes - triggers return movement */
	UFUNCTION()
	void OnActionAnimationEnded(UAnimMontage *Montage, bool bInterrupted);

	/** Track whether we're waiting for animation */
	bool bWaitingForAnimationEnd = false;

	/** True when all defense windows have resolved. Coordinated with bWaitingForAnimationEnd
	 *  via TryFinalizeAsyncAction — finalize only when both are done. */
	bool bAllDefensesResolved = false;

	/** One-shot latch: the async completion callback fires EXACTLY ONCE per action.
	 *  Reset in ExecuteActionAsync alongside the coordination flags; raised in
	 *  CompleteAsyncActionFinal before Execute so a double finalize (e.g. timeout
	 *  failsafe + legitimate finalize) cannot double-fire or no-op the advance. */
	bool bAsyncCompletionFired = false;

	/** B-166: bumped each time an async action starts, so a call that finalized its action can
	 *  tell whether the completion already started the next one (a ritual fire on the next turn). */
	int32 AsyncActionSerial = 0;

	/** Finalize iff both defenses resolved AND animation finished (or no animation). */
	void TryFinalizeAsyncAction();

	/** S-123: a spell's cast animation runs on this long after its last hit, then is cut (the Ember's FireBall ran ~4.4 s on, the camera still). */
	static constexpr float SPELL_RECOVERY_AFTER_LAST_HIT_SECONDS = 0.5f;  // TODO: tune in PIE
	FTimerHandle SpellRecoveryCutTimer;
	/** S-123: every window of a spell has closed on its own hits: its cast animation ends SPELL_RECOVERY_AFTER_LAST_HIT_SECONDS later. */
	void ScheduleSpellRecoveryCut();
	void CutSpellRecovery(int32 ActionSerial);

	// ========================================
	// ASYNC EXECUTION - INTERNAL METHODS
	// ========================================

	/** Get or cache DefenseSystem */
	UDefenseSystem *GetDefenseSystem() const;

	/** Bind to DefenseSystem events */
	void BindDefenseSystemEvents();

	/** Unbind from DefenseSystem events */
	void UnbindDefenseSystemEvents();

	/**
	 * Called by DefenseSystem when a defense window closes
	 * Applies damage based on defense result, removes from pending list
	 * NOTE: Must be UFUNCTION for dynamic delegate binding
	 */
	UFUNCTION()
	void OnDefenseWindowClosed(AActor *Defender, const FDefenseResult &DefenseResult);

	/**
	 * Check if all defenses resolved, finalize action if so
	 */
	void CheckAndFinalizeAsyncAction();

	/**
	 * Finalize async action - apply remaining effects, fire callback
	 */
	void FinalizeAsyncAction();

	/**
	 * Called when async action times out (failsafe)
	 */
	void OnAsyncActionTimeout();

	/**
	 * Execute spell action asynchronously (opens defense windows)
	 */
	void ExecuteSpellAsync(AActor *Caster, const FAction &Action, UCharacterData *CasterData);

	/**
	 * Merged attack+ability async dispatch (Cluster 2). Reads the unified skill pointer
	 * (ResolveActionSkill); an attack is an ability with AbilityInfusionLevel=0 (charge multipliers
	 * L0-neutral). Routed from both the Ability and Attack switch labels until Cluster 3 collapses
	 * the enum. Opens defense windows.
	 */
	void ExecuteSkillAsync(AActor *User, const FAction &Action, UCharacterData *UserData);

	/** Execute item with animation - no movement required */
	void ExecuteItemAsync(AActor *Actor, const FAction &Action, UCharacterData *CharData);

	// ==================== ASYNC EXECUTOR SHARED HELPERS ====================

	/** Reject early when an action carries infusion intent but the data asset
	 *  refuses it. Returns true if the action should proceed, false if rejected
	 *  (sets PartialResult error and calls FinalizeAsyncAction). Shared by all
	 *  three async executors. Pass InfusionLevel=0 for attacks (no charge concept). */
	bool ValidateInfusionGate(const FAction &Action, bool bImmuneToInfusion, int32 InfusionLevel);

	/** Combined immunity: true if the action itself is immune OR the wielder's
	 *  active weapon / active ring is immune. Equipment immunity blocks infusion
	 *  only — status buildup is unaffected. */
	bool IsInfusionImmune(AActor *User, bool bActionImmune) const;

	/** Sync PartialResult.BaseDamageBeforeDefense and compute DamagePerHit from the
	 *  finalized damage. Shared cleanup across all three async paths. Also resolves
	 *  the skill's DamageSplit
	 *  into ResolvedDamageSplit on the context (D1) — stash only; OutDamagePerHit
	 *  stays the legacy even split until the runner consumes the table (Stage 12).
	 *  Assumes CurrentExecutionContext.IsSet(). */
	void FinalizeDamageInputs(const USkillDataBase *Skill, int32 FinalDamage, int32 HitCount, int32 &OutDamagePerHit);

	/** Unified log line for async action dispatch. Replaces three near-identical
	 *  trailing UE_LOG calls in the async executors. Spell size is dropped from
	 *  the unified log — was diagnostic noise, not behavioural. */
	void LogActionDispatch(
		EActionType ActionType,
		int32 InfusionLevel,
		int32 FinalDamage,
		int32 NumTargets) const;

	// ==================== ASYNC COMPLETION ====================

	/** Cached result sent when the action completes. */
	FActionResult PendingFinalResult;

	/** Final completion — fires the async callback + completion broadcasts. */
	void CompleteAsyncActionFinal(AActor *Executor);

	/**
	 * Open defense windows for all targets (does NOT apply damage yet)
	 * @param Attacker The attacking actor
	 * @param Targets List of targets
	 * @param AttackSize Size of attack (for dodge threshold)
	 * @param BaseDamage Base damage before defense
	 * @param DamagePerHit Damage per hit (for multi-hit)
	 * @param HitCount Number of hits
	 * @param Element Element type
	 * @param bCanCrit Can hits critically strike?
	 * @param ActionType Spell/Ability/Attack — drives ApplyHit stat selection post-defense
	 * @param InfusionLevel 0–2; spells/abilities carry their charge level, attacks pass 0
	 * @param SelectedSource Infusion source for future buildup routing (Phase C)
	 * @param BaseStatusBuildup Per-target buildup amount (defense modifies this) — Phase C1
	 * @param PhysicalDamageType Physical type (Session Y) — drives bar-cap trigger
	 *                           when Element is Generic. None for spells/abilities.
	 * @param WindowDuration Defense window duration
	 */
	void OpenDefenseWindowsForTargets(
		AActor *Attacker,
		const TArray<AActor *> &Targets,
		float AttackSize,
		int32 BaseDamage,
		int32 DamagePerHit,
		int32 HitCount,
		ESpellElement Element,
		bool bCanCrit,
		EActionType ActionType,
		int32 InfusionLevel,
		EInfusionSourceOption SelectedSource,
		int32 BaseStatusBuildup,
		EPhysicalDamageType PhysicalDamageType,
		float WindowDuration = 0.3f);

	// == == == == == == == == == == == == == == == == == == == ==
	// BROKEN DARKNESS INTEGRATION
	// ========================================

	/**
	 * Get BrokenDarknessManager component from actor
	 */
	UBrokenDarknessManager *GetBrokenDarknessManager(AActor *Actor) const;

	/**
	 * Check and roll for Broken Darkness transformation
	 * Called at start of action execution
	 * Triggers on: underpowered cast, L2 infusion
	 */
	void CheckBrokenDarknessBreak(AActor *Actor, const FAction &Action, UCharacterData *CharData);

	/**
	 * Process forbidden element cast for BD characters
	 * Applies self-damage if casting Dark Light or Dark Void
	 */
	void ProcessForbiddenElementCast(AActor *Actor, ESpellElement Element, float BaseDamage);

	// ==================== MOVEMENT INTEGRATION ====================
	/** Get execution range from action data (warp striking offset) */
	float GetExecutionRange(const FAction &Action) const;

	/** Arena center for movement calculations */
	FVector CachedArenaCenter = FVector::ZeroVector;

	// ==================== ORIGIN SNAPSHOT (SC-D) ====================
	/** Warp-origin snapshot — the pre-action pose the ReturnMontage warp targets.
	 *  Written at execution start (ExecuteActionAsync), read at the warp-return
	 *  (PlayReturnStep). Position is owned by root-motion montages + warp (W3);
	 *  the runner records where the action started so the return leg can warp back. */
	FVector GridPosition = FVector::ZeroVector;
	FRotator GridRotation = FRotator::ZeroRotator;
	bool bHasGridPosition = false;
	/** S-40: whose slot GridPosition is (an item use doesn't record one). */
	TWeakObjectPtr<AActor> GridPositionOwner;
	/** S-118c: where the return leg began, so a return that ends off its slot says short or past. */
	TOptional<FVector> ReturnStartLocation;

	// ==================== FALLEN ACTOR HOME (S-40) ====================
	/** How long a character that fell on its own action takes to move back to its slot. */
	static constexpr float FALLEN_HOME_DASH_SECONDS = 0.3f; // TODO: tune with Crown in PIE
	/** Closer than this to its slot counts as home (no move). */
	static constexpr float FALLEN_HOME_TOLERANCE = 1.0f;

	/** Every end of an action calls this for the actor: a fallen one away from its slot moves back quickly,
	 *  then its downed pose plays there; anyone else just has its held fall released. */
	void BringFallenHome(AActor *Actor);
	/** S-107: further than this from its slot at the end of its montage chain, a standing attacker is brought home.
	 *  S-107b: 20, since AM_SAS_LightHit_Return ends 10-12 cm off the slot. */
	static constexpr float STANDING_HOME_TOLERANCE = 20.0f;
	/** S-107: the end of a montage chain: a standing attacker still away from its slot (a warped attack with no return
	 *  animation) moves back the same quick way, with a warning naming the skill so the missing data shows. */
	void BringStandingHome(AActor *Actor, const USkillDataBase *EndedSkill);
	void StartHomeDash(AActor *Actor, bool bFallen);
	void StepFallenHomeDash();
	void EndFallenHomeDash();

	TWeakObjectPtr<AActor> FallenDashActor;
	/** S-107: the move is a fallen actor's (a revive lands it at once); false: a standing attacker's */
	bool bDashForFallen = true;
	FVector FallenDashStart = FVector::ZeroVector;
	FVector FallenDashEnd = FVector::ZeroVector;
	float FallenDashStartTime = 0.0f;

protected:
	/**
	 * Spawn spell delivery based on DeliveryType
	 * - Projectile: Spawns ASkillProjectile
	 * - AOE/Instant: Spawns VFX directly, opens defense window
	 */
	virtual void SpawnSpellDelivery(
		AActor *Caster,
		const TArray<AActor *> &Targets,
		USpellData *Spell,
		float FinalImpactRadius,
		float FinalVisualScale,
		int32 FinalDamage,
		bool bIsBrokenDarkness);

	/** Spawn projectile actor (Projectile). Entry non-null = the
	 *  Cast-entry dispatch path (D6): entry class/speed/Trail win;
	 *  null = legacy loose-field path. ONE spawn site for both. */
	void SpawnProjectileActor(
		AActor *Caster,
		AActor *Target,
		USkillDataBase *Skill,
		float FinalImpactRadius,
		float FinalVisualScale,
		int32 FinalDamage,
		bool bIsBrokenDarkness,
		ESpellElement InResolvedElement,
		const FSkillCastEntry *Entry = nullptr,
		int32 CastEntryIndex = INDEX_NONE);

	/** Spawn AOE effect (no projectile). Entry non-null = ground visual from
	 *  the entry's Trail; null = loose SpellVFX. */
	void SpawnAOEEffect(
		AActor *Caster,
		AActor *Target,
		USkillDataBase *Skill,
		ESpellElement InElement,
		float FinalImpactRadius,
		float FinalVisualScale,
		int32 FinalDamage,
		bool bIsBrokenDarkness,
		const FSkillCastEntry *Entry = nullptr,
		int32 CastEntryIndex = INDEX_NONE);

	/** Resolve instant spell (immediate hit, now defendable per-impact at the Cast
	 *  notify — Hard difficulty). Entry non-null = visual from the entry's Trail;
	 *  null = loose SpellVFX. CastEntryIndex keys the per-cast-entry defense
	 *  difficulty (INDEX_NONE → Easy ×1.0), mirroring SpawnAOEEffect. */
	void ResolveInstantSpell(
		AActor *Caster,
		AActor *Target,
		USkillDataBase *Skill,
		ESpellElement InElement,
		float FinalImpactRadius,
		int32 FinalDamage,
		bool bIsBrokenDarkness,
		const FSkillCastEntry *Entry = nullptr,
		int32 CastEntryIndex = INDEX_NONE);

	/** Entry-based delivery dispatch (D6 Stage 12) — the ONE spawn site both
	 *  trigger paths share (UCombatNotify Family=Cast AND the legacy
	 *  SpellRelease name-notify). Sizing comes from the ENTRY (Size = hitbox,
	 *  VisualScale = visual) × the infusion SpellSize multiplier — for migrated
	 *  content this reproduces the legacy BaseSize math exactly. Count>1
	 *  staggers via the burst chain. */
	void DispatchSpellCast(
		AActor *Caster,
		USkillDataBase *Skill,
		ESpellElement InElement,
		const FSkillCastEntry &Entry,
		float SpellSize,
		const TArray<AActor *> &ExplicitTargets,
		int32 Damage,
		int32 CastEntryIndex = INDEX_NONE);

	/** Burst stagger (Count>1): first spawn immediate, remainder queued and
	 *  spawned one per BurstInterval (the spike's SpawnNextBurst pattern;
	 *  multi-target bursts queue per target in dispatch order). */
	void SpawnNextBurstProjectile();

	// Burst chain state — one active burst per action lifecycle; cleared in
	// CancelAsyncAction and when the queue drains.
	FSkillCastEntry ActiveBurstEntry;

	/** Cast-entry index of the active burst — all Count projectiles share it (Option A). */
	int32 ActiveBurstCastEntryIndex = INDEX_NONE;

	UPROPERTY()
	USkillDataBase *ActiveBurstSpell = nullptr;

	TWeakObjectPtr<AActor> ActiveBurstCaster;
	TArray<TWeakObjectPtr<AActor>> BurstSpawnQueue;
	float ActiveBurstImpactRadius = 1.0f;
	float ActiveBurstVisualScale = 1.0f;
	int32 ActiveBurstDamage = 0;
	bool bActiveBurstIsBD = false;
	/** Resolved element for the active burst's continuation projectiles (Cluster 3c). */
	ESpellElement ActiveBurstElement = ESpellElement::None;
	FTimerHandle BurstTimerHandle;

	/** Pending telegraph timers (the "incoming!" cues scheduled backward from each notify's time at
	 *  montage start). Tracked so a cancelled/aborted action clears them — no stale tell fires for an
	 *  impact that never lands. Cleared in FinalizeAsyncAction + CancelAsyncAction. */
	TArray<FTimerHandle> TelegraphTimerHandles;

	/** S-17: the guard cue for an impact SecondsToImpact away, on OnlyDefender or (null) every defender still waiting for a hit. */
	void ScheduleDefenseCue(AActor *OnlyDefender, float SecondsToImpact);

	bool IsDefendableNotify(const class UCombatNotify &Notify) const;

	/** Spawn support skill VFX (Self/Ally - no defense window). B-043e: routed (RouteSpellResolve); the effect
	 *  itself is ResolveSupportSpellEffect. */
	void SpawnSupportSpellEffect(
		AActor *Caster,
		const TArray<AActor *> &Targets,
		USkillDataBase *Skill,
		ESpellElement InElement,
		float FinalVisualScale,
		bool bIsBrokenDarkness);

	/** Called when projectile impacts target */
	UFUNCTION()
	void OnProjectileImpact(AActor *Target, FVector ImpactLocation, float ImpactRadius, int32 Damage, int32 CastEntryIndex);

	/** Called when target dodged projectile */
	UFUNCTION()
	void OnProjectileDodged(AActor *Target, FVector ImpactLocation);

	// ==================== PROJECTILES THROUGH THE ABILITY (B-043d, Q-043d) ====================

	/** The running action's caster (the projectile's), or null outside an action. */
	AActor *GetExecutingActor() const;

	/** True when a projectile landing on Target resolves per impact (ResolveSpellArrival's own checks). */
	bool CanResolveSpellArrival(AActor *Target) const;

	/** A projectile landing on Target: to the caster's skill ability when one runs the action and waits for its
	 *  projectiles (WoRSkillAbilities::SendProjectileEvent), else ResolveProjectileArrival. False when Target has
	 *  no count-based window (a support spell's hits land at its window's close). */
	bool RouteProjectileArrival(AActor *Target, int32 CastEntryIndex);

	/** One projectile landing, resolved per impact (ResolveSpellArrival). The ability's arrival task calls it. */
	bool ResolveProjectileArrival(AActor *Target, int32 CastEntryIndex);

	/** One dodged projectile: recorded as 0 damage and counted as an arrival so its window can close. */
	void ResolveProjectileDodge(AActor *Target);

	/** True while a burst still has projectiles to spawn. */
	bool HasBurstQueued() const { return !BurstSpawnQueue.IsEmpty(); }

	/** Takes a burst's stagger back on the executor's own timer (an ability running it ended mid-burst). */
	void ResumeBurstTimer(float Interval);

	// ==================== FLIGHTLESS SPELL RESOLUTIONS THROUGH THE ABILITY (B-043e, Q-043e) ====================

	/** B-043e: the old SpawnAOEEffect body, unchanged: ground VFX, then this defender's per-impact resolve
	 *  (ResolveSpellArrival), or nothing for a support spell (its window's close lands it). */
	void ResolveAOEEffect(AActor *Caster, AActor *Target, USkillDataBase *Skill, ESpellElement InElement,
						  float FinalImpactRadius, float FinalVisualScale, int32 FinalDamage, bool bIsBrokenDarkness,
						  const FSkillCastEntry *Entry, int32 CastEntryIndex);

	/** B-043e: the old ResolveInstantSpell body, unchanged: VFX at the target, then its per-impact resolve. */
	void ResolveInstantSpellEffect(AActor *Caster, AActor *Target, USkillDataBase *Skill, ESpellElement InElement,
								   float FinalImpactRadius, int32 FinalDamage, bool bIsBrokenDarkness,
								   const FSkillCastEntry *Entry, int32 CastEntryIndex);

	/** B-043e: the old SpawnSupportSpellEffect body, unchanged: the support VFX on each target. */
	void ResolveSupportSpellEffect(AActor *Caster, const TArray<AActor *> &Targets, USkillDataBase *Skill,
								   ESpellElement InElement, float FinalVisualScale, bool bIsBrokenDarkness);

	/** B-043e (Q-043e): where an AOE / Instant / Support resolution goes. To the action's skill ability when one is
	 *  running it and waiting for spell resolutions (WoRSkillAbilities::SendSpellResolveEvent), else straight to
	 *  ResolveRoutedSpell. Exactly once: the resolution is held in RoutingSpellResolve while the event is out; the
	 *  ability takes it (TakeRoutedSpellResolve) and resolves it, and one nobody took is resolved here. */
	void RouteSpellResolve(const FWoRSpellResolve &Resolve);

	/** B-043e: resolves one routed resolution through its kind's old body. */
	void ResolveRoutedSpell(const FWoRSpellResolve &Resolve);

	/** B-043e: hands the resolution being routed to the ability that got its event, if it is of that kind and for
	 *  that event target, and clears it so nothing else resolves it. False when there is none to take. */
	bool TakeRoutedSpellResolve(EWoRSpellResolveKind Kind, const AActor *EventTarget, FWoRSpellResolve &OutResolve);

	/** B-043e: the resolution RouteSpellResolve has out as an event, until it is taken or resolved. */
	TOptional<FWoRSpellResolve> RoutingSpellResolve;
};