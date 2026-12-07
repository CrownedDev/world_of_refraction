// SkillDataBase.h
// Shared base class for all skill-shaped data assets (abilities, spells, weapon attacks).
// Carries fields that every skill has in common.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Loadout/LoadoutConstants.h"
#include "Combat/Defense/DefenseDifficulty.h"
#include "Combat/TargetType.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/WorldStatRequirements.h"
#include "Skills/Definitions/SkillGearRequirement.h"
#include "Skills/Definitions/ESpellDeliveryType.h"
#include "Skills/Definitions/SkillVFXEntry.h"
#include "Skills/Definitions/SkillSFXEntry.h"
#include "Skills/Definitions/SkillCastEntry.h"
#include "Skills/Definitions/EScalingTier.h"
#include "Combat/Actions/EAbilityExecutionType.h"
#include "Combat/Camera/CombatCameraTypes.h" // B-371: FSkillCameraTuning
#include "Combat/Actions/ActionPipsRules.h" // B-170c: ACTION_COST_DEFAULT
#include "GameplayTagContainer.h" // SourceTags — loot/draft source-tag layer (§7.9 C1)

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "SkillDataBase.generated.h"

class UTexture2D;
class UCharacterData;
class UAnimMontage;
class ULevelSequence;
class UEffectDefinition;

/**
 * One authored per-hit damage exception (D1). HitNumber is 1-based.
 * Hits without an entry share the remaining percent evenly.
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDamageSplitEntry
{
    GENERATED_BODY()

    /** Which hit this entry applies to (1 = first hit). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Split", meta = (ClampMin = "1"))
    int32 HitNumber = 1;

    /** Percent of total damage this hit carries (0-100 scale). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Split", meta = (ClampMin = "0.0", ClampMax = "100.0"))
    float Percent = 0.0f;

    /** This hit's per-defense-type difficulty (parry/dodge/block). Defaults all-Inherit →
     *  resolves to the skill-level DefaultDifficulty, then Easy (×1.0). Merged onto the damage
     *  entry so a hit's damage and its defense difficulty are authored together — they can no
     *  longer drift apart. Resolved via ResolveImpactDifficulty (reads the same array). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Split")
    FDefenseDifficultyTriple Difficulty;

    /** This hit deals no damage (a pure interaction moment — e.g. a grab-connect). The defense window
     *  still opens (defendable/interruptable); only damage is suppressed. Default false. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
    bool bIgnoreDamage = false;

    /** This hit applies no status buildup. Independent of bIgnoreDamage (all four combinations
     *  authorable). Default false. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
    bool bIgnoreStatus = false;

    /** If this hit is successfully parried OR dodged (by ALL targets), the rest of the attack aborts
     *  (montage stops, no further hits/casts; plays the return montage if authored). Default false. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
    bool bInterruptable = false;
};

/** Resolve authored split entries into a full per-hit percent table (length
 *  HitCount, 0-100 scale, summing to 100). Empty Split → even 100/N per hit —
 *  identical to the legacy even split. Invalid entries (out-of-range /
 *  duplicate / non-positive) warn and are skipped; a table that can't sum to
 *  100 warns and is normalized (redistribute, never amplify). Shared by the
 *  runtime resolution (FinalizeDamageInputs) and UDamageSplitDebug so the
 *  debug output is exactly what executes. */
WORLD_OF_REFRACTION_API TArray<float> ResolveDamageSplit(int32 HitCount, const TArray<FDamageSplitEntry> &Split);

/** Resolve the per-hit difficulty (carried on the DamageSplit entries) into a full per-impact
 *  table (length HitCount). For each impact ordinal: use the DamageSplit entry with the matching
 *  HitNumber if present (its Difficulty; .Percent is ignored here), else Default; then resolve each
 *  field Inherit → Default → Easy. The resolved table carries NO Inherit values (every field is
 *  concrete Easy/Medium/Hard/Impossible) — clean for cluster 3/4 to consume. Reads the SAME array as
 *  ResolveDamageSplit so per-hit damage and difficulty can't drift; invalid/duplicate entries warn
 *  and are skipped (first wins). */
WORLD_OF_REFRACTION_API TArray<FDefenseDifficultyTriple> ResolveImpactDifficulty(
    int32 HitCount, const TArray<FDamageSplitEntry> &Split, const FDefenseDifficultyTriple &Default);

struct FSkillCastEntry;

/** Resolve each cast-entry's authored Difficulty into a dense per-cast-entry table (length
 *  CastArray.Num()). Per field: entry tier -> Default -> Easy (no Inherit survives). Empty CastArray
 *  -> empty table (the cluster-4 reader guards with IsValidIndex -> default triple -> Easy x1.0, same
 *  shape as the melee reader). Spell analog of ResolveImpactDifficulty, keyed by cast-entry index. */
WORLD_OF_REFRACTION_API TArray<FDefenseDifficultyTriple> ResolveCastDifficulty(
    const TArray<FSkillCastEntry> &CastArray, const FDefenseDifficultyTriple &Default);

/**
 * USkillDataBase
 * Truly-shared fields for abilities, spells, and weapon attacks.
 * Subclasses extend with asset-specific data (cost, requirements, delivery, etc.).
 */
/** B-572 (D-225, TrialPoolDesign §7): seeing an enemy's kit is not free; it comes as two variations of one skill. */
UENUM(BlueprintType)
enum class EKitSight : uint8
{
    None,
    /** Used on an enemy on the map before the fight; costs EP; shows that enemy's full kit. */
    Field,
    /** Once owned, enemies show their gear as the player gets close. */
    AlwaysOn
};

UCLASS(Abstract, BlueprintType)
class WORLD_OF_REFRACTION_API USkillDataBase : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    // ==================== SOURCE (loot/draft tags) ====================

    /** GameplayTag sources this definition can drop from (e.g. Source.Floor.2, Source.Vendor.X).
     *  Authored per-asset in the editor; inherited by USpellData / UAbilityData. The loot draft
     *  (C0 asset registry + C2 tag-query, deferred) filters candidates by these. INERT until then —
     *  nothing reads it yet. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Source")
    FGameplayTagContainer SourceTags;

    // ==================== IDENTITY ====================

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FString Name = TEXT("Unnamed Skill");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
    FString Description = TEXT("");

    // ==================== PRESENTATION ====================

    /** Display icon for UI (slot bars, menus). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
    TObjectPtr<UTexture2D> Icon = nullptr;

    /** Camera cinematic while this skill runs (Design/CombatCamera.md §3). Bound at runtime: tag the
     *  caster track "Caster" and the target track "Targets". Empty = the code-built shot patterns (B-371, Q-371). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
    TSoftObjectPtr<ULevelSequence> CameraSequence;

    /** B-371 (Q-371): tuning of the code-built shot patterns this skill plays when it has no CameraSequence. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
    FSkillCameraTuning CameraTuning;

    /** B-600 (Q-600): the camera style this skill's shots follow. Standard is the attack camera every skill had before. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
    ESkillCameraStyle CameraStyle = ESkillCameraStyle::Standard;

    // ==================== EXECUTION ====================

    /** DESCRIPTIVE tag (D3): how this skill executes, for UI / AI filtering /
     *  categorization — uniform across abilities, spells, and weapon attacks.
     *  Movement is owned by the runner's montage chain + warp (W3); this tag no
     *  longer gates an approach. IsMelee() still reads it for the melee
     *  ExecutionRange (warp striking offset). Default Melee preserves existing
     *  ability assets (serialize-by-name); USpellData overrides to Ranged.
     *  Folded from UCastableSkillDataBase at the base merge. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    EAbilityExecutionType ExecutionType = EAbilityExecutionType::Melee;

    /** Melee warp-in stop distance: how far short of the target the motion-warp stops for a melee strike.
     *  Only consumed by montages with a Motion Warping window (displaced/lunge attacks); in-place content
     *  ignores it. Meaningful only for melee execution (the GetExecutionRange IsMelee gate + the editor
     *  EditCondition below). Hoisted from UWeaponAttackData (100) + UAbilityData (150) to the root at
     *  step 2 of the attack/ability merge; reconciled default 100. The Melee EditCondition was restored
     *  at the base merge — ExecutionType now lives on the same class, so it can reference it again. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat",
              meta = (EditCondition = "ExecutionType == EAbilityExecutionType::Melee", EditConditionHides, ClampMin = "0.0"))
    float ExecutionRange = 100.0f;

    // ==================== COMBAT ====================

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "1"))
    int32 HitCount = 1;

    /** Per-hit damage exceptions (D1). Empty = even split across HitCount —
     *  the current behavior. Authored hits take their Percent; unassigned hits
     *  share the remainder evenly. Resolved once at action start via
     *  ResolveDamageSplit; consumed by the fused-montage runner (Stage 12). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (TitleProperty = "HitNumber"))
    TArray<FDamageSplitEntry> DamageSplit;

    /** Skill-level defense-difficulty fallback for impacts whose DamageSplit entry leaves a field
     *  Inherit (and for hits with no DamageSplit entry at all). Inherit here → Easy (×1.0). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    FDefenseDifficultyTriple DefaultDifficulty;

    /** Per-hit status buildup amount. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat",
              meta = (ClampMin = "0"))
    int32 StatusBuildup = 0;

    /** If true, orchestrator rejects this skill when an infusion source is selected. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    bool bImmuneToInfusion = false;

    // ==================== EFFECTS ====================

    /** Referenced effect bundles (author once as a UEffectDefinition, point several
     *  skills at the same asset). The skill's effects come entirely from these bundles;
     *  resolved into GetAllEffects() each gather (live link). Null/unloaded entries are
     *  skipped. The per-definition effect/payload cap for stable-ID packing lives on
     *  UEffectDefinition::IsDataValid, not here (a skill may reference many bundles). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    TArray<TObjectPtr<UEffectDefinition>> ReferencedEffects;

    /** The full applied set, by value: every effect flattened from ReferencedEffects.
     *  The cast gather and the effect-classification gates read this. Compacting:
     *  null/unloaded references are skipped. */
    UFUNCTION(BlueprintCallable, Category = "Effects")
    TArray<FSkillEffect> GetAllEffects() const;

    /** Def-identity carrier (R1): same flatten as GetAllEffects(), but each effect is
     *  tagged with its source def's id + bundle index so R2's apply path can pack a
     *  stable per-definition EffectID. Additive — nothing reads this yet. */
    TArray<FGatheredEffect> GetAllEffectsGathered() const;

    // ============================================================
    // Folded from UCastableSkillDataBase at the base merge — all three
    // leaves (attack/ability/spell) were its only subclasses, so the
    // intermediate had zero polymorphic purpose.
    // ============================================================

    // ==================== IDENTITY (cast) ====================

    /** Tier for break calculations and difficulty scaling. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EItemTier Tier = EItemTier::F_Tier;

    /** B-572 (TrialPoolDesign §7): knowing this skill lets its owner see enemy kits (TrialKitSight). None for every
     *  other skill. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EKitSight KitSight = EKitSight::None;

    // ==================== TARGETING ====================

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    ETargetType TargetType = ETargetType::Enemy;

    /** How many targets this skill hits. Single = 1 (player picks or auto-self),
     *  Double = exactly 2 (player picks 2 for active; auto-resolved for passive effects),
     *  All = all valid targets of the TargetType. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    ETargetCount TargetCount = ETargetCount::Single;

    /** DEPRECATED — legacy combined target type. Migrated to TargetType + TargetCount
     *  in PostLoad. Do not use directly. Named LegacyTargetType (not TargetType_DEPRECATED)
     *  so UHT does not strip the suffix and collide its FName with the live TargetType
     *  field. B-621 retired the PropertyRedirects that routed legacy data here (every asset is migrated, and the
     *  redirect also caught the live TargetType); PostLoad takes a Self / Ally target back from it. */
    UPROPERTY()
    ETargetType_Legacy LegacyTargetType = ETargetType_Legacy::SingleEnemy;

    /** Set true after PostLoad migration so the migration doesn't re-run on already-
     *  migrated assets. */
    UPROPERTY()
    bool bTargetAxisMigrated = false;

    // ==================== COMBAT (cast) ====================

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
    int32 BaseDamage = 0;

    /** Souls-style stat scaling: each entry adds base * GetScalingTierCoefficient(tier) *
     *  GetScalingFraction(stat) to this skill's damage (additive across entries, applied in
     *  DamageCalculator Step 1). EMPTY = no stat scaling (flat base damage). A stat absent from the array
     *  does not scale. Authored per-skill; shared by abilities + spells. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
    TArray<FStatScaling> StatScaling;

    /** Ignore Defense, as a percent (D-086): this skill's hits cut the target's Defense and positive
     *  element resistance by this share (Q-146b A). 0 = none, 100 = all (the old all-or-nothing). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent"))
    float IgnoreDefensePercent = 0.0f;

    /** Default 0 means free. Attacks are free unless designers set a cost. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
    int32 BaseEnergyCost = 0;

    /** B-170c (Q-170b): the actions this skill costs from the banked actions, on top of its Energy. At least 1
     *  (ActionPips.md §3.1: a free action could repeat without limit in one turn), at most 3 (Q-170j, Crown: small 1,
     *  medium 2, large 3; ActionPipsConstants::ACTION_COST_MAX, clamped when read). A cost above the user's Max
     *  Actions makes it unusable. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "1", ClampMax = "3"))
    int32 ActionCost = ActionPipsConstants::ACTION_COST_DEFAULT;

    /** Turns before this skill fires after arming. 0 = fires this turn (no
     *  deferral). N = arms now, fires at the start of the turn N global turns
     *  ahead (the deferral mechanism is D8 Stage 8b/8c). FIFO if multiple land
     *  the same turn. Renamed/hoisted from SpellData.TurnCost (CoreRedirect);
     *  old default-1 spell assets self-migrate to 0 via delta serialization. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
    int32 ActivationDelay = 0;

    // ==================== DELIVERY ====================

    /** DEPRECATED (D6, meta'd Stage 12 SC7): load-only — delivery is
     *  per-entry on CastArray; only the migration, the empty-CastArray
     *  fallback dispatch, and the async-decision fallback still read this.
     *  Hard-delete at the post-SC8 resave bake. */
    UPROPERTY(BlueprintReadOnly, Category = "Delivery", meta = (DeprecatedProperty))
    ESpellDeliveryType DeliveryType = ESpellDeliveryType::Projectile;

    /** DEPRECATED (D6, meta'd Stage 12 SC7): load-only — per-entry on
     *  CastArray; only the migration + empty-CastArray fallback still read
     *  this. Hard-delete at the post-SC8 resave bake. */
    UPROPERTY(BlueprintReadOnly, Category = "Delivery", meta = (DeprecatedProperty))
    float ProjectileSpeed = 1500.0f;

    /** Cast deliveries (D6). INDEX-ORDERED: a UCombatNotify (Family=Cast,
     *  Index=N) fires entry N — array position IS identity. Each entry is one
     *  self-contained delivery (fireball-then-pillar = two entries: Projectile
     *  + AOE). Consumed by the fused-montage runner (Stage 12); populated via
     *  PostLoad migration from the loose delivery fields. All three skill
     *  types inherit it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (TitleProperty = "Label"))
    TArray<FSkillCastEntry> CastArray;

    // ==================== ANIMATION ====================

    /** The unified skill montage (D2) — the field the fused-montage runner
     *  plays at Stage 12. Populated via PostLoad migration from the leaf
     *  montage fields (CastAnimation / ExecutionMontage / AttackMontage) until
     *  readers switch; the leaf fields stay runtime-authoritative until then. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
    UAnimMontage *SkillMontage = nullptr;

    /** B-503b (D-215): a weapon attack's swing on the map: SkillMontage's strike without the approach. Its first
     *  Impact notify times the field hit. Unset: the field attack hits at once with no animation. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
    TSoftObjectPtr<UAnimMontage> FieldMontage;

    /** Optional wind-up montage played BEFORE SkillMontage (the cast lead-in).
     *  Null = skip straight to SkillMontage (opt-in, like ReturnMontage —
     *  presence is the trigger, no flag/duration gate). Carries its own
     *  UCombatNotify notifies like any montage. All three types inherit it.
     *  Chain: [RitualCastMontage] → [ApproachMontage] → SkillMontage → [ReturnMontage]. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
    UAnimMontage *RitualCastMontage = nullptr;

    /** S-115: optional dash played BEFORE SkillMontage (after any ritual cast). It carries the approach warp to the strike point (the
     *  same target, burst and ExecutionRange as a SkillMontage approach), so SkillMontage then strikes in place. Its Impact / Cast
     *  notifies are ignored (a dash, not a hit). Null = SkillMontage carries the approach, as before. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
    UAnimMontage *ApproachMontage = nullptr;

    /** Optional post-cast return montage — the runner plays it after
     *  SkillMontage IFF set (null = no return leg). Plays in-place this
     *  stage; warp-to-origin movement is the deferred movement arc. All
     *  three skill types inherit it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
    UAnimMontage *ReturnMontage = nullptr;

    /** Montage play-rate scalar (D7) — uniform across all three skill types;
     *  stat scaling layers on top. 1.0 = no change (the regression guard).
     *  Hoisted from WeaponAttackData; the runner plays SkillMontage at this
     *  rate (Stage 12). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.5", ClampMax = "2.0"))
    float BaseAnimSpeed = 1.0f;

    // ==================== VISUALS ====================

    /** Role-classified VFX entries (D5). INDEX-ORDERED: a UCombatNotify
     *  (Family=VFX, Index=N) selects entry N — array position IS identity.
     *  Role drives code-spawned visuals (e.g. projectile impact fires
     *  Impact-role entries). Consumed by the fused-montage runner (Stage 12);
     *  populated via PostLoad migration from the loose spell VFX fields
     *  (Stage 10B). All three skill types inherit it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (TitleProperty = "Label"))
    TArray<FSkillVFXEntry> VFXArray;

    /** B-618: the skill's sounds. INDEX-ORDERED like VFXArray: a UCombatNotify (Family=SFX, Index=N) plays Notify
     *  entry N; Impact entries play at the target on each landed hit or projectile arrival. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (TitleProperty = "Label"))
    TArray<FSkillSFXEntry> SFXArray;

    // ==================== REQUIREMENTS ====================

    // ShowOnlyInnerProperties: inline the struct's fields under the category
    // header — without it the panel shows "Requirements" twice (category +
    // identically-named member row). Inherited by all three leaves.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements",
              meta = (ShowOnlyInnerProperties))
    FWorldStatRequirements Requirements;

    /** D-224 (§5.2): the piece this skill needs to sit in. Read GetGearRequirement(). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements")
    FSkillGearRequirement GearRequirement;

    /** GearRequirement, or what the old fields say while Kind is None (until the editor pass sets every skill's). */
    virtual FSkillGearRequirement GetGearRequirement() const { return GearRequirement; }

    // ==================== EFFECT HELPERS ====================

    UFUNCTION(BlueprintPure, Category = "Skill|Effects")
    bool HasDrainEffect() const;

    UFUNCTION(BlueprintPure, Category = "Skill|Effects")
    bool HasBuffEffects() const;

    UFUNCTION(BlueprintPure, Category = "Skill|Effects")
    bool HasDebuffEffects() const;

    // ==================== REQUIREMENT QUERIES ====================

    UFUNCTION(BlueprintPure, Category = "Skill|Requirements")
    bool MeetsRequirements(const UCharacterData *Character) const;

    UFUNCTION(BlueprintPure, Category = "Skill|Requirements")
    int32 GetTotalDeficit(const UCharacterData *Character) const;

    UFUNCTION(BlueprintPure, Category = "Skill|Requirements")
    float CalculateRequirementPenalty(const UCharacterData *Character) const;

    /** Per-pillar requirement-gap percents for AddPillarPercent (whole-number percent:
     *  5.0 = +5%). Each pillar independently maps (RequiredWorld{Pillar} - World{Pillar}Level)
     *  through the ±5 requirement ladder. Null Character → all 0. Read by
     *  UActionExecutor's action stat assembly (RequirementGapScaling). */
    UFUNCTION(BlueprintPure, Category = "Skill|Requirements")
    void GetRequirementGapPillarPercents(const UCharacterData *Character,
        float &OutMindPct, float &OutBodyPct, float &OutSpiritPct) const;

    // ==================== DAMAGE / ENERGY (shared) ====================
    // Hoisted from UAbilityData at the attack/ability merge (Cluster 1) so the merged
    // FAction.SkillData (USkillDataBase*) path can compute damage/energy for BOTH attacks and
    // abilities — the formula is identical across the leaves. Deliberately NON-UFUNCTION (a
    // sibling, USpellData, already declares same-named, differently-signatured methods; making
    // these virtual/UFUNCTION would trip name-hiding / Blueprint-overload errors). UAbilityData
    // keeps its own UFUNCTION versions for Blueprint exposure; their bodies are identical.

    /** Attacker-side base damage: BaseDamage (no requirement penalty any more). The RawDamage multiplier
     *  is applied once downstream by DamageCalculator. bIsInfused is accepted for call-site symmetry
     *  but no longer affects the value (the element-infusion damage penalty was removed). */
    int32 CalculateDamage(const UCharacterData *Character, bool bIsInfused) const;

    /** Energy cost: BaseEnergyCost, * INFUSION_ENERGY_MULTIPLIER when
     *  infused. Matches the UAbilityData normal/infused split. */
    int32 CalculateEnergyCost(const UCharacterData *Character, bool bIsInfused) const;

    // ==================== DISCRIMINATOR ====================

    /** True if this is a basic weapon attack (vs an ability/spell). Overridden per leaf. Used to
     *  discriminate attacks from abilities once they share the merged FAction.SkillData pointer.
     *  Correct in both eras: UWeaponAttackData → true today; post-reparent attacks are UAbilityData
     *  with bIsAttack=true → true. */
    virtual bool IsAttack() const { return false; }

    // ==================== DISPLAY ====================

    UFUNCTION(BlueprintPure, Category = "Skill|Display")
    FString GetTierString() const;

    /** One-line stat summary (hits / buildup / energy / speed). Hoisted from UWeaponAttackData at the
     *  attack/ability merge (step 5a) — reads only base fields, so it serves every skill leaf. Stays a
     *  UFUNCTION (no leaf declares GetAttackSummary anymore, so no Blueprint name-collision). */
    UFUNCTION(BlueprintPure, Category = "Skill|Display")
    FString GetAttackSummary() const;

    // ==================== DEBUG ====================

    /** Caster-free dump (the Spell/AbilityDataDebug strings need a character). */
    FString GetSkillDataString() const;

    UFUNCTION(CallInEditor, Category = "Debug")
    void PrintSkillData() const;

    // ==================== MIGRATION ====================

    /** Migrates the legacy conflated ETargetType (7 values) onto the new
     *  TargetType + TargetCount two-axis model. Runs on every load until the
     *  asset is re-saved with the new field values. Lives outside WITH_EDITOR so
     *  it runs at runtime load too. */
    virtual void PostLoad() override;

    // ==================== EDITOR VALIDATION ====================

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};
