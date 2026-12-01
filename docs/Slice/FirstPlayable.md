# First playable slice

Branch `slice/first-playable` (brain's, Crown 2026-11-30). Workers branch from it; the brain merges into it; Crown merges it to dev. No sound. Lore, story and final looks stay Crown's: placeholders are marked as such.

## The route

Title → New game → **hub realm** (purple weather) → Loadout / vendors → Gate → **one trial**: 2-3 fights → a boss → back to the hub **with loot** → spend it → go again.

"Done" = Crown can play it start to finish on keyboard or pad, win it, with no hitch over 100 ms and nothing that needs the console.

## Known gaps (code-checked or seen in the 2026-11-30 assessment)

| # | Gap | Evidence | Owner |
|---|---|---|---|
| G1 | The Gate's trial list is empty ("Test Trial" only) | `docs/PIE/qa/2026-11-30/assessment-playthrough.md:41,154` | Writer + editor |
| G2 | No win has been seen; no boss at the end of a trial; loot back to the hub unseen | assessment "Not reached" | QA baseline first |
| G3 | Enemy's hit lands ~3.4 s after the hero's action | assessment, smaller findings | Writer (fight feel) |
| G4 | The hub is a test map (`TestLevel_Nav`, `Config/DefaultGame.ini:39`) | code | Editor: hub realm dressing |
| G5 | Hero has no name ("You" / "Generic" / "Transient") | assessment §9 | Lore: Crown names; placeholder only |
| G6 | Spells with no or default looks | to list in the baseline | Editor: new VFX packs |
| G7 | Trial walk: ~12 frames of 50-160 ms a few seconds after arrival, on a fresh editor (the battle preload's Niagara compiles) | `docs/PIE/S-7.md` check 8; editor-only (cooked builds compile no Niagara, NiagaraSystem.cpp:3826) | Verify in a packaged build at the D-068 check |
| G8 | Tuning to revisit at Crown's playtest: a Medium enemy tries a defence on 45% of hits (PA-36), so two dodged Bolts in a row happen; S-10 now shows "Dodged" | `AIDecisionConstants.h:45`, tuning `AIDefenseAttemptMedium`; the brain, 2026-12-01: keep for now | Crown's playtest |

## Assets to use (Crown's PC only, git-ignored)

- Weather: a new **area-weather asset** for the hub and each trial; a trial's weather starts its battles (Crown, 2026-11-30; Writer job S-3). The SoStylized `DA_Weather_*` are leader cosmetics tied to HP (`CosmeticsData.h:107`): not a place's weather.
- Hub: `/Game/StylizedCrystals`, `/Game/Stylized_Landscape`, Floating Isles (`/Game/Fab/…`, importing).
- Weapons: `/Game/Atris_swords`, `/Game/Stylized_Dark_Sword`, `/Game/Sword`, `/Game/Fab/*`.
- Spell VFX: `/Game/FantasyRPGVFXPack`, `/Game/FantasyVFXPack`, `/Game/GemShader`.

## In / parked

In: anything on the route above. Parked: tutorials, term hints, text size (Crown 2026-11-30), co-op, sound, any second trial, any new system the route doesn't touch. A parked backlog job stays `TODO`; the slice doesn't edit `Backlog.md` order.

## Stages (Crown, 2026-11-30: "do this in stages… start on a small section, i.e. hub design")

- **Stage 1, the hub realm:** layout plan (`docs/Slice/HubRealm.md`), ground and dressing in `L_HubRealm`, its own purple area weather (S-3, hub half). Crown checks it before stage 2.
- **Stage 2, the trial:** trial data, QA baseline, a boss win ends the run, enemy-turn pacing (S-2).
- **Stage 3, the first themed map: "Rise of the Imperial Blades"** (Crown, 2026-11-30). Nightreign-sized open map, one map per theme shared by every class and lord (fits `RunStructure.md` §4, "one unified map", and pillar 5's 30-45 min run). Stage 2 proves the loop on the small test trial first. Lore (who the Imperial Blades are, the map's story) is Crown's.
  - **Main bosses (Crown, 2026-11-30):** Garnet, Amethyst (Prisma), Sapphire (Flowers), Eric (Citrine), Amber, Emerald (Sanctum), Orthos (Prisma). Sheet builds: `docs/Design/CharacterDesigns/*_VRoid.md`.
  - **No timer** (Crown, 2026-11-30): no closing circle; pressure comes from wipes and resources (`RunStructure.md:19`).
  - **Mini-bosses:** Cosmica, Zandark, Maximus (Madman, two versions). Sheets on Drive (`Cosmica.JPG`, `Zandark.png`); no build notes yet.
- Later stages follow the order below.

## Order

1. QA baseline of the route (editor worker) → fills G2, G6.
2. Hub realm: weather, then dressing, one piece at a time with screenshots.
3. A real trial with fights and a boss (G1, G2).
4. Fight feel (G3 and what the baseline finds).
5. Spell looks, weapon meshes.
6. Smoothness pass (D-068), then Crown's playtest.

## Log

- 2026-11-30: branch synced with dev (efe301b33). Plan written.
