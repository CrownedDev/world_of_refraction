// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Net/UnrealNetwork.h"
#include "Character/CharacterData.h"
#include "Character/StatLayers.h"
#include "Combat/Actions/ActionPipsRules.h"
#include "Character/StatConstants.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Character/EWorldPillar.h"
#include "AI/EAIDifficulty.h"
#include "CharacterDataComponent.generated.h"

enum class ESubStat : uint8;

namespace WorldStatConstants
{
    /** Max a LIVE world-stat pillar can reach in a run (live = asset baseline + head-start + earned/bought):
     *  7 per pillar, 21 in total (Crown, 2026-10-27, analysis/BaselineNumbers.md; B-222), the asset's own
     *  ceiling. Head-start and earned levels clamp here, so a high asset level leaves less to earn. */
    constexpr int32 LIVE_MAX = StatConstants::MAX_WORLD_STAT_LEVEL;

    /** Total head-start points allocatable across Mind+Body+Spirit (the §8 account-perk budget). */
    constexpr int32 HEAD_START_BUDGET = 4;
}

/**
 * Delegate signatures for HP/EP changes
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHPChanged, int32, CurrentHP, int32, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEPChanged, int32, CurrentEP, int32, MaxEP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActionsChanged, int32, CurrentActions, int32, MaxActions);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDied, AActor *, DeadActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnResurrected, AActor *, ResurrectedActor);

class USkillEffectManager;
struct FCrystalId;

/**
 * FEffectiveStats — a one-call snapshot of a character's effective (layered) stats,
 * packed by UCharacterDataComponent::GetEffectiveStats. Each field is the VERBATIM
 * return of an existing getter — no recompute, no reorder — so a consumer reading a
 * field gets the same value as calling that getter directly, in one call. Additive
 * convenience: existing direct-getter callers are unaffected.
 *
 * ⚠️ SpellDamage is the COMPOSED scalar — read freely by Broken Darkness and the
 * crystal-wear power term, but DamageCalculator MUST keep its own per-layer sourcing
 * (see the field note). It is the only field with a consumer restriction.
 */
USTRUCT(BlueprintType)
struct FEffectiveStats
{
    GENERATED_BODY()

    /** Composed 4-layer SpellDamage scalar = GetEffectiveSpellDamage()
     *  ((innate+equipment) × stone × transient). This is the value the non-pipeline
     *  consumers read: Broken Darkness overload / forbidden-cast scaling AND the
     *  crystal-wear POWER term (more spell power = more strain = more wear), plus UI.
     *  ⚠️ DamageCalculator MUST keep its per-layer sourcing — do NOT read this field in
     *     the damage pipeline: it interleaves ActionMods / Grid / defender terms, so
     *     reading the pre-composed value would reintroduce the byte-identity break.
     *     Wear and BD use it freely; only the damage pipeline is off-limits. */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Stats")
    float SpellDamage = 1.0f;

    /** = GetEffectiveStatusMultiplier() — composed (innate + equipment + StatusStone)
     *  × transient buff/debuff. */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Stats")
    float StatusMultiplier = 1.0f;

    /** = GetEffectiveEfficiencyMultiplier() — composed (innate + equipment + EfficiencyStone
     *  + transient). */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Stats")
    float EfficiencyMultiplier = 1.0f;

    /** = GetEffectiveResistance() — composed, element-AGNOSTIC self-resistance (innate +
     *  equipment + ResistanceStone + transient ModifyStatusResist). NOT the SBM element-
     *  matched defense value. */
    UPROPERTY(BlueprintReadOnly, Category = "Combat|Stats")
    float Resistance = 0.0f;
};

/**
 * CharacterDataComponent
 * Runtime character state (HP, EP, alive/dead)
 * Wraps CharacterData asset for combat use
 * Replicated for multiplayer
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UCharacterDataComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCharacterDataComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;

    /** Re-runs RecomputeMaxPools when a transient pool (MaxHP/MaxEnergy) buff/debuff
     *  applies or expires on this owner. Bound to the SkillEffectManager's OnEffectApplied
     *  + OnEffectRemoved in BeginPlay; gated to this owner + pool effect types. */
    UFUNCTION()
    void HandlePoolEffectChanged(AActor *Target, const FActiveSkillEffect &Effect);

    // ========================================
    // CHARACTER TEMPLATE
    // ========================================

    /** Reference to character template (set in editor/BP). Replicated (B-131); sent only when it changes. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Character")
    UCharacterData *CharacterData;

    /** B-360b: the party member this pawn plays (FPartyMember::MemberId), stamped by ABattleGameMode before spawn
     *  finishes so two copies of one character each find their own slot (vitals, formation, pool key, commander).
     *  B-503s2: the trial map's leader pawn too (ATrialGameMode), and a hub pawn when its controller possesses it
     *  (StampPartyMember). Invalid: not spawned from the party (an enemy); the first member with CharacterData stands in. */
    UPROPERTY(BlueprintReadOnly, Replicated, Category = "Character")
    FGuid PartyMemberId;

    /** B-503s2: stamps a pawn that spawned unstamped (the hub's) with its member, then puts the member's recorded
     *  weapon in hand (FPartyMember::ActiveWeaponId), which its spawn could not read. No-op when already stamped. */
    void StampPartyMember(const FGuid &MemberId);

    // ========================================
    // RUNTIME STATE (REPLICATED)
    // ========================================

    UPROPERTY(ReplicatedUsing = OnRep_CurrentHP, BlueprintReadOnly, Category = "Combat")
    int32 CurrentHP;

    UPROPERTY(ReplicatedUsing = OnRep_CurrentEP, BlueprintReadOnly, Category = "Combat")
    int32 CurrentEP;

    /** Replicated (B-131): derived on the server from gear the client may not hold, and read by the
     *  clients' OnRep_CurrentHP / EP and HUD bars. A max-only change re-broadcasts through the same OnRep. */
    UPROPERTY(ReplicatedUsing = OnRep_CurrentHP, BlueprintReadOnly, Category = "Combat")
    int32 MaxHP;

    UPROPERTY(ReplicatedUsing = OnRep_CurrentEP, BlueprintReadOnly, Category = "Combat")
    int32 MaxEP;

    /** Per-fight (B-170a, D-064): the banked actions (ActionPips.md §3.1). Set by ResetActionsForFight,
     *  changed only through the action functions below; meaningless outside a fight. Not saved. Nothing
     *  reads it for turns until B-170b / B-170c. */
    UPROPERTY(ReplicatedUsing = OnRep_CurrentActions, BlueprintReadOnly, Category = "Combat|Actions")
    int32 CurrentActions = 0;

    /** Per-fight (Q-170j, Crown 2026-11-12): actions that cost actions used this turn, at most
     *  ActionPipsConstants::SKILLS_PER_TURN_MAX. Counted by the orchestrator, reset at the holder's turn start; the
     *  HUD shows "Skills 2/2" (B-645: SKILLS_PER_TURN_MAX 2). Broadcasts OnActionsChanged. Not saved. */
    UPROPERTY(ReplicatedUsing = OnRep_SkillsUsedThisTurn, BlueprintReadOnly, Category = "Combat|Actions")
    int32 SkillsUsedThisTurn = 0;

    /** Per-fight (B-645, D-282): Utility actions used this turn (items, Position, Flee), at most UTILITY_PER_TURN_MAX;
     *  reset with SkillsUsedThisTurn. Not saved. */
    UPROPERTY(ReplicatedUsing = OnRep_SkillsUsedThisTurn, BlueprintReadOnly, Category = "Combat|Actions")
    int32 UtilityUsedThisTurn = 0;

    /** Per-fight (B-645, D-282): Defend and Position (a row move) are once a turn. Reset with SkillsUsedThisTurn. */
    UPROPERTY(ReplicatedUsing = OnRep_SkillsUsedThisTurn, BlueprintReadOnly, Category = "Combat|Actions")
    bool bDefendedThisTurn = false;
    UPROPERTY(ReplicatedUsing = OnRep_SkillsUsedThisTurn, BlueprintReadOnly, Category = "Combat|Actions")
    bool bMovedThisTurn = false;

    /** Per-fight (B-645, D-282): the holder's own turns counted toward the Action Stone in hand's next gain (its
     *  countdown, "Action Stone 1/3"); it gains at the count's EveryTurns. Not saved. */
    UPROPERTY(ReplicatedUsing = OnRep_SkillsUsedThisTurn, BlueprintReadOnly, Category = "Combat|Actions")
    int32 ActionStoneTurnsCounted = 0;

    /** Per-fight (B-645, D-282): turn starts left on Second Wind (+1 action each). Not saved. */
    UPROPERTY(ReplicatedUsing = OnRep_SkillsUsedThisTurn, BlueprintReadOnly, Category = "Combat|Actions")
    int32 SecondWindTurnsLeft = 0;

    UPROPERTY(ReplicatedUsing = OnRep_bIsAlive, BlueprintReadOnly, Category = "Combat")
    bool bIsAlive;

    /** B-611 (Q-611): a practice fighter (the dummy and the party in a practice fight) never falls: at 0 HP its HP
     *  refills to max (CheckDeath). Per-fight state on the fighter (D-064), set by the battle at spawn. */
    bool bCannotFall = false;

    /** B-611: the training dummy never acts; its turn passes at once (ACombatOrchestrator::RequestActionFromActor). */
    bool bTrainingDummy = false;

    /** Per-fight (B-071): the local player drives this character through the command
     *  menu although the PlayerController doesn't possess it (a Player-controlled
     *  party member, D-004). Read through CombatControl::IsPlayerDriven, never directly. */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "Combat")
    bool bPlayerDriven = false;

    /** Per-fight (B-346): the AI seat's difficulty when this party member is an AI seat (set at spawn
     *  from FPartyMember::AISeatDifficulty, default Medium). Read through CombatControl::GetAISeatDifficulty. */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "Combat")
    EAIDifficulty AISeatDifficulty = EAIDifficulty::Medium;

    /**
     * Runtime "is currently BD" state — the SOLE authority for BD-ness (direct
     * model). True if the character is behaviourally Broken Darkness right now:
     * a born-BD (seeded true at init from UCharacterData::bBrokenDarknessInnate
     * via the auto-flip) OR a runtime-transformed character (RollForBreak →
     * TriggerTransformation). The arc-2 switch flips it both ways.
     *
     * IMPORTANT: Read via IsBrokenDarkness() — never read this field directly,
     * EXCEPT the EP gates (ServerGainEnergy/ServerSetEP) which intentionally
     * read it raw. Born-nature is a separate axis — query
     * UCharacterData::bBrokenDarknessInnate, not this flag.
     *
     * Not saved (B-348 removed its SaveGame tag, D-059; persisting it is B-348b),
     * so the flag is session-only as of this commit.
     */
    UPROPERTY(ReplicatedUsing = OnRep_bIsBrokenDarkness, VisibleAnywhere, BlueprintReadOnly, Category = "Combat|BrokenDarkness")
    bool bIsBrokenDarkness = false;

    // ========================================
    // INITIALIZATION
    // ========================================

    /** Initialize HP/EP from CharacterData template */
    UFUNCTION(BlueprintCallable, Category = "Character")
    void InitializeFromTemplate();

    /** Reset to full HP/EP */
    UFUNCTION(BlueprintCallable, Category = "Character")
    void ResetToMax();

    /** Recompute MaxHP / MaxEP using the crystal-modified Body/Spirit pillars
     *  plus the active loadout's BonusMaxHP / BonusMaxEnergy contribution.
     *  Called from BeginPlay; safe to call again when equipment changes
     *  mid-combat. Does NOT clamp CurrentHP/CurrentEP or broadcast change
     *  events — caller decides clamp/refill/notify policy. */
    UFUNCTION(BlueprintCallable, Category = "Character")
    void RecomputeMaxPools();

    /** The layers the last RecomputeMaxPools built MaxHP / MaxEP from (B-042u, Q-042u), for the GAS pool sources.
     *  False without CharacterData, or when the max no longer comes from them (set another way since:
     *  InitializeFromTemplate, a direct write). */
    bool GetMaxHPLayers(FWoRPoolLayers &OutLayers) const;
    bool GetMaxEPLayers(FWoRPoolLayers &OutLayers) const;

    // ========================================
    // HP MANAGEMENT (SERVER ONLY)
    // ========================================
    // B-131: the Server* functions here are plain calls, not RPCs: run them on the authority. A client's
    // inputs reach the server through the player controller's RPCs (B-229).

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerTakeDamage(int32 Damage);

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerHeal(int32 Amount);

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerSetHP(int32 NewHP);

    // ========================================
    // EP MANAGEMENT (SERVER ONLY)
    // ========================================

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerSpendEnergy(int32 Amount);

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerGainEnergy(int32 Amount);

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerSetEP(int32 NewEP);

    /**
     * Server-only: Broken Darkness absorption-energy gain. Unlike
     * ServerGainEnergy this is NOT suppressed for BD characters — it is the
     * event-driven gain path (parry / block absorption, crystal use). Permits
     * CurrentEP to rise above MaxEP into overload: the upper bound is
     * AbsoluteMax, which BrokenDarknessManager supplies as MaxEP + its
     * OverloadCapacity. Broadcasts OnEPChanged.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerGainBrokenDarknessEnergy(int32 Amount, int32 AbsoluteMax);

    // ========================================
    // DEATH/RESURRECTION (SERVER ONLY)
    // ========================================

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerResurrect(int32 HPToRestore);

    /** D-253: the HP a revival or a death-save leaves: MaxHPFraction of max HP, raised by HealingBoostPercent
     *  (a Healing Boost total, in percent), from 1 to max HP. */
    int32 GetBoostedRevivalHP(float MaxHPFraction, float HealingBoostPercent) const;

    /** D-253: the Healing Boost total (percent) this character held when its HP reached 0. Death takes the buff
     *  itself; this one number stays for a Sapphire revive and is cleared by it. 0 while alive. */
    float GetHealingBoostAtDeath() const { return HealingBoostAtDeath; }

    // ========================================
    // EVENTS
    // ========================================

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnHPChanged OnHPChanged;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnEPChanged OnEPChanged;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnDied OnDied;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnResurrected OnResurrected;

    // ==================== EQUIPMENT ACCESS ====================

    /** Get currently active weapon (for visual systems like mesh, VFX) */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    UWeaponData *GetActiveWeapon() const;

    /** True if this character has a usable EP-spend target.
     *  Resonator-specific in spirit; for other classes EP is always usable so
     *  this is moot. Returns true when:
     *   - Active weapon present (weapon attacks cost EP), OR
     *   - Primary slot is Evolution (Evolution spells cost EP per locked design).
     *  Used by ServerGainEnergy / ServerSetEP suppression and the panel
     *  EP-bar visibility rule. */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    bool HasUsableEPTarget() const;

    // ==================== DEBUG ====================
    /** Debug: Toggle between primary and secondary weapon */
    UFUNCTION(BlueprintCallable, Category = "Debug", meta = (CallInEditor = "true"))
    void DebugToggleWeapon();

    // ==================== CRYSTAL-AWARE PILLAR VALUES ====================

    /** Base EffectiveMind from the asset, modified by TWO pillar-modifier
     *  sources layered in order:
     *   1. The slotted primary evolution crystal's Pillar/SubStats contribution.
     *   2. The active loadout's BonusMindModifierPercent (multiplicative on top).
     *  Either layer is independently optional. Falls back to the raw asset
     *  value if no LoadoutComponent is present.
     *  Use in place of CharacterData->GetEffectiveMind() for any system that
     *  needs to see crystal- and equipment-driven pillar adjustments. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedMind() const;

    /** Body equivalent of GetEvolutionModifiedMind — see comment there.
     *  Equipment layer uses BonusBodyModifierPercent. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedBody() const;

    /** Spirit equivalent of GetEvolutionModifiedMind — see comment there.
     *  Equipment layer uses BonusSpiritModifierPercent. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedSpirit() const;

    /** Crystal-aware Luck: pillar-scaled against GetEvolutionModifiedSpirit plus
     *  the active loadout's BonusLuck contribution. Input is UNBOUNDED (no upper
     *  cap) and may go negative (debuff curse); LUCK_RAW_MAX is the per-consumer
     *  normalization basis, not a cap here. Each consumer upper-clamps its own
     *  normalized fraction (FMath::Min(RawLuck/LUCK_RAW_MAX, 1)) and lets negatives
     *  pass. Use in place of CharacterData->CalculateLuck() for any consumer that
     *  should respect crystal Spirit modifier AND equipment-driven bonuses
     *  (crit bonus, break skip, dodge, drops). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEquipmentModifiedLuck() const;

    /** Luck-modified probability: BaseChance + (normalized Luck × LuckMaxBonus), where the
     *  normalized Luck is FMath::Min(GetEquipmentModifiedLuck()/LUCK_RAW_MAX, 1) — upper-clamped,
     *  negatives pass (curse model: a negative result simply never fires in a roll). Single home for
     *  every luck-influenced chance (break skip, crit chance, dodge, drops). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetLuckModifiedChance(float BaseChance, float LuckMaxBonus) const;

    /** Thin roller over GetLuckModifiedChance for FRand sites (break skip, future dodge/drops).
     *  Not BlueprintPure — it draws from the battle stream (UBattleRandomSubsystem), so each call advances it. */
    bool RollLuckChance(float BaseChance, float LuckMaxBonus) const;

    /** Crystal-aware derived-stat helpers. Each mirrors the asset's matching
     *  Calculate* formula shape, but reads GetEvolutionModified{Mind,Body,Spirit}
     *  as the EffectivePillar input. Use these in place of the raw asset
     *  Calculate* calls anywhere the slotted primary evolution crystal's
     *  pillar modifier should apply. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedSpellDamage() const;

    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedRawDamage() const;

    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedCritChance() const;

    // Crystal-aware defense REDUCTION fraction [0, 0.5] (cluster 4: flat-int -> capped %).
    // TODO: rename to GetEvolutionModifiedDefenseReduction in a Blueprint-aware pass (has an
    // existing FunctionRedirect — a rename must re-point it).
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedFlatDefense() const;

    /** Fully-layered SpellDamage scalar: innate (GetEvolutionModifiedSpellDamage)
     *  + equipment BonusSpellDamage, then ×stone ×transient. This is the SAME value
     *  DamageCalculator's spell path produces MINUS the call-specific ActionMods,
     *  Grid, and defender terms (which have no analogue outside a damage call) — so
     *  it is the correct scalar for non-pipeline consumers (Broken Darkness overload
     *  / forbidden-cast self-cost). Composed from the three per-layer helpers below,
     *  which DamageCalculator DRY-sources at its own (unchanged) step order. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveSpellDamage() const;

    /** The Pattern P layers of SpellDamage, RawDamage, ActionSpeed, SpellSpeed (B-042p), StatusMultiplier,
     *  Defense, CritDamage (B-042q), Luck, Reflex (B-042r) or the Efficiency reduction (B-042s): their getters return
     *  Compose() of these, and the GAS stat sources apply them. False for any other sub-stat, and for Defense, Luck,
     *  Reflex or Efficiency without CharacterData
     *  (their getters' early returns). */
    bool GetStatLayers(ESubStat Stat, FWoRStatLayers &OutLayers) const;

    /** A pillar's layers over its world base (B-042t): GetEvolutionModified* caps their modifier alone, which
     *  equals Compose() for a non-negative base, and the GAS pillar sources apply them. False without
     *  CharacterData (the getters' early return). */
    bool GetPillarLayers(EWorldPillar Pillar, FWoRStatLayers &OutLayers) const;

    /** L2 — additive equipment SpellDamage term (BonusSpellDamage × per-point), the
     *  value Step 1 of CalculateDamage adds into AttackerMult AFTER ActionMods. Single
     *  source for the equipment layer. 0 when no loadout / no BonusSpellDamage. */
    float GetEquipmentSpellDamageTerm() const;

    /** L3 — fusion-aware attached-stone SpellDamage MULTIPLIER (1 + stone%/100), the
     *  factor Step 1.25b applies to RunningDamage. Reads through GetAttachedStonePercent
     *  so a SpellDamageStone — direct or as a fusion half — flows. 1.0 when none. */
    float GetStoneSpellDamageFactor() const;

    /** L4 — transient SpellDamage MULTIPLIER (1 + (SpellDamageBuff − SpellDamageDebuff)/100),
     *  the factor Step 2 applies inside GetStatusEffectDamageModifier (also the Amethyst
     *  gamble's spell arm). Single source for the transient layer. 1.0 when none. */
    float GetTransientSpellDamageFactor() const;

    /** Physical mirror of GetEffectiveSpellDamage — fully-layered RawDamage scalar:
     *  (innate GetEvolutionModifiedRawDamage + equipment BonusRawDamage) × stone × transient,
     *  then the [0,2] normalization clamp. Composed from the three per-layer helpers below,
     *  which DamageCalculator DRY-sources at its own (unchanged) physical step order. For
     *  non-pipeline / future composed consumers (e.g. AI threat scoring); the pipeline does
     *  NOT read it (it composes per-layer with call-specific terms interleaved). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveRawDamage() const;

    /** L2 — additive equipment RawDamage term (BonusRawDamage × per-point), the value Step 1
     *  of CalculateDamage adds into AttackerMult. Physical mirror of GetEquipmentSpellDamageTerm.
     *  0 when no loadout / no BonusRawDamage. */
    float GetEquipmentRawDamageTerm() const;

    /** L3 — fusion-aware attached-stone RawDamage MULTIPLIER (1 + stone%/100), the factor
     *  Step 1.25 applies to RunningDamage. Physical mirror of GetStoneSpellDamageFactor.
     *  1.0 when none. */
    float GetStoneRawDamageFactor() const;

    /** L4 — transient RawDamage MULTIPLIER (1 + (RawDamageBuff − RawDamageDebuff)/100), the
     *  factor Step 2 applies (physical arm) inside GetStatusEffectDamageModifier. Physical
     *  mirror of GetTransientSpellDamageFactor. 1.0 when none. */
    float GetTransientRawDamageFactor() const;

    /** Effective ActionSpeed MULTIPLIER (Pattern P, cluster 5g) — the animation/attack-pacing
     *  scalar: CalculateAnimationSpeed() clamped ALONE at STAT_MULT_CAP (×1.5), THEN equipment
     *  BonusActionSpeed (per-point read as a fraction) × attached ActionSpeedStone × transient
     *  ActionSpeedBuff/Debuff, bounded by the [0, STAT_MODIFIER_MAX ×2.0] compose ceiling.
     *  Returns a pure ×1.0–×2.0 multiplier — montage BaseAnimSpeed + per-action ActionMods stay
     *  at the ActionExecutor call site. ×1.0 at zero gear (byte-identical with no speed gear). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveActionSpeed() const;

    /** Effective SpellSpeed MULTIPLIER (Pattern P, cluster 5g) — Mind/cast mirror of
     *  GetEffectiveActionSpeed: CalculateSpellSpeed() clamped ALONE at STAT_MULT_CAP (×1.5), THEN
     *  BonusSpellSpeed × attached SpellSpeedStone × transient SpellSpeedBuff/Debuff, bounded by
     *  [0, ×2.0]. Pure multiplier; BaseAnimSpeed + ActionMods stay at the call site. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveSpellSpeed() const;

    /** Gear-beyond MULTIPLIER for the attacker's defense-window speed term (cluster A1). Returns the
     *  same gear LAYERS GetEffectiveActionSpeed/SpellSpeed compose — evolution-pillar modifier (crystal
     *  + equipment pillar% + pillar buff) × Bonus{Action,Spell}Speed (per-point fraction) × attached
     *  {Action,Spell}SpeedStone × transient {Action,Spell}SpeedBuff/Debuff — but as a bare multiplier
     *  on the RAW ±0.25-capped CalculateSpeedWindowPenalty term, NOT the play-rate getter (its ×1.5
     *  cap + ×400 movement lineage would distort the seconds math — see CharacterData.h :537).
     *  Type-aware: physical → ActionSpeed/Body, spell → SpellSpeed/Mind. 1.0 at zero gear. */
    float SpeedWindowGearFactor(EActionType AttackType) const;

    /** Gear-beyond MULTIPLIER for the DEFENDER's defense-window Reflex term (cluster B-5) — the Body
     *  mirror of SpeedWindowGearFactor. Composes the Reflex gear LAYERS as multiplicative fractions:
     *  evolution-pillar modifier (crystal + equipment Body% + pillar buff, as a ratio over RAW Body)
     *  × BonusReflex (per-point fraction, B-2) × attached ReflexStone (B-3) × transient ReflexBuff/Debuff
     *  (B-4) — a bare multiplier on the RAW ≤0.25-capped CalculateReflexWindowBonus term. Reflex ADDS to
     *  the window (defender widens), so this scales HOW MUCH it widens. 1.0 at zero Reflex gear. */
    float ReflexWindowGearFactor() const;

    // ==================== ACTION PIPS (B-170a, ActionPips.md §2, §3.1) ====================

    /** The action-point sources (FWoRActionPointLayers). No asset authors action points yet (Q-170a). */
    FWoRActionPointLayers GetActionPointLayers() const;

    /** The composed action points (gear + evolutions + buffs; +25 and +50 make 75). */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetActionPoints() const;

    /** B-645 (D-282 final): GetMaxActionsBase with the Max Actions Buff / Debuff, within the floor and the cap. */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetMaxActions() const;

    /** B-645 (D-282 final): Max Actions before buffs: the Body pillar level's capacity, filled by the Reflex points
     *  (ActionPipsRules::MaxActionsForBodyAndReflex, the one place the source is chosen). */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetMaxActionsBase() const;

    /** B-645 (D-282 final): Max Actions' capacity from the Body pillar level (GetWorldBody). */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetMaxActionsCapacity() const;

    /** B-645 (D-282 final): the character's Reflex points plus gear's at their tier worth (no Body multiplier). */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetReflexPointsForActions() const;

    /** The action points toward the next Max Action (175 -> 75), for "Max 3 (+75/100)". */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetActionPointProgress() const;

    /** Added to the action points by wor.Actions.AddPoints (UActionPipsDebug), so Max Actions can be
     *  checked in PIE before any asset authors action points. Not saved, not replicated. */
    UPROPERTY(Transient)
    int32 DebugActionPoints = 0;

    /** OBSOLETE (B-170i): nothing reads it since the regain moved to the Reflex value; kept until PIE.
     *  Reflex's share of its window range, 0..1, read as the defense window reads it: the stat term
     *  (CalculateReflexWindowBonus) x its gear factor (ReflexWindowGearFactor), over WINDOW_CAP_SECONDS. */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    float GetReflexRegainShare() const;

    /** B-170i (Crown, 2026-11-12): the Reflex value the regain reads: the character's own Reflex points plus the
     *  gear's (each gear point already at its tier's worth, GetActiveStatBonus), x the Body multiplier with every
     *  external lift (crystal, gear pillar, buffs, over-cap: GetEvolutionModifiedBody). Reflex stones and Reflex
     *  buffs (percent) widen the defense window only. Never below 0. */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    float GetRegainReflexValue() const;

    /** B-170i: the Reflex value per +1 regain: REGAIN_STEP x the natural Body multiplier (the character's own
     *  Body level only), so levelling Body cancels out. */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    float GetRegainReflexStep() const;

    /** Actions regained per turn: 1 + one per whole step of Reflex value (ActionPipsRules::RegainForReflexValue). */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetActionRegain() const;

    /** "Regain 2 (Reflex 18.0 / 30.0)" (ActionPipsRules::RegainString), for wor.Actions.Print. */
    FString GetActionRegainString() const;

    // Server only, like the EP functions (B-131): plain calls run on the authority. Each broadcasts
    // OnActionsChanged when the count changes.

    /** Fight start: a full bank, Max (B-645, D-282; was D-274's 1). Clears the per-turn counts, Second Wind and the
     *  Action Stone count. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    void ResetActionsForFight();

    /** A turn's regain: never past Max, nothing at or above it (BankAfterRegain). */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    void RegainActions();

    /** +Amount; past Max only with bMayPassMax (Emerald, Gain Action); the extra lasts until the holder's turn ends
     *  (ExpireActionsAboveMax, Q-170f2). */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    void GainActions(int32 Amount, bool bMayPassMax);

    /** Q-170j: one more action that cost actions this turn (SkillsUsedThisTurn). Server only. */
    void NoteSkillUsed();

    /** B-645 (D-282): one more action of Category this turn (Skill, Utility, Defend; Free counts nothing). Server only. */
    void NoteActionUsed(EWoRActionCategory Category);

    /** B-645 (D-282): a Position (row move) this turn: one Utility, once a turn. Server only. */
    void NotePositionUsed();

    /** B-645: what the holder used this turn, for ActionPipsRules::CanUseCategory. */
    FWoRTurnActionUse GetTurnActionUse() const;

    /** Q-170j: the holder's turn starts (or a fight): no skills used yet (B-645: nor Utility, Defend, Position). Server only. */
    void ResetSkillsUsedThisTurn();

    /** B-645 (D-282): the Action Stone in the stone socket of the weapon in hand, if any (only the weapon in hand counts). */
    bool GetActionStoneInHand(FCrystalId &OutStone) const;

    /** B-645 (D-282): Second Wind for Turns of the holder's next turn starts (+1 action each); a second use restarts
     *  the count, never stacks. Server only. */
    void StartSecondWind(int32 Turns);

    /** B-645 (D-282): the turn-start gains past the +1 regain: the Action Stone in hand counts one turn and gains at its
     *  count; Second Wind gives its +1. The gains may pass Max (bonus actions, lost at turn end, as Gain Action's). The
     *  orchestrator calls it after the regain and before the waiting changes. Server only. */
    void ApplyTurnStartActionGains();

    /** Pays an action cost: false, and nothing spent, when Amount is not positive or above CurrentActions. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    bool SpendActions(int32 Amount);

    /** -Amount from an effect (Lose Action, a status break): never below 0. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    void LoseActions(int32 Amount);

    /** Q-170f2 (Crown, 2026-11-12): the holder's turn ends, so actions above Max are lost (a bonus, or a bank above a
     *  lowered Max, Q-170f3); banked actions up to Max carry over (ActionPipsRules::BankAtTurnEnd). The orchestrator calls it at each of the holder's own
     *  turn ends in an action-pips fight. Server only. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    void ExpireActionsAboveMax();

    /** B-170d: the net Max Actions Buff minus Debuff held (whole actions); 0 without an effect manager. */
    int32 GetMaxActionsChange() const;

    /** B-170d (ActionPips.md §1 step 2): Change (+gain / -loss) lands at the holder's TurnsLeft-th turn start from now
     *  (1 = the next). Server only; ignored at 0 change or TurnsLeft below 1 (a change "now" calls Gain / LoseActions). */
    void AddWaitingActionChange(int32 Change, int32 TurnsLeft, bool bMayPassMax);

    /** B-170d (ActionPips.md §1 step 2): counts one turn start on every waiting change and lands those due: the gains
     *  first, then the losses (a loss is never wasted on an empty bank). The orchestrator calls it after the regain
     *  and before the 0-action check. */
    void ApplyWaitingActionChanges();

    /** B-170d (D-064): drops every waiting change. The orchestrator calls it at every fight start and end, so none
     *  outlives its fight. */
    void ClearWaitingActionChanges();

    const TArray<FWoRWaitingActionChange> &GetWaitingActionChanges() const { return WaitingActionChanges; }

    /** "+1 next turn, -1 in 2 turns", or "none" (wor.Actions.Print). */
    FString GetWaitingActionChangesString() const;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnActionsChanged OnActionsChanged;

    /** One-call snapshot of the effective layered stats (FEffectiveStats). Each field
     *  is the verbatim return of an existing getter. Additive convenience for snapshot
     *  consumers (e.g. the crystal-wear input cluster); existing direct-getter callers
     *  are unaffected. See the struct's SpellDamage field note — it is the composed
     *  scalar (BD + wear read it; the damage pipeline must not). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    FEffectiveStats GetEffectiveStats() const;

    /** Effective Efficiency cost/drain multiplier: innate (crystal-aware Mind) +
     *  equipment BonusEfficiency + attached EfficiencyStone, all as reductions under
     *  ONE clamp. The sole Efficiency getter — drives BD drain / durability / EP cost.
     *  Collapses to the innate-only term when the owner has no BonusEfficiency and no
     *  EfficiencyStone. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveEfficiencyMultiplier() const;

    /** The composed Efficiency cost REDUCTION (GetStatLayers), [0, EFFICIENCY_GEAR_CEILING]; the multiplier
     *  is 1 - this. 0 without CharacterData. */
    float GetEffectiveEfficiencyReduction() const;

    /** Crystal-aware StatusMultiplier — mirrors
     *  UCharacterData::CalculateStatusMultiplier but uses
     *  GetEvolutionModifiedSpirit() in place of GetEffectiveSpirit().
     *  Returns 1+frac like the raw formula. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedStatusMultiplier() const;

    /** Crystal-aware Spirit-Resistance STAT term, capped ALONE at UNIVERSAL_STAT_CAP (0.5) — the
     *  stat-layer base for the multiplicative "general" resistance bucket (cluster A2). Clamped at 0.5
     *  (not RESISTANCE_MAX 1.0) so the crystal-boosted stat can't reach the full ceiling ALONE and blow
     *  the +50% stat cap; equipment/stone multiply it past 0.5, element/curse add on top. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetCrystalResistanceStatCapped() const;

    /** THE single source of truth for a character's effective StatusMultiplier (T3 consolidation):
     *  general permanent gear MULTIPLICATIVE (stat capped ×1.5 alone, then BonusStatusMultiplier +
     *  StatusStone past it) × MULTIPLICATIVE transient ×(1 + (StatusMultiplierBuff − Debuff)/100),
     *  clamped [0, 2.0]. Read by the live buildup (AddStatusBuildup), the BD overload bake, AND
     *  crystal-wear — lockstep by construction (GetSourceStatusMultiplierFactor was retired). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveStatusMultiplier() const;

    /** Element-AGNOSTIC composed self-resistance for the crystal-wear CONTROL term:
     *  innate (raw, unclamped) + equipment BonusResistance + attached ResistanceStone +
     *  transient ModifyStatusResist (the blanket channel — NOT the element-matched
     *  ResistanceBuff/Debuff). Deliberately NOT the StatusBuildupManager element-matched
     *  defense aggregate, and NO inner [0/-1, MAX] clamp (wear's ControlFactor bounds it).
     *  A ResistanceStone/resist-buff raises this → more control → less wear. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveResistance() const;

    // ========================================
    // BROKEN DARKNESS STATE
    // ========================================

    /**
     * Returns true if this character is currently behaviourally Broken Darkness.
     * Direct model: returns the runtime bIsBrokenDarkness flag — true for a
     * born-BD (seeded at init by UCharacterData::bBrokenDarknessInnate via the
     * auto-flip) OR a runtime-transformed character; the arc-2 switch flips it
     * both ways. Current-state only — born-nature is queried separately via
     * UCharacterData::bBrokenDarknessInnate.
     *
     * All BD-aware code should call this helper rather than checking
     * InnateElement or bIsBrokenDarkness directly (the EP gates excepted).
     */
    UFUNCTION(BlueprintPure, Category = "BrokenDarkness")
    bool IsBrokenDarkness() const;

    /**
     * Server-only: set the runtime BD flag. Called by
     * BrokenDarknessManager::TriggerTransformation on a successful break roll.
     * CurrentEP carries over — the energy held at transformation becomes the
     * new BD's starting absorption buffer.
     */
    UFUNCTION(BlueprintCallable, Category = "BrokenDarkness")
    void ServerSetBrokenDarkness(bool bNewState);

    /**
     * Display-time element for UI. Delegates to UCharacterData::GetElement
     * (Caster → InnateElement; others → Generic); Generic when no CharacterData
     * is set. A BD reads as Darkness here (its innate element) — BD identity is
     * NOT a distinct element value. UI that needs the BD tint/label queries
     * IsBrokenDarkness() and uses the ElementColors::BrokenDarkness constant
     * (e.g. CombatCommandMenuSubsystem refraction tint).
     *
     * UI callers should prefer this over reading InnateElement directly.
     * Gameplay-internal reads (ActionExecutor element resolution, BD validation)
     * keep their existing paths — those already reason about the underlying
     * CharacterData.
     */
    UFUNCTION(BlueprintPure, Category = "Character|Element")
    ESpellElement GetDisplayElement() const;

    // ========================================
    // WORLD STATS (runtime layer — §7 LOCKED MODEL)
    // ========================================
    // Layering (Option A — one live value per pillar):
    //   live = asset baseline (UCharacterData::WorldXLevel) + head-start (persistent) + earned/bought (run).
    // Live is the combat value (C2 repoints readers here, off the asset). Run reset re-seeds (asset +
    // head-start), wiping earned. Head-start is the per-character persistent floor (not saved yet: B-348b, dormant
    // until a save system exists — mirrors bIsBrokenDarkness above).

    /** Live combat world-stat value (per pillar). Run-scoped — NOT SaveGame; re-seeded each run.
     *  Combat's requirement reads use it (B-217, FWorldPillarLevels::FromComponent). */
    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 LiveWorldMind = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 LiveWorldBody = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 LiveWorldSpirit = 0;

    /** Head-start allocation (per pillar) — the starting floor raised by §8 perks. B-348b: a rostered member's copy of
     *  FPartyMember::HeadStart* (its saved home), read at each seed and written back by SetHeadStartAllocation; an
     *  enemy or a pawn outside a party keeps it here only. Capped at HEAD_START_BUDGET total across pillars. */
    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 HeadStartMind = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 HeadStartBody = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 HeadStartSpirit = 0;

    /** How many world-stat points were BOUGHT this run — drives the escalating vendor price (C4).
     *  Run-scoped (NOT SaveGame; reset by ResetRunWorldStats). ⚠️ ONE shared counter across all
     *  pillars for now (simplest ramp) — flagged as a tuning call (could go per-pillar later). */
    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 WorldStatPurchaseCount = 0;

    // ---- Accessors (the C2 repoint target — read these instead of CharData->WorldXLevel) ----

    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldMind() const { return LiveWorldMind; }

    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldBody() const { return LiveWorldBody; }

    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldSpirit() const { return LiveWorldSpirit; }

    /** B-364: this run's over-cap points on Pillar (0-3; OverCapRules). Each lifts the pillar's sub-stats by 5 %. */
    int32 GetOverCapPoints(EWorldPillar Pillar) const;

    /** Pillar-keyed live read — for the earn/buy ops (C3/C4) that take an EWorldPillar. */
    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldStat(EWorldPillar Pillar) const;

    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldStatPurchaseCount() const { return WorldStatPurchaseCount; }

    // ---- Ops ----

    /** Seed the live values: Live[X] = asset WorldXLevel + HeadStart[X], per pillar (clamped to
     *  LIVE_MAX). Called at spawn (BeginPlay) and by ResetRunWorldStats. Idempotent. */
    void SeedWorldStats();

    /** Run reset: re-seed live (asset + head-start, wiping earned) AND zero the vendor ramp. */
    UFUNCTION(BlueprintCallable, Category = "Stats|World")
    void ResetRunWorldStats();

    /** Grant earned world-stat points to a pillar (combat-win faucet, C3). Live[Pillar] += N, clamped
     *  to LIVE_MAX. Returns false if N<=0 or the pillar is already at cap. */
    UFUNCTION(BlueprintCallable, Category = "Stats|World")
    bool AddEarnedWorldStat(EWorldPillar Pillar, int32 N = 1);

    /** Set the head-start allocation (the respec + the "in-run allocation self-saves" write).
     *  Rejects (returns false) if any is negative or M+B+S exceeds HEAD_START_BUDGET. On success,
     *  re-seeds live so the new floor takes effect. ⚠️ Re-seed WIPES earned this run (Option A has no
     *  separate earned store) — fine if respec is a hub/between-runs action; flag if mid-run respec
     *  must preserve earned. */
    UFUNCTION(BlueprintCallable, Category = "Stats|World")
    bool SetHeadStartAllocation(int32 M, int32 B, int32 S);

    /** Bump the run purchase counter after a successful vendor buy (called by C4's BuyWorldStat). */
    void IncrementPurchaseCount();

    /** B-115: this character's party record when it is a rostered member, for the carried
     *  crystal and absorption state; null for an enemy or outside a party. B-223b: the orchestrator asks it
     *  which fallen or standing members roll a level drop. */
    const struct FPartyMember *FindCarriedPartyMember() const;

private:
    /** What RecomputeMaxPools built MaxHP / MaxEP from (GetMaxHPLayers / GetMaxEPLayers). */
    FWoRPoolLayers MaxHPLayers;
    FWoRPoolLayers MaxEPLayers;


    /** B-223 (D-102): the run that keeps this party member's earned pillar levels across level travel, and its
     *  key there; null for an enemy, outside a party or without a game instance. */
    class UTrialRunSubsystem *FindRunLevelStore(FName &OutKey) const;

    /** Mutable pointer to a pillar's live field — the single dispatch for the pillar-keyed ops. */
    int32 *LiveFieldFor(EWorldPillar Pillar);

    // ========================================
    // REPLICATION CALLBACKS
    // ========================================

    UFUNCTION()
    void OnRep_CurrentHP();

    UFUNCTION()
    void OnRep_CurrentEP();

    UFUNCTION()
    void OnRep_CurrentActions();

    UFUNCTION()
    void OnRep_SkillsUsedThisTurn();

    /** Writes CurrentActions on the authority and broadcasts OnActionsChanged when it changed. */
    void SetCurrentActions(int32 NewActions);

    /** Per-fight (B-170d, D-064): gains and losses waiting for a later turn start. Server only, not replicated,
     *  not saved; the orchestrator clears them at every fight start and in FinishCombat, whatever the switch. */
    TArray<FWoRWaitingActionChange> WaitingActionChanges;

    UFUNCTION()
    void OnRep_bIsAlive();

    UFUNCTION()
    void OnRep_bIsBrokenDarkness();

    // ========================================
    // INTERNAL HELPERS
    // ========================================

    void CheckDeath();
    bool HasServerAuthority() const;
    int32 CalculateMaxHealth() const;
    int32 CalculateMaxEnergy() const;

    /** Cached SkillEffectManager accessor — lazily resolves the GameInstance subsystem
     *  and re-resolves whenever the cache is null. Honours "never cache subsystem
     *  pointers across PIE sessions": a fresh component starts with a null cache and
     *  re-fetches. Mirrors UDamageCalculator::GetSkillEffectManager. Same subsystem
     *  pointer as the prior inline GetWorld()->GetGameInstance()->GetSubsystem reads,
     *  so every routed site stays byte-identical. */
    USkillEffectManager *GetSkillEffectManager() const;

    UPROPERTY()
    mutable USkillEffectManager *CachedSkillEffectManager = nullptr;

    /** GetHealingBoostAtDeath. Per-fight state on the fighter (D-064); server side, read by the revive that uses it. */
    float HealingBoostAtDeath = 0.0f;
};