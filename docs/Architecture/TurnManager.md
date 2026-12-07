# Turn Manager

## Overview

`UTurnManager` is a `UGameInstanceSubsystem` that owns turn order for a combat
encounter. It uses a debt-based scheduling algorithm driven by speed ratios: faster
combatants accumulate "turn debt" more quickly and therefore act more often. It does
not run combat itself — `ACombatOrchestrator` drives it and listens to its events.

The scheduling rule (per the header comment):
- `SpeedRatio = ActorSpeed / SlowestSpeed` (the slowest combatant is 1.0).
- Each *round* adds `SpeedRatio` to every combatant's `TurnsOwed`.
- The combatant with the highest net debt (`TurnsOwed - TurnsTaken`) goes next.
- A new round begins only when no living combatant has positive net debt.
- **Pinned bonus turns preempt all of the above**: a ready `PendingTurns` entry fires
  at its slot regardless of debt (see *Pinned bonus turns*).

Debt accumulates per ROUND, not per turn — the file's top comment
("CORRECTED VERSION") and the inline notes call out that per-turn accumulation was
a prior bug.

The single scheduler step is `AdvanceSimState`: the live path (`AdvanceToNextTurn`,
real state) and the materialized upcoming-turn **belt** (`RebuildBelt`, scratch state)
both run through it — turn selection exists in exactly one place.

## Architecture

### `UTurnManager` (UGameInstanceSubsystem)

Internal state:
- `TArray<FCombatantTurnDebt> Combatants` — one entry per combatant in the encounter.
- `AActor* CurrentActor` — the actor whose turn is currently active.
- `AActor* PreviousActor` — the prior `CurrentActor` (set in `AdvanceToNextTurn`).
- `int32 GlobalTurnCount` — total turns taken since combat started.
- `bool bCombatActive` — whether an encounter is in progress.
- `mutable USkillEffectManager* SkillEffectManagerRef` — lazily acquired via
  `GetSkillEffectManager()`; used to fold turn-speed modifiers into effective speed.
- `TArray<FScheduledTurn> PendingTurns` — pinned bonus turns (Emerald); delay burns
  down on every turn taken, ready entries fire from `AdvanceSimState`'s pinned-fire
  step; see *Pinned bonus turns*.
- `TArray<FPreviewTurnEntry> TurnBelt` — materialized upcoming turns (excludes the
  current turn), up to `TURN_BELT_HORIZON` (16). Rebuilt by `RebuildBelt` every
  `AdvanceToNextTurn` *before* `OnTurnStarted` fires; `PreviewTurnOrder` slices it.
- `bool bCurrentTurnIsBonus` — true when the current turn is an Emerald bonus turn being
  taken. Recomputed every `AdvanceToNextTurn` at the consume point; surfaced to the
  turn-order UI via `GetCurrentTurnIsBonus()`. Reset on `InitializeCombat`/`EndCombat`.

### `FCombatantTurnDebt` (USTRUCT)

Per-combatant scheduling record:
- `AActor* Actor`, `int32 TeamIndex`, `int32 PositionInTeam` — identity.
- `float TurnsOwed` — accumulated debt.
- `int32 TurnsTaken` — turns this combatant has actually taken.
- `float SpeedRatio` — recomputed by `CalculateSpeedRatios()`.
- Cached tie-break stats: `CachedSpeed`, `CachedActionSpeed`, `CachedMind`,
  `CachedBody`, `CachedSpirit`.

### `FScheduledTurn` (USTRUCT)

A pinned bonus turn (Emerald) — fires at its slot regardless of debt:
- `AActor* Actor` — who receives the bonus turn(s).
- `int32 TurnsRemaining` — delay in turns until fire; every turn taken (normal or a fired
  pinned turn) decrements every OTHER pending entry. Ready at `<= 0`.
- `int32 Count` — bonus turns granted when it fires (S-rank = 2, back-to-back).

## How It Works

### Initialization (`InitializeCombat`)

1. If combat is already active, calls `EndCombat()` first.
2. Clears `Combatants`, resets `GlobalTurnCount`, `CurrentActor`, `PreviousActor`,
   `bCurrentTurnIsBonus` (and `PendingTurns` is not re-seeded — bonus turns are
   combat-scoped).
3. Builds an `FCombatantTurnDebt` for each non-null actor — Team1 actors get
   `TeamIndex = 0`, Team2 actors get `TeamIndex = 1` — and calls
   `CacheActorStats()` on each.
4. Sets `bCombatActive = true`, calls `CalculateSpeedRatios()`, then
   `AdvanceToNextTurn()` to start the first turn.

### Stat caching (`CacheActorStats`)

Reads the actor's `UCharacterDataComponent` / `UCharacterData`:
- `CachedSpeed` = `CharacterData->CalculateTurnSpeedWithSpirit(CharComp->GetEvolutionModifiedSpirit())`
  (rounded), plus the actor's active equipment `FEquipmentStatBonus::BonusTurnSpeed`
  from `ULoadoutComponent::GetActiveStatBonus` — which now includes an innate
  (primary-slot) evolution's flat substats.
- `CachedActionSpeed` = `GetTotalActionSpeed()`.
- `CachedMind/Body/Spirit` = `WorldMindLevel/WorldBodyLevel/WorldSpiritLevel`.
- Fallback defaults (Speed 5, ActionSpeed 5, Mind/Body/Spirit 3) when no character
  data is present (testing).

**Turn speed reads pillar-MODIFIED Spirit** (deliberate balance change): the formula
lives on the asset as `CalculateTurnSpeedWithSpirit(Spirit)`; `CacheActorStats`
supplies the component's `GetEvolutionModifiedSpirit()` (evolution crystal % ×
equipment % × transient Spirit buff/debuff), so gear Spirit% paces turn order like
every other Spirit-derived stat. The asset's `CalculateTurnSpeed()` remains the
raw-Spirit wrapper (debug prints). Two consequences: `CachedSpeed` is no longer the
pristine base — the level-1 tie-break can shift with Spirit% gear/buffs — and
`SpiritBuff`/`SpiritDebuff` are in `IsSpeedEffect`, so their apply/expiry fires the
speed recompute. TurnSpeed-specific effects (`ModifyTurnSpeed`/`TurnSpeedBuff`/
`TurnSpeedDebuff`) still apply in `CalculateSpeedRatios`, not here — the two layers
are distinct effect types, no double-count.

**Evolution boundaries**: innate (primary-slot) evolutions feed turn speed through
`GetActiveStatBonus` (Base + Generated, pillar percents zeroed there to avoid
double-applying `ApplyEvolutionPillarModifier`'s crystal layer); ATTACHED-to-gear
evolutions are infusion-only and never feed pacing — a stricter primary-only gate
than the pillar-modifier/resistance reads, which allow attached too (deliberate).
**Infusion never alters turn speed**: TurnSpeed is dropped from all three
`FActionStatModifiers` writers (the evolution mapping, Reality `AddFlatPercent`,
pillar-mode `AddPillarPercent`); the field is kept as an explicit never-applied
marker.

### Speed ratios (`CalculateSpeedRatios`)

Computes effective speed on the fly each call so that `OnActorDied` /
`OnActorResurrected` (which recalc without re-caching) do not compound:

`EffectiveSpeed = CachedSpeed * (1 + (ModifyTurnSpeed + TurnSpeedBuff - TurnSpeedDebuff)/100)`

Those three modifier values come from `SkillEffectManager::GetTotalStatModifier`.
The slowest effective speed among *living* combatants becomes the baseline; each
combatant's `SpeedRatio = EffectiveSpeed / SlowestSpeed`.

### Advancing turns (`AdvanceToNextTurn`)

1. Saves `PreviousActor = CurrentActor`.
2. Calls `AdvanceSimState(Combatants, PendingTurns, Picked)` — the single scheduler
   step, on REAL state. Returns false when no living combatant remains → error log +
   `EndCombat()`.
3. Sets `CurrentActor = Picked.Actor`, `bCurrentTurnIsBonus = Picked.bIsBonusTurn`
   (set *before* the broadcast so the UI's refresh reads the result), increments
   `GlobalTurnCount`.
4. `RebuildBelt()` — the belt reflects post-advance state. Deliberately *before* the
   broadcast: the turn-order strip refreshes synchronously inside `OnTurnStarted` and
   reads `PreviewTurnOrder` (a belt slice).
5. Broadcasts `OnTurnStarted(CurrentActor, GlobalTurnCount)`.

### The scheduler step (`AdvanceSimState`)

Advances ONE turn on the passed state (live arrays or belt scratch copies):

1. **Pinned-fire** — scans `Pending` (FIFO) for a ready entry (`TurnsRemaining <= 0`).
   If the grantee is alive: emit it as a bonus turn (`bIsBonusTurn=true`), decrement
   `Count` (entry removed at 0), `TurnsTaken++` on the grantee, then decrement every OTHER
   pending entry's delay (all turns count), return — no debt machinery runs. A
   dead/invalid grantee's entry is dropped without emitting a turn.
2. **Round-check** — if no living combatant has net debt above `KINDA_SMALL_NUMBER`,
   adds each LIVING combatant's `SpeedRatio` to its `TurnsOwed` (the dead accrue nothing,
   so a revived combatant gets no catch-up burst).
3. **Select** — living combatant with highest net debt; ties via
   `ShouldBreakTieInFavor()`. `TurnsTaken++` on the pick (a normal, unflagged turn).
4. **Delay countdown** — every `Pending` entry's `TurnsRemaining` drops by 1 (the
   pinned-fire path does the same for every other entry: all turns count).

Deliberately log-free: `RebuildBelt` replays it 16× per rebuild.

### The belt (`RebuildBelt`)

Copies `Combatants` + `PendingTurns` into scratch arrays and runs `AdvanceSimState`
forward up to `TURN_BELT_HORIZON` (16) steps, filling `TurnBelt`. Pinned bonuses
therefore appear in the belt at their exact future slots.

### Tie-breaking (`ShouldBreakTieInFavor`)

Ordered cascade:
1. Higher `CachedSpeed` wins.
2. Higher `CachedActionSpeed` wins.
3. Underdog rule — *lower* total of Mind+Body+Spirit wins (rewards glass cannons).
4. Higher `CachedBody`, then 5. higher `CachedMind`, then 6. higher `CachedSpirit`.
7. Deterministic fallback — lower `TeamIndex`, then lower `PositionInTeam`.

### Turn-order preview (`PreviewTurnOrder`)

A slice of `TurnBelt` — no forward simulation. Callers ask ≤ 10; the belt horizon is
16, so the slice always covers them (asking beyond the belt returns what's available).
Pinned Emerald bonuses appear **inline at their exact slot** flagged
`bIsBonusTurn=true`. Used by UI, AI Emerald-exposure lookahead, and
`DebugPrintTurnOrder`. Note: a snapshot from the last advance — mid-turn state changes
don't appear until the next turn (no runtime caller queries in that window).

### Speed/life-state changes

- `OnActorSpeedChanged(Actor)` — re-caches that combatant's stats, recalculates all
  ratios, broadcasts `OnSpeedChanged`.
- `OnActorDied(Actor)` / `OnActorResurrected(Actor)` — recalculate ratios (the
  slowest combatant may have changed); they do NOT re-cache stats.
- `RequestExtraTurn(Actor, bIsBonusTurn=false)` — credits `+1.0` to that combatant's
  `TurnsOwed`, so the debt scheduler picks it again soon (the ExtraAction skill effect
  path). The bonus path is RETIRED: `bIsBonusTurn=true` is a warn-and-ignore no-op —
  bonuses go through `ScheduleBonusTurn`.

### Pinned bonus turns (`ScheduleBonusTurn`, Emerald)

Bonus turns are **positional**, not debt credits: they land at guaranteed slots.
`ScheduleBonusTurn(Actor, DelayTurns, Count=1)` (DelayTurns ≥ 0) appends an
`FScheduledTurn`. Delay N means "N turns pass, then fire" — every turn (normal or
another fired bonus) burns delay. All Emerald tiers route through it (F=6 … A=1, count 1); S-rank is
delay 0 count 2 — two back-to-back bonus turns starting on the very next scheduler
step. Bonus = **borrow-from-future**: the fire does `TurnsTaken++` with no `TurnsOwed`
credit, so the grantee's next *normal* turn slips one slot per bonus taken. A dead
grantee's pinned turn is skipped without emitting a turn. `bCurrentTurnIsBonus` is set
from the picked entry each advance and surfaced via `GetCurrentTurnIsBonus()` for the
current-actor slot tint; upcoming bonuses show flagged in the belt/preview.
`PendingTurns` is cleared on `InitializeCombat`/`EndCombat`.

### Ending combat (`EndCombat`)

Broadcasts `OnCombatEnded(GlobalTurnCount)`, then clears `bCombatActive`,
`Combatants`, `CurrentActor`, `PreviousActor`, `PendingTurns`, resets
`GlobalTurnCount`, and clears `bCurrentTurnIsBonus`.

### Fixed rotation (B-170b; the only turn order since B-170h2)

Every fight runs the fixed rotation (`ActionPips.md` §3.2, Q-170d, Q-170f, build choices Q-170b2); the `wor.Turns.ActionPips` switch and the speed timeline were deleted by B-170h2:
- `AdvanceSimState` takes an `FTurnRotation &` (the live `Rotation`, or `RebuildBelt`'s scratch copy). The pinned-fire step runs first as built (bonus lands next, skip on a bonus, Execution speed race, opening-round wait); then `FTurnRotation::PickNext` replaces the debt pick, the 2:1 cap, the tie-break and the Wind yield. A rotation turn burns pinned delays like any turn; pinned turns don't take a rotation seat.
- `FTurnRotation` (`Public/Combat/TurnRotation.h`, plain data, indexes into `Combatants`): `RoundOrder` (the rest of the round; `FTurnRotationSeat` = combatant index + `bEmptySeat`), `LeadTeam`, `LastDrawnSlot[2]`, `bOpeningRoundNext`, `RoundsBuilt`. `BuildRound`: an opening round of the striking side if first strike, else the sides alternate lead first, seats per side = the larger side's living count, each side drawing the next living slot after its last draw (so a smaller side's rotation carries on across rounds; 4v1 = P1 B P2 B P3 B P4 B). `PickNext` uses up seats: a dead holder's own seat is dropped, its empty seat passes to the next living teammate; `TurnsToSkip` removes a seat. `OnActorDied` calls `OnCombatantDied` so a revive re-enters from the next round.
- `DelayNextTurn` and `OnActorSpeedChanged` return at once (Wind takes an action in B-170d; speed no longer moves turns).
- Debug: `GetTurnModeString()` (mode, round, rest of the round), printed by `DebugPrintTurnOrder` and `wor.Turns.PrintBelt`; `IsRotationMode()`. Spec `WoR.Turns.Rotation`.

## Integration Points

### Delegates broadcast

- `FOnTurnStarted OnTurnStarted` — `(AActor* Actor, int32 TurnNumber)`, fired in
  `AdvanceToNextTurn`.
- `FOnTurnEnded OnTurnEnded` — `(AActor* Actor, int32 TurnNumber)`. Declared and
  bound by consumers, but no `OnTurnEnded.Broadcast(...)` call exists in
  `TurnManager.cpp` — see Known Limitations.
- `FOnCombatEnded OnCombatEnded` — `(int32 FinalTurnCount)`, fired in `EndCombat`.
- `FOnSpeedChanged OnSpeedChanged` — `(AActor* Actor)`, fired in
  `OnActorSpeedChanged`.

### Subsystems / components it depends on

- `USkillEffectManager` (GameInstanceSubsystem) — lazily acquired; supplies
  `ModifyTurnSpeed` / `TurnSpeedBuff` / `TurnSpeedDebuff` modifiers.
- `UCharacterDataComponent` / `UCharacterData` — `bIsAlive`, `CalculateTurnSpeed`,
  `GetTotalActionSpeed`, world stat levels.
- `ULoadoutComponent` — `GetActiveStatBonus` for equipment turn-speed bonus.

### What depends on it

- `ACombatOrchestrator` — calls `InitializeCombat`, `AdvanceToNextTurn`,
  `EndCombat`; binds `OnTurnStarted` / `OnTurnEnded` / `OnCombatEnded`.
- `ULoadoutComponent` — calls `OnActorSpeedChanged` on weapon/ring hot-swap (per
  the comment in `CacheActorStats`).
- UI — consumes `PreviewTurnOrder` for turn-order display (including the `bIsBonusTurn`
  slot flag) and `GetCurrentTurnIsBonus()` for the current-actor slot tint.
- `UItemExecutor` (Emerald) — calls `ScheduleBonusTurn(Target, Delay, Count)` for ALL
  tiers from `ExecuteBonusTurnEffect` (S = delay 0 count 2, identified by delay==0).

## Known Limitations / TODOs

No `// TODO`, `// FIXME`, or `// HACK` markers were found in either file.

Observations from the code:
- `OnTurnEnded` is declared as a delegate and bound by `ACombatOrchestrator`, but
  `TurnManager.cpp` never calls `OnTurnEnded.Broadcast`. `ACombatOrchestrator`'s
  `HandleTurnEnded` even references an `EndCurrentTurn()` method that does not
  exist on `UTurnManager` — so `OnTurnEnded` appears to be effectively dead. End-of-
  turn logic is handled in the orchestrator's `OnActionCompleted` instead.
- The `// CORRECTED VERSION` file header and the `// CORRECTED` / `// NEW` section
  banners are historical refactor markers, not active issues.
- `OnActorDied` / `OnActorResurrected` do not re-cache stats; this is intentional
  (commented in `CalculateSpeedRatios`) but means a resurrected actor keeps its
  pre-death cached stats until an explicit `OnActorSpeedChanged`.

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-05-17 | Initial documentation | docs/architecture-documentation |
| 2026-06-09 | Delayed bonus-turn scheduler (Emerald): `FScheduledTurn`/`PendingTurns`, `ScheduleBonusTurn`, decrement-and-fire loop in `AdvanceToNextTurn` (reuses `RequestExtraTurn`), dead-actor skip, combat-scoped clear. Bonus-flag surfacing: `UntakenBonusTurns` + `bCurrentTurnIsBonus` + the `FPreviewTurnEntry::bIsBonusTurn` preview flag (inline scheduled bonuses + current-actor slot tint). | feature/weapon-stones |
| 2026-06-11 | Turn-order migrated to materialized belt. `AdvanceSimState` is the single scheduler step driving both live turns and the belt; `PreviewTurnOrder` now slices `TurnBelt`. Bonus turns are positional (pinned `PendingTurns` entries with `Count`), not debt credits: delay N = N normal turns then fire, S-rank = delay0 count2 (two back-to-back). Bonus = borrow-from-future (`TurnsTaken++` no `TurnsOwed` credit, so grantee's next normal turn slips one slot per bonus). Dead grantee's pinned turn is skipped. Retired: `GetNextCombatant`, `UntakenBonusTurns`, debt-soft `RequestExtraTurn` bonus path (now warn-no-op). | feature/weapon-stones |
| 2026-06-11 | Turn-invalidation signals: `ModifyTurnSpeed` + `RemoveEffectsByName` notify (SkillEffectManager); `SetActiveLoadoutIndex` notify + `RecomputeMaxPools`; gated speed notify on crystal detach (InventoryComponent); TurnManager binds `OnDied`/`OnResurrected` per combatant in `InitializeCombat` (unbound in `EndCombat`) so REAL death/revive recalcs ratios; accumulate is alive-filtered — dead actors stop banking debt (no revive turn-burst); `AccumulateDebtRound` deleted; broken elemental fusion contributes no stats (`GetAttachedStonePercent` IsBroken guard). | fix/turn-invalidation-signals |
| 2026-06-11 | Evolution + pillar turn speed: turn speed reads pillar-MODIFIED Spirit via `CalculateTurnSpeedWithSpirit(Spirit)` on the asset, `CacheActorStats` supplying `GetEvolutionModifiedSpirit()` — gear Spirit% (weapon/ring/evolution) now paces (balance change). Innate (primary-slot) evolution flat stats feed `GetActiveStatBonus` (pillar % zeroed there; attached evolutions stay infusion-only). `SpiritBuff`/`SpiritDebuff` added to `IsSpeedEffect`. Infusion never alters turn speed: TurnSpeed dropped from all three `FActionStatModifiers` writers; field kept as never-applied marker. | feature/evolution-pillar-turnspeed |
| 2026-10-26 | B-117 doc sweep: every turn (normal or a fired bonus) counts down every other pending delay; the dead accrue no debt; removed the stale `AccumulateDebtRound` note (C4-10). No code change. | chore/B-117-stale-text-sweep |
| 2026-10-26 | B-063: `DelayNextTurn(Actor, Places)` (Wind break, D-014): `FCombatantTurnDebt::PlacesToYield`; when the debt pick lands on a delayed combatant, the next in line takes that turn and the yield counts down. Pinned turns aren't moved; a death clears it; the belt is rebuilt at once. File logs to `LogWoRCombat`. | feature/B-063-status-breaks |
| 2026-10-26 | B-067: every combatant component lookup goes through `TurnManagerComponentOf` (IsValid first), so a destroyed combatant is skipped like a dead one; logs use `GetNameSafe`. Spec `WoR.Combat.SmallFixes`. | fix/B-067-small-fixes |
| 2026-10-26 | B-185 (Q-185) first strike: `InitializeCombat` takes an optional `OpeningTeam` (-1 = none); the other side's combatants carry `bWaitsForOpening` and are skipped by the debt pick until no living member of the opening side still owes a turn, then all flags clear. In the sim state, so the belt shows it. `ACombatOrchestrator::SetFirstStrike` (per-fight, D-064) feeds it and is used once. Spec `WoR.Combat.FirstStrike`. | feature/B-185-first-strike |
| 2026-10-27 | B-042v: `GetEffectiveTurnSpeed` / `GetTurnSpeedLayers`, one getter for the effective turn speed (CalculateSpeedRatios uses it; same arithmetic); `ComputeCachedTurnSpeed` holds CacheActorStats' speed maths. | feature/B-042v-gas-turn-speed |
| 2026-10-29 | B-289: spec `WoR.TurnManager.SpeedAndTies` (`TurnSpeedTieBreakSpec.cpp`) pins ET-04 (base 10, stat cap 15, gear past 15 up to 20) and ET-08 tie-break steps 1-5, 7 and 8, one case each. Step 6 (higher Spirit) is unreachable after equal total, Body and Mind, so it has no case. No code change. | chore/B-289-turn-speed-tiebreak |
| 2026-11-02 | B-289: `WoR.TurnManager.SpeedAndTies` pins turn speed 10 / 15 / 20 and each tie-break step; step 6 (higher Spirit) can never decide. | chore/B-289-turn-speed-tiebreak |
| 2026-11-02 | B-295 (D-052): an Emerald bonus turn (`ETurnType::Bonus`) is no longer counted as taken in `AdvanceSimState`, so it is a real extra turn; other pinned turns (Execution) still count. The 2:1 cap on bonuses is B-297 (TODO in code). Spec `WoR.Turns.EmeraldExtraTurn`. | fix/B-295-emerald-real-extra-turn |
| 2026-11-03 | B-297 (D-049): `CalculateSpeedRatios` caps each ratio at `MAX_TURN_RATIO` (2). `FCombatantTurnDebt::TurnsSinceOpponent` counts a combatant's turns since anyone on the other side acted; the debt pick skips one at the cap while anyone else can act, and a Wind yield won't hand the turn to a capped next-in-line (that place is spent, Q-297b). Pinned turns count toward it but don't wait (Q-297, B-297b). Debug print shows `InARow`. Spec `WoR.Turns.TurnCap`. | fix/B-297-turn-cap |
| 2026-11-03 | B-297b (Q-297 A): Emerald bonus turns ignore the 2:1 cap (Execution turns do too, by code only, no ruling), so an S Emerald's two turns stay back to back (ET-12); they still count toward `TurnsSinceOpponent`. No scheduler change; the TODO is replaced by the ruling. New case in `WoR.Turns.TurnCap`. | fix/B-297b-bonus-cap |
| 2026-11-02 | B-291: `OnRoundAdded` (broadcast when the live turn order starts a new round; never for the belt preview) for the balance simulator; rounds are counted from that event (D-064), no round-count field. | feature/B-291-headless-seams |
| 2026-11-03 | B-228: `UTurnStateComponent` on `AWoRGameState` mirrors the turn state for every player (bound to `OnTurnStarted` / `OnSpeedChanged` / `OnCombatEnded` on the server). The turn-order strip and the command menu read it when present; the strip seeds its turn number from it. Built on the desktop 2026-11-04. | feature/B-228-turn-state-gamestate |
| 2026-11-03 | B-341 (D-133, Q-341, Q-341b): the speed timeline stays. `ShouldBreakTieInFavor` is 3 steps (base speed, party first, slot; the 8-step chain kept as `ShouldBreakTieInFavorEightStep`, OBSOLETE). One bonus-turn rule on the deckbuilder's turn belt: `GrantBonusTurn` (a ready pinned entry at the front, `FScheduledTurn::bLandsNext`) lands right after the current turn; `SkipNextTurn` (`FCombatantTurnDebt::TurnsToSkip`) removes the holder's next Normal or Bonus turn, which never happens (no cap count, no delay burn); `OnActorDied` purges the holder's bonus turns and skips; `OnActorResurrected` re-enters it from the next round. Emerald and Extra Action grant through it; `ScheduleBonusTurn` / `RequestExtraTurn` OBSOLETE (B-341). Debug: `wor.Turns.GrantBonus`, `wor.Turns.SkipNext`, Skips in the turn-order print. Specs `WoR.Turns.Belt`, `WoR.TurnManager.SpeedAndTies`, `WoR.Turns.BonusTurn`. Unbuilt (cloud). | feature/B-341-turn-rules-trim |
| 2026-11-04 | B-341 built and tested on the desktop; merged into dev. | feature/B-341-turn-rules-trim |
| 2026-11-04 | B-336 (D-129, D-064): TurnManager and the other nine per-fight subsystems (ActionExecutor, DefenseSystem, CombatGridSubsystem, WeatherStateManager, SkillEffectManager, StatusBuildupManager, InfusionChargeManager, AIDecisionManager, CombatCommandMenuSubsystem) derive from `UWoRFightSubsystem` (a `UWorldSubsystem`, Game + PIE worlds): one per world, fresh after a level change. Look them up with `WoRFight::Get<T>(Context)` (`Combat/WoRFightSubsystem.h`), which also returns game-instance subsystems. Game-instance subsystems must not cache them (DamageCalculator / ItemExecutor caches removed). Debug: `wor.Fight.Subsystems`. Spec `WoR.Combat.FightSubsystems`. | refactor/B-336-world-subsystems |
| 2026-11-09 | B-170 plan (D-088 confirmed): fixed rotation, banked action pips, Turn Speed retired. `docs/analysis/ActionPips.md` lists what changes here (rotation behind `wor.Turns.ActionPips`; the debt pick, 2:1 cap, tie-break and `DelayNextTurn` retired after PIE). No code yet. | docs/B-170-action-pips-plan |
| 2026-11-09 | B-170b: the fixed rotation behind `wor.Turns.ActionPips` (default 0, latched per fight): `FTurnRotation` (`Combat/TurnRotation.h/.cpp`), `AdvanceSimState` takes the rotation state, `RebuildBelt` steps a copy (the strip shows the rotation), `OnActorDied` purges own seats and passes extra seats; `DelayNextTurn` / `OnActorSpeedChanged` no-ops when on; `GetTurnModeString` in the turn-order print and `wor.Turns.PrintBelt`. Spec `WoR.Turns.Rotation`; existing turn specs unchanged at 0. Build choices Q-170b2. | `feature/B-170b-turn-rotation-cloud` (UNBUILT) |
| 2026-11-09 | B-170b built and merged into dev (cloud branch + dev; full suite green, wor-reviewer: no must-fix; header comment names `GetTurnModeString`). | `feature/B-170b-turn-rotation` |
| 2026-11-09 | B-170c: `ScheduleExecutionTurn` rebuilds the belt and broadcasts `OnSpeedChanged`, as `GrantBonusTurn` does: with action pips, arming a ritual no longer ends the turn, so the strip shows the Execution turn at once. | `feature/B-170c-multi-action-turns` |
| 2026-11-14 | B-170h2: the speed timeline is deleted. `AdvanceSimState` fires a ready pinned turn, else `FTurnRotation::PickNext`; gone: `CalculateSpeedRatios`, `TurnsOwed` / `SpeedRatio`, the 2:1 cap (`TurnsSinceOpponent`), both tie-breaks, the Wind yield (`PlacesToYield`), the OBSOLETE cached tie-break stats, `bRotationMode` / `IsRotationMode` and `wor.Turns.ActionPips` (`TurnRotation::IsActionPipsOn`). `RequestExtraTurn` and `DelayNextTurn` are OBSOLETE no-ops for Blueprint callers (B-170h3); `OnActorSpeedChanged` re-reads the base speed and broadcasts. The orchestrator, AI, HUD, command menu, effect text and loadout switch lose their off branches. Specs deleted: TurnCapSpec, TurnSpeedTieBreakSpec, TurnManagerSpec, TurnSwitchSpec. | `refactor/B-170h2-speed-timeline-delete-cloud-2` (UNBUILT; replayed on dev 2026-11-15) |
| 2026-11-25 | B-624c (Q-624c): `CountsTurnOf`: a ritual's Execution entry burns delay only on its caster's own turns; bonus entries count every turn. The orchestrator starts a ritual's fire a tick after its Execution turn begins, so its strike montage isn't stomped by the caster's last montage ending in that frame | `fix/B-624c-ritual-bugs` |
| 2026-12-07 | S-98: `FightClockStart` is set in `InitializeCombat`; `EndCombat` hands the fight's seconds and `GlobalTurnCount` to `UTrialRunSubsystem::RecordFightTime` for the `[RunTime]` log. | `feature/S-98-run-measure` |
| 2026-12-07 | S-102: a fight left before its end still counts as run fight time: `RecordUnfinishedFightTime` (from `Deinitialize`, when a reload or quit closes the world mid-fight, and from `UTrialRunSubsystem::FinishRun`, which a quit reaches before the world closes) records it once with `bFinished` false; `EndCombat` after it adds nothing (`FightClockStart` is 0 once recorded). A flee already ended through `EndCombat` and was counted. | `fix/S-102-run-measure-followups` |
