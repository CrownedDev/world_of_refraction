# Packaging

## Overview
A packaged build cooks only what the maps and their assets reference. This game finds many data assets at runtime by an asset-registry scan or a fixed path, so nothing references them; without rules they would be missing from a packaged build. B-278 adds the rules and the PSO (shader pipeline) cache steps so first fights don't stutter.

## Architecture
- **Asset Manager rules** (`Config/DefaultGame.ini`, `[/Script/Engine.AssetManagerSettings]`): one `PrimaryAssetTypesToScan` entry per type, `CookRule=AlwaysCook`, scanning `/Game`:

  | Type | Why nothing references it |
  |---|---|
  | `StoryLinesData` | `StoryUnlocks::GatherStoryData` scans the registry |
  | `BossData` | `BossData.cpp` scans the registry |
  | `ReactionTriggerData` | `ReactionTrigger.cpp` scans the registry |
  | `MemoryData` | `MemoryConditions.cpp` scans the registry |
  | `ResistanceProfileData`, `CombatTuningData` | loaded by a fixed path |
  | `TrialData` | picked by the hub, saved by id |
  | `CharacterForm` | `UCharacterFormSubsystem` lists the forms by type (`GetPrimaryAssetIdList`) |
  | `WeaponData`, `RingData`, `EvolutionItemData`, `SpellData`, `AbilityData` | `TrialLoot::GatherPool` scans every equipment and skill asset for its pool tags |

  The other types (`CharacterData`, `InventoryData`) stay `Unknown` (cooked when referenced).
- **Packaging settings** (`[/Script/UnrealEd.ProjectPackagingSettings]`): `MapsToCook` lists the five levels (travel opens them by name: `HubLevel`, the trials' `Level` / `EncounterLevel`); `DirectoriesToAlwaysCook` the player-form meshes `AWoRPlayerState` loads by path.
- **Check:** `WoR.Packaging.CookRules` (`Tests/CookRulesSpec.cpp`) fails when a listed type has no AlwaysCook rule. A new scanned or path-loaded type goes in that list and in `DefaultGame.ini`.

## Packaged build for measuring (S-95)
- `bash Scripts/ue/package.sh` runs RunUAT BuildCookRun (build, cook, stage, pak, archive) for a Development Win64 build of the game target. Run it from the checkout that has every content pack: the git-ignored packs (`Fab`, `StylizedCrystals`, `FantasyRPGVFXPack`, `Paragon*`) are not in a fresh worktree, and their references then cook as missing.
- Output: `WOR_PACKAGE_DIR` (default `WoR_Packages/Development/Windows` beside the main checkout, outside the repo). The log is `Saved/ClaudeLogs/package.log`; the script prints the time, errors, warnings by kind, missing packages by folder, the size and the exe.
- `Play_1080p.bat` in the output launches 1920x1080 windowed with `wor.Perf.FightReport 1` and `wor.Perf.HitchLog 1` (`-ExecCmds`, read after the first map loads) and writes its log to `RunLogs/world_of_refraction.log` beside the game (`-abslog`), so `[FightPerf]` / `[Hitch]` lines land there.
- `WOR_PACKAGE_ARGS` adds BuildCookRun arguments (`-iterate` for an iterative cook).
- The game target does not compile editor-only engine calls: guard them with `WITH_EDITOR` (or `WITH_METADATA` for enum/class metadata). The editor build never shows these errors; a package run does.

## PSO cache (desktop step)
UE 5.8 precaches PSOs at load by default (`r.PSOPrecaching`), which removes most first-use hitches. If a packaged Development build still hitches on the first fight's effects, record a bundled cache:
1. Package Development with **Share Material Shader Code** and **Shared Material Native Libraries** on (Project Settings > Packaging).
2. Run the packaged game with `-logPSO`, play hub → trial → fight (cast every element once), quit.
3. Copy the `.upipelinecache` files from `Saved/CollectedPSOs` and the `.shk` files from the cook output into `Build/Windows/PipelineCaches/`, then package again.
4. In-game, `r.ShaderPipelineCache.Enabled 1` loads it (set in `DefaultEngine.ini [SystemSettings]` once a cache exists).

## Integration points
- `UAssetManager` (engine): reads the rules at cook and at runtime.
- Every registry scan listed above.

## Known limitations / TODOs
- `/Game/Testing` assets are cooked too (the rules scan `/Game`); a Shipping build should exclude them (`DirectoriesToNeverCook`) once the test actors are retired (D-067).
- The registry scans load every asset of a type synchronously (`TrialLoot` TODO): fine at the current counts.
- New maps must be added to `MapsToCook`.

## Changelog
| Date | Change | Branch |
|---|---|---|
| 2026-11-08 | B-278 (CC part): AlwaysCook rules for the scanned / path-loaded types, `MapsToCook`, the player-form mesh directory, `CookRulesSpec`, the PSO steps. The packaged run is the desktop step. | `feature/B-278-asset-manager-rules-cloud` (UNBUILT) |
| 2026-12-07 | S-95: `Scripts/ue/package.sh` (Development Win64 package outside the repo, `Play_1080p.bat` with the perf CVars and its own log); two editor-only calls guarded so the game target compiles (`FightEffectPreload` external actors, `WoRIconTable` enum metadata). | `chore/S-95-package-script` |

| 2026-12-07 | S-98: `ApparelData` gets its AlwaysCook scan rule in `DefaultGame.ini` (the packaged drop pool scans the asset registry, so uncooked apparel never dropped); `CookRulesSpec` lists it. | `feature/S-98-run-measure` |
| 2026-12-07 | S-101 (the first packaged run): `CharacterData` is AlwaysCook (a save names party members by path; `DA_Character_BrokenDarkness` was dropped on load), `CookRulesSpec` checks it; the combat tuning and resistance profile loaders ask `FPackageName::DoesPackageExist` first (neither asset exists, so the package no longer load-warns for them); E maps to Interact in code; the party name saves as text; the battle transition takes no viewport screenshot where the viewport has no texture (the `InRHITexture` ensure and its 2 s stall). Not fixed: typed console text (paste works); the DefaultSceneRoot warning is asset-side (no C++ root on either class). | `fix/S-101-package-bugs` |
