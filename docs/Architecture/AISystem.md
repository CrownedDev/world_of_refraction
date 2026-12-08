# AI System

## Overview

The AI System drives non-player combatants through their turns and through defensive reactions during turn-based combat. It chooses a turn action (Attack / Spell / Ability / Item / Defend), selects targets, decides infusion levels, and — separately — reacts inside the defense window with a Block/Parry/Dodge.

Its single class is `UAIDecisionManager`, a `UGameInstanceSubsystem`. All decisions are routed through the standard combat action pipeline (`FAction` submitted to `ACombatOrchestrator`), so AI turns and player turns share the same execution path. Decision quality scales with `EAIDifficulty` (`Easy`, `Medium`, `Hard`, `Expert`).

## Architecture

### `UAIDecisionManager` (`UGameInstanceSubsystem`)

Combat-registration state:
- `ACombatOrchestrator* CurrentCombat` — the active combat, set via `SetCombatOrchestrator` / cleared via `ClearCombatOrchestrator`.
- `AActor* PendingActor` — the actor currently waiting on a thinking-delay timer.
- `FTimerHandle ThinkingTimerHandle` — the turn-decision delay timer.
- `UDefenseSystem* DefenseSystemRef` — cached lazily (may not exist at `Initialize`).
- `TMap<AActor*, FTimerHandle> DefenseTimerHandles` — per-actor defense reaction timers.

Public API (`UFUNCTION(BlueprintCallable)`):
- `SetCombatOrchestrator` / `ClearCombatOrchestrator` — combat registration.
- `RequestDecision(AActor*)` — request a turn decision (applies a thinking delay then submits).
- `GetCurrentDifficulty()` — `BlueprintPure`, reads difficulty from the orchestrator.

AI defense is **not** Blueprint-exposed: the per-impact entry `TrySynthesizeImpactDefense(...)` is a plain C++ method invoked by `UActionExecutor::ResolveImpactDefense` (see Defense flow below).

Internal subsystem accessors: `GetSkillEffectManager()`, `GetActionExecutor()`.

#### Decision-logic functions (private)

- `ExecuteDecision` — timer callback; validates turn ownership, builds the action, submits it.
- `BuildAction` — top-level dispatch: Easy = random; Medium+ = `BuildAction_Smart`.
- `ChooseActionType` — random action-type pick (used by Easy).
- `BuildAction_Smart` — four-branch decision: survival → cleanse → support (S-108) → offensive.
- `TrySurvivalBranch`, `TryCleanseBranch`, `BuildOffensiveAction` — the branches.
- Thinking delay: `GetThinkingDelayRange`, `CalculateThinkingDelay`.

#### Target scoring & estimation

- `ScoreTarget`, `SelectBestTarget`, `EstimateBestDamage`.
- `EstimateSpellDamage`, `EstimateAbilityDamage` — execution-accurate estimates that route through `UDamageCalculator` with `FActionStatModifiers` computed by `UActionExecutor`.
- `EstimateStatusScore` (spell and ability overloads) — scores a skill's status-buildup payload.
- `CanAffordSpell`, `CanAffordAbility` — EP-affordability checks via `UActionExecutor::CalculateActionEnergyCost`.
- `CalculateThreatLevel`, `CanKillTarget`.
- HP/EP helpers: `GetHPPercent`, `GetCurrentHP`, `GetMaxHP`, `GetCurrentEP`, `GetMaxEP`, `GetCharacterData`.
- `HasDangerousDebuff` — detects stun (`SkipTurn`) or a lethal DOT.
- `GetLethalDoTPerTick` — per-tick value of a **one-tick-lethal** DOT on a target (Emerald enemy-gate), else 0; `GetRescueExposureTurns` — target-team turn-slots before the target's next turn via `UTurnManager::PreviewTurnOrder` (Emerald exposure window).

#### Loadout detection helpers

`FindHealingSpell` (Restoration school + `Heal`/`HealthRestore` effect), `FindCleanseSpell` (`Cleanse` effect), `FindHealingItem` (an item that gives HP on use, `EItemEffectType::RestoreHealth`: the Health Potion, B-579; not the Healing Stone, which is a boost since D-252, and not Sapphire), `FindCleanseItem` (Iolite crystal), `FindEnergyItem` (Citrine crystal), `FindBonusTurnItem` (Emerald — `GrantBonusTurn` item).

#### Defense logic

`ChooseDefenseType`, `GetDefenseAttemptChance`, `CalculateDefenseDelta`, and the per-impact entry `TrySynthesizeImpactDefense`.

#### Status-bar & infusion

`IsStatusBarNearTrigger`, `WouldTriggerStatusBar`, `IsValuableStatus`, `DecideSpellInfusionLevel`, `DecideAbilityInfusionLevel`.

**Infusion source + charge (6-5; Medium+ only — Easy never infuses).** The AI doesn't just pick a charge *level*; it picks a *source* and guards the cost:
- **Source selection** — spells via `DecideSpellInfusionSource` → `UActionExecutor::GetAllowedInfusionSourcesForSpell` (the 1:1 origin binding; first allowed, Evolution preferred for the BD/Reality two-source case; empty → don't infuse). Abilities (not origin-bound) via `DecideAbilityInfusionSource` heuristic: Caster → `Innate`, Resonator → `ActiveRing`, else first available crystal source, else `Raw`.
- **HP-affordability guard** — `ClampInfusionLevelForHP` gates the HP-paying sources (`Raw`, `Innate`-on-spell, `Evolution`) through `UInfusionCostHelper::WouldKill` on the exact pre-Efficiency infused EP, dropping L2 → L1 → L0 until survivable (prefers a weaker infusion over self-death). Crystal sources skip it (they pay durability, not HP).
- **Prediction parity** — `EstimateSpellDamage`/`EstimateAbilityDamage` and the level deciders call the real charge getters (`GetChargeDamageMultiplier`/`GetChargeStatusMultiplier` + `ResolveInfusionMode`), so the AI's mode-aware, stat-scaled estimates match execution. The old hand-rolled flat constants (`CHARGE_L2_DAMAGE_MULT`, `SPELL_L1_BUILDUP_MULT`) were removed; the double-apply in the deciders was fixed (estimator called at the target level, single application point).

See `InfusionSystem.md` for the full cost/effect/binding model.

### `AIDecisionConstants.h` — `namespace AIConstants`

All tunable values are `constexpr` in this namespace:
- **Target scoring** — `KILL_POTENTIAL_SCORE` (2000), `HP_MISSING_WEIGHT` (500), `THREAT_WEIGHT` (2.0).
- **Status buildup** — `STATUS_SCORE_WEIGHT` (0.3), tier scores `STATUS_SCORE_TRIGGER` (50), `STATUS_SCORE_CONTRIBUTE` (12), `STATUS_SCORE_REDUNDANT` (5); threat multipliers `RAW_DAMAGE_THREAT_MULT` (2.0), `STATUS_MULTIPLIER_THREAT_MULT` (1.5), `SPELL_POWER_THREAT_MULT` (2.0).
- **Thinking delays** — per-difficulty min/max ranges (`EASY_THINK_*` 0.6–0.9s, Medium 0.45–0.7s, Hard 0.3–0.5s, `EXPERT_THINK_*` 0.2–0.3s; S-2).
- **Defense rates** — per-difficulty `*_DEFENSE_ATTEMPT` (Easy 0.30 → Expert 0.75, B-293c) for the per-impact attempt roll, and `*_DELTA_BAND_MULT` (Easy 2.6 → Expert 0.8, B-293c) governing aim-within-the-authored-band.
- **Survival thresholds** — `SURVIVAL_HP_THRESHOLD` (0.25), `ENERGY_CONSERVATION_THRESHOLD` (0.50), `ENERGY_ABUNDANT_THRESHOLD` (0.70).
- **Emerald valuation** — `KILL_SECURE_FACTOR` (1.0), `FREE_ACTION_FACTOR` (1.0), `EMERALD_EXPOSURE_LOOKAHEAD` (10), `STARVE_MARGIN` (1.3), `DELAY_DECAY` (0.15), `ESTIMATED_EP_REGEN_PER_TURN` (0 — self-target dormant; no passive EP regen exists).

## How It Works

### Turn decision flow

1. **`RequestDecision(AIActor)`** — stores `PendingActor`, computes a difficulty-based thinking delay via `CalculateThinkingDelay` (random within the difficulty's range), and schedules `ExecuteDecision` on `ThinkingTimerHandle`.
2. **`ExecuteDecision`** — captures the actor locally and clears `PendingActor` **before** submitting (submission can synchronously advance the turn). It validates that the actor is still the orchestrator's current actor — if the turn moved on while thinking, the decision is dropped. Otherwise it calls `BuildAction` and `CurrentCombat->SubmitActionAsync`.
3. **`BuildAction`** — fetches `ULoadoutComponent` and `UCharacterDataComponent`, gets living enemies via `CurrentCombat->GetLivingEnemies`. With no enemies it defends. **Easy** difficulty picks a random action type and random target with simplified data population. **Medium/Hard/Expert** delegate to `BuildAction_Smart`.

### Smart decision branches (`BuildAction_Smart`)

Evaluated in priority order; the first that returns an action wins:

1. **Survival (`TrySurvivalBranch`)** — if HP% ≤ a difficulty-scaled threshold (0.4 for Hard/Expert, 0.25 otherwise): try a healing spell (affordability checked via `UActionExecutor::CalculateActionEnergyCost`), then a healing item (Sapphire), else Defend. Secondarily, if energy% is below `ENERGY_CONSERVATION_THRESHOLD`, use an energy item (Citrine).
2. **Cleanse (`TryCleanseBranch`)** — if `HasDangerousDebuff` is true, use a cleanse spell (affordability-checked) or a cleanse item (Iolite).
3. **Support (`TrySupportBranch`, S-108)** — heal the most-hurt living ally (not itself) at or under `ALLY_HEAL_HP_THRESHOLD` (50%) with its heal spell when the heal reaches allies (`Ally` / `Anyone`); else cast an ally buff (`IsAllyBuffSkill`: aimed at an ally, or at itself (S-107b: then the caster is the only candidate), no damage, a buff payload, no heal) on the highest-threat ally lacking it (`AllyHasBuff`: every buff type it gives held, not permanent, with any turn left: `ALLY_BUFF_REFRESH_TURNS_LEFT` is 0 since S-108b). Energy and action pips are checked.
4. **Offensive (`BuildOffensiveAction`)** — see below.

### Offensive action (`BuildOffensiveAction`)

1. `SelectBestTarget` scores every living enemy (Easy = random target). `ScoreTarget` sums: `KILL_POTENTIAL_SCORE` if `CanKillTarget`, a missing-HP bonus (`(1 - HP%) * HP_MISSING_WEIGHT`), and `CalculateThreatLevel * THREAT_WEIGHT`. Threat itself weights crystal-modified raw damage, total status multiplier, and crystal-modified spell damage.
2. Available action types are gathered (Attack/Spell/Ability) and each scored:
   - **Attack** — best `FinalDamage` across all **affordable** weapon attacks via `UDamageCalculator::CalculateAttackDamage` (a weapon attack can cost EP; S-107b).
   - **Spell** — best `EstimateSpellDamage + EstimateStatusScore * STATUS_SCORE_WEIGHT` among **affordable** Destruction-school spells.
   - **Ability** — same combined score among affordable abilities.
3. The highest-scoring action type is chosen; the concrete spell/ability/attack is then re-selected by the same combined-score metric. If no affordable spell/ability exists, the action falls through to Defend.
4. For spells/abilities, `DecideSpellInfusionLevel` / `DecideAbilityInfusionLevel` picks an infusion level (0/1/2); if the infused cost is unaffordable it drops to L0.
5. **Wind-ups (S-108):** a skill with `ActivationDelay` > 0 is scored `Score / (1 + AIDelayDecay x Delay)` (`ValueByLanding`, the Emerald's discount) and is left out (`MayArm`) while the actor has one armed (`ACombatOrchestrator::HasArmedSkill`) or is at or under `AILastStandHPThreshold`.
6. **Near-best roll (S-108):** every affordable pick and its score is kept (`FAIScoredSkill`); `RollNearBest` rolls by score among those within `NEAR_BEST_SCORE_SHARE` (15%) of the top on the seeded battle random, so one skill is not used every turn. One near pick draws no number. The Emerald check still compares against the top score.

### Emerald (bonus-turn item) valuation (`BuildOffensiveAction`, Medium+)

After `BestScore` (the best **affordable** action this turn, in HP-damage units) and `BestTarget` are both known — and only there, since both are needed — `BuildOffensiveAction` evaluates whether to instead spend the turn on an **Emerald** bonus-turn item. Easy never reaches here. `FindBonusTurnItem` locates a usable `GrantBonusTurn` (Emerald) item; `CrystalEffectTable::GetEmeraldBonusTurnDelay` gives its tier delay (F=6 … S=0). All Emerald scores are in the **same HP-damage units** as `BestScore`, so they slot directly into the `> BestScore` comparison — `KILL_POTENTIAL_SCORE` (target-selection scale) is deliberately **not** reused.

**Enemy-target (the gamble) — secure a one-tick-lethal DoT kill before the target's team can rescue it.** Gated on `GetLethalDoTPerTick(BestTarget) > 0` (a DoT whose **single next tick** alone ≥ target HP — the *one-tick-lethal* test, distinct from `HasDangerousDebuff`'s accumulated-lethal check, because Emerald forces only one extra turn = one extra tick) **AND** `!CanKillTarget(AIActor, BestTarget, BestScore)` (the AI can't already kill it this turn). Score: `TargetCurrentHP × KILL_SECURE_FACTOR + ThreatPerTurnHP × ExposureTurns − ThreatPerTurnHP × FREE_ACTION_FACTOR`, where `ThreatPerTurnHP = EstimateBestDamage(BestTarget, AIActor)` (the target's own best damage against the AI, natively in HP units) and `ExposureTurns = GetRescueExposureTurns(AIActor, BestTarget)` (target-team turn-slots before the target's next appearance in `UTurnManager::PreviewTurnOrder` — the window their team has to heal/cleanse the pending kill). If the score beats `BestScore`, emit an `Item` action (Emerald) at `BestTarget`. Only `BestTarget` is considered — a one-tick-lethal target is near-dead, so `HP_MISSING_WEIGHT` makes it the selected target in practice.

**Self-target (tempo) — DORMANT.** The intended trigger is EP-starvation: hold a high-value action the AI can't afford this turn (`UnaffordableBest`, tracked alongside `BestScore` in the scoring loop, with its cost) for a bonus turn after EP regenerates. Gate: `CurrentEP + ESTIMATED_EP_REGEN_PER_TURN × DelayTurns ≥ heldCost`, then `UnaffordableBest × (1/(1+DELAY_DECAY×DelayTurns)) − BestScore > BestScore`. **The combat model has no passive per-turn EP regen**, so `ESTIMATED_EP_REGEN_PER_TURN = 0` keeps this path inert — the machinery is wired and correct but never fires until a real EP-regen mechanic exists.

**Future — activating self-target.** The gate is `CurrentEP + ESTIMATED_EP_REGEN_PER_TURN × DelayTurns ≥ heldCost` (the AI must be able to afford the held action by the time the bonus turn fires). To activate, set `ESTIMATED_EP_REGEN_PER_TURN` > 0 — modelling the EP the caster reclaims per turn — **only once a real passive per-turn EP-regen mechanic lands**; otherwise the projection would be fiction. Tracked in `docs/TODO.md`.

### Action pips (B-170f, behind `wor.Turns.ActionPips`)

Only in an action-pips fight (`IsActionPipsFight()`, the orchestrator's latched mode); at 0 every path below returns early and the AI acts once a turn, as before. Plan: `docs/analysis/ActionPips.md` §3.6; build choices Q-170f2.
- **Asked once per action:** `ACombatOrchestrator::CanContinueTurn` asks the AI again while it has actions; a stunned or Void-broken turn is one action.
- **Spend or bank:** `ExecuteDecision` builds and validates the pick as before, then asks `DecideSpendOrBank` (`AI/AIActionPips.h`, pure): Defend and picks by need (heal, cleanse, fallback) are spent; Easy spends but stops early (`AI_EASY_END_TURN_EARLY_CHANCE`) after its first action of a turn; a held pick worth more than the pick now ÷ `AI_BANK_FOR_HELD_PICK_FACTOR` banks; a pick at or under `AI_END_TURN_SCORE_FLOOR` banks unless the bank is at Max; otherwise spend. Bank = `EActionType::EndTurn`. `PickNotes` (per-decision scratch, reset in `BuildAction`) carries the pick's score and the held pick.
- **Action costs:** `CanPayActionsOrHold` (`ActionPipsRules::CanAfford`) filters `ChooseBestSkill` and both weapon-attack loops; a cost above the bank but within Max becomes the held pick, one above Max never counts. No payable attack = Defend.
- **Scoring:** `ScoreSkill` adds `ScoreActionEffects`: each Gain / Lose Action and Max Actions Up / Down payload is worth `ActionChangeWorth` (one action of the affected unit's threat, `GetActionWorth` = `EstimateBestDamage`; a Max change × `AI_MAX_ACTION_WORTH_IN_ACTIONS`), plus on the AI's side (Self / Ally payloads), minus on the target; the Ice / Wind break's actions lost (`BreakTable::For(GetPendingTrigger)`) count when the hit reaches the status score's trigger tier.
- **Emerald:** `TryActionPipsEmerald` replaces the bonus-turn valuation: on the foe, `GetActionWorth` × its regain × turns lost (S two); on itself, the tier's actions (`EMERALD_ALLY_ACTIONS_GAINED`) × its own worth × `1 / (1 + AIDelayDecay × delay)`; used when the better beats the best pick and the bank pays its cost.
- **Debug:** a Verbose `[AIDecisionManager] <actor>: spend|bank (<reason>)` line after each decision's preview line, and `GetLastSpendOrBankString()`.
- **Debug (S-124):** `wor.AI.ForceNextSkill <fighter name or enemy index> <skill asset name>`: that fighter's next AI pick is that skill (in its kit or not), then it clears. Logs `next pick is forced to` and `uses its forced pick`.

### Damage / status estimation

`EstimateSpellDamage` / `EstimateAbilityDamage` build a full `FAction`, call `UActionExecutor::ComputeActionStatModifiers` to fold in Reality/Evolution sources, then run `UDamageCalculator::CalculateDamage` with `bCanCrit=false` and fold expected crit back in (`1 + CritChance * (CritMult - 1)`, where `CritMult = UDamageCalculator::GetCritDamageMultiplier(Attacker)` — the attacker's *actual* x1.0–x2.0 crit-damage multiplier; `AIDecisionManager.cpp:723,787`. The old fixed `CRIT_MULTIPLIER` constant was retired). L2 infusion multiplies by `InfusionConstants::CHARGE_L2_DAMAGE_MULT`. If subsystems are unavailable they fall back to the raw asset damage value.

`EstimateStatusScore` returns `STATUS_SCORE_REDUNDANT` if the target already has a dangerous debuff, `STATUS_SCORE_TRIGGER` if the hit would trigger the bar (`WouldTriggerStatusBar`) or the bar is near triggering (`IsStatusBarNearTrigger`), else `STATUS_SCORE_CONTRIBUTE`. Zero buildup scores 0.

### Infusion decisions

`DecideSpellInfusionLevel` / `DecideAbilityInfusionLevel`: Easy never infuses. Otherwise — if L0 already kills, return 0; if L2 kills and energy is above `ENERGY_CONSERVATION_THRESHOLD`, return 2; Medium+ may return 1 when an L1 status buildup would trigger the bar (and L0 wouldn't) on a valuable status, and Hard+ may return 1 when the bar is >70% full and energy is above `ENERGY_ABUNDANT_THRESHOLD`. Low energy forces 0.

### Defense flow (`TrySynthesizeImpactDefense`)

AI defense is synthesized **per impact** — there is no window-level timer or scheduled decision. `UActionExecutor::ResolveImpactDefense` calls `TrySynthesizeImpactDefense(Defender, Attacker, AttackType, BaseDamage, AttackSize, ImpactDifficulty, ImpactTime)` once per impact for an AI defender; the same chokepoint covers melee, projectile, and AOE impacts.

1. **Attempt roll (per impact).** Rolls against `GetDefenseAttemptChance(Difficulty)`; on failure the AI eats that impact. Each impact is rolled independently — no single per-window decision survives across impacts.
2. `ChooseDefenseType` picks a defense. Dodge is always viable — the attack-size gate was removed, so the AI dodges on timing alone exactly like the player (`bCanDodge` is unconditionally true). A lethal hit (`BaseDamage >= CurrentHP`) always returns `Dodge`. Otherwise — Easy always Blocks; Medium Blocks or Dodges (no Parry); Hard/Expert prefer Dodge, then Parry (70% chance Expert, 40% otherwise), then Block. Block/Parry remain the fallbacks, so the AI is never stranded without a defense.
3. **Aim within the band.** `CalculateDefenseDelta(Difficulty, ChosenType, ImpactDifficulty, …)` computes how far from the impact the synthesized press lands. The band tier comes from the **impact** (keyed on the chosen press type) and is fed straight to `DefenseDifficultyMultiplier` — mirroring the matcher's `TypeTier` exactly (same `Inherit`/`None` → `Easy` ×1.0 terminal), so the AI aims at the same band the matcher judges. AI skill governs **only aim-within-band** via `*_DELTA_BAND_MULT` (Easy ~3× outside the band → usually whiffs early; Expert 0.35 → deep in the perfect band).
4. **Backdated submit.** The press is submitted at `InputTime = ImpactTime − Delta` via `UDefenseSystem::SubmitDefenseInput` (Dodge picks a random `EDefenseDirection`). It is then judged by the **same `MatchAndConsumeInput`** the player's input flows through — there is no separate AI accuracy roll. The AI never "schedules"; it backdates a synthesized press that the shared matcher accepts or rejects purely on timing.

> **Per-impact difficulty window (not authored by the AI).** The *acceptance* window the submitted input must land inside is not fixed — `UDefenseSystem` independently scales it per impact **and per defense type** by the attack's authored `EDefenseDifficulty` (`Inherit`/`Easy` ×1.0 / `Medium` / `Hard` / `Impossible`, via `DefenseDifficultyMultiplier`, `DefenseSystem.cpp:328-364`). On a harder impact the band the AI's reaction timing must hit is much tighter (Impossible floors at `IMPOSSIBLE_WINDOW_FLOOR`, below the normal `MINIMUM_DEFENSE_WINDOW`). The AI neither authors nor reads the tier; it reacts against whatever window `DefenseSystem` enforces.

## Integration Points

### Delegates broadcast

`UAIDecisionManager` does **not** declare or broadcast any delegates. It is a consumer that drives other systems via direct calls.

### Subsystems / components it depends on

- `ACombatOrchestrator` — `GetCurrentActor`, `GetLivingEnemies`, `GetCombatDifficulty`, `SubmitActionAsync`.
- `UActionExecutor` — `ComputeActionStatModifiers`, `CalculateActionEnergyCost` (energy-cost and stat-modifier source of truth).
- `UDamageCalculator` — `CalculateDamage`, `CalculateAttackDamage`, `GetCriticalChance`.
- `UDefenseSystem` — `SubmitDefenseInput`. (The size-based `CanDodgeAttack` dependency was removed — dodge is timing-only.)
- `USkillEffectManager` — `GetActiveEffects`, `HasActiveDOT`, `GetDebuffCount` (for `HasDangerousDebuff` / `IsValuableStatus`).
- `UStatusBuildupManager` — `GetStatusBarPercent`, `GetBuildupToTrigger`, `GetPendingTrigger`.
- `ULoadoutComponent` — available spells/abilities/attacks and usable items.
- `UCharacterDataComponent` / `UCharacterData` — HP/EP, crystal-modified stats, status multiplier.
- `FTimerManager` (world) — thinking-delay timers. (Defense is timerless — AI defense is synthesized per impact and backdated, not scheduled.)

### Systems that depend on it

- `ACombatOrchestrator` (or combat setup) — registers itself via `SetCombatOrchestrator` and calls `RequestDecision` on AI turns.
- `UActionExecutor` — calls `TrySynthesizeImpactDefense` per impact (in `ResolveImpactDefense`) for AI defenders; the synthesized, backdated press is judged by the shared `UDefenseSystem` matcher.

## Known Limitations / TODOs

- **Multi-hit damage estimate** (B-029): `EstimateActionDamage` treats a multi-hit skill as one hit; execution splits the damage per hit and rounds/floors each (`AIDecisionManager.cpp` TODO).

- *(resolved sweep-2)* `Action.SpellSource` resolution — `BuildOffensiveAction`, `CanAffordSpell`, `EstimateSpellDamage`, `TrySurvivalBranch` (heal), and `TryCleanseBranch` now call `ULoadoutComponent::ResolveSpellSource(Spell)` at all six AI cost/damage-evaluation sites (`AIDecisionManager.cpp:691, 862, 1008, 1021, 1095, 1417`). AI casts now route through the correct cost model (`Innate` → full EP, `Evolution` → wear-as-cost with BD carve-outs, `RingCrystal`/`WeaponCrystal` → 0 EP). Probe-then-OutAction pairs in the survival/cleanse branches resolve source once and reuse so affordability and submission stay consistent.
- **Offensive spell filter is Destruction-only** — `BuildOffensiveAction` and its scoring loop skip any spell whose `School != ESpellSchool::Destruction`, so non-Destruction offensive spells are never used offensively.
- **Easy-difficulty action data is simplified** — the Easy branch picks random spells/abilities with no affordability or target-quality checks; it can pick actions the actor cannot pay for.
- **`IsValuableStatus` / pending-trigger default** — when `UStatusBuildupManager::GetPendingTrigger` returns `None`, infusion logic defaults the assumed status to `DOT`; the comment notes abilities apply physical status rather than a specific type, so the assumption is approximate.
- **No cached subsystem pointers** — consistent with the project rule (`GetSkillEffectManager` / `GetActionExecutor` fetch per call); `DefenseSystemRef` is the one cached reference and is re-fetched lazily if null.
- **AI scores flat at L0** — candidates are ranked uninfused, then a source + charge level is chosen for the winner; the AI does not model (source × level) as distinct candidates. Deeper per-mode candidate fidelity is deferred (see `InfusionSystem.md`).
- **Action pips (B-170f):** the AI gives an Emerald only to itself or the foe; an action effect's worth ignores its conditions (OnHit etc.); the break's action loss is read from the bar's pending trigger (the last hit's kind), not the skill's own element. A held pick can wait indefinitely if a Lose Action lands on the AI every turn (the bank never reaches its cost; the at-Max guard doesn't fire). The heal, cleanse and Easy picks don't check the bank; a refused one falls back (`BuildFallbackAction`), which is safe but wastes the decision. In an action-pips fight the Emerald look-ahead (`GetRescueExposureTurns`) is not used (Q-170f2: an Emerald on a foe removes its turn, there is no early tick to secure).
- No `// FIXME` or `// HACK` markers were found in the source.
- **TODO (S-142): GAS read of buff turns.** `USkillEffectManager::GetEffectsByType`'s GAS branch (`SkillEffectManager.cpp:2336-2353`) fills neither `RemainingTurns` nor `bPermanent`, so with `GWoREffectsUseGAS` = 1 `AllyHasBuff` sees every buff as run out and the support branch would recast each one whenever the S-142 rest allows. Off today (legacy effects are read).

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-05-17 | Initial documentation | docs/architecture-documentation |
| 2026-05-28 | Sweep-2 — AI now resolves spell source via `ULoadoutComponent::ResolveSpellSource(Spell)` at all six previously-hardcoded `ESpellSource::Innate` sites in `AIDecisionManager`. Casts route through the correct cost model. | feature/integration-gaps-sweep-2 |
| 2026-06-09 | Emerald (bonus-turn item) enemy-target valuation added to `BuildOffensiveAction` (Medium+): one-tick-lethal-DoT gate (`GetLethalDoTPerTick`) + not-already-killable, scored in HP units (`KILL_SECURE` + threat×exposure − threat×freeAction; threat = `EstimateBestDamage`, exposure = `GetRescueExposureTurns`/`PreviewTurnOrder`); `FindBonusTurnItem`. Self-target valuation wired but DORMANT (`ESTIMATED_EP_REGEN_PER_TURN=0` — no passive EP regen). | feature/weapon-stones |
| 2026-06-16 | Dodge is timing-only (Option B). The AI's attack-size dodge gate (`bCanDodge = CanDodgeAttack(Defender, AttackSize)`) was neutralized to `bCanDodge = true` so the AI dodges on timing like the player; `ChooseDefenseType` may freely pick Dodge (Block/Parry stay the fallbacks). `UDefenseSystem::CanDodgeAttack`/`GetDodgeThreshold`/`BaseDodgeThreshold` were deleted (fully dead after both the player and AI size-gates were removed). | feature/realtime-defense |
| 2026-06-16 | Doc-sync: documented the per-impact `EDefenseDifficulty` axis (`Easy`/`Medium`/`Hard`/`Impossible`) that `UDefenseSystem` applies to the defender's acceptance window per defense type (`DefenseDifficultyMultiplier`), which the AI reacts against but does not author. Fixed the crit-fold formula in §Damage/status estimation — the retired fixed `CRIT_MULTIPLIER` constant is now `UDamageCalculator::GetCritDamageMultiplier`. | feature/realtime-defense |
| 2026-06-18 | Infusion rework (6-5): documented AI source selection (`DecideSpellInfusionSource` via the 1:1 spell-origin binding; `DecideAbilityInfusionSource` heuristic), the `ClampInfusionLevelForHP` HP-affordability guard (`WouldKill`, drops level over self-death), and the mirror reconcile — estimators/deciders now call the real charge getters (mode-aware, stat-scaled), the double-apply fixed, and the legacy flat constants removed. Replaced the now-false "inline `* 1.5f` literals" limitation with the "AI scores flat at L0" deferral. | feature/realtime-defense | 
| 2026-10-26 | B-009: the impact-anchored press now uses world time. `ImpactTime` (and so `InputTime = ImpactTime − Delta`) comes from `UDefenseSystem::GetDefenseClockSeconds` (`World->GetTimeSeconds`), the same clock as the window open time and the close timer, not `FPlatformTime::Seconds`. An explicit `InputTime` is honoured when `!= 0.0`, so a negative early-world anchor is kept. | fix/B-009-defense-world-time |
| 2026-10-26 | B-023 — the AI reads the effect types the game applies. `HasDangerousDebuff` and `IsValuableStatus` key on `Stun` (Lightning bar cap) instead of `SkipTurn`, which D-014 makes a Wind turn-order delay, not a stun. `FindCleanseSpell` matches `CleanseSelf` (the legacy `Cleanse` type has no handler; `CleanseAllies` skips the caster and the AI only has a self-cleanse branch). A stunned AI still takes `BuildFallbackAction`. Spec `WoR.AI.StatusQueries` (friend of `UAIDecisionManager`). | fix/B-023-ai-live-enums |
| 2026-10-26 | B-029 — one damage estimator. `EstimateSpellDamage`/`EstimateAbilityDamage` are wrappers over private `EstimateActionDamage`, which takes the pre-defense damage and element from the new `UActionExecutor::PreviewActionDamage` (the same call `ExecuteSpellAsync`/`ExecuteSkillAsync` now use), then the damage calculator once with `ApplyHit`'s inputs, then expected crit. Fixes the multipliers-after-defense rounding drift, the raw (unresolved) element, and the missing infusion source on infused estimates. Spec `WoR.AI.DamageEstimate`. | fix/B-029-ai-damage-estimate |
| 2026-10-26 | B-181: new `UAIDecisionManager::GetUsableSpells(Loadout)` (static): `GetAvailableSpells` minus spells with a `GetBrokenSourceReason` (D-083). Every AI spell read uses it, so the AI no longer picks a broken primary evolution's Breakthrough spells (kept since Q-159) or a broken ring's higher-tier preset spells, instead of falling back after `ValidateAction` refuses them. A broken weapon or ring crystal's spells were already absent from `GetAvailableSpells`; its F-tier ring spells are B-197. | fix/B-181-ai-skips-greyed-spells |
| 2026-10-26 | B-114: `UAbilityData::CalculateStatusBuildup` reads the authored `StatusBuildup` (support skills 0, no infusion-immune gate) instead of 5 per hit; it and `USpellData::CalculateStatusBuildup` no longer multiply by `HitCount` (the live hit spreads the authored value over its hits). `BASE_STATUS_BUILDUP_PER_HIT` is now unused (remove after PIE). Spec `WoR.AI.BuildupEstimate`. | fix/B-114-ai-buildup-estimate |
| 2026-10-26 | B-071 (D-044, Q-071): `UAIDecisionManager::GetDifficultyFor(Actor)` returns `AIConstants::ALLY_AI_DIFFICULTY` (Hard, TODO tune) for a local-party member and the encounter's difficulty otherwise; every in-decision difficulty read uses it. New `CancelPendingDecision` (the player takes a member over on its turn). | feature/B-071-party-into-battle |
| 2026-10-26 | B-199 (Q-063b, Q-199): `UAIDecisionManager::BuildRandomAction` plays a Void-broken combatant's turn: Defend, the basic attack, each usable spell and ability, each kept only if `ValidateAction` accepts it, aimed by its `TargetType` (Self: the holder; Ally: the holder or a living ally; Enemy/Anyone: a living enemy), one picked through `UBattleRandomSubsystem`; no items, Flee or switch. `ExecuteDecision` uses it while `RandomSkill` is active (Stun wins). `ACombatOrchestrator::RequestActionFromActor` hands a Void-broken member you play to the AI for that turn; `GetControlSwitchRefusedReason` refuses a switch meanwhile and `PrintState` tags it Void break (random). Spec `WoR.Effects.VoidRandomAction`. | feature/B-199-void-random-action |
| 2026-10-26 | B-200: `UAIDecisionManager::EstimateBaseStatusBuildup` (authored buildup × `UCharacterDataComponent::GetEffectiveStatusMultiplier`, the factor `AddStatusBuildup` applies) feeds both `EstimateStatusScore` overloads and both infusion-level choices; before, they read the asset's innate multiplier (the spell infusion choice none). Element-keyed Status Multiplier buffs not read yet (TODO). Spec `WoR.AI.BuildupEstimate` (buffed attacker). | fix/B-200-ai-live-status-multiplier |
| 2026-10-26 | B-197 (D-083): `GetUsableSpells` adds back the active (else primary) ring's assigned and preset spells when its spell source is broken (`GetAvailableSpells` offers none), then the `GetBrokenSourceReason` filter keeps only the F-tier ones, so the AI casts them like the player. The list is `FRingLoadoutEntry::GetAllSpells(bAsIfIntact=true)` (lock rule and slot cap kept); `ULoadoutComponent::ResolveSpellSource` returns `RingCrystal` for them (it returned Innate, a paid cast). `ULoadoutComponent::GetBrokenSourceReason` also greys a broken weapon crystal's loadout-level `AssignedSpells`. A broken secondary weapon is still unchecked (B-204). Spec `WoR.Combat.BrokenSources`. | fix/B-197-ai-broken-ring |
| 2026-11-02 | B-241 (A4): one infusion-level helper for spells and abilities (Medium+ gate on both); `GetEnergyFraction` returns 0 at Max EP 0 instead of dividing; the survival branch skips the energy item for a pool-less fighter. | refactor/B-241-ai-infusion-level |
| 2026-11-02 | B-042ye: `HasDangerousDebuff` / `GetLethalDoTPerTick` walk `GetHeldEffects` and size DOTs with `PreviewDotTickDamage` (GAS at `wor.Effects.UseGAS 1`, Q-042ye). | refactor/B-042ye-gas-effect-reads |
| 2026-11-03 | B-259 (P3): `EstimateActionDamage` memoises within one decision (`EstimateMemo`, keyed by attacker, target, skill, type, infusion level and sources; on only inside `BuildAction`, emptied on exit); the preview itself is `ComputeActionDamageEstimate`. Debug: `EstimatePreviewCount` / `EstimateMemoHitCount`, Verbose log per decision. | refactor/B-259-ai-estimate-memo |
| 2026-11-03 | B-293c (Q-293c, Expedition 33): defence attempts 0.30 / 0.45 / 0.60 / 0.75, parry 0.25 / 0.5, aim 2.6 / 1.9 / 1.3 / 0.8 band (even steps; Hard no longer turns most hits away). Values only. Unbuilt (cloud). | chore/B-293c-balance-tuning |
| 2026-11-03 | B-344 (D-136): the trial difficulty sets the enemy AI tier (`TrialGate::GetEnemyAIDifficulty`); encounters and boss arenas override only with `bOverrideAIDifficulty`. Unbuilt (cloud). | feature/B-344-difficulty-sets-ai |
| 2026-11-03 | B-345 (D-136, Q-345): one scoring path for spell and ability AI (`MakeSkillAction`, `EstimateSkillDamage`, `EstimateSkillStatusScore`, `ScoreSkill`, `CanAffordSkill`, `DecideSkillInfusionSource` / `Level`, `ChooseBestSkill`, `ApplySkillChoice`); the old twins forward and are flagged OBSOLETE (B-345). The scoring weights, status tiers, thresholds, Emerald factors and defence attempt chances are read from `UCombatTuningData` ("AI"; `AIConstants` = defaults). Spec `WoR.AI.OneSkillPath`. Written unbuilt (cloud); built on the desktop 2026-11-04 (the B-341 OBSOLETE self-Emerald branch reads `Tuning.AIStarveMargin`; a spec case drives `ApplySkillChoice` for a spell and an ability). | feature/B-345-one-ai-path |
| 2026-11-04 | B-356 (D-146, Q-356; built and tested on the desktop): no AI decision reads `ESpellSchool`. `IsOffensiveSpell` (aimed at enemies, damage or a debuff) picks offensive spells; `IsHealingSpell` (a Heal / HealthRestore payload) picks heals. Spec `WoR.Spells.Schools`. Unbuilt (cloud). | feature/B-356-three-schools |
| 2026-11-04 | B-356b: `IsHealPick` (a healing spell that is not offensive) drives `FindHealingSpell`, so a drain is an attack, never the heal; `IsOffensiveSpell` also accepts a 0-damage status attack (`StatusBuildup > 0`) at enemies. `USpellDataDebug::GetSchoolEffectMismatchString` audits every spell asset's school against the AI's effect reading (friend of `UAIDecisionManager`); the authored content: three empty damage-school spells, two Enhancement-tagged attacks (`docs/PIE/B-356.md`). Built and tested on the desktop. | feature/B-356b-three-schools-part2 |
| 2026-11-09 | B-170f (ActionPips.md §3.6, Q-170f2): in an action-pips fight the AI is asked once per action and spends or banks (`AI/AIActionPips.h` `DecideSpendOrBank`; End Turn), skips picks its bank can't pay (`CanPayActionsOrHold`, held pick within Max), scores the action effects and the Ice / Wind break's action loss (`ScoreActionEffects`), and values Emerald by Crown's rule (`TryActionPipsEmerald`). Debug: `GetLastSpendOrBankString`, a Verbose spend / bank line. Spec `WoR.AI.ActionPips`. Switch 0 unchanged. | `feature/B-170f-ai-actions-cloud` (UNBUILT) |
| 2026-11-22 | B-577 (D-252): the low-HP heal no longer picks the Healing Stone. `FindHealingItem` still looks for `EItemEffectType::RestoreHealth`; the stone is `HealingBoost` now, so nothing is found until the Health Potion (B-579). No new scoring. | `feature/B-577-healing-stone` |
| 2026-11-22 | B-579 (D-253): the low-HP heal is the Health Potion. No AI code changed: `FindHealingItem` looks for `EItemEffectType::RestoreHealth`, which the Health Potion now is. `FindEnergyItem` finds the Energy Potion as well as a Citrine (Q-579). The survival log names the item used. | `feature/B-579-potions` |
| 2026-11-30 | S-2: enemy turns no longer wait 1-3.5 s. The thinking times are cut so the next actor starts within about 0.5-1 s (Expedition 33's pace; PA-34). `[TurnPace]` Log lines (world time) at the turn's request, the decision and the first impact (`AIDecisionManager.cpp`, `ActionExecutorMontage.cpp`) let the pace be measured from the log. | `feature/S-2-enemy-turn-pace` |
| 2026-12-01 | S-36: Easy's random spell pick filters heals through `UAIDecisionManager::GetEasySpellPicks` (heal picks only at or under `AIHealHPThresholdEasy`); a heal pick targets the caster; heal-only above the threshold falls back to the basic attack. Medium and up unchanged (offensive-only pick plus the survival path). PA-35b. | `fix/S-36-easy-heal-gate` |
| 2026-12-02 | S-60 (Q-S60, PA-35c): a Boss-rank enemy heals itself at most once per fight. `ACombatOrchestrator::CanSelfHeal` / `NoteSelfHeal` keep `SelfHealedBosses` on the battle actor (D-064), cleared in `StartCombat`; `TrySurvivalBranch` skips the heal spell, the healing item and the low-HP Defend fallback after it, and the Easy spell pick gets no heal pick. Other ranks unchanged. Spec `WoR.AI.BossSelfHeal`. | `fix/S-60-boss-heal-cleanse-labels` |
| 2026-12-07 | S-108 (Q-S108, PA-35e): support branch (`TrySupportBranch`: heal the most-hurt ally at or under 50%, else buff the ally lacking it); wind-ups valued by landing (`ValueByLanding`) and not armed while armed or at the survival gate (`MayArm`, `ACombatOrchestrator::HasArmedSkill`); Medium and up roll among picks within 15% of the top (`RollNearBest`); Easy's attack pick takes any weapon's attack. Logs: `heals`, `buffs`, `rolls ... over ...`, `does not arm`. Spec `WoR.AI.EnemyRoles`. | `feature/S-108-enemy-ai-roles` |
| 2026-12-07 | S-107b: the boss logged `chose an invalid action (Not enough energy)`. Weapon attacks can cost EP, but the Smart attack scoring never checked energy (before S-108 too), and since S-108 those attacks also fed `RollNearBest`. Attacks are now scored only when `CanAffordSkill`; Easy's random attack, ability and spell picks skip what the caster cannot pay for and Defend when nothing is left. A self-target buff (the Warden's `DA_Sword_Ability_Rally`) now counts for the support branch, with the caster as its only target; it was skipped (Ally targets only). Specs `WoR.AI.EnemyRoles` (S-107b energy, Medium and Easy; the self-target Rally). | `fix/S-107b-arm-beat-and-ai-energy` |
| 2026-12-07 | S-108b: the Warden cast Rally on itself every turn and never attacked. Rally lasts 2 turns and ticks at the end of the cast turn, so it had 1 left on its next turn, and `AllyHasBuff` counted a buff as held only with more than `ALLY_BUFF_REFRESH_TURNS_LEFT` (1) turns left. That constant is now 0: a buff with any turn left is held. Spec `WoR.AI.EnemyRoles` (S-108b case) applies a real 2-turn buff and ticks it the way a fight does. | `fix/S-108b-rally-and-boss-difficulty` |
| 2026-12-08 | S-124 (QA): `wor.AI.ForceNextSkill`. `UAIDecisionManager::ForceNextSkill` keeps one forced pick; `ExecuteDecision` swaps it in after the normal build (`TryForcedSkill`; not when stunned; never banked), then clears it. A Self / Ally skill goes on the caster, any other at the chosen enemy, else the first living enemy. Lookup: `FindFighterForDebug` (name part, or index into the opposing party), `FindSkillForDebug` (the kit, then any skill asset of that name). Spec `WoR.AI.ForceNextSkill`. | `fix/S-124-ai-force-skill` |
| 2026-12-08 | S-125 (the editor's boss PIE: the Fire Lord's Heart of Fire, a Self spell, was cast at the hero): Easy's random spell pick aimed every non-heal spell at a random enemy. `AimOwnSideSkill` (ETargetType Self / Ally) runs in `ExecuteDecision` before validation, for every pick path: Self on the caster, Ally on the ally chosen, else the caster; an Anyone skill that cannot hurt (no damage, buildup or debuff) counts as a buff too. `BuildTurnAction` builds what `ExecuteDecision` submits. Logs `aims at its own side`. (OverHeat is an Enemy drain, right as it is; BlazingSpeed read Anyone, set to Self by the editor.) Spec `WoR.AI.EnemyRoles` (S-125). | `fix/S-125-own-side-casts` |
| 2026-12-08 | S-132a (Q-S132): `ChooseDefenseType` no longer forces a Dodge on a lethal hit (PA-36): the pick is the tier's usual one. Found: a phase-2 boss (AI +2, Expert) dodges about 3 hits in 4 anyway (always Dodge, perfect-band timing, 75% attempt); left for S-134. Spec `WoR.AI.DefenseChoice`. | `fix/S-132-defence-feel` |
| 2026-12-08 | S-142: buff rest. The support branch recast each buff the turn it ran out (it runs before offence; `AllyHasBuff` needs `RemainingTurns` > 0), so the Fire Lord spent most turns buffing. After an ally-buff cast is submitted (`NoteSupportCast`), its caster skips the buff part of `TrySupportBranch` for as many of its own turns as the buff lasts (`FBuffRest`, counted once per turn number by `CountDownBuffRest` as the decision ends); heals and survival are not held. Spec `WoR.AI.EnemyRoles` (S-142). TODO above: the GAS read of buff turns. | feature/S-142-buff-rest |
| 2026-12-08 | S-145: Easy's random pick (`BuildAction`) now skips a wind-up `MayArm` refuses (one armed, or at 45% HP or less), as the scored path does; the Tidecaller on Easy stacked Tidal Waves and three landed in one enemy phase (PA-35e). Spec `WoR.AI.EnemyRoles`. | `fix/S-145-deferred-cast-stall` |
| 2026-12-08 | S-151 (PA-35f): the smart path's offensive fallback Defend now becomes End Turn (bank kept) unless `IsDefendWorthAnAction`: hurt (`AILastStandHPThreshold`), a living foe has an armed wind-up, or the bank is full. And `TrySurvivalBranch`'s last-stand Defend now needs `CanAllyHeal` (another living unit on its side carries a healing spell) or `IsFoeWindUpArmed`; otherwise it fights on. Sim probes: about 3 in 4 ally Defends were that last-stand guard, every turn until death; the rest were the offensive fallback at a full bank (Spirits have Max Actions 1, kit skills cost 1, so Defend there costs nothing). `ExecuteDecision` skips the spend-or-bank check for End Turn and its debug line reads bank. Specs `WoR.AI.ActionPips` (S-151). | `fix/S-151-ai-ally-defend` |
| 2026-12-08 | S-155 (PA-35g, the brain's S-151 PIE: neither AI ally guarded the armed Master's Wrath that killed the Water Lord): `TryGuardLethalWindUp` runs after the survival branch in `BuildAction_Smart`; it Defends when `IsLethalWindUpGuardable` (the armed foe wind-ups that reach the unit and fire before its next normal turn, from `ACombatOrchestrator::GetArmedHitsLandingBeforeNextTurn` on the turn belt preview, add up to at least its HP and to less than its HP once halved by Defend), Defend is still usable this turn and not already held. | `fix/S-155-defend-lethal-windup` |
