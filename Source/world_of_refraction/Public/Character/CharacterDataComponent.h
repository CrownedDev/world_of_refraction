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
    constexpr int32 LIVE_MAX = StatConstants::MAX_WORLD_STAT_LEVEL;

    constexpr int32 HEAD_START_BUDGET = 4;
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHPChanged, int32, CurrentHP, int32, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEPChanged, int32, CurrentEP, int32, MaxEP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActionsChanged, int32, CurrentActions, int32, MaxActions);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDied, AActor *, DeadActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnResurrected, AActor *, ResurrectedActor);

class USkillEffectManager;
struct FCrystalId;

/** FEffectiveStats — a one-call snapshot of a character's effective (layered) stats, packed by UCharacterDataComponent::GetEffectiveStats. */
USTRUCT(BlueprintType)
struct FEffectiveStats
{
    GENERATED_BODY()

    /** Composed 4-layer SpellDamage scalar = GetEffectiveSpellDamage() ((innate+equipment) × stone × transient). */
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

    /** Re-runs RecomputeMaxPools when a transient pool (MaxHP/MaxEnergy) buff/debuff applies or expires on this owner. */
    UFUNCTION()
    void HandlePoolEffectChanged(AActor *Target, const FActiveSkillEffect &Effect);

    /** Reference to character template (set in editor/BP). Replicated (B-131); sent only when it changes. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Character")
    UCharacterData *CharacterData;

    /** The party member this pawn plays (FPartyMember::MemberId), stamped by ABattleGameMode before spawn finishes so two copies of one character each find their own slot (vitals, formation, pool key, commander). */
    UPROPERTY(BlueprintReadOnly, Replicated, Category = "Character")
    FGuid PartyMemberId;

    void StampPartyMember(const FGuid &MemberId);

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

    /** Per-fight (B-170a, D-064): the banked actions (ActionPips.md §3.1). */
    UPROPERTY(ReplicatedUsing = OnRep_CurrentActions, BlueprintReadOnly, Category = "Combat|Actions")
    int32 CurrentActions = 0;

    /** Per-fight (Q-170j, Crown 2026-11-12): actions that cost actions used this turn, at most ActionPipsConstants::SKILLS_PER_TURN_MAX. */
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

    // Q-611, D-064
    bool bCannotFall = false;

    bool bTrainingDummy = false;

    /** Per-fight (B-071): the local player drives this character through the command menu although the PlayerController doesn't possess it (a Player-controlled party member, D-004). */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "Combat")
    bool bPlayerDriven = false;

    /** Per-fight (B-346): the AI seat's difficulty when this party member is an AI seat (set at spawn
     *  from FPartyMember::AISeatDifficulty, default Medium). Read through CombatControl::GetAISeatDifficulty. */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "Combat")
    EAIDifficulty AISeatDifficulty = EAIDifficulty::Medium;

    /** Per-fight (S-79): a boss phase's element change replaces the innate element for the rest of the fight. */
    void SetFightElement(ESpellElement Element);

    /** The innate element in this fight: a boss phase's change (S-79), else the character's own InnateElement. */
    ESpellElement GetFightInnateElement() const;

    /** Runtime "is currently BD" state — the SOLE authority for BD-ness (direct model). (D-059) */
    UPROPERTY(ReplicatedUsing = OnRep_bIsBrokenDarkness, VisibleAnywhere, BlueprintReadOnly, Category = "Combat|BrokenDarkness")
    bool bIsBrokenDarkness = false;

    /** Initialize HP/EP from CharacterData template */
    UFUNCTION(BlueprintCallable, Category = "Character")
    void InitializeFromTemplate();

    /** Reset to full HP/EP */
    UFUNCTION(BlueprintCallable, Category = "Character")
    void ResetToMax();

    /** Recompute MaxHP / MaxEP using the crystal-modified Body/Spirit pillars plus the active loadout's BonusMaxHP / BonusMaxEnergy contribution. */
    UFUNCTION(BlueprintCallable, Category = "Character")
    void RecomputeMaxPools();

    // Q-042u
    bool GetMaxHPLayers(FWoRPoolLayers &OutLayers) const;
    bool GetMaxEPLayers(FWoRPoolLayers &OutLayers) const;

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerTakeDamage(int32 Damage);

    /** S-135, S-137: returns the HP really gained: after the boss heal cap (S-79) and up to max HP; 0 when none. */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    int32 ServerHeal(int32 Amount);

    /** S-79 (Q-S79d): one heal restores at most this share of max HP for the rest of the fight (0: no cap); set on a Boss-rank enemy. */
    void SetFightHealCap(float ShareOfMaxHP) { FightHealCapShare = FMath::Max(0.0f, ShareOfMaxHP); }

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerSetHP(int32 NewHP);

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerSpendEnergy(int32 Amount);

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerGainEnergy(int32 Amount);

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerSetEP(int32 NewEP);

    /** Server-only: Broken Darkness absorption-energy gain. */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerGainBrokenDarknessEnergy(int32 Amount, int32 AbsoluteMax);

    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ServerResurrect(int32 HPToRestore);

    // D-253
    int32 GetBoostedRevivalHP(float MaxHPFraction, float HealingBoostPercent) const;

    // D-253
    float GetHealingBoostAtDeath() const { return HealingBoostAtDeath; }

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnHPChanged OnHPChanged;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnEPChanged OnEPChanged;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnDied OnDied;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnResurrected OnResurrected;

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

    /** Crystal-aware Luck: pillar-scaled against GetEvolutionModifiedSpirit plus the active loadout's BonusLuck contribution. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEquipmentModifiedLuck() const;

    /** Luck-modified probability: BaseChance + (normalized Luck × LuckMaxBonus), where the normalized Luck is FMath::Min(GetEquipmentModifiedLuck()/LUCK_RAW_MAX, 1) — upper-clamped, negatives pass (curse model: a negative result simply never fires in a roll). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetLuckModifiedChance(float BaseChance, float LuckMaxBonus) const;

    bool RollLuckChance(float BaseChance, float LuckMaxBonus) const;

    /** Crystal-aware derived-stat helpers. */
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

    /** Fully-layered SpellDamage scalar: innate (GetEvolutionModifiedSpellDamage) + equipment BonusSpellDamage, then ×stone ×transient. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveSpellDamage() const;

    bool GetStatLayers(ESubStat Stat, FWoRStatLayers &OutLayers) const;

    bool GetPillarLayers(EWorldPillar Pillar, FWoRStatLayers &OutLayers) const;

    float GetEquipmentSpellDamageTerm() const;

    float GetStoneSpellDamageFactor() const;

    float GetTransientSpellDamageFactor() const;

    /** Physical mirror of GetEffectiveSpellDamage — fully-layered RawDamage scalar: (innate GetEvolutionModifiedRawDamage + equipment BonusRawDamage) × stone × transient, then the [0,2] normalization clamp. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveRawDamage() const;

    float GetEquipmentRawDamageTerm() const;

    float GetStoneRawDamageFactor() const;

    float GetTransientRawDamageFactor() const;

    /** Effective ActionSpeed MULTIPLIER (Pattern P, cluster 5g) — the animation/attack-pacing scalar: CalculateAnimationSpeed() clamped ALONE at STAT_MULT_CAP (×1.5), THEN equipment BonusActionSpeed (per-point read as a fraction) × attached ActionSpeedStone × transient ActionSpeedBuff/Debuff, bounded by the [0, STAT_MODIFIER_MAX ×2.0] compose ceiling. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveActionSpeed() const;

    /** Effective SpellSpeed MULTIPLIER (Pattern P, cluster 5g) — Mind/cast mirror of GetEffectiveActionSpeed: CalculateSpellSpeed() clamped ALONE at STAT_MULT_CAP (×1.5), THEN BonusSpellSpeed × attached SpellSpeedStone × transient SpellSpeedBuff/Debuff, bounded by [0, ×2.0]. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveSpellSpeed() const;

    float SpeedWindowGearFactor(EActionType AttackType) const;

    float ReflexWindowGearFactor() const;

    // Q-170a
    FWoRActionPointLayers GetActionPointLayers() const;

    /** The composed action points (gear + evolutions + buffs; +25 and +50 make 75). */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetActionPoints() const;

    /** GetMaxActionsBase with the Max Actions Buff / Debuff, within the floor and the cap. (D-282) */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetMaxActions() const;

    /** Max Actions before buffs: the Body pillar level's capacity, filled by the Reflex points (ActionPipsRules::MaxActionsForBodyAndReflex, the one place the source is chosen). (D-282) */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetMaxActionsBase() const;

    /** Max Actions' capacity from the Body pillar level (GetWorldBody). (D-282) */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetMaxActionsCapacity() const;

    /** The character's Reflex points plus gear's at their tier worth (no Body multiplier). (D-282) */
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

    /** The Reflex value the regain reads: the character's own Reflex points plus the gear's (each gear point already at its tier's worth, GetActiveStatBonus), x the Body multiplier with every external lift (crystal, gear pillar, buffs, over-cap: GetEvolutionModifiedBody). */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    float GetRegainReflexValue() const;

    /** The Reflex value per +1 regain: REGAIN_STEP x the natural Body multiplier (the character's own Body level only), so levelling Body cancels out. */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    float GetRegainReflexStep() const;

    /** Actions regained per turn: 1 + one per whole step of Reflex value (ActionPipsRules::RegainForReflexValue). */
    UFUNCTION(BlueprintPure, Category = "Combat|Actions")
    int32 GetActionRegain() const;

    FString GetActionRegainString() const;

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

    // Q-170j
    void NoteSkillUsed();

    // D-282
    void NoteActionUsed(EWoRActionCategory Category);

    // D-282
    void NotePositionUsed();

    FWoRTurnActionUse GetTurnActionUse() const;

    // Q-170j
    void ResetSkillsUsedThisTurn();

    // D-282
    bool GetActionStoneInHand(FCrystalId &OutStone) const;

    // D-282
    void StartSecondWind(int32 Turns);

    // D-282
    void ApplyTurnStartActionGains();

    /** Pays an action cost: false, and nothing spent, when Amount is not positive or above CurrentActions. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    bool SpendActions(int32 Amount);

    /** -Amount from an effect (Lose Action, a status break): never below 0. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    void LoseActions(int32 Amount);

    /** The holder's turn ends, so actions above Max are lost (a bonus, or a bank above a lowered Max, Q-170f3); banked actions up to Max carry over (ActionPipsRules::BankAtTurnEnd). */
    UFUNCTION(BlueprintCallable, Category = "Combat|Actions")
    void ExpireActionsAboveMax();

    int32 GetMaxActionsChange() const;

    void AddWaitingActionChange(int32 Change, int32 TurnsLeft, bool bMayPassMax);

    void ApplyWaitingActionChanges();

    // D-064
    void ClearWaitingActionChanges();

    const TArray<FWoRWaitingActionChange> &GetWaitingActionChanges() const { return WaitingActionChanges; }

    FString GetWaitingActionChangesString() const;

    UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
    FOnActionsChanged OnActionsChanged;

    /** One-call snapshot of the effective layered stats (FEffectiveStats). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    FEffectiveStats GetEffectiveStats() const;

    /** Effective Efficiency cost/drain multiplier: innate (crystal-aware Mind) + equipment BonusEfficiency + attached EfficiencyStone, all as reductions under ONE clamp. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveEfficiencyMultiplier() const;

    float GetEffectiveEfficiencyReduction() const;

    /** Crystal-aware StatusMultiplier — mirrors
     *  UCharacterData::CalculateStatusMultiplier but uses
     *  GetEvolutionModifiedSpirit() in place of GetEffectiveSpirit().
     *  Returns 1+frac like the raw formula. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEvolutionModifiedStatusMultiplier() const;

    /** Crystal-aware Spirit-Resistance STAT term, capped ALONE at UNIVERSAL_STAT_CAP (0.5) — the stat-layer base for the multiplicative "general" resistance bucket (cluster A2). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetCrystalResistanceStatCapped() const;

    /** THE single source of truth for a character's effective StatusMultiplier (T3 consolidation): general permanent gear MULTIPLICATIVE (stat capped ×1.5 alone, then BonusStatusMultiplier + StatusStone past it) × MULTIPLICATIVE transient ×(1 + (StatusMultiplierBuff − Debuff)/100), clamped [0, 2.0]. */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveStatusMultiplier() const;

    /** Element-AGNOSTIC composed self-resistance for the crystal-wear CONTROL term: innate (raw, unclamped) + equipment BonusResistance + attached ResistanceStone + transient ModifyStatusResist (the blanket channel — NOT the element-matched ResistanceBuff/Debuff). */
    UFUNCTION(BlueprintPure, Category = "Combat|Stats")
    float GetEffectiveResistance() const;

    /** Returns true if this character is currently behaviourally Broken Darkness. */
    UFUNCTION(BlueprintPure, Category = "BrokenDarkness")
    bool IsBrokenDarkness() const;

    /** Server-only: set the runtime BD flag. */
    UFUNCTION(BlueprintCallable, Category = "BrokenDarkness")
    void ServerSetBrokenDarkness(bool bNewState);

    /** Display-time element for UI. */
    UFUNCTION(BlueprintPure, Category = "Character|Element")
    ESpellElement GetDisplayElement() const;

    /** Live combat world-stat value (per pillar). Run-scoped — NOT SaveGame; re-seeded each run.
     *  Combat's requirement reads use it (B-217, FWorldPillarLevels::FromComponent). */
    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 LiveWorldMind = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 LiveWorldBody = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 LiveWorldSpirit = 0;

    /** Head-start allocation (per pillar) — the starting floor raised by §8 perks. */
    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 HeadStartMind = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 HeadStartBody = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 HeadStartSpirit = 0;

    /** How many world-stat points were BOUGHT this run — drives the escalating vendor price (C4). */
    UPROPERTY(BlueprintReadOnly, Category = "Stats|World")
    int32 WorldStatPurchaseCount = 0;

    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldMind() const { return LiveWorldMind; }

    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldBody() const { return LiveWorldBody; }

    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldSpirit() const { return LiveWorldSpirit; }

    int32 GetOverCapPoints(EWorldPillar Pillar) const;

    /** Pillar-keyed live read — for the earn/buy ops (C3/C4) that take an EWorldPillar. */
    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldStat(EWorldPillar Pillar) const;

    UFUNCTION(BlueprintPure, Category = "Stats|World")
    int32 GetWorldStatPurchaseCount() const { return WorldStatPurchaseCount; }

    void SeedWorldStats();

    /** Run reset: re-seed live (asset + head-start, wiping earned) AND zero the vendor ramp. */
    UFUNCTION(BlueprintCallable, Category = "Stats|World")
    void ResetRunWorldStats();

    /** Grant earned world-stat points to a pillar (combat-win faucet, C3). Live[Pillar] += N, clamped
     *  to LIVE_MAX. Returns false if N<=0 or the pillar is already at cap. */
    UFUNCTION(BlueprintCallable, Category = "Stats|World")
    bool AddEarnedWorldStat(EWorldPillar Pillar, int32 N = 1);

    /** Set the head-start allocation (the respec + the "in-run allocation self-saves" write). */
    UFUNCTION(BlueprintCallable, Category = "Stats|World")
    bool SetHeadStartAllocation(int32 M, int32 B, int32 S);

    void IncrementPurchaseCount();

    const struct FPartyMember *FindCarriedPartyMember() const;

private:
    FWoRPoolLayers MaxHPLayers;
    FWoRPoolLayers MaxEPLayers;

    // S-79
    UPROPERTY(Replicated, Transient)
    bool bHasFightElement = false;

    UPROPERTY(Replicated, Transient)
    ESpellElement FightElement = ESpellElement::None;

    // S-79 (Q-S79d): server-only, heals run there
    UPROPERTY(Transient)
    float FightHealCapShare = 0.0f;


    // D-102
    class UTrialRunSubsystem *FindRunLevelStore(FName &OutKey) const;

    int32 *LiveFieldFor(EWorldPillar Pillar);

    UFUNCTION()
    void OnRep_CurrentHP();

    UFUNCTION()
    void OnRep_CurrentEP();

    UFUNCTION()
    void OnRep_CurrentActions();

    UFUNCTION()
    void OnRep_SkillsUsedThisTurn();

    void SetCurrentActions(int32 NewActions);

    // D-064
    TArray<FWoRWaitingActionChange> WaitingActionChanges;

    UFUNCTION()
    void OnRep_bIsAlive();

    UFUNCTION()
    void OnRep_bIsBrokenDarkness();

    void CheckDeath();
    bool HasServerAuthority() const;
    int32 CalculateMaxHealth() const;
    int32 CalculateMaxEnergy() const;

    USkillEffectManager *GetSkillEffectManager() const;

    UPROPERTY()
    mutable USkillEffectManager *CachedSkillEffectManager = nullptr;

    // D-064
    float HealingBoostAtDeath = 0.0f;
};