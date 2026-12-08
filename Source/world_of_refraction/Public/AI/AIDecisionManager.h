
#pragma once

#include "CoreMinimal.h"
#include "Combat/WoRFightSubsystem.h"
#include "AI/EAIDifficulty.h"
#include "AI/AIDecisionConstants.h"
#include "AI/AIActionPips.h"
#include "Combat/Actions/ActionStructs.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/DefenseDifficulty.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "AIDecisionManager.generated.h"

class ACombatOrchestrator;
class UCharacterDataComponent;
class ULoadoutComponent;
class USkillEffectManager;
class UDamageCalculator;
class UActionExecutor;
class UDefenseSystem;
class UCharacterData;
class USkillDataBase;

/** S-108: one affordable pick and its score, for the near-best roll. */
struct FAIScoredSkill
{
    USkillDataBase *Skill = nullptr;
    float Score = 0.0f;
    bool bWeaponAttack = false;
};

enum class EAIActionChoice : uint8
{
    Attack,
    Spell,
    Ability,
    Defend
};

/**
 * Handles AI decision making during combat
 * Routes turn decisions through standard action pipeline
 */
UCLASS()
class WORLD_OF_REFRACTION_API UAIDecisionManager : public UWoRFightSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase &Collection) override;
    virtual void Deinitialize() override;

    /** Set the active combat orchestrator */
    UFUNCTION(BlueprintCallable, Category = "AI")
    void SetCombatOrchestrator(ACombatOrchestrator *Orchestrator);

    /** Clear combat reference */
    UFUNCTION(BlueprintCallable, Category = "AI")
    void ClearCombatOrchestrator();

    /**
     * Request AI decision for an actor's turn
     * Applies thinking delay based on difficulty, then submits action
     */
    UFUNCTION(BlueprintCallable, Category = "AI")
    void RequestDecision(AActor *AIActor);

    void CancelPendingDecision();

    /** The level ForActor plays at: a local-party member's AI seat setting (B-346, default Medium),
     *  else the encounter's difficulty. */
    UFUNCTION(BlueprintPure, Category = "AI")
    EAIDifficulty GetDifficultyFor(const AActor *ForActor) const;

    // D-083
    static TArray<USpellData *> GetUsableSpells(const ULoadoutComponent *Loadout);

    /** S-36: Easy's random spell pick casts a heal (IsHealPick) only at or under HealThreshold, the survival path's gate. */
    static TArray<USpellData *> GetEasySpellPicks(TArray<USpellData *> Spells, float HPFraction, float HealThreshold);

    /** S-125: a Self or Ally skill (its ETargetType), or an Anyone skill that cannot hurt, goes on the caster's own side:
     *  Self on the caster, Ally / Anyone on the ally it chose, else the caster. Any pick path may have aimed it at an enemy (Easy aimed every non-heal spell there).
     *  Returns whether the targets changed. */
    static bool AimOwnSideSkill(AActor *Caster, FAction &Action, const TArray<AActor *> &LivingAllies);

    // Q-063b, Q-199
    FAction BuildRandomAction(AActor *Actor) const;

    static float EstimateBaseStatusBuildup(const UCharacterDataComponent *AttackerComp, const USkillDataBase *Skill);

    /** S-79 (Q-S79a): an All-count skill aimed at an enemy hits every living enemy, as the player's does; the chosen one stays first.
     *  Returns whether the targets grew. */
    static bool ExpandGroupTargets(FAction &Action, const TArray<AActor *> &LivingEnemies);

    const FString &GetLastSpendOrBankString() const { return LastSpendOrBankString; }

    /** S-124 (QA, wor.AI.ForceNextSkill): Actor's next AI pick is Skill, in its kit or not, then the force clears.
     *  A Self / Ally skill goes on the caster; any other at the target the AI chose, else the first living enemy. */
    void ForceNextSkill(AActor *Actor, USkillDataBase *Skill);

    /** S-124: the fighter named (case-blind, part of the name) or the enemy at that index in the opposing party. */
    static AActor *FindFighterForDebug(const ACombatOrchestrator *Combat, const FString &NameOrIndex);

    /** S-124: a skill in Actor's kit by asset name (case-blind), else any skill asset of that name. */
    static USkillDataBase *FindSkillForDebug(const AActor *Actor, const FString &AssetName);

    void TrySynthesizeImpactDefense(AActor *Defender, AActor *Attacker, EActionType AttackType,
                                    int32 BaseDamage, float AttackSize,
                                    const FDefenseDifficultyTriple &ImpactDifficulty, double ImpactTime);

private:
    friend class FAIStatusQuerySpec;
    friend class FAIDamageEstimateSpec;
    friend class FAIInfusionLevelSpec;
    friend class FGASEffectReadsSpec;
    friend class FAIOneSkillPathSpec;
    friend class FAIBossSelfHealSpec;
    friend class FAIForceNextSkillSpec;
    friend class FAIEnemyRolesSpec;
    friend class FSpellSchoolSpec;
    friend class FAIActionPipsSpec;
    friend class FInfusionSameElementStackSpec;
    friend class FHealingStoneSpec;
    friend class FPotionsSpec;
    friend class FAIDefenseChoiceSpec;
    friend class USpellDataDebug;

    // D-064
    FAIPickNotes PickNotes;

    FString LastSpendOrBankString;

    TWeakObjectPtr<AActor> LastActedActor;
    int32 LastActedTurn = INDEX_NONE;

    void ResetActedThisTurn();

    // S-124: one forced pick at a time
    TWeakObjectPtr<AActor> ForcedSkillActor;
    UPROPERTY()
    TObjectPtr<USkillDataBase> ForcedSkill;

    /** S-124: replaces Action with the forced skill if Actor has one; returns whether it did. */
    bool TryForcedSkill(AActor *Actor, FAction &Action);

    /** S-142: after an ally-buff cast, its caster skips the support branch's buffs for as many of its own turns as the buff lasts
     *  (heals are not held). Counted once per turn number, so a turn with several actions counts once. */
    struct FBuffRest
    {
        int32 TurnsLeft = 0;
        int32 LastCountedTurn = INDEX_NONE;
    };
    TMap<TWeakObjectPtr<const AActor>, FBuffRest> BuffRests;
    void NoteSupportCast(const AActor *Actor, const FAction &Action, int32 TurnNumber);
    void CountDownBuffRest(const AActor *Actor, int32 TurnNumber);
    bool IsBuffResting(const AActor *Actor) const;

    bool CanPayActionsOrHold(AActor *Actor, int32 ActionCost, float Score);

    FAISpendOrBankDecision DecideSpendOrBank(AActor *Actor, const FAction &Pick) const;

    float GetActionWorth(AActor *Unit, AActor *Victim);

    float ScoreActionEffects(AActor *Attacker, AActor *Target, USkillDataBase *Skill);

    // Q-170f
    bool TryActionPipsEmerald(AActor *AIActor, const FCrystalId &EmeraldId, AActor *BestTarget, float BestScore,
                              FAction &OutEmerald);

    USkillEffectManager *GetSkillEffectManager() const;

    UActionExecutor *GetActionExecutor() const;

    /** Active combat reference */
    UPROPERTY()
    ACombatOrchestrator *CurrentCombat = nullptr;

    FTimerHandle ThinkingTimerHandle;

    /** Actor waiting for decision */
    UPROPERTY()
    AActor *PendingActor = nullptr;

    void ExecuteDecision();

    FAction BuildAction(AActor *AIActor);

    /** The turn's action as ExecuteDecision submits it: built (stun fallback, random skill or the pick), the S-124 force,
     *  the S-79 group, the S-125 own-side aim. bOutForced: the force was used. */
    FAction BuildTurnAction(AActor *Actor, bool bStunned, bool bRandomAction, bool &bOutForced);

    FAction BuildFallbackAction(AActor *AIActor) const;

    EAIActionChoice ChooseActionType(AActor *AIActor, ULoadoutComponent *Loadout);

    void GetThinkingDelayRange(EAIDifficulty Difficulty, float &OutMin, float &OutMax) const;

    float CalculateThinkingDelay(EAIDifficulty Difficulty) const;

    /** Defense system reference */
    UPROPERTY()
    UDefenseSystem *DefenseSystemRef = nullptr;

    EDefenseType ChooseDefenseType(AActor *Defender, float AttackSize, int32 BaseDamage, EAIDifficulty Difficulty) const;

    float GetDefenseAttemptChance(EAIDifficulty Difficulty) const;

    double CalculateDefenseDelta(EAIDifficulty AIDiff, EDefenseType ChosenType,
                                 const FDefenseDifficultyTriple &ImpactDifficulty,
                                 AActor *Defender, AActor *Attacker, EActionType AttackType) const;

    /** Get current difficulty from combat (the encounter's: it drives the enemies) */
    UFUNCTION(BlueprintPure, Category = "AI")
    EAIDifficulty GetCurrentDifficulty() const;

    int32 ScoreTarget(AActor *Attacker, AActor *Target, int32 EstimatedDamage);

    AActor *SelectBestTarget(AActor *Attacker, const TArray<AActor *> &Enemies);

    int32 EstimateBestDamage(AActor *Attacker, AActor *Target);

    // OBSOLETE (B-345): forwards to EstimateSkillDamage; kept until the one path is proven in PIE.
    int32 EstimateSpellDamage(AActor *Attacker, AActor *Target, USpellData *Spell, int32 InfusionLevel = 0, EInfusionSourceOption InfusionSource = EInfusionSourceOption::None) const;

    // OBSOLETE (B-345): forwards to EstimateSkillDamage.
    int32 EstimateAbilityDamage(AActor *Attacker, AActor *Target, UAbilityData *Ability, int32 InfusionLevel = 0, EInfusionSourceOption InfusionSource = EInfusionSourceOption::None) const;

    int32 EstimateActionDamage(AActor *Attacker, AActor *Target, const FAction &Action) const;

    int32 ComputeActionDamageEstimate(AActor *Attacker, AActor *Target, const FAction &Action) const;

    // D-064
    using FEstimateKey = TTuple<const AActor *, const AActor *, const USkillDataBase *, uint8, int32, uint8, uint8>;
    mutable TMap<FEstimateKey, int32> EstimateMemo;
    bool bEstimateMemoActive = false;

    mutable int32 EstimatePreviewCount = 0;
    mutable int32 EstimateMemoHitCount = 0;

    // OBSOLETE (B-345): forwards to EstimateSkillStatusScore.
    float EstimateStatusScore(AActor *Attacker, AActor *Target, USpellData *Spell);

    // OBSOLETE (B-345): forwards to EstimateSkillStatusScore.
    float EstimateStatusScore(AActor *Attacker, AActor *Target, UAbilityData *Ability);

    // OBSOLETE (B-345): forwards to CanAffordSkill.
    bool CanAffordSpell(AActor *Actor, USpellData *Spell, int32 InfusionLevel = 0) const;

    // OBSOLETE (B-345): forwards to CanAffordSkill.
    bool CanAffordAbility(AActor *Actor, UAbilityData *Ability, int32 InfusionLevel = 0) const;

    // D-136

    FAction MakeSkillAction(AActor *Attacker, AActor *Target, USkillDataBase *Skill, int32 InfusionLevel = 0,
                            EInfusionSourceOption InfusionSource = EInfusionSourceOption::None) const;

    int32 EstimateSkillDamage(AActor *Attacker, AActor *Target, USkillDataBase *Skill, int32 InfusionLevel = 0,
                              EInfusionSourceOption InfusionSource = EInfusionSourceOption::None) const;

    float EstimateSkillStatusScore(AActor *Attacker, AActor *Target, USkillDataBase *Skill);

    float ScoreSkill(AActor *Attacker, AActor *Target, USkillDataBase *Skill);

    bool CanAffordSkill(AActor *Actor, USkillDataBase *Skill, int32 InfusionLevel = 0) const;

    EInfusionSourceOption DecideSkillInfusionSource(AActor *Attacker, USkillDataBase *Skill) const;

    int32 DecideSkillInfusionLevel(AActor *Attacker, AActor *Target, USkillDataBase *Skill) const;

    USkillDataBase *ChooseBestSkill(AActor *AIActor, AActor *Target, const TArray<USkillDataBase *> &Candidates,
                                    float &OutBestScore, float &InOutUnaffordableBest, int32 &InOutUnaffordableCost,
                                    TArray<FAIScoredSkill> *OutScored = nullptr);
    /** S-108 (Q-S108): Medium and up pick by weight among the picks within NEAR_BEST_SCORE_SHARE of the top (seeded battle random);
     *  null when nothing scores above 0. One near pick draws no random number. */
    USkillDataBase *RollNearBest(const TArray<FAIScoredSkill> &Scored) const;
    /** S-108: the turns a skill waits after arming (0 = lands now). */
    int32 GetSkillActivationDelay(AActor *Actor, USkillDataBase *Skill) const;
    /** S-108: a wind-up is worth its score discounted by the turns until it lands (the Emerald's AIDelayDecay). */
    float ValueByLanding(AActor *Actor, USkillDataBase *Skill, float Score) const;
    /** S-108: a wind-up is not armed while one is armed already, nor at or under the survival gate (AILastStandHPThreshold). */
    bool MayArm(AActor *Actor, USkillDataBase *Skill);

    void ApplySkillChoice(AActor *AIActor, UCharacterDataComponent *CharComp, USkillDataBase *Skill, FAction &Action) const;

    static TArray<USkillDataBase *> GetOffensiveSkills(ULoadoutComponent *Loadout, EAIActionChoice Category);

    // D-146
    static bool IsOffensiveSpell(const USpellData &Spell);

    static bool IsHealingSpell(const USpellData &Spell);

    static bool IsHealPick(const USpellData &Spell);

    int32 CalculateThreatLevel(AActor *Actor);

    bool CanKillTarget(AActor *Attacker, AActor *Target, int32 Damage);

    float GetHPPercent(AActor *Actor);

    int32 GetCurrentHP(AActor *Actor);

    int32 GetMaxHP(AActor *Actor);

    FAction BuildAction_Smart(AActor *AIActor, ULoadoutComponent *Loadout, UCharacterDataComponent *CharComp);

    /** S-151: with nothing to strike with, Defend is worth its action only when hurt (AILastStandHPThreshold), a foe's
     *  wind-up is armed, or the bank is full (the next regain would be lost); otherwise the AI ends its turn and banks. */
    bool IsDefendWorthAnAction(AActor *Actor, const UCharacterDataComponent &CharComp);
    /** S-151: a living foe of Actor has a wind-up armed (a telegraphed hit is coming). */
    bool IsFoeWindUpArmed(AActor *Actor) const;

    /** S-155: an armed foe wind-up aimed at Actor would kill it, and Defend's damage cut would let it live. */
    bool IsLethalWindUpGuardable(AActor *Actor);

    /** S-155: Defend (once a turn, not already held) against a lethal wind-up, as Expedition 33's telegraphs let you prepare. */
    bool TryGuardLethalWindUp(AActor *AIActor, const UCharacterDataComponent &CharComp, FAction &OutAction);
    /** S-151: another living unit on Actor's side carries a healing spell, so a hurt unit that guards may be healed. */
    bool CanAllyHeal(AActor *Actor);

    bool TrySurvivalBranch(AActor *AIActor, ULoadoutComponent *Loadout, FAction &OutAction);

    /** S-60: marks a boss's one self-heal when the heal is actually submitted (ExecuteDecision). */
    void NoteIfSelfHeal(AActor *Actor, const FAction &Action) const;

    bool TryCleanseBranch(AActor *AIActor, ULoadoutComponent *Loadout, FAction &OutAction);
    /** S-108 (Q-S108): heal the most-hurt ally at or under ALLY_HEAL_HP_THRESHOLD, else buff the strongest ally lacking the buff. */
    bool TrySupportBranch(AActor *AIActor, ULoadoutComponent *Loadout, FAction &OutAction);
    AActor *FindMostHurtAlly(AActor *AIActor, float HPThreshold);
    /** S-108: an ally- or self-target skill (S-107b) with no damage that gives a buff (Rally); heals are the heal branch's. */
    static bool IsAllyBuffSkill(const USkillDataBase &Skill);
    /** S-108: Ally holds every buff Buff gives, each with more than ALLY_BUFF_REFRESH_TURNS_LEFT (0, S-108b) turns left (gear's lasting effects do not count). */
    bool AllyHasBuff(AActor *Ally, const USkillDataBase &Buff) const;

    FAction BuildOffensiveAction(AActor *AIActor, ULoadoutComponent *Loadout, UCharacterDataComponent *CharComp);

    bool HasDangerousDebuff(AActor *Actor);

    USpellData *FindHealingSpell(ULoadoutComponent *Loadout);
    FCrystalId FindHealingItem(ULoadoutComponent *Loadout, bool &bOutFound);

    FCrystalId FindDefyDeathItem(ULoadoutComponent *Loadout, bool &bOutFound);

    USpellData *FindCleanseSpell(ULoadoutComponent *Loadout);
    FCrystalId FindCleanseItem(ULoadoutComponent *Loadout, bool &bOutFound);

    FCrystalId FindEnergyItem(ULoadoutComponent *Loadout, bool &bOutFound);

    FCrystalId FindBonusTurnItem(ULoadoutComponent *Loadout, bool &bOutFound);

    float GetLethalDoTPerTick(AActor *Target);

    int32 GetRescueExposureTurns(AActor *AIActor, AActor *Target) const;

    int32 GetCurrentEP(AActor *Actor) const;
    int32 GetMaxEP(AActor *Actor) const;
    float GetEnergyFraction(AActor *Actor) const;

    int32 DecideInfusionLevel(AActor *Attacker, AActor *Target, const USkillDataBase *Skill, EInfusionSourceOption Source,
                              TFunctionRef<int32(int32)> EstimateDamageAtLevel) const;

    UCharacterData *GetCharacterData(AActor *Actor) const;

    bool IsStatusBarNearTrigger(AActor *Target, float Threshold) const;

    bool IsStatusBarNearTrigger(AActor *Target) const;

    bool WouldTriggerStatusBar(AActor *Attacker, AActor *Target, float BuildupAmount) const;

    bool IsValuableStatus(ESkillEffectType StatusType, AActor *Target) const;

    // OBSOLETE (B-345): forwards to DecideSkillInfusionLevel.
    int32 DecideSpellInfusionLevel(AActor *Attacker, AActor *Target, USpellData *Spell) const;

    // OBSOLETE (B-345): forwards to DecideSkillInfusionLevel.
    int32 DecideAbilityInfusionLevel(AActor *Attacker, AActor *Target, UAbilityData *Ability) const;

    EInfusionSourceOption DecideSpellInfusionSource(AActor *Attacker, USpellData *Spell) const;

    EInfusionSourceOption DecideAbilityInfusionSource(AActor *Attacker) const;

    int32 ClampInfusionLevelForHP(AActor *Attacker, UCharacterDataComponent *Comp, int32 BaseEnergyCost,
                                  bool bIsSpell, EInfusionSourceOption Source, int32 Level,
                                  const FAction &Action) const;
};