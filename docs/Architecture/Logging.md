# Logging

## Overview

Project log categories, so the Output Log can be filtered per system instead of everything landing in `LogTemp`. Declared in `Public/WoRLog.h`, defined in `Private/WoRLog.cpp`.

## Architecture

| Category | Use for |
|---|---|
| `LogWoR` | General, module-level, test helpers |
| `LogWoRCombat` | Turn flow, orchestrator, actions, damage |
| `LogWoREffects` | Skill effects, status buildup, Broken Darkness |
| `LogWoRAI` | AI decisions and scoring |
| `LogWoRLoadout` | Loadouts, inventory, equipment, crystals |
| `LogWoRUI` | Widgets, HUD, menus |
| `LogWoREconomy` | Currency, shop, merchant, dismantle/upgrade |

All are `Log` verbosity by default, compile-time `All`, and exported with `WORLD_OF_REFRACTION_API`.

**Rule:** new code uses these categories. An existing file moves its `LogTemp` calls over when it is touched for other work; there's no bulk migration. At creation, about 83 files still used `LogTemp`.

## Integration Points

- Include `WoRLog.h`.
- Raise or lower a category at runtime with the console command `Log <Category> <Verbosity>`, e.g. `Log LogWoRCombat Verbose` or `Log LogWoRAI Warning`.

## Known Limitations / TODOs

- The category-to-system mapping (Broken Darkness under Effects, crystals under Loadout) is a reading of the B-006 backlog line, not a recorded decision.
- No per-category default verbosity in `DefaultEngine.ini` yet.

## Changelog

| Date | Change | Branch |
|---|---|---|
| 2026-10-26 | Created: 7 categories; first user is the test-world helper (B-006) | `chore/B-006-log-categories` |
| 2026-10-27 | B-141: routine per-hit / per-turn lines move to `Verbose` (TierGap, defense-window close, action validation, infusion VFX, Broken Darkness checks and strain, combat-menu traces) on `LogWoRCombat` / `LogWoRUI`; Broken Darkness events (break, transform, revert, overload, forbidden cast) go from Warning to `Log`. Error paths unchanged. | `chore/B-141-per-hit-logs-verbose` |
| 2026-11-02 | B-266 (D-068): `TRACE_CPUPROFILER_EVENT_SCOPE` markers on stat reads, attribute sync, AI decision, preview damage and the effect mirror, for Unreal Insights. | chore/B-266-profiling-markers |
| 2026-11-03 | B-264 (P7): per-action / per-hit / per-turn `Log` and `Display` lines in the fight path (orchestrator, turn manager, action executor and montage, effects, buildup, AI, command menu, grid, items, projectiles, defense, BD, loadout, crystals, anim instance, infusion VFX, weapon mesh) moved to `Verbose`. Still at `Log`: combat start / end / win, flee, take-over, deaths / resurrections, BD break reason / transform / revert / overload, status breaks, crystal / evolution / ring breaks, combat-end crystal loss / repair, subsystem init. Debug commands and `*TestActor`s unchanged. See them with `log LogTemp Verbose` (or the `LogWoR*` category). | chore/B-264-log-levels |
| 2026-11-07 | B-349 (D-139, Q-349): every console command `wor.<System>.<Verb>`; forty flat names renamed (table in `docs/PIE/B-349.md`), `wor.PrintCombatTuning` removed as a duplicate of `wor.Tuning.Print`; PIE checklists, Architecture, Rules and Design docs updated. Unbuilt (cloud pre-write). | chore/B-349-console-names-cloud |
| 2026-11-16 | B-547: `[CombatAnimInstance] NativeInit ran` (once per pawn, about 13 a hub load) and its notify line move from `LogTemp` Warning / Verbose to `LogWoRCombat` Verbose | `fix/B-547-dress-once-anim-log` |
| 2026-12-01 | S-7: `[FightEntry]` lines time the trial fight entry (`WoRFightEntryTiming` in `Debug/Perf/FrameTimeDebug.h`): encounter, battle map loaded, first battle frame, spawns, orchestrator, loadouts, effect preload, grid/camera, turn order, HUD, fight started; then each frame over 50 ms in the fight's first 5 s and a total. `[FightEffects] warming <system> held the frame N ms` names a slow Niagara warm-up step. Empty in Shipping. | `fix/S-7-fight-entry-stall` |
| 2026-12-01 | S-7b: a trial run preloads its battle map's assets and the party's fight effects while the trial map is walked (`UTrialRunSubsystem::PreloadBattle`, `WoRFightEffects::PreloadBattle`); `[FightEffects] battle preload: a N ms frame while loading / warming` names any hitch it makes, `[TrialRun] Battle preload released` at the run's end. S-7 measured 2111 ms of the first fight's 2328 ms entry as the map's cold load. | `fix/S-7b-preload-battle-map` |
| 2026-12-01 | S-7c: the trial arrival's loading screen is held (`ULoadingScreenSubsystem::Hold`/`Release`, at most 3 s past the map load) until the battle preload's warm-up is done, so its hitches (Niagara compile requests, the map settling) land under the covered screen; `[Loading] Hidden (…; a hold ran past its limit)` when the cap hit. | `fix/S-7c-preload-under-loading` |
| 2026-12-01 | S-7d: the fight-effect warm-up waits for a frame under 50 ms and for the last system's Niagara compile before the next (at most 2 s, `MAX_WARM_WAIT_SECONDS`), so editor compile results no longer pile onto the walking frames. Editor only: `UNiagaraSystem::RequestCompile` does nothing in a cooked build. | `fix/S-7d-warm-one-compile` |
| 2026-12-07 | S-87: `wor.Perf.HitchLog 1` logs `[Hitch] N ms frame: <notes>` for each frame over 50 ms (`WoRHitchLog`, `Debug/Perf/FrameTimeDebug.h`); notes come from turn start, action submit, boss phase, run-end save, level travel and `WoRHitchLog::LoadNoted` (a fight-time sync load the preload missed). The fight-start preload also gathers skill sounds and camera shots, fighters' guard/parry/dodge effects and a boss's cinematics and phase-added skills (`WoRFightEffects::GatherFighterPaths`). | `fix/S-87-fight-hitches` |
| 2026-12-07 | S-90: hitch notes for the camera's deferred turn shot, boss cinematic start and end, and the AI decision (`UAIDecisionManager::ExecuteDecision`). The fight-start preload spawns each Niagara system once out of sight (`WoRFightEffects::Preload` with the fight's world). Clearer lines: `[ApplyHit] Base=` (was `Dmg=`, the skill base) plus a dealt-HP line, the deferred arm at Log with its EP, RingSpells after the fill, a Guard press with no window, target actor names, bench ids in `wor.Party.Print`. | `fix/S-90-boss-rerun-bugs` |
| 2026-12-07 | S-94 (Roadmap milestone 2): `wor.Perf.FightReport 1` measures each fight (`WoRFightPerf`, `Debug/Perf/FrameTimeDebug.h`; `UTurnManager` begins and ends it): each timed press logs `[FightPerf] <press -> response> at N ms: M ms (target 100)` (or no change in 500 ms), and the fight's end logs one Display line `[FightPerf] N frames: X fps average, 1% low Y fps; H hitch(es) over 50 ms; worst W ms: <its hitch notes>; P press(es): average, max, over 100 ms, unanswered`. It shares the hitch log's frame hook (no Tick). Presses: Guard, Dodge, Confirm; responses: a menu change or refusal, a player-driven defence montage. Empty in Shipping. | `feature/S-94-perf-measures` |
| 2026-12-07 | S-97: `wor.Perf.Stall` stalls the frame that runs it (it waited for `wor.Perf.Start`'s frame hook), so the hitch log and the fight report see it; the stalled frame notes `wor.Perf.Stall N`. | `feature/S-97-notify-time-tool` |
| 2026-12-07 | S-103: the hitch log names fight-entry stalls. Each `WoRFightEntryTiming` phase (encounter, battle map loaded, first battle frame, spawns, loadouts, preload request, grid/camera, turn order, HUD) leaves a `fight entry: <phase>` note, timed or not. Engine events no system notes are noted: `engine: map load <map>` / `map loaded` (a travel's load runs the frame after its `travel to` note) and `engine: garbage collection`. A frame over 50 ms also lists `engine: N package load(s) in flight` and, in the editor, `engine: N shader job(s) compiling`. `WoRHitchLog::LoadNoted` takes a soft class; the battle pawn, orchestrator and party member pawn classes load through it, and the run holds them (`UTrialRunSubsystem::KeepForRun`) until it ends, so later fights don't load them again (a run restored from a save loads them once more at its first fight). Known limit: the engine-note lambdas are bound once per process and never removed, like the fight report's world-cleanup hook; a Live Coding patch of FrameTimeDebug.cpp keeps the old ones until the editor restarts. | `fix/S-103-fight-entry-stalls` |
| 2026-12-07 | S-105: the agent tool's own screenshots (`CapturePicture`, editor module) note `agent screenshot` (`WoRHitchLog::NoteAgentScreenshot`); the fight report leaves those frames out of its worst frame, hitch count and fps (`FWoRFrameTimeLog::MarkOwnCapture`) and ends with `N agent screenshot frame(s) left out`; their `[Hitch]` lines still print. A `[Hitch]` line now prints every note (the 12-note cut and `(+N more)` are gone). New notes: `covered: battle transition holds the screen` (the map change under the battle transition, Q-S103), `fight end: <state>, results`, `sync load <results class> (results screen)`, `results continue: leaving the fight`, `encounter exit: save`. | `feature/S-105-entry-cover-perf-notes` |
| 2026-12-07 | S-109: the fight's first second notes `fight opening: N s in (first draws: HUD, pawns, materials)` each frame (`WatchOpeningFrame`), and a frame over 50 ms lists `engine: N PSO precompile(s) in flight` (`PipelineStateCache::GetNumActivePipelinePrecompileTasks`; the module now depends on `RHI`). Frames under the battle transition's arrival note `covered: battle transition holds the screen`. | `fix/S-109-transition-polish` |
| 2026-12-07 | S-120 (packaged run): the hitch log's `nothing noted (last: X)` now reads `last: X, N s before`, since X is from an earlier frame, not the hitch. A hitch inside a collection spanning frames is noted `engine: garbage collection still running` (pre/post collect delegates). The hub controller logs its world at BeginPlay, and the E path logs the mapping, binding, Started and Triggered of the interact action (`[Interact]`). | `fix/S-120-package-blockers` |
