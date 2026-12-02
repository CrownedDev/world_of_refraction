# Design Decisions: archive

Answered and decided entries moved out of [`DesignDecisions.md`](DesignDecisions.md) (D-132, B-340). Same numbers and format; they are still the standing rulings. To reopen one, move it back to `DesignDecisions.md` as `OPEN`.

---

## Decided

Moved here once applied. Newest first.

| ID | Decision | Date | Applied in |
|---|---|---|---|
| D-114 | **[VRoid]** V uses Manny/Quinn + the B-143 void material; VRoid builds only the named characters. No V template: each named character starts from VRoid's base body, proportions kept consistent across the cast by one shared slider preset (saved after Amethyst). Every character's default face is a straight, neutral expression; every VRM expression (happy, angry, sad, surprised, relaxed, blink, mouth shapes) stays in the export for Unreal to drive | 2026-11-02 | B-280 (`chore/B-280-vroid-pipeline`; `CharacterPipeline.md` step 1) |
| D-113 | **[VRoid]** Characters are built and exported **nude** (VRoid body, face, hair, colours; every outfit slot cleared); clothing is separate cosmetic pieces later. Where clothing comes from (Blender, a UE pack, a commission, or VRoid/BOOTH textures with commercial terms checked) is decided another day: first make the characters exist | 2026-11-02 | B-280 (`chore/B-280-vroid-pipeline`) |
| D-112 | **[VRoid]** VRoid is driven through the VRoid MCP: Crown installs VRoid Studio 2.14.0 (the latest), BepInEx 6 IL2CPP be.788 and brainrom/vroid-studio-mcp v1.0.0, chosen after the Terms flag on reverse engineering (`CharacterPipeline.md` Licensing). VRM export stays in VRoid's own window | 2026-11-02 | B-280 (`chore/B-280-vroid-pipeline`) |
| D-075 | A fight that ends mid-action: the unfinished action pays no infusion HP cost; its defense windows are dropped | 2026-10-26 | B-030 (`UActionExecutor::ResetForCombat`; TODO removed in `chore/apply-D-073-D-075-D-076`) |
| D-040 | A Refractor's innate spells always work, whatever it wears (already the code) | 2026-10-26 | `chore/apply-D-034-041` (Rules 01 CL-C2) |
| D-034 | Crit damage ceiling with gear is x2.5 (the code); docs fixed | 2026-10-26 | `chore/apply-D-034-041` (docs); comments in B-147 |
| D-064 | No new per-fight state on GameInstance subsystems: battle actors / GameState / PlayerState | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md standing rules) |
| D-057 | Heavy visuals/audio: new data-asset fields use soft refs; existing hard refs stay | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md standing rules) |
| D-058 | Content naming: new assets only, plus the junk/duplicate cleanup | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md; B-123, B-122 TODO) |
| D-059 | Saves: explicit save structs, not SaveGame tags | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md; B-090 note; B-124 re-worded, after B-090) |
| D-060 | Old dev saves wiped with a warning below the minimum version until the first public build | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md; B-090 note) |
| D-061 | Localisation-ready now (all player text FText); translations at the first public build, human translators or disclose AI | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md; B-127 TODO; B-105/B-045 notes) |
| D-062 | Shared game words in C++ LOCTEXT name tables | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md; B-126 TODO) |
| D-063 | Fixed keys for now; unique input action names | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md standing rules) |
| D-065 | Co-op scheduled after the single-player loop (B-090, B-105) | 2026-10-26 | `chore/apply-D-057-068` (B-131 blocked on it) |
| D-066 | Functional level tests after B-105 | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md standing rules) |
| D-067 | Retire each legacy *TestActor after a matching spec and Crown's PIE pass | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md standing rules) |
| D-068 | Frame budget: 60 fps at 1080p on Crown's PC, checked once per milestone | 2026-10-26 | `chore/apply-D-057-068` (CLAUDE.md standing rules) |
| D-023 | Stunned = plain basic attack or Defend. No infused or charged attack, no Flee, no Switch Weapon | 2026-10-26 | `fix/B-092-stunned-menu-defend` (gate + menu) |
| D-022 | Only `BP_CombatGameMode` was really deleted, so it was restored. The other 15 widgets were moved, not deleted, and stay where they are; they get replaced in the CommonUI rebuild (D-024). Crown confirmed | 2026-10-26 | `chore/D-022-restore-combat-gamemode` |
| — | CommonUI: yes | 2026-10-25 | `ArchitectureReview_2026-10.md` §3 |
| — | GAS: adopt, 4 stages; BD option C; real-time field abilities yes; ASC on the character | 2026-10-25 | `Design/GASMigration.md` |
| — | All gameplay logic in C++; BP for layout/visuals only | 2026-10-25 | `analysis/CodebaseReview_2026-10.md` §8 |
| — | UI: Expedition 33 combat layout; deckbuilder art direction + layouts; gamepad yes; flat panels for now | 2026-10-25 | `Design/UI_ScreenInventory.md`, `Design/UI_DeckbuilderReuse.md` |
| — | Source art: save what we use (LFS) | 2026-10-25 | `.gitattributes`, `UI_DeckbuilderReuse.md` §4 |


---

## Entries

In their original order.

### D-001 — What does stun do?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-061
**Question:** Does a stunned character skip the turn, or can it still Attack / Defend?
**Context:**
- `ActionExecutor::ValidateAction` blocks every action while stunned (`ActionExecutor.cpp:167`). The enum comment says only "Attack/Defend" are allowed (`ESkillEffectType.h:122`).
- Arc A makes stunned actors pass their turn automatically.
**Options:**
- A: skip the turn entirely (current, after Arc A).
- B: Attack and Defend allowed.
- C: Defend only.
**Recommendation:** A. Simplest, and readable for the player.
**Answer (Crown):** **B** (2026-10-26). A stunned character can still **Attack or Defend**; spells, abilities and items are blocked.
**Notes for Claude:**
- `ActionExecutor::ValidateAction`: stun blocks Spell/Ability/Item but allows the basic attack and Defend. "Basic attack" = the loadout's current attack (`GetCurrentAttack`), not any ability.
- Remove the turn-start auto-pass for stunned actors (Arc A, `ProceedWithTurnStart`); keep the invalid-action fallback as the safety net.
- Command menu shows only Attack + Defend while stunned; AI `BuildAction` picks attack or defend while stunned (fallback already does).
- Update `WoR.Combat.HangFixes` stun test (it asserts the old skip rule) and the `ESkillEffectType.h:122` comment stays true.

### D-002 — What happens after winning vs losing a battle?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-072
**Question:** Where does each outcome send the player?
**Context:** Today both return to the trial, which reloads with the enemy respawned (`BattleGameMode.h:11-13`). The results screen now exists (branch B).
**Options:**
- A: Win → back to the trial with the enemy gone; Lose → back to the hub.
- B: Lose → retry the fight.
- C: Lose → back to the trial at the last checkpoint.
**Recommendation:** A for now. Needs the persistence work (B-090) for "enemy gone".
**Answer (Crown):** **Trials are runs, Elden Ring Nightreign style** (2026-10-26), as already set out in `Design/Resources_Design.md` (one hub, trial = run).
- **Win a fight** → continue the trial; that enemy stays beaten.
- **Lose a fight** → the run ends; back to the hub.
- **Lost at run end:** run world-stat levels, Gold, gear found in the run, slotted crystals (consumed).
- **Kept:** the pool (everything unlocked) **with its upgrade levels**, Prisms/Diamond, head-start allocation.
- **Upgrades happen both in the hub and during a run**, and an item's level is what you get the next time you bring or find it ("you find it again at the same level you had it last time").
**Notes for Claude:**
- **Costs stay as the code has them** (Crown, 2026-10-26): upgrading (tier-up) costs leveling essence + ½ Reality **anywhere** (hub or run, `EconomyService::TryLevelUpEntry`), never Gold. Only *buying* differs by place: Prisms in the hub, Gold in a run.
- Interpretation to confirm with Crown when applying: an upgrade made *during* a run is written back to the pool (kept). If unsure, ask before building it.
- "Enemy stays beaten" and run state across level loads need the persistence work (B-090); routing (lose → hub) can land first.
- Co-op revive on defeat: not decided yet (later, with co-op).

### D-003 — How do recruited party members get into battle?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-071
**Question:** How do they get from the party list into a fight?
**Context:**
- The battle roster is built only from actors standing in the arena sphere (`EncounterComponent.cpp:182-197`). Recruits are never spawned into the trial.
- All pawns spawn as `DefaultPlayerPawnClass` (`BattleGameMode.cpp:133`).
**Options:**
- A: taken from the party list when the encounter starts, each spawned with its own `FPartyMember.PawnClass`.
- B: recruits follow the player around the trial and join via the sphere.
**Recommendation:** A. No follower AI is needed, and it works for co-op later.
**Answer (Crown):** (2026-10-26) **Both, by who the member is:**
- **Party members (characters):** you build your team in the hub before a run, and you can also **find characters during a trial** and add them. They join a fight from the party list when it starts (option A): spawned next to the leader, each with its own `FPartyMember.PawnClass`.
- **Human players (co-op):** the radius system (option B). Only players whose radius overlaps the encounter are pulled into the fight.
**Notes for Claude:** - Single-player now: build A (spawn from the party list at encounter start, `EncounterComponent.cpp:182-197`, `BattleGameMode.cpp:133`). Keep the sphere-overlap gather for player pawns so co-op can use it later; don't delete it.
- Finding characters in a trial: the recruit flow already exists in the hub; reusing it inside a trial is a separate job (B-076). Whether a character found in a run stays after the run is open (D-026).
- Party size, slots and leader rules: as in the party system today (`docs/Architecture/PartySystem.md`).

### D-004 — Are non-leader party members AI-controlled in battle?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-071
**Question:** Who acts for party members other than the leader?
**Context:** Only PC0's pawn is player-controlled; the others run on AI (`CombatOrchestrator.cpp:1198-1209`).
**Options:**
- A: the player controls every party member on their turn (Expedition 33 style).
- B: AI companions.
**Recommendation:** A, because it's the genre standard. AI control stays for co-op ghosts.
**Answer (Crown):** (2026-10-26) **Your choice, per party member:** you can control a member yourself on their turn, or let the AI play them.
**Notes for Claude:** - Add a per-member control setting (Player / AI) on `FPartyMember`, set on the hub party screen; default Player. The leader is always Player.
- Player-controlled members use the normal command menu on their turn; AI members use the existing AI path (`CombatOrchestrator.cpp:1198-1209`, which today keys on PC0's pawn only).
- Whether the setting can be changed mid-fight is open (D-026).

### D-005 — Should elements change damage?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-064
**Question:** Weakness/resistance multipliers, or are elements status-buildup only?
**Context:** `ElementMultiplier = 1.0f` always (`DamageCalculator.cpp:207-208`).
**Options:**
- A: status-only (current).
- B: a weakness wheel.
- C: per-character resistances only.
**Recommendation:** C. A light touch that keeps the buildup system as the star.
**Answer (Crown):** **C** (2026-10-26). The resistance table, which already sets each character's starting weaknesses, changes **damage as well as status buildup**. Crown notes the table's structure could be improved, as with other systems.
**Notes for Claude:**
- Use the same composed resistance the buildup path reads (class table `ClassInnateResistanceTable.h` + gear sources, `docs/Architecture/ResistanceSystem.md`) to set `ElementMultiplier` (`DamageCalculator.cpp:207-208`): `1 - resistance × ElementDamageResistanceScale`, clamped. The scale is a named constant, `// TODO: tune` (a lighter touch than buildup).
- Element column only for now. If the physical columns (Slash/Pierce/Impact) would double-count with Defense, leave them out and say so in the hand-off.
- Tests: weak takes more, resistant takes less, neutral unchanged, `None` element unchanged.
- The table restructure is its own job (B-095), not part of B-064.

### D-006 — Where do Prisms come from?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-073
**Question:** What grants Prisms in C++?
**Context:** Nothing in C++ grants Prisms or Gold; the wallet starts at 0 (`CurrencyComponent.h:129-145`). The deckbuilder shows "+120 Prisms" on victory.
**Options:**
- A: battle rewards scaled by difficulty.
- B: plus trial completion bonuses.
- C: plus a starting grant.
**Recommendation:** A + C.
**Answer (Crown):** **A, Nightreign style** (2026-10-26; changed from Hades style the same day, to slow down upgrading). **Prisms are paid when a run ends, win or lose**, more the further you got and the harder the difficulty. The same goes for upgrade materials earned in a run. Later, **passive effects can raise the payout** (e.g. "+10% Prisms at run end").
**Notes for Claude:**
- **Prisms:** tally per run (fights won, how far you got, difficulty) and bank it once at run end, on a win or a failure. Not banked during the run. Named constants, `// TODO: tune`.
- **Upgrade materials** (leveling essence etc.) earned *in a run* follow the same rule: paid at run end. Essence from dismantling stays as it is. If the code makes this split unclear, raise a decision rather than guess.
- **Gold:** unchanged. Every battle won in a run grants Gold, scaled by difficulty; spent at trial vendors; lost at run end.
- Results screen shows "+N Gold" per fight; the run-end screen shows the Prism/material payout.
- Passive payout boosts are a later job (B-096): a hook where the payout total is computed (one multiplier, default 1.0) so passives can add to it.
- Not decided here: a starting Prism grant for a new save.

### D-007 — Can Generic cast weapon-crystal spells?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-080
**Question:** Is it intended that Generic can cast spells from a crystal on its weapon?
**Context:** The menu shows them to any class (`FCombatCapabilities.cpp:62-68`), but `UCharacterData::CanUseSpells()` is false for Generic.
**Options:**
- A: no, block it.
- B: yes, it's Generic's only spell access.
**Recommendation:** Crown's call; it defines Generic's identity.
**Answer (Crown):** (2026-10-26) **A for spells, plus a damage type on skills.** Generic can't cast spells from a weapon crystal. Generic gets elements on its abilities **only through a crystal**. _(Clarified by D-027, same day: weapons never give spells to any class; Generic **can** cast spells through rings.)_
- Every skill has a **damage type**. A physical skill starts as **Physical**; an infusion (a crystal / chosen source) changes its damage type to that **element**.
- The same applies to **Generic spells** (non-Generic classes): they take the element of their source.
- Crown: the deckbuilder explains this well. It is the simplest level of this same game, so its rules are a good reference.
**Notes for Claude:**
- Weapon-crystal spells go for every class (D-027, B-098); ring spells stay available to Generic. Don't apply the old "Generic sees no spells" gate.
- **Fix found while checking:** an infused ability takes the user's **innate** element (`ActionExecutor.cpp:1450-1455`), but Generic, the only class with abilities, has no innate element (`ECharacterClass.h` `HasInnateElement`), so a Generic's infused ability deals **no element** today. The status path already uses the chosen source (`ActionExecutor.cpp:2253`). Damage must use the selected source's element too (crystal on the weapon), else Physical.
- Deckbuilder reference (`wor-deckbuilder/docs/reference/01-card-model.md` "Cast through", Pivot "Generic element memory"): a Generic Ability starts Physical and takes its source's element; a Generic Refraction needs an elemental source. Its extra costs: the switch cost is **not adopted** (Crown, 2026-10-26, rules review: no switching cost; pick the source fresh each use); the extra Energy for a physical ability dealing an element is D-035.
- Tests: Generic + fire crystal → infused ability deals Fire; uninfused → Physical; Generic with a ring can cast its spells.

### D-008 — Do gear effects update when swapping mid-combat?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-081
**Question:** When a weapon is toggled or a ring switched mid-fight, does the new gear's effect apply?
**Context:** Effects are armed once at combat start (`CombatOrchestrator.cpp:1163-1170`). After a swap, the old effects stay and the new ones never apply.
**Options:**
- A: re-gather on swap (old effects off, new on).
- B: locked at combat start.
**Recommendation:** A. Otherwise the Resonator ring switch is cosmetic.
**Answer (Crown):** **A** (2026-10-26): effects follow the swap. (Crown believed this was already built; re-checked the same day, it isn't, see notes.)
**Notes for Claude:**
- Checked 2026-10-26: gear **stat bonuses** already follow a swap (`ToggleEquipment()` / `SetActiveRingIndex()` refresh cached stats, `LoadoutSystem.md`), but gear **effects** don't. They are applied and armed once in `PrepareAllLoadoutsForBattle` (`CombatOrchestrator.cpp:1181-1197`), and `SkillEffectSystem.md` says "No mid-combat re-application". Nothing listens to a swap.
- On a weapon toggle or ring switch: remove the old gear's starting effects and disarm its conditionals, then apply/arm the new gear's (same `GetActiveEffectsGathered` / `GetActiveConditionalEffectsGathered` calls). Don't touch effects from skills or enemies.
- Tests: swap away removes the old ring's effect; swap back restores it once (no stacking).

### D-009 — Do stones and fusions on rings work?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-082
**Question:** Should stones on rings have any effect?
**Context:** Fusions are allowed on rings (`RingData.cpp:40-44`), but every stone read goes through the active weapon only. Ring stones are inert.
**Options:**
- A: rings' stones count.
- B: disallow stones on rings.
**Recommendation:** A, for Resonators.
**Answer (Crown):** **A** (2026-10-26): on a ring, the stat-stone half of an elemental fusion counts.
**Notes for Claude:**
- Already settled, checked 2026-10-26: rings reject bare augment stones and augmented (two-stone) fusions, and accept only elemental fusions (`RingData.cpp:30-44`); the crystal half gives the ring its spells (`AugmentStoneSystem.md` "Rings + AugmentStones").
- To build: the stone half's **attached form** (the permanent `+X%` self-passive to the holder) applies from a ring too. Today stone reads go through the active weapon only.
- Which rings count: the same rule gear effects use (the Resonator's active ring, a primary ring), unless D-008's swap rule says otherwise; stays consistent with B-081.
- Tests: ring with a DefenseStone + Fire crystal fusion raises Defense and still offers the Fire spells.

### D-010 — Resonator ring rules
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-083
**Question:** "Up to 3 of the same element": enforce it? And is the ring cap 5 or 6?
**Context:** Only a budget of 5 is enforced (`LoadoutConstants.h:31`). The comment says 6 (`ECharacterClass.h:24`).
**Answer (Crown):** (2026-10-26) **Keep the budget of 5; drop "up to 3 of the same element" (B).** Any mix of ring elements; the budget is the only limit.
**Notes for Claude:**
- No rule change in code: the budget of 5 (`LoadoutConstants.h:31`, primary + rings) already stands, and no same-element cap exists.
- Fix the stale class comment (`ECharacterClass.h:24-29`: "6 slots, up to 3 same element") to describe the budget of 5. Also check the rest of that comment block against D-027 (e.g. "2 physical weapons", "1 weapon") and correct it.

### D-011 — Once-per-match effects: per character or per match?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-062
**Question:** If two enemies wear the same "once per match" gear, does each get its own use?
**Context:** It's tracked per effect ID (`SkillEffectManager.h:423`), so the second wearer is blocked.
**Recommendation:** Per character.
**Answer (Crown):** **A, once per character** (2026-10-26). Each wearer gets their own use.
**Notes for Claude:** key `FiredOnceThisMatch` (`SkillEffectManager.h:423`, checked at `SkillEffectManager.cpp:100`, set at `:261`) on (actor, EffectID) instead of EffectID alone; still cleared by `ResetForNewCombat()`. Matches the deckbuilder (a card's fires-once belongs to that card). Test: two wearers of the same once-per-match gear each fire once.

### D-012 — Repeated status caps: refresh or stack?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-062
**Question:** When a bar caps again (Burn twice), refresh the existing effect or add a second?
**Context:** Random IDs make it stack today (`SkillEffectManager.cpp:2405`).
**Recommendation:** Refresh.
**Answer (Crown):** **C, the deckbuilder rule** (2026-10-26): the same source again **refreshes** the effect it already put on you; a different source **adds** its own.
**Notes for Claude:**
- Today every capped-bar effect gets `EffectID = FMath::Rand()` (`SkillEffectManager.cpp`, `ApplyTriggeredSkillEffect`), so they always stack.
- Identity = (status type, element, source actor). Same identity → reset the duration (and re-snapshot the source's boost, as the deckbuilder's DoT rule does: `04-effects.md` DoT row); different source → a new effect.
- Tests: same attacker Burns twice → one Burn, timer reset; two attackers → two Burns.

### D-013 — Do status bars carry over between fights?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** —
**Context:** Arc A resets them at every combat end.
**Recommendation:** Reset (current after Arc A).
**Answer (Crown):** **A, reset every fight** (2026-10-26). Status bars start empty in each fight. HP, EP, absorption and durability carry over within a trial run (souls-like attrition); status bars don't.
**Notes for Claude:** already the behaviour since Arc A (reset at combat end); nothing to build. Keep it when the effects overhaul / GAS stage 3 lands.

### D-014 — What does Wind's "skip turn" do?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-063
**Question:** Wind's bar cap stores SkipTurn but nothing enforces it. Is it the same as stun?
**Recommendation:** Pass the next turn (like stun), distinct name and icon.
**Answer (Crown):** **B, pushed back in the turn order** (2026-10-26). A full Wind bar knocks the target later in the queue; it isn't a stun (Lightning owns Stun).
**Notes for Claude:**
- Checked: the Wind cap resolves to `SkipTurn` (`BarCapTriggerResolver.h`), which nothing enforces; Lightning resolves to `Stun`.
- Build it as a turn-order delay through `UTurnManager` (it already re-sorts on speed changes: `SkillEffectManager::NotifySpeedChanged` → `OnActorSpeedChanged`). How far back is a named constant, `// TODO: tune`. Visible on the turn strip.
- Keep the `SkipTurn` enum member (append-only); give it this meaning, with its own name and icon (e.g. "Gusted"; naming is Crown's, ask if unsure).
- Tests: a full Wind bar moves the target later in the next turn order; it still acts that round.

### D-015 — Should cleanse remove your own gear effects?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-065
**Context:** On-hit gear effects count as debuffs, so `CleanseSelf` strips them. Iolite also strips an enemy's permanent gear buffs, and nothing re-applies them (`ESkillEffectType.h:391-393`, `ItemExecutor.cpp:1029-1041`).
**Recommendation:** Cleanse removes only effects applied by others; gear effects are immune.
**Answer (Crown):** **A** (2026-10-26). Cleanse (and Iolite) only removes effects **someone else applied**; gear effects are immune, yours and the enemy's.
**Notes for Claude:**
- Gear effects (applied via `ApplyEquipmentEffects` / armed conditionals) need a "from gear" mark on the active effect; `CleanseSelf`/`CleanseAllies` and Iolite (`ItemExecutor.cpp:1025-1045`) skip marked effects.
- Leave `IsDebuff()`'s classification (`ESkillEffectType.h:386-396`) alone; the exemption is by origin, not type.
- Tests: cleanse removes an enemy's Burn but keeps your "attacks apply Burn" ring; Iolite on an enemy keeps their gear buffs.

### D-016 — Can equipped items be dismantled?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** B-084
**Recommendation:** No. Block it with a message.
**Answer (Crown):** **C, with a warning** (2026-10-26): "This is equipped in loadout N. Dismantle anyway?", then it's unequipped and dismantled. Crown: **a Generic or Resonator can't enter combat with no gear.**
**Notes for Claude:**
- Checked: dismantling destroys the item for Gear essence by tier (`EconomyService::DismantleWeapon/DismantleRing`), with no equipped check, and loadouts hold copies (B-085), so a dismantled item stays usable in its loadout.
- Dismantle: if the item is in any saved loadout, require a confirm (placeholder UI per the PIE rule), then remove it from those loadouts, then dismantle.
- **Dismantling loses the item's upgrades for good** (Crown, 2026-10-26): it leaves the pool with its upgrade levels; getting the item again starts it from scratch. The warning says so ("You'll lose its upgrades").
- If that leaves a Generic or Resonator with no gear, say so in the warning ("X will have no gear and can't fight until you equip something").
- Combat entry: a Generic or Resonator with no gear can't enter a fight. A Refractor can (innate). Today an empty primary is valid (`FSavedLoadout.cpp` `EPrimarySlotType::None`). A gearless party member is **left out** of the fight (Crown, 2026-10-26); the fight still starts with the others (B-071).
- Tests: dismantling an equipped weapon removes it from the loadout; a gearless Generic is refused at fight start.

### D-018 — Art pack licences for Unreal
**Status:** DECIDED · **Raised:** 2026-10-25 · **Blocks:** asset import (later)
**Question:** Confirm each pack in the deckbuilder's `CREDITS.md` allows Unreal / commercial use.
**Checked (2026-10-26, from the deckbuilder's `CREDITS.md`; the vendor licence files aren't in git):**
| Pack | Unreal + commercial game? | Catch |
|---|---|---|
| Spectral SC, Lato (fonts) | Yes (SIL OFL) | Files may be committed and shipped |
| PONETI Classic Fantasy UI Kit, Fantasy Icons Megapack | Yes: Unity says Asset Store assets may be used in other engines under the standard EULA ([Unity support](https://support.unity.com/hc/en-us/articles/34387186019988-Can-I-use-assets-from-the-Asset-Store-with-other-engines)) | No redistribution; players mustn't be able to extract raw files. **Check** each store page says "Standard Unity Asset Store EULA" (no extra publisher terms) |
| nulllgames Gems & Wood kit | Yes (author's comment: any commercial use, any media) | Terms are only a comment; screenshot it |
| godboyhappy HD Spell VFX (8 packs) | Yes (custom licence: commercial games, modify freely) | No resale/redistribution of the images. Store link missing in CREDITS |
| Dumivid Mechanized Magic, dobo Casual UI, CafeDraw Fantasy Card Assets | Yes (CC0) | none |
| Kitsinu Galaxy Backgrounds | Yes (royalty-free, commercial games) | No redistributing as a pack |
| Squibbls Card Backs | Yes | No redistribution even modified |
| AD Sounds Cards Vol. II | Yes (commercial games) | Don't remix or claim the files |
| Stormwave Glass SFX Vol. I | Yes (royalty-free, bought) | The agreement PDF wasn't in the download: **get it** |
All of them allow use inside the game; none allows sharing the raw files. "Save what we use" in this **private** repo is fine; never make it public.
**Answer (Crown):** (2026-10-26) No further checks: Crown is confident the packs are fine. Keep the repo private (no raw files shared).

### D-019 — Where does the mockup generator live?
**Status:** ANSWERED · **Raised:** 2026-10-25 · **Blocks:** —
**Question:** Copy `tools/ui_drafts/` into this repo, or keep it in wor-deckbuilder?
**Answer (Crown):** **Answered by D-025 = A** (2026-10-26): the tool is copied into this repo (`Tools/ui_drafts/`).
**Notes for Claude:** Nothing to apply beyond B-100.

### D-020 — Is the account pool shared across characters?
**Status:** ANSWERED; **changed by D-117** (2026-11-03: gear is per character again, home storage shared) · **Raised:** 2026-10-25 · **Blocks:** B-091
**Question:** Is the owned pool shared by all characters, or per character?
**Context:** `InitializeFromPool` copies the whole pool into one pawn (`InventoryComponent.cpp:1446-1503`). With 3 party members, each would get duplicates.
**Answer (Crown):** **A, one shared pool per player** (2026-10-26). All your characters draw from the same collection; an item you own once can be equipped by one character at a time.
**Notes for Claude:**
- Fits D-026 (one shared run inventory for the party). The pool is account scope (`APlayerState` or the save, `CurrencySystem.md` routing note); characters equip *from* it, they don't each copy it.
- Fix `InitializeFromPool` copying the whole pool into each pawn (`InventoryComponent.cpp:1446-1503`).
- **Gear presets (Crown, 2026-10-26):** you can preset each character's gear (their saved loadouts, `UInventoryComponent::SavedLoadouts`), drawn from the shared pool. Presets reference pool items (B-085), never copies.
- An item can sit in several characters' presets; only one can wear it at a time. Suggested clash rule (not ruled; confirm when building): the party screen flags the clash and you pick who wears it, before the run or fight starts.
- Tests: a party of 3 with one Fire Sword has exactly one; equipping it on a second member doesn't duplicate it.

### D-021 — How do you get your loadout at the start of a run?
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** B-091
**Question:** Random draft of 3 loadouts (as `Resources_Design.md` §draft says) or something else?
**Answer (Crown):** **Purchase model, option A** (2026-10-26). No RNG draft: at run start you **buy** your loadout from **your pool** with a **starting Gold budget**.
- Prices scale with tier and level, so the budget forces choices (one great weapon vs a balanced kit).
- **Unspent Gold carries into the run** (trial vendors: upgrades, world stats).
- Account perks can raise the starting budget; slot limits still apply (1 weapon / 2 rings / 1 evolution early, growing with perks).
- Crystals are still consumed per run.
**Notes for Claude:** supersedes the "3 loadouts spawn (the draft)" mechanic in `Resources_Design.md` (update that section when applied); the Luck-weighted drop curve stays for **in-run finds**, not the loadout. Budget size and price curve are tuning values → named constants with `// TODO: tune`.

### D-022 — Were the 16 asset deletions in commit 41c3e86d intended?
**Status:** DECIDED: applied and confirmed by Crown, 2026-10-26 (row in Decided) · **Raised:** 2026-10-26 · **Blocks:** nothing
**Question:** Keep or delete the old combat/shop widgets and `BP_CombatGameMode` that commit `41c3e86d` removed?
**Context:**
- `41c3e86d` is titled "docs: deckbuilder UI reference (reference only)". It also deleted 16 `.uasset`s: `WBP_CharacterPanel` (×2), `WBP_EffectRow`, `WBP_Enemy/PlayerPanelContainer`, `WBP_CombatMenu`, `WBP_CombatMenuButton`, `WBP_DurabilityHeader`, `WBP_TurnOrderSlot/Strip/StripContainer`, `WBP_ShopWindow`, `WBP_CartRow`, `WBP_StockRow`, `WBP_HUDTestActor` and `BP_CombatGameMode`. It also modified ~15 character/weapon data assets, `TestLevel_Nav`, `BP_CombatOrchestrator` and `BP_HubPlayerController`.
- These deletions are already on `main` and `dev`. `refactor/bp-logic-to-cpp` still has the assets, and its native HUD drives them (CharacterPanelWidget, turn-order slot binding).
- Merging `dev` into it (B-002) would apply the deletions. It also conflicts in `CombatOrchestrator.h/.cpp`, `BattleGameMode.cpp` and `CharacterPanelWidget.h/.cpp`. The merge was aborted untouched.
**Options:**
- A: deletions were intended (CommonUI rebuild) → B-002 accepts them, and the refactor branch's native widgets are rebuilt on CommonUI later.
- B: accidental → restore the 16 assets on `dev` from `41c3e86d^` (one commit, LFS), then B-002 merges cleanly asset-wise.
- C: accidental, and the data-asset/map edits in the same commit were too → review that whole commit in the editor before deciding.
**Recommendation:** B or C. The commit message says "reference only", and `BP_CombatGameMode` going missing is likely to break the battle map. Check in the editor whether `dev` still opens a fight.
**Answer (Crown):** **B: accidental** (2026-10-26). Restore the 16 deleted assets.
**Notes for Claude (D-022 answer):**
- Restore exactly the 16 deleted `.uasset`s on `dev` from `41c3e86d^` (`git checkout 41c3e86d^ -- <paths>`), one commit, LFS; then B-002 can proceed.
- Only the **deletions** were ruled accidental. The other changes in that commit (data assets, `TestLevel_Nav`, `BP_CombatOrchestrator`, `BP_HubPlayerController`, CommonUI/party C++) came from Crown's CommonUI WIP — **leave them**; flag anything that conflicts.
- After restoring, confirm `dev` builds + tests, and that `BP_CombatGameMode` is referenced again where the battle map expects it.
**Applied (2026-10-26, `chore/D-022-restore-combat-gamemode`), please confirm:** a closer look showed only **1 of the 16 was really deleted**.
- **Restored:** `Content/Core/GameModes/BP_CombatGameMode.uasset` (from `41c3e86d^`).
- **Not restored, because they were *moved*, not deleted:** the other 15 widgets were re-added in the same commit under `Content/UI/UMG/...` (an editor move: same names, `WBP_CharacterPanel` ×2 merged into one, package paths updated). Restoring them would duplicate every widget at the old paths. No C++/config hard-codes either path.
- `refactor/bp-logic-to-cpp` changed **no** `Content/` files since its merge base, so B-002's merge takes the moves with no asset conflicts.
- If you *did* want the old-path copies back too, say so: it's one more `git checkout 41c3e86d^ -- <paths>` commit.
**Notes for Claude:** whichever answer, resolve the 4 C++ conflicts by keeping Arc A's cleanup (`ReleaseCombatResources`, InProgress-before-InitializeCombat) together with the refactor's native HUD calls, then rebuild + test.

### D-023 — Can a stunned character infuse its basic attack, and can it flee or switch weapon?
**Status:** DECIDED: applied in B-092, 2026-10-26 (row in Decided) · **Raised:** 2026-10-26 · **Blocks:** nothing
**Question:** Under D-001 (stunned = Attack or Defend), does "Attack" include an infused or crystal-charged attack, and are Flee and Switch Weapon blocked?
**Context:**
- B-061 lets a stunned actor use the loadout's current basic attack. The gate checks only the action type and the skill, so an attack with an infusion charge level still passes and spends EP/charge (`ActionExecutor.cpp` cost path).
- B-061 blocks Flee and Switch Weapon, reading D-001's "can still Attack or Defend" and the Stun enum's "can only Attack or Defend" literally.
**Options:**
- A: plain attack only. Infusion is refused while stunned (charge forced to 0), and Flee/Switch stay blocked.
- B: infused attack allowed (it's still "the attack"), and Flee/Switch stay blocked. This is the current behaviour.
- C: B, plus Flee and/or Switch Weapon allowed.
**Recommendation:** A. Stun should mean "your basic swing or brace", and infusion is the EP-spend layer that Silenced already gates.
**Answer (Crown):** **A: plain attack only** (2026-10-26). No infused/charged attack, no Flee, no Switch Weapon while stunned.
**Notes for Claude:** A → in `IsActionAllowedWhileStunned`, also require no infusion charge; add a StunRule test. C → add the allowed types to the same function.
- Defend (Crown, 2026-10-26): **add a Defend button to the combat menu now (B-092)**; later Defend also gets its own **key binding** (keyboard + gamepad), see B-093.

### D-024 — Keep the current UI or rebuild it on CommonUI?
**Status:** DECIDED · **Raised:** 2026-10-26 · **Applied:** `docs/Backlog.md` → "UI rebuild"
**Answer (Crown, 2026-10-26):** rebuild the UI on CommonUI rather than restyle the current widgets. Same as the deckbuilder: **mockups first, from the kit assets, and Crown reviews them before anything is built.**
**Crystal theme (Crown, 2026-10-26):** the UI should **focus on crystal themes**: crystal light, faceted shapes, element gems (the art direction's "dark stone and steel, lit by crystal", leaning harder on the crystal). Mockups show at least one more-crystal option where a piece has candidates.
**Element colours (Crown, 2026-10-26):** Reality is **indigo**, Void is **violet** (keeps the two apart; the kit has no Reality badge, so draw one in indigo).
**Broken Darkness display (Crown, 2026-10-26):** absorption stacks as a multiplier on the EP value, "89 (x3)"; overload drawn on the EP bar (the bar continues past full into the overload band), not a separate gauge. **Bar colour (Crown, 2026-10-26):** up to full, the bar is the **absorbed element's colour** (`CurrentAlignmentElement`; the normal EP colour when nothing is absorbed yet); past full, it switches to **dark variants of that colour that intensify** through the overload steps (the existing 100% / 110% / 120% thresholds, `CombatConstants::OVERLOAD_*_THRESHOLD`). A glow/pulse at the top step for colour-blind readability is a suggestion, not ruled. Checked: overload is `CurrentEP` above `MaxEP`, the same field (`BrokenDarkness.md` "Energy"); today's panel only colours the EP text (`CharacterPanelWidget::RefreshEnergyBar`).
**Notes for Claude:**
- Replace one screen group at a time. The old widgets keep working until the new screen passes Crown's PIE check, then they're retired (B-106).
- Logic stays in C++ (`refactor/bp-logic-to-cpp`, B-002/B-003); new widgets are layout only on those bases.
- Mockups need no editor. Building and importing do (CC+UE jobs).
- The moved widgets in `Content/UI/UMG/` (D-022) aren't worth more investigation: they are replaced anyway.

### D-025 — Where does the mockup tool live, and where do the mockups go?
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** B-100 (then the whole UI rebuild)
**Question:** Copy the deckbuilder's mockup tool into this repo, and are the drafts committed so Crown can review them from the phone?
**Context:** `tools/ui_drafts/` in `wor-deckbuilder` (Python + Pillow) draws plain + annotated 1280×720 drafts from the licensed kit in `wor.game/assets/ui/library/` (git-ignored there). Its drafts are git-ignored too, so they can only be seen on the PC (`UI_DeckbuilderReuse.md` §5, open item 4).
**Options:**
- A: copy the tool into `Tools/ui_drafts/` here; it reads the kit from a local path (env var `WOR_UI_KIT`); drafts committed under `docs/Design/screen_mockups/<area>/<screen>/vN/` (LFS, private repo) so they open on the phone.
- B: as A, but drafts stay git-ignored (PC only, like the deckbuilder).
- C: keep the tool in the deckbuilder and point its output at this repo.
**Recommendation:** A. One repo to work in, and you can review drafts from your phone. The repo is private and LFS-tracks `png`; drafts are small (1280×720).
**Answer (Crown):** **A** (2026-10-26). Copy the tool into this repo; commit the drafts so they can be reviewed from the phone.
**Notes for Claude:** tool under `Tools/ui_drafts/`, kit path from env var `WOR_UI_KIT` (fail with a clear message if unset); drafts under `docs/Design/screen_mockups/<area>/<screen>/vN/` (`_plain.png` + `_annotated.png`, LFS). Copy only the tool code, never the kit itself.

### D-026 — Party follow-ups: do found characters stay, and can you switch control mid-fight?
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** B-076 (part), B-071 (control switch only)
**Question:** (1) Does a character you find during a trial stay in your roster after the run? (2) Can you switch a member between you and the AI during a fight?
**Context:** D-003/D-004 answers (2026-10-26). Runs reset found gear to a pool (trials are runs); characters aren't covered yet.
**Options:**
- (1) A: they stay (recruited for good) · B: run-only, gone after the run · C: run-only, but you unlock them to recruit in the hub.
- (2) A: hub only · B: also mid-fight, on that member's turn.
**Recommendation:** (1) C: finding them in a run is the reward, and the hub keeps the team-building · (2) B: cheap to add and handy when a fight turns.
**Answer (Crown):** (2026-10-26)
- **(1) B, run-only.** The characters you find in a trial are the same characters you'd find in the hub. Finding one in a run is temporary: they leave when the run ends. They come **ungeared**; you gear them yourself, and the gear in your run inventory is the gear they use as well (one shared run inventory for the party).
- **(2) B.** You can switch a member between you and the AI mid-fight, on that member's turn.
**Notes for Claude:**
- B-076: a character found in a trial is added to the party for that run only and removed at run end (no roster or save change). Draw them from the same character templates as the hub recruits.
- Found characters start with empty slots; equipping draws from the run inventory, the same one the leader uses. Gear stays in the run inventory when it's unequipped or the character leaves.
- How a hub-built team's own gear works at run start isn't covered by this answer (D-021 covers the leader's run-start loadout). If B-076 needs it, raise a new decision rather than assume.
- B-071: the Player/AI switch is also offered on the member's turn in combat (a command-menu entry).

### D-027 — Should classes gate skills, or only change passives (the deckbuilder way)?
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** — (shapes B-080 and later class work)
**Question:** Keep the hard class gate (Generic = abilities only, Refractor/Resonator = spells only), or let any class use any skill it has a source for, with classes differing by passives?
**Context:**
- This game: helpers `CharacterClassHelpers::CanUseAbilities` (Generic-only) and `CanUseSpells` (not Generic) exist (`ECharacterClass.h:45-55`), but combat doesn't use them (corrected 2026-10-26, see Answer).
- Deckbuilder: no class gate. Abilities need their weapons; spells need an elemental source (Ring, Evolution, a Refractor's innate), never a weapon. Classes differ by passives: Generic +1 Physical Resistance, Resonator +1 Resistance per keyed Ring's element, Refractor +3 Amp and +1 Resistance to its innate (`01-card-model.md` "Class passives").
**Options:**
- A: keep the hard gate (current).
- B: the deckbuilder model: gear and sources decide, classes give passives.
- C: half-way: Generic is still spell-less (D-007), but Refractors and Resonators can also use weapon abilities.
**Recommendation:** none yet: it defines the classes. B makes builds freer and matches the deckbuilder; A keeps classes very distinct.
**Answer (Crown):** (2026-10-26) **The deckbuilder way, with classes unique by design.** Each class's slots and rules make it what it is; what a character can use comes from what its class slots hold. **Weapons never give spells:** a weapon with a crystal gives **elemental (infused) abilities**. Spells come from rings, evolutions and a Refractor's innate.
**The classes as the code has them (checked in code and confirmed by Crown, 2026-10-26):**
- **Generic:** primary slot (weapon, ring or evolution) + a secondary weapon slot. **With an evolution, the primary is locked to the evolution and the secondary weapon stays** (Crown, 2026-10-26; the code disagrees in places, B-099). With two weapons, the shown weapon decides which abilities are available (`LoadoutComponent.cpp:1803`).
- **Refractor (Caster):** primary slot (weapon, ring or evolution) + **innate spells with a cost system**: each spell costs its tier (F 1 … S 7), budget 24, at most 6 per school; each world pillar (Mind/Body/Spirit) at 4/7/5+ cuts costs by 1, minimum 1; Broken Darkness doubles the budget to 48 (`SpellPoolConstants.h`, `LoadoutSystem.md` "Caster innate spell budget").
- **Resonator:** primary slot (weapon or evolution, not a ring) + a **ring loadout**, all sharing one **budget of 5**: weapon 1 (2 with a crystal, 3 with an evolution on it), evolution primary 2, ring 1 (evolved ring 2) (`LoadoutConstants.h:31-34`, `LoadoutComponent.cpp:607-655`). It casts the active ring's spells.
**Notes for Claude:**
- Abilities are already slot-driven: the combat menu shows the active weapon's abilities for any class (`FCombatCapabilities.cpp:49-59`). `CharacterClassHelpers::CanUseAbilities/CanUseSpells` (`ECharacterClass.h:45-55`) and `UCharacterData::CanUseSpells/CanUseAbilities` (`CharacterData.h:261-264`) are not used by combat. B-097 checks for any other callers and removes them, or flags them; no behaviour change.
- The real change is B-098: weapon-crystal spells (`AssignedSpells`, `FCombatCapabilities.cpp:61-67`) become infused abilities.
- Class passives like the deckbuilder's are **not** ruled here; suggest them in a new decision if wanted.

### D-029 — Ice as a sub-element of Water: how does it work?
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** — (new job once answered)
**Question:** Crown (2026-10-26): Water should have a sub-element, Ice. What can be Ice, and what does a full Ice bar do?
**Context:**
- This game has no Ice (`ESpellElement` has none).
- Deckbuilder (`02-enums.md` "Ice — a damage type, not an element"): Ice is a **damage type**, not a full element. No Ice crystal, ring or Refractor; an Ice skill is keyed Water and Water sources unlock it. Ice resistance also resists Water; Water Amp doesn't boost Ice; "on Water hit" hears Ice too. Guideline: Ice is a heavier, slower Water (more Energy, more damage).
**Options:**
- A: the deckbuilder model (Ice = a Water damage type for some skills).
- B: a full tenth element with its own crystals, rings and Refractors.
**Recommendation:** A, per the deckbuilder; much smaller, and it keeps nine elements. Follow-up if A: what a full Ice bar does (Water's is "no healing"), e.g. Freeze = slower turns.
**Answer (Crown):** (2026-10-26) **A, the deckbuilder model**, and **a full Ice bar slows action speed** (Freeze).
**Notes for Claude:**
- Add `Ice` to the element/damage-type enum **at the end** (append-only, explicit value). Ice is a damage type only: no Ice crystal, ring or Refractor innate; Ice skills are Water-keyed and Water sources unlock them.
- Resistance and triggers per the deckbuilder table (`02-enums.md` "Ice — a damage type, not an element"): Ice resistance covers Ice and Water; Water Amp doesn't boost Ice; "on Water hit" hears Ice. Resistance table (D-005) gets an Ice column; values `// TODO: tune`.
- Ice bar cap → a timed **turn-speed debuff** (the existing `TurnSpeedDebuff` effect), not Wind's one-off push-back (D-014). Duration and size named constants, `// TODO: tune`.
- Needs a survey first: every `switch` on the element enum, element colours/icons, the buildup bars and the UI list of elements.

### D-030 — What a full status bar does, and how long
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** — (shapes B-062, B-063, B-064a)
**Question:** Crown (2026-10-26) wants the status-bar caps changed: what does each one do, and for how long?
**Answer (Crown):** (2026-10-26) **A full bar does something big for 2 turns**, counted the deckbuilder way: **2 of the affected character's own turns**, not every turn that passes. Examples:
- **Wind:** pushes your next two turns down the turn order (refines D-014).
- **Water:** ~~lowers healing for two turns~~ → slows Action and Spell Speed, 1 turn (D-090, Crown 2026-10-26).
- **Ice:** slows action speed for two turns (D-029).
**Notes for Claude:**
- Turn counting per the deckbuilder (`04-effects.md` "For N turns counts the holder's turns"): it counts the holder's turns; applied during the holder's own turn, that turn counts as turn 1; it ends when the holder's turn after those starts. Put this in one shared helper (it's also what GAS stage 3's turn tracker needs, B-042/B-044).
- Duration: **1 turn since D-090** (was 2), a named constant (`STATUS_CAP_TURNS`); sizes ("how big") are named constants, `// TODO: tune`.
- The other caps (Fire burn, Earth defence down, Lightning stun, Light crit down, Darkness silence) follow the same 2-holder-turns rule unless Crown says otherwise; flag any that already have a different authored duration rather than overwrite it.
- Water today is `HealBlock` (blocks all healing); change it to a healing reduction (named constant).

### D-031 — Item and skill descriptions: the deckbuilder's nested text
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** — (shapes B-044, B-045, the tooltip screens)
**Answer (Crown):** (2026-10-26) Use **the same nested descriptions as the deckbuilder**.
**What that is** (`wor-deckbuilder/docs/design/WoR_TCG_Pivot_Design.md` "Card text as a tree"; generated text per `docs/reference/07-text-grammar.md`):
- The text is a **tree**: level 1 is the trigger (On Hit, On Damage, Activate, Passive…); each indented level adds a condition ("While below 30 HP"), all of which must hold; the leaves are the effects with their numbers, duration and charges. One item can have several triggers.
- **Passive** holds only always-on effects and bonus stats; conditional ones nest under their condition.
- **Short form** for small spaces: one line per trigger, "Trigger: effect", with "*" when it has conditions ("On Hit*: Gain 2 Energy").
- **Live lighting** in fights: conditional lines are greyed; when the condition holds now, the branch lights **green (buff) or red (debuff)**. The pop-up of the base item shows no lighting.
- Text is **generated from the data**, never hand-written, so it can't drift from what the item does.
**Notes for Claude:**
- Needs the effect data to carry trigger → nested conditions → effects; B-044 covers that in its comparison.
- A text generator (B-045) with tests per the deckbuilder's fixtures (`09-fixtures.md`, text-grammar rows), then the skill tooltip / item detail screens use it (UI rebuild).
- Words follow this game's names (Refractor, Refraction where player-facing per the deckbuilder's naming doc); ask Crown on any new player-facing term.

### D-032 — Shape of a run (trial)
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Written up:** `docs/Design/RunStructure.md` · **Blocks:** — (shapes trial content, enemies, rewards, UI)
**Context:** `Resources_Design.md` "Trial = the run" leaves the shape deferred; §7.1 describes an older "continuous escalating climb". Code: each trial is a walkable map behind a hub door (`TrialData.h`: Name, Element, Level, EncounterLevel; LootPool, POIs, Boss, Modifiers banked), fights start on contact (`EncounterComponent`).
**Answer (Crown):**
- **(1) Open maps, Nightreign style** (2026-10-26): you roam the trial's map and choose your fights; abilities and movement out in the world (field abilities, `GASMigration.md`); vendors, chests and characters to find along the way; the boss at the end. "Just enjoy yourself." Supersedes §7.1's escalating climb.
- **(2) Goal: A and C** (2026-10-26): **no timer**; the boss can be faced whenever you're ready, **and** you collect **memory fragments** while exploring. How the two combine is the next question (D-032 part 3).
- **(3) The story behind trials** (Crown, 2026-10-26): the **Elemental Lords** are characters from Crown's story who have **lost their memories**. In the trials they **face versions of themselves**, and find **items, gear and dialogue relating to themselves**:
  - Lore dialogue is **logged** (e.g. the Garnet Lord and the Void Lord share history, so they have lines about each other).
  - Lords **react to what you bring**: face one carrying a specific weapon and they may notice it and give you a **quest** (e.g. a weapon tied to the Fire Lord).
  - This needs **bound gear and skills** (D-033).
- **(4) Memory fragments** (Crown, 2026-10-26): A, **a fragment unlocks a memory** (scene, lore, dialogue, maybe a quest). A memory **can also weaken or strengthen the boss**, and that's **authored per memory from the lore** (a designer picks the effect), not a fixed happy/sad rule.
  - **Character-specific:** the same fragment or item means different things to different lords. The Garnet Lord carrying a weapon may get a deep memory where the Amethyst Lord gets little. Who you are and what you carry both decide what plays.
  - **No hint (A):** the player doesn't know what a fragment does until it plays. Exploring is a gamble.
- **(5) Leaving early: C + B** (Crown, 2026-10-26): you can only leave at **exit points** on the map (C), and leaving **pays less** (B). **The full payout only comes from death or victory.** The leave-confirm screen says so plainly (e.g. "Leaving now pays N of M Prisms. Full rewards only for beating the boss or falling in battle."). The reduced share is a named constant, `// TODO: tune`. Replaces `Resources_Design.md` §7.2's "leave early = forfeit everything".
- **(6) What's on a trial map** (Crown, 2026-10-26), all ten: **enemies** (optional fights), **mini-bosses** (tougher, better rewards, may guard fragments), **memory fragments**, **characters to recruit** (run-only, D-026), **vendors** (Gold), **chests**, **exit points**, **rest spots** (heal HP/EP), **lore objects** (logged dialogue and notes), **the boss arena**. **Rest spots double as exit points.**
  - These are `TrialData.h`'s banked POIs / LootPool / Boss fields.
- **(7) Resting** (Crown, 2026-10-26, after comparing Nightreign and Elden Ring):
  - Rest spots **fully heal** (HP, EP) and are **where you sort your inventory and loadout** during a run. They're also exit points.
  - **Beating a mini-boss creates a new rest spot** there (Nightreign).
  - **Resting does not reset enemies.** Beaten enemies stay beaten (D-002).
  - **Optional boss revival:** a trigger can **revive a beaten boss, stronger**, for a **higher chance at better gear**. That's the opt-in way to farm. Where the trigger is, how much stronger, and whether it covers mini-bosses too isn't ruled; ask when building.
- **(8) Trials and lords: B** (Crown, 2026-10-26): **any lord can enter any trial**, and the trial reacts to who's there. **Everything is cross-linked:** all characters have interactions with each other in some way, so e.g. the Water Lord entering the Fire Lord's run gets lore about their reactions to each other.
- **(9) Reaction triggers** (Crown, 2026-10-26): one data structure, **"if these are equipped while facing this character → trigger these"**:
  - **Equipped is a list**: e.g. if these three items are equipped together.
  - **Facing** a given character (a lord, its mirror, an NPC).
  - **Triggers** any mix of: effects (e.g. the hidden bound bonus, a boss weaken/strengthen), a quest, dialogue.
  - Bound gear (D-033), memory reactions (part 4) and lord-vs-lord lore all use this one structure.
- **(10) Difficulty: A, picked at the door** (Crown, 2026-10-26). Gates also come in **variations**, e.g. **Past, Present, Future, Anger** and more, so the door needs to **show what the gate represents** (its variation, plus the difficulty pick) before you enter. The variation names are **examples only**.
- **(11) What a variation changes** (Crown, 2026-10-26): **the boss.** It may be a **variant of the lord** (e.g. a younger version) or **someone related to them**, with the story that goes with it. **No rule twists** (Crown, 2026-10-26): a variation changes the boss and story, not the rules.
- **(12) Maps** (Crown, 2026-10-26): **one unified map per representation** (variation), shared by every lord's trial. It's **tailored to the trial's element** with the weather system and other element assets (sky, lighting, effects, props), not a separate map per lord.
  - Today the weather system only swaps the in-combat sky by team dominance (`WeatherSystem.md`). Tinting the explore map by trial element is new work; `TrialData.Element` already exists.
**Notes for Claude:** the lords exist as data already (`DA_Character_FireLord` plus 6 more, commit `bdf2557`; Fire, Water, Darkness, Broken Darkness, Earth, Wind, Light, Lightning, Void, Reality). Build reaction triggers as one data asset type (e.g. `UReactionTriggerData`: required equipped items (all of), who's wearing them (optional: a specific lord), facing character, then effects / quest / dialogue). Reuse the condition model from B-044/D-031 (trigger → nested conditions → effects) rather than a second system. Data shape to propose when building (not ruled): a memory-fragment data asset with its trial, per-lord entries (which lord, optional item it reacts to, lore text/dialogue, depth), and an authored boss effect per entry (weaken / strengthen / none, size). Record further answers here; when complete, write `docs/Design/RunStructure.md` and point `Resources_Design.md` §7.1 at it.

### D-033 — Bound gear and skills
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** — (lord quests, trial loot, D-032)
**Question:** Crown wants bound gear/skills so items can belong to a lord (e.g. the Fire Lord's weapon). How do they work?
**Context:**
- This game has nothing like it yet.
- Deckbuilder (`WoR_TCG_Pivot_Design.md`, 2026-10-14): **Bonded** cards are a Character's own cards; **Bonded effects** give that Character a bonus when using them (e.g. Garrick with Dual Blades). **Signature** cards are what a Character's encounter always brings.
**Options (who can use a bound item):**
- A: anyone can equip it; only its own lord gets the **bound bonus** (and the reactions and quests).
- B: only its own lord can equip it.
- C: anyone can, but it's weaker in other hands.
**Recommendation:** A, the deckbuilder's Bonded model: nothing is locked away, and the bound bonus makes the right pairing feel special. A lord's trial version uses its bound kit as its **signature** gear (what it always brings).
**Answer (Crown):** **A** (2026-10-26): anyone can equip a bound item; only its own lord gets the **bound bonus**, the reactions and the quests. **The bound bonus is hidden unless the item is equipped by its owner** (Crown, 2026-10-26): on anyone else it doesn't show; on its own lord the description shows it.
**Notes for Claude:**
- Data: a bound item names its lord (one field on the item asset) and carries a bound-bonus effect list, applied only when the wearer is that lord (same gear-effect path as D-008).
- Hidden: the description generator (D-031/B-045) shows bound-bonus rows only when the item is equipped by its own lord.
- A lord's mirror version in its trial carries its bound kit as its signature gear (deckbuilder "Signature").

### D-034 — Crit damage ceiling: x2.5 or x2.0?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** What is the biggest multiplier a crit can reach with gear?
**Context:** The stat caps crit damage at x1.5; gear multiplies it toward `CRIT_DAMAGE_GEAR_CEILING = 2.5` (`CombatConstants.h:192`). `DamageCalculator.md` and `Luck.md` say x2.0. Rules: `docs/Rules/02-elements-and-damage.md` CED-2.
**Options:** A x2.5 (code) / B x2.0 (docs).
**Recommendation:** B, because the docs were written to that design and the other gear ceilings are x2.0; the 2.5 looks like drift.
**Answer (Crown):** **A, x2.5** (2026-10-26, after comparing PoE2, Diablo 4 and Expedition 33: freedom games don't hard-cap crit damage; crit chance being multiplicative already limits it). Fix the docs (`DamageCalculator.md`, `Luck.md`) to x2.5; the code stays. Uncapped with diminishing returns is a possible later step.
**Applied:** docs fixed to x2.5 (`DamageCalculator.md`, `Luck.md`, Rules 02 ED-19/CED-2, `chore/apply-D-034-041`); the `CombatConstants.h:184`, `DamageCalculator.h` and `AIDecisionManager.cpp` comments and `StatComposition.md` fixed in B-147.

### D-035 — Should infusing an ability cost extra on top of the charge level?
**Status:** DECIDED (applied in B-147) · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** An infused ability pays the flat x1.5 `INFUSION_ENERGY_MULTIPLIER` and then the charge multiplier (L1 x1.5, L2 x2.0): about x2.25 / x3.0 EP. A spell pays only x1.5 / x2.0. Keep the double surcharge?
**Context:** `InfusionConstants` comments and `Infusion.md` say abilities and spells share the charge; two comments give wrong numbers ("30%/60%", "1.15x/1.30x"). Rules: 02 CED-1.
**Options:** A keep both (abilities cost more) / B charge multiplier only (same as spells).
**Recommendation:** A, because the deckbuilder also makes a physical ability pay +1 Energy to deal an element (`wor-deckbuilder/docs/reference/01-card-model.md:93`, "Cast through"). Fix the comments either way.
**Answer (Crown):** **A** (2026-10-26): keep the extra x1.5 for infusing an ability on top of the charge level (deckbuilder: a physical ability pays more to deal an element). Fix the two wrong comments.
**Applied:** the two wrong comments fixed in B-147; Rules 02 ED-30/CED-1 updated.

### D-036 — Under D-005, which resistance scales damage?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-064 (now after B-145)
**Question:** When resistance starts scaling elemental damage (D-005), do the general Resistance stat (up to 100% with gear) and resistance buffs count, or only the per-element columns?
**Context:** D-005's notes say "class table + gear"; the buildup path's value also includes the general stat and buffs. Stacked with Defense's 85% cap it could approach immunity. Rules: 02 CED-3.
**Options:** A per-element columns only / B everything the buildup path uses.
**Recommendation:** A, because it can't stack toward immunity and it matches the deckbuilder, where resistance is per element.
**Answer (Crown):** **A** (2026-10-26): only **per-element resistance** (class table + gear + element-specific effects) scales elemental damage, **1:1** (+20% Fire = 20% less Fire damage; −15% = 15% more), **capped at ±50%** (compared with PoE 75%, Diablo 4 70%, Elden Ring diminishing returns; lower because turn-based fights are a few hits). General Resistance and blanket buffs don't count. Crown also wants the resistance system **implemented better** (B-145).
**Queued:** B-064 waits for the B-145 resistance plan (same files); Rules 02 ED-27/CED-3 updated.

### D-037 — What is "Physical" in code?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-080 (now after B-145)
**Question:** D-007 says uninfused skills deal Physical, but there is no Physical element: they deal `None` plus Slash/Pierce/Impact. Is Physical "None + its physical type", or a new `ESpellElement` member?
**Context:** `ESpellElement.h:28-34`; `EPhysicalDamageType.h:12-15`. Rules: 02 CED-4.
**Options:** A None + physical type, shown as "Physical" / B a new enum member (appended).
**Recommendation:** A, because it needs no enum change and resistance and buildup already read the physical type.
**Answer (Crown):** **C** (2026-10-26, after comparing Expedition 33, Elden Ring, PoE/Diablo 4, BG3: Physical is a damage type, a peer of the elements): add a proper **damage type**: Physical (with its subtypes Slash / Pierce / Impact), the nine elements, and Ice (D-029). It's separate from the **element** a character, crystal or ring *is* (`ESpellElement`), as the deckbuilder does (`DamageType` vs `Affinity`/`Element`).
**Notes for Claude:**
- Do it inside the GAS / resistance redesign (B-145, B-041/B-042), not as a separate pass: same files. Until then the game **shows** "Physical" for None + physical type (A as a stopgap).
- New enum appended-only with explicit values; `ESpellElement` stays for identity. Ice (B-064a) goes on the damage type, not on `ESpellElement`.
- Resistance per damage type (one attribute each), so Physical resistance sits beside the elements.
**Queued:** B-080 and B-064a wait for B-145; Rules 02 CED-4 updated.

### D-038 — What does Silenced block?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** Spells only, or every EP spend (abilities, infusion)?
**Context:** The code blocks spells only (`ActionExecutor.cpp:176-180`). The display name ("No EP Spend"), `docs/archive/Mechanics/Status/StatusEffects.md` and D-023's reasoning say every EP spend. Rules: 03 C3-2, 04 C4-6.
**Options:** A spells only (code) / B every EP spend.
**Recommendation:** B, because that's what the name and the docs promise; under A a silenced Generic is barely affected.
**Answer (Crown):** **B, reshaped** (2026-10-26): Silenced affects **every Energy spend** (spells, abilities, infusion), but instead of a full block it **seals part of your Energy**: **50% of max EP is locked for 1 of the holder's turns** (D-030 as changed by D-090); you can only spend the rest. Basic attack, Defend and items still work.
**Notes for Claude:**
- Sealed share is a named constant (`SILENCE_SEALED_EP_FRACTION = 0.5f`, `// TODO: tune`). Spendable EP = CurrentEP − sealed amount (floored at 0); validation and the menu read spendable EP.
- UI: the sealed part of the EP bar is drawn dark (fits the B-111 bar work).
- Replaces the spells-only block at `ActionExecutor.cpp:176-180`; the display name "No EP Spend" changes to match (naming: ask Crown).
- Broken Darkness: its EP is the same field, so the seal applies to it too unless Crown says otherwise.
**Queued:** B-148 (the seal). Its display name is D-070.

### D-039 — How many spells does an evolution hold?
**Status:** DECIDED (applied in B-147) · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** Set by the evolution's tier (1–6), or a flat number?
**Context:** Combat caps it by tier (`LoadoutComponent.cpp:575-581`); the saved-loadout check uses a flat 6 (`FSavedLoadout.cpp:190-195`); `EvolutionCrystals.md` says about 4. Rules: 01 CL-C1.
**Options:** A by tier, 1–6 / B flat 6 / C flat 4.
**Recommendation:** A, the live rule; then make the saved-loadout check match.
**Answer (Crown):** **A, by tier, as already designed** (2026-10-26): crystals and evolutions hold spells by their tier (1–6, the shared `SlotsForContainerTier` curve). Not a new decision: fix the saved-loadout check's flat 6 (`FSavedLoadout.cpp:190-195`) and `EvolutionCrystals.md`'s "about 4" to match.
**Applied (B-147):** the live check (`LoadoutRules.cpp`) already capped by tier; a test now pins it, and `EvolutionCrystals.md` is fixed. The flat 6 remains only in the legacy `FSavedLoadout::GetValidationErrorsLegacy`, which B-172 retires. An evolution *attached* to a weapon or ring now holds spells by its tier too (**Q-147 = B**, applied).

### D-040 — Does a Refractor's innate always work?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** Here a Refractor's innate spells always work. In the deckbuilder they work only while a gear slot is empty. Should wearing gear switch them off?
**Context:** Rules: 01 CL-C2; `wor-deckbuilder/docs/reference/01-card-model.md` (Refractor passive). Raised only because the two games differ.
**Options:** A always on (current) / B only while the gear slot is empty (deckbuilder).
**Recommendation:** A, because a Refractor here has only one gear slot, so B would make gear and innate an either-or.
**Answer (Crown):** **A, always on** (2026-10-26): a Refractor's innate spells always work, whatever is in the primary slot. Already the code (`FCombatCapabilities.cpp:80-85` offers `InnateSpells` for every Caster, checked 2026-10-26); nothing to build. The deckbuilder's empty-slot rule doesn't apply here.
**Applied:** nothing to build; Rules 01 CL-C2 updated (`chore/apply-D-034-041`).

### D-041 — Are skill requirements a gate or only a scale?
**Status:** DECIDED (applied in B-147) · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** Can a character use a skill it is under-levelled for?
**Context:** The code never blocks; the requirement gap only scales the skill down. A commented-out refusal sits at `ActionExecutor.cpp:233-236`, and `Stats.md` says pillar levels "gate skill tiers". Rules: 01 CL-C3.
**Options:** A usable, just weaker (current) / B refused below the requirement.
**Recommendation:** A, the current behaviour; then delete the commented-out gate and fix `Stats.md`.
**Answer (Crown):** **A, usable but weaker** (2026-10-26): the shipped requirement-gap scaling stays (`Mechanics/Scaling/RequirementGap.md`); overreaching also feeds Broken Darkness strain. Delete the commented-out refusal (`ActionExecutor.cpp:233-236`) and fix `Stats.md`'s "gates skill tiers". Crown: like everything else, it could be **done better**, so it's in the standard-way redesign (B-146).
**Applied (B-147):** the commented-out refusal deleted, `Stats.md` fixed; the redesign is B-146.

### D-042 — Does a member's chosen cell decide where they start a fight?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** `FPartyMember.PreferredRow/PreferredColumn` are saved, but `StartCombat` puts both sides in the Middle row (`CombatOrchestrator.cpp:214-215`), so the ±5% row bonus never applies in play. Use the chosen cell?
**Context:** Rules: 06 Cp-2. The deckbuilder has no grid.
**Options:** A start in the chosen cell / B everyone in the Middle row (current).
**Recommendation:** A, because the row bonus and the stored formation exist for it.
**Answer (Crown):** **A** (2026-10-26): members start in their **chosen formation cell**, so row bonuses apply. Replace the Middle-row auto-assign (`CombatOrchestrator.cpp:222-223`) with each member's `PreferredRow/PreferredColumn`, falling back to auto-assign when unset or clashing. Enemies use their own preferred cells (tanks front, casters back, per `AIArchitecture.md`'s placeholder heuristic) until authored. **Formation can be changed at rest spots** during a run (Crown, 2026-10-26), alongside inventory and loadout (D-032 part 7).
**Queued:** B-149 (start in the chosen cell); formation at rest spots comes with the rest-spot work.
**Changed by D-134 (B-342):** three rows, no columns: a member starts in its chosen **row**; the stored column is obsolete.

### D-043 — How does a fallen party member come back during a run?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** Sapphire only revives inside a fight, and members dead at a fight's end are never spawned again, so a death lasts the rest of the run. Is that the rule?
**Context:** `EncounterComponent.cpp:210-260` leaves dead members out. Rules: 06 Cp-3.
**Options:** A no return this run (current) / B a trial vendor or rest-point service / C revive with low HP after the fight.
**Recommendation:** A for now (souls-like attrition, as in D-013), with B as a later vendor service.
**Answer (Crown):** **B** (2026-10-26): a fallen member can be **revived during a fight by spells or items** (Sapphire today; revive spells too), and **revived at a rest spot** (full heal, as rest spots already give). Otherwise they sit out the fights in between.
**Notes for Claude:** today members dead at a fight's end are left out for good (`EncounterComponent.cpp:210-260`); rest spots must bring them back. Check that a revive **spell** effect exists, not only the Sapphire item; if not, raise it. Rest spots themselves are part of the trial work (`RunStructure.md`).
**Queued:** B-150 (fallen members stay in the party; revive at rest spots). No revive **spell** effect exists (`ESkillEffectType` `Revive` was renamed `LastStand`; only Sapphire's `DefyDeath` revives), so that part is D-071.

### D-044 — What difficulty do AI-controlled party members play at?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-071
**Question:** One difficulty per encounter drives every AI character, so on an Easy encounter your own AI allies act near-randomly and try to defend only 40% of hits.
**Context:** `AI/AIDecisionManager.cpp:193-199` (one difficulty per encounter). Rules: 06 Cp-4.
**Options:** A a fixed ally tier / B the encounter's difficulty (current) / C a player setting.
**Recommendation:** A, because an easier fight shouldn't make your own team worse.
**Answer (Crown):** **A now, C later** (2026-10-26): AI-controlled party members play at a **fixed, good level** whatever the encounter's difficulty (named constant, `// TODO: tune`; the encounter difficulty drives enemies only). Later: **tactics** the player sets per ally (Dragon Quest / Persona style), a new decision when it comes up.
**Queued:** B-071 (now TODO).

### D-045 — Who do you control when the leader is down?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-071
**Question:** D-004 says the leader is always player-controlled. Today the player takes the first living member spawned, and if the leader dies the rest play on AI. What should happen?
**Context:** `Trial/BattleGameMode.cpp:129-170` possesses the first living member. Rules: 06 Cp-6.
**Options:** A only members set to Player (B-071); if none are left, the AI finishes the fight / B you take over the next living member.
**Recommendation:** A, because it keeps D-026's per-member choice meaningful.
**Answer (Crown):** **B by default, as a setting** (2026-10-26): when every member set to Player has fallen, **you take over the remaining AI members** so you never just watch. A **setting** lets the player choose instead to let the AI finish the fight (A).
**Notes for Claude:** setting on the Settings screen (Gameplay), default "Take over" (B), alternative "Let AI finish" (A). The leader stays Player while alive (D-004). Placeholder UI per the PIE rule until the CommonUI Settings screen exists.
**Queued:** B-071 (now TODO), with the setting as placeholder UI.

### D-046 — One wallet per player, or per character?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-073
**Question:** The wallet (Gold, Prisms, Diamond) sits on each character, while the gear pool and run inventory are shared (D-020, D-026).
**Context:** `Currency/CurrencyComponent.h:15-24`. Rules: 05 Cx-5. The deckbuilder has one account-wide currency and shared Essences (`wor-deckbuilder/docs/design/WoR_TCG_Pivot_Design.md` §5).
**Options:** A one wallet per player, everything / B Prisms and Diamond per player, essence per character / C per character (current).
**Recommendation:** A, because the pool and run inventory are already shared (D-020, D-026), and per-character essence would strand upgrades.
**Answer (Crown):** **A** (2026-10-26): **one wallet per player** for everything (Gold, Prisms, Diamond, all essences), like the shared pool (D-020) and run inventory (D-026). Move the currency off each character (`CurrencyComponent.h:15-24`) to player scope (PlayerState / the save, per D-064's rule).
**Queued:** B-151 (one wallet per player); B-073 still waits for D-048.

### D-047 — Where can you upgrade, repair, merge and downgrade?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** D-002 says upgrades work in the hub and in a run. `docs/archive/Mechanics/Economy/Hubs.md` says upgrade, repair and merge are run-only, and still describes the draft run start that D-021 replaced. Which split holds for repair, merge and downgrade?
**Context:** `docs/archive/Mechanics/Economy/Hubs.md` (composition table); `D-002`. Rules: 05 Cx-4.
**Options:** A upgrade in both (D-002); repair, merge, downgrade as Hubs.md says / B every service in both places.
**Recommendation:** A, because it keeps the one written design and only overrides it where D-002 ruled.
**Answer (Crown):** **B** (2026-10-26): **every service works in both places**: buy (Prisms at home, Gold in a run), upgrade, repair, merge, downgrade, reroll. In a run they sit at **rest spots** and **vendors**; at home, at the hub's service NPCs. Supersedes `Hubs.md`'s run-only split (written for the old two-hub model).
**Notes for Claude:** compared (2026-10-26): Expedition 33 upgrades at camp/rest points; Dark Souls 3 and Elden Ring at a blacksmith in the hub; Nightreign levels at Sites of Grace. Costs stay as each service carries them (`Upgrading.md`, `Merging.md`). Update `Hubs.md` when applied.
**Applied:** `Hubs.md` updated (every service in both places); the services themselves are unbuilt (`chore/apply-D-042-047`).

### D-048 — What does Gold buy in a run?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-073
**Question:** A code comment and `Currency.md` say consumables and temporary buffs. D-021 says the run-start loadout, in-run purchases and world stats. D-002 says upgrades never cost Gold, yet in-run shops charge Prisms today (`Purchase`).
**Context:** Rules: 05 Cx-1, Cx-6.
**Options:** A D-021's list only (run-start loadout, in-run purchases, world stats) / B also consumables and temporary buffs.
**Recommendation:** A, as it matches D-002 and D-021; then update the comment (`CurrencyComponent.h:128`) and `Currency.md`. Price trial merchants in Gold when B-073 lands.
**Answer (Crown):** **B** (2026-10-26): Gold buys the **run loadout**, gear at **in-run vendors**, **world stats**, **consumables** (healing, revive items such as Sapphire) and **temporary buffs**. Never upgrades (D-002). In-run shops charge Gold, not Prisms.
- **Naming (Crown):** the "starting loadout" becomes the **purchase loadout**, bought from a **loadout vendor** at the start of a run (D-021's purchase model, given an NPC).
**Notes for Claude:** fix the comment at `CurrencyComponent.h:128` and `Currency.md`; trial merchants priced in Gold when B-073 lands. The loadout vendor is a placeholder UI (C++) until the CommonUI screen exists.

### D-049 — Cap turns at 2 per round of the slowest?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** `MAX_TURN_RATIO = 2` and `TURN_SPEED_THRESHOLD_DOUBLE` exist (`CombatConstants.h:331`), but the scheduler never reads them, so a fast character can get any number of turns per round.
**Context:** `Combat/CombatConstants.h:330-331` (unread constants); `Combat/TurnManager.cpp:265-270` (uncapped ratio). Rules: 04 C4-1.
**Options:** A cap at 2:1 / B no cap (current).
**Recommendation:** A, because the constants show that was the design, and an uncapped ratio lets stacked speed lock enemies out.
**Answer (Crown):** **A** (2026-10-26): cap turns at **2 per turn of the slowest** (`MAX_TURN_RATIO = 2`, which the scheduler must now read: `TurnManager.cpp` speed ratio). Wind push-back (D-014/D-030), Ice slow (D-029) and bonus turns all act within the cap. Compared: FFX (uncapped), Expedition 33, Octopath (one per round).

### D-050 — How long does Defend last?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** Defend's +50% Defense for 1 turn ticks away at the end of the defender's own turn, before anyone attacks, so it does nothing.
**Context:** `Combat/Actions/ActionExecutor.cpp:2787-2792` gives it; the end-of-turn tick (`Combat/CombatOrchestrator.cpp:589`, `Skills/Effects/SkillEffectManager.cpp:1125-1145`) removes it. Rules: 04 C4-2. In the deckbuilder, Defend lasts until your next turn starts (`04-effects.md`, "Lasts").
**Options:** A until your next turn starts / B as now.
**Recommendation:** A (the deckbuilder's rule), with the 50% and the duration as named constants.
**Answer (Crown):** **A** (2026-10-26): Defend lasts **until the defender's next turn starts**, covering every enemy turn in between (deckbuilder rule; the shared holder-turn counting of D-030). Today it ticks off at the end of the defender's own turn and does nothing. The +50% and the duration become named constants (`// TODO: tune`).

### D-051 — How are effect durations counted?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-062, B-063
**Question:** The code ends an effect at the end of the holder's Nth turn, and a new effect acts the moment it lands, so a 2-turn DoT ticks 3 times. D-030 counts the landing turn as turn 1 and ends the effect as the next turn starts. Should D-030's counting apply to every timed effect, with exactly N ticks?
**Context:** `Skills/Effects/SkillEffectManager.cpp:1099-1153` (expiry), `:232-237, 974-991` (DoT ticks). Rules: 04 C4-3, C4-4. The deckbuilder gives exactly N ticks (`04-effects.md`, "Lasts").
**Options:** A D-030 counting everywhere, exactly N ticks / B D-030 for bar caps only.
**Recommendation:** A, one counting rule for everything, matching the deckbuilder.
**Answer (Crown):** **A** (2026-10-26): **one counting rule for every timed effect**: the holder's own turns, the landing turn counts as turn 1, ends as the holder's next turn after those starts, **exactly N ticks** (D-030, D-050; deckbuilder `04-effects.md` "Lasts"). One shared helper.

### D-052 — Is Emerald's bonus turn extra, or the same turn moved earlier?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** Emerald's turn counts as a turn taken with no credit, so it costs a later normal turn. Extra Action adds a real turn.
**Context:** `Combat/TurnManager.cpp:566-575` (pinned turn, no credit), `:305` (Extra Action). The deckbuilder's `AddTurn` adds a turn (`04-effects.md`, verb 7). Rules: 04 C4-5.
**Options:** A a real extra turn / B a turn moved earlier (current), named to match.
**Recommendation:** A, because players read "bonus turn" as an extra one, and it matches the deckbuilder.
**Answer (Crown):** **A** (2026-10-26): Emerald's bonus turn is a **real extra turn** (no later normal turn lost), like Extra Action and the deckbuilder's Add Turn. It still respects the 2:1 cap (D-049). Change `TurnManager.cpp:563-571` (pinned turn currently costs a future slot).
**Superseded in part** by Q-297 A (Crown, 2026-11-03): the bonus turn goes past the 2:1 cap.

### D-053 — Does the same effect from two gear pieces add up?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-062
**Question:** Here two gear pieces giving the same effect merge into one (deliberate, per `SkillEffects.md`). The deckbuilder adds one per source, which is also D-012's idea (a different source adds).
**Context:** `Skills/Effects/SkillEffectManager.cpp:319-330`; the deckbuilder's `Stat` duration row (`04-effects.md`). Rules: 04 C4-7.
**Options:** A add up, one per source item / B merge (current).
**Recommendation:** A, so D-012's rule covers gear too.
**Answer (Crown):** **A, the item is the source** (2026-10-26, the deckbuilder's model): an effect's identity is **the item (or skill) it comes from**, not the shared effect definition.
- The **same item** applying its effect again **refreshes** it (D-012).
- A **different item** with the same effect **adds** its own (Sword A + Ring B, each +10% Fire = +20%). Two copies of one ring are two sources.
- An effect can be ticked **"doesn't stack"** on its definition for things that would break if doubled (e.g. "revive once per fight"); a second source then adds nothing (Elden Ring's same-talisman rule).
**Notes for Claude:** effect definitions stay as **templates** only. Change the identity used for merging (`SkillEffectManager.cpp:320-331`, `PackEffectID(DefID, BundleIndex, payload)`) to include the source item's `PersistentID` (or the skill / actor for non-gear sources), consistent with D-011 (per character) and D-012 (per source). Add a `bDoesNotStack` flag to the definition. Fold into B-062 and the effects review (B-044).

### D-054 — Is "Turn Speed Up" a buff?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** `ModifyTurnSpeed` is displayed "Turn Speed Up" and adds speed (`Combat/TurnManager.cpp:228-231`), but `IsDebuff` lists it (`Skills/Effects/ESkillEffectType.h:390`), so cleansing an ally strips it and Iolite can't strip it from an enemy. Is it a buff?
**Context:** Rules: 04 C4-8.
**Options:** A a buff / B sign-aware, like Status Resist Up / C a debuff (current).
**Recommendation:** A, matching its name and what it does.
**Answer (Crown):** (2026-10-26) **On an ally it's a buff; on an enemy it's a debuff.** Used on an ally it speeds them up (a buff, cleanse leaves it, Iolite can strip it); used on an enemy it slows them (a debuff, cleanse removes it).
**Notes for Claude:** this is the stat-stone consumable rule (`AugmentStoneSystem.md` "dual-form": ally → +X%, enemy → −X%, the sign flips on target allegiance). Implement as sign-aware (option B, like `ModifyStatusResist`): the sign is set when applied, from the target's side relative to the applier; `IsBuff`/`IsDebuff` read the sign. Remove `ModifyTurnSpeed` from the unconditional debuff list (`ESkillEffectType.h:390`).

### D-055 — Do bonus and Execution turns count toward effect durations?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** B-062, B-063
**Question:** D-030 counts "the holder's own turns". Does an Emerald bonus turn or an Execution turn count as one of them?
**Context:** Pinned turns are taken from `Combat/TurnManager.cpp:566-575`; the effect tick runs on every turn end (`Skills/Effects/SkillEffectManager.cpp:1099-1153`). Rules: 04 Gaps.
**Options:** A every turn the holder takes counts / B only normal turns count.
**Recommendation:** A, the simplest to read ("2 of your turns" means any 2 turns you take), and it needs no special case.
**Answer (Crown):** **A** (2026-10-26): every turn the holder takes counts toward durations, bonus and Execution turns included. Bonus turns are real turns (D-052).

### D-056 — Do the generic Speed Buff/Debuff move turn order?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-046) · **Blocks:** —
**Question:** `docs/archive/Mechanics/Combat/TurnOrder.md` says Slow (`SpeedDebuff`) pushes turns back, but the scheduler reads only Turn Speed Up/Buff/Debuff (`Combat/TurnManager.cpp:228-231`); `SpeedBuff`/`SpeedDebuff` trigger a recalculation that changes nothing (`Skills/Effects/SkillEffectManager.cpp:2374-2375`).
**Context:** Rules: 04 C4-9.
**Options:** A yes, like Turn Speed / B no, fix the doc.
**Recommendation:** B, keeping one speed stat for turn order; D-029 already gives Ice its own turn-speed slow.
**Answer (Crown):** **C, retire them** (2026-10-26): the legacy generic `SpeedBuff`/`SpeedDebuff` (unused outside test actors, `ESkillEffectType.h` "Legacy Generic") are retired: kept in the enum (append-only), marked `[Obsolete]`-style with a comment, rejected by data validation so nothing new uses them. Turn order keeps one family (Turn Speed: `TurnSpeedBuff`/`TurnSpeedDebuff`/`ModifyTurnSpeed`); **Action Speed** (attack animation rate) and **Spell Speed** (spell animation rate) stay as they are. Fix `docs/archive/Mechanics/Combat/TurnOrder.md` (Slow doesn't move turns).

### D-057 — Heavy visuals on data assets: hard or soft references?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** —
**Question:** Heavy visuals on data assets: hard or soft references?
**Context:** Montages, meshes and Niagara VFX on data assets are hard references (`WeaponData.h:57-124`, `SpellData.h:55-81`, `CosmeticsData.h:32-75`), so they load up front; Epic recommends soft references for heavy content. The newer VFX entries are already soft (`SkillCastEntry.h:59`). See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A keep hard; new visual/audio fields use soft refs / B migrate the existing fields now.
**Recommendation:** A, because a turn-based game with small arenas has no memory or load pressure today, and the migration touches many `.uasset`s for nothing visible.
**Answer (Crown):** **A, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-058 — Content naming: rename existing drift, or new assets only?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** B-123
**Question:** Content naming: rename existing drift, or new assets only?
**Context:** Prefixes are mostly Epic-style (456 `DA_`); drift is small (`Anim_` ×15, unprefixed maps, `DA_Spells_Fire_FireBall` vs `DA_Spell_*`). Renames create redirectors and touch LFS `.uasset`s. See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A new assets only, plus the junk/duplicate cleanup (B-122) / B also rename the existing drift.
**Recommendation:** A, because renaming risks breaking assets for a small gain.
**Answer (Crown):** **A, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-059 — Save: SaveGame tags or explicit save structs?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** B-124
**Question:** Save: SaveGame tags or explicit save structs?
**Context:** The dormant `SaveGame` tags on owned items miss their identity (`FWeaponInventoryEntry.h:59-72`); `UPoolSubsystem` holds the data to save (`PoolSubsystem.h:170-229`). See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A `SaveGame` tags read through `ArIsSaveGame` / B an explicit save struct, the pool's data copied whole.
**Recommendation:** B, because it is one obvious place to look and needs no per-field tagging discipline; tags pay off for generically saved actors, and we save a subsystem.
**Answer (Crown):** **B, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-060 — Old dev saves: wipe or upgrade?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** B-090
**Question:** Old dev saves: wipe or upgrade?
**Context:** Rules still change often (enum and struct renames, D-027 removing weapon spells). B-090 adds a version stamp and an upgrade hook. See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A write an upgrade step for every change / B until the first public build, saves below a minimum version are wiped with a warning; upgrade steps after that.
**Recommendation:** B, because writing upgrades for play-test saves is wasted work.
**Answer (Crown):** **B, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-061 — Localisation scope
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** B-127
**Question:** Localisation scope?
**Context:** Asset text is `FString` (`EquipmentDataBase.h:64,70`, `SkillDataBase.h:125,128`); about 70 player-facing `FText::FromString` calls; no localisation target. The CommonUI rebuild and B-045 are about to add much more text. See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A English only, ever / B localisation-ready now (all player text `FText`), translations and a localisation target at the first public build.
**Recommendation:** B, because it costs almost nothing while the UI is rebuilt and is expensive to retrofit.
**Answer (Crown):** **B, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068). Steam's AI disclosure covers AI-made localisation that ships: use human translators when translating, or disclose.

### D-062 — Where shared game words live (element, status, trigger names, button verbs)
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** B-126
**Question:** Where shared game words live (element, status, trigger names, button verbs)?
**Context:** Today they are English `TEXT()` in `SkillEffectDisplayNames.h` and enum metadata (`UMETA(DisplayName)`), which is stripped in cooked builds. See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A one String Table asset designers can edit / B `LOCTEXT` name tables in C++.
**Recommendation:** B for now, because the words are tied to enums the code owns and can be tested; move to a String Table if a writer or translator needs them.
**Answer (Crown):** **B, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-063 — Key rebinding in the first playable build?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** —
**Question:** Key rebinding in the first playable build?
**Context:** Input is Enhanced Input only, about 4 combat keys (`CombatPlayerController.h:51-71`); B-093 adds Defend/Infusion keys. Epic still marks runtime remapping (`UEnhancedInputUserSettings`) as experimental. See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A build rebinding now, on the settings screen / B fixed keys for now, action names kept unique so rebinding can come later.
**Recommendation:** B, because the feature is still experimental and the key count is small.
**Answer (Crown):** **B, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-064 — Stop adding per-fight state to GameInstance subsystems?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** —
**Question:** Stop adding per-fight state to GameInstance subsystems?
**Context:** Turn, menu, defense and effect state live in GameInstance subsystems, which never replicate; this is the first thing co-op would have to undo (`docs/analysis/ArchitectureReview_2026-10.md` §1.6/§1.9). See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A add a CLAUDE.md rule now: new per-fight state goes on the battle's actors / GameState / PlayerState / B keep the pattern, migrate when co-op starts.
**Recommendation:** A, because it costs nothing from here on and shrinks the co-op bill.
**Answer (Crown):** **A, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-065 — When does co-op move from Later to scheduled?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** B-131
**Question:** When does co-op move from Later to scheduled?
**Context:** D-003 keeps the co-op sphere gather; the Backlog has co-op only under Later. B-090 (save) and PlayerState ownership are tied to it. See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A after the single-player loop (B-090, B-105) / B after GAS stage 3.
**Recommendation:** A, so the save and PlayerState travel are designed together.
**Answer (Crown):** **A, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-066 — When to add functional (level) tests?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** —
**Question:** When to add functional (level) tests?
**Context:** All 35 tests are headless specs; Epic also offers `AFunctionalTest` and Gauntlet. A fight map built now would be rebuilt with the new HUD (B-105). See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A now / B after B-105.
**Recommendation:** B, because specs cover the rules meanwhile and the map would be rebuilt anyway.
**Answer (Crown):** **B, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-067 — Retire the legacy `*TestActor` classes?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** —
**Question:** Retire the legacy `*TestActor` classes?
**Context:** Five test actors (about 3.15k lines) duplicate logic the specs now cover; they were kept for manual PIE checks (B-008 stubbed them out of Shipping). See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A retire each one after a matching spec lands and Crown's PIE pass / B keep them as manual tools.
**Recommendation:** A, one at a time, because duplicate logic drifts from the real code.
**Answer (Crown):** **A, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-068 — A demo frame budget
**Status:** DECIDED · **Raised:** 2026-10-26 (B-047) · **Blocks:** —
**Question:** A demo frame budget?
**Context:** No budget exists and nothing has been profiled; the code is event-driven but has a few per-frame costs (B-138, B-139, B-140). See `docs/analysis/BestPractice_2026-10.md`.
**Options:** A 60 fps at 1080p on Crown's PC, checked once per milestone / B no budget until content is heavier.
**Recommendation:** A, because a number to check against makes regressions visible early.
**Answer (Crown):** **A, the recommendation** (2026-10-26, accepted with the other technical decisions D-057–D-068).

### D-069 — Enemies and bosses
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Written up:** `docs/Design/Enemies.md` · **Blocks:** — (enemy content, encounter composition Arc 2)
**Context:** already designed: enemies are characters with inventories/loadouts like players (`Resources_Design.md` §7.9: generic enemies roll from a source-tag item pool, bosses bespoke); AI (`AIArchitecture.md`); multi-enemy encounters (`EncounterCompositionSystem.md` Arc 2). Not designed: what you fight, and how they appear on the open maps (`RunStructure.md`).
**Answer (Crown):**
- **(1) Both echoes and creatures (C)** (2026-10-26). **Every mob enemy is "V", as an enemy.** Concept sheet: `docs/Design/CharacterDesigns/V_turnaround.png` (shared by Crown 2026-10-26; to be added from the PC, as the cloud session cannot upload LFS files):
  - V: 7 ft, 160 kg; black suit; a faceless head and hands with a **galaxy pattern** on a violet body base; a gold tie with a star; dark smoke wisps rising off the body.
  - Built on **Manny and Quinn** (UE5's mannequins) as the main guide: their skeleton, rig and animations, with V's look on top.
  - Creatures add variety alongside the V mobs.
- **(2) Visible enemies + first strike (C)** (2026-10-26): enemies are **visible on the map**, standing guard or patrolling; you can approach or avoid them, and **touching one starts the fight** (Expedition 33 / Persona). **First strike:** hit an enemy with a field ability before it notices you and you **start with an advantage** (e.g. act first, or it starts damaged); get caught from behind and **the enemy gets the advantage**. The advantage's exact form and size are tuning (*tune*).
- **(3) Fight size: B, teams of three** (2026-10-26): enemies roam in **teams of up to three**; touching one pulls in its team. Fights are at most **3 v 3**. **If several enemy teams are caught in one fight** (e.g. overlapping radii, as with co-op players in D-003), the opponents are **the strongest member of each team**, keeping it to three.
- **(4) Bosses: B, phases** (2026-10-26): at set HP points the boss changes (new skills, element or stance shift, a line of dialogue); collected memories can alter phases (skip one, add a harder one). **How phases work in detail is to be discussed with Crown later** (open: how phases are authored, what can change, how memories plug in). Don't build beyond a placeholder until then.
- **(5) Mini-bosses: D, a mix chosen per trial** (2026-10-26): **elite V** (stronger, special gear, a distinct look), **story characters** connected to the lords (bringing lore, dialogue and reactions), and **big elemental creatures**.
- **(6) Enemy strength: A** (2026-10-26): set by the **difficulty picked at the door** and **where on the map** they are (zones nearer the boss are tougher; you can wander into a hard zone early). **No scaling to the party.** Harder zones roll gear from richer item pools, so they drop better loot.
**Notes for Claude:** the item-pool tags in `Resources_Design.md` §7.9 were written for floors (`Source.Floor.N`); on open maps they become zones (e.g. `Source.Zone.<n>`) crossed with difficulty. Propose the tag names when building. "strongest" needs one measure; propose the existing caliber (`GetTotalPool()`, `Resources_Design.md` §7.9) rather than a new score, and confirm with Crown when building. How the fight resolves more than three teams isn't ruled. first strike is a real-time field ability (`GASMigration.md`, field abilities). Today fights start on contact via `EncounterComponent`'s sphere; the advantage needs a hook into battle start (turn order / opening damage). mobs share one body (V on the Manny/Quinn skeleton), so variety comes from their **gear and class** (the same inventory/loadout system as players) and element tinting, not new models. Record further answers here; write `docs/Design/Enemies.md` when complete.
- **First strike (Crown, 2026-10-26):** the advantage is that **the side with first strike acts first** in the fight (both ways: you strike first, or the enemy catches you from behind).

### D-070 — Display name for the reshaped Silenced
**Status:** ANSWERED · **Raised:** 2026-10-26 (applying D-038) · **Blocks:** — (B-148 keeps the old name until answered)
**Question:** Silenced now seals half your Energy instead of blocking spells. What should the player see it called?
**Context:** The enum's display name is "Silenced (No EP Spend)" (`ESkillEffectType.h:129`), which no longer fits. D-038's notes say to ask Crown.
**Options:** A "Silenced" (keep the word, new tooltip: half your Energy is sealed) / B "Sealed" / C another name.
**Recommendation:** A, because the Darkness cap and the docs already say Silenced; only the tooltip changes.
**Answer (Crown):** **A** (2026-10-26): keep **"Silenced"**; the tooltip says half your Energy is sealed.

### D-071 — Revive spells: what do they do?
**Status:** ANSWERED · **Raised:** 2026-10-26 (applying D-043) · **Blocks:** — (B-150 builds the rest-spot revive without it)
**Question:** D-043 says spells can revive a fallen ally mid-fight, but there is no revive spell effect. How should one work?
**Context:** The old `Revive` skill effect was renamed `LastStand` (survive a killing blow, `ESkillEffectType.h:200-201`). Only Sapphire's `DefyDeath` item effect revives a dead ally (`ItemEffectType.h:86-90`).
**Options:** A a new `Resurrect` skill effect: brings a dead ally back at the effect's value as % of max HP, reusing Sapphire's revive path / B revive stays item-only (Sapphire) / C revive spells only out of combat.
**Recommendation:** A, because D-043 asks for revive spells and Sapphire's path already does the hard part (turn order, death state); the HP % is a per-spell value.
**Answer (Crown):** **A** (2026-10-26): a new **Resurrect** skill effect brings a fallen ally back at the effect's value as a % of max HP, reusing Sapphire's revive path.

### D-072 — Crystal tier limits per character
**Status:** ANSWERED · **Raised:** 2026-10-26 (Crown) · **Blocks:** — · **Changed by D-143 / B-354** (2026-11-04: the bands retire; one S-tier crystal per battle loadout is the only cap. D-143 is recorded on `docs/D-128-136-simplicity-round2`; this branch merges after it)
**Answer (Crown):** (2026-10-26) **Per character**, a cap on how many crystals of each tier band can be equipped at once:
| Tier band | Max equipped per character |
|---|---|
| S | 1 |
| A / B | 2 |
| C / D | 3 |
| E / F | 4 |
**Notes for Claude:**
- Counts **utility crystals** in the character's **item slots**, per crystal (stacks count each one); attachments don't count (D-077). Enforced in loadout validation (`LoadoutComponent::GetValidationErrors` and the saved-loadout check), with a clear message.
- **Bands are combined** (Crown, 2026-10-26: "A or B = 2"): at most 2 crystals of tier A or B together; likewise C or D = 3, E or F = 4.
- The deckbuilder caps S-tier **equipment** at 3 per kind per deck and leaves crystals uncapped (`WoR_TCG_Pivot_Design.md` §8b rule 4); this is this game's own rule.
- Caps as named constants.

### D-073 — One loadout validator: which rule wins where the three disagree?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-028) · **Blocks:** B-028
**Question:** B-028 merges the three loadout validators into one rule set. Where they give different answers today, which answer should the one rule set give?
**Context:** the three are the saved-loadout (editor) check `FSavedLoadout::GetValidationErrors` (`FSavedLoadout.cpp:25`), the pre-fight check `ULoadoutComponent::GetValidationErrors` (`LoadoutComponent.cpp:478`, reports errors), and the pre-fight slot cleaner `CollectInvalidSlotFindings` (`:773`, empties bad slots). None has a test. The main disagreements:
- **Evolution spell cap:** the editor check allows 6 spells on any evolution; the pre-fight checks allow 1–6 by the evolution's tier (F 1 … A/S 6). An F-tier evolution with 3 spells passes in the editor and gets cut in the fight.
- **Broken Darkness:** the editor check uses BD rules when BD spell pools are authored; the pre-fight checks use them when the character *is* BD. A BD character with ordinary spells (or a non-BD character with BD pools) gets opposite verdicts.
- **Spell weight budgets** (24 normal, 48 BD) are checked before a fight only.
- **Resonator budget:** the editor check costs gear from the asset; the pre-fight checks cost the owned instance (its real crystal), and charge 1 for an empty weapon slot where the editor charges 0.
- **Editor-only checks:** a slot typed Weapon/Ring/Evolution with nothing in it; more than 6 abilities on a weapon or stone; item quantity 0–3 and more than 6 items; an empty ring slot. Before a fight these pass silently.
- **Slot-cleaner-only checks:** ability matches weapon type and wield mode; weapon/ring spells need a crystal of a matching element. The pre-fight error check doesn't report these, so slots get cleared with no "validation failed" message.
**Options:** A **one rule set, pre-fight answer wins** where they conflict (tier spell cap, BD-by-character, budgets on, instance costs), plus every check that only one of them has today, so the editor warns about what the fight would cut / B **merge only the two pre-fight checks** (error list + slot cleaner; adds the cleaner's coherence checks to the error list) and leave the editor check as it is / C go through the list one by one.
**Recommendation:** A, because the fight is what the player sees: an editor check that passes a loadout the fight then cuts is the bug the review found. It makes some existing authored loadouts show new editor warnings (e.g. an over-cap evolution); nothing changes in play. The deckbuilder has no loadout validator to borrow from (its decks are card lists).
**Answer (Crown):** **A** (2026-10-26): **one rule set; the fight's answer wins** where the checks disagree, plus every check only one of them has today, so saving a loadout warns about anything the fight would cut. Include the crystal tier limits (D-072).
- **You can't make an invalid loadout** (Crown, 2026-10-26): the same rule set runs **when you equip**, so anything that would break a rule is **refused or dropped** right there (with a short reason), rather than saved and warned about. A loadout that's already invalid (old save, changed rules) has its invalid parts dropped when loaded, with a message saying what was removed.
**Notes for Claude:** _optional_

### D-074 — Combat camera: the open parts
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** — (camera arc)
**Context:** the camera is already designed (`Resources_Design.md` "Combat camera — COMPLETE ARCHITECTURE", 2026-06-25, Expedition 33 model): one camera per character following shared mode rules (Turn: close over-the-shoulder; Action: the skill's Level Sequence; Not your turn: pan out; Defence possibly folded into Action, pending a play-test); viewer perspective follows what you control; centred/wider option and a camera-movement-off toggle. Nothing is built: the old `CombatCameraManager` was deleted (`Gaps/Roadmap.md`).
**Answer (Crown):**
- **(1) Skill cinematics: C** (2026-10-26): **reusable template sequences by skill type** (melee swing, ranged shot, area spell, buff, …) for most skills, and **hand-made sequences for signature moves** (lord skills, bosses, big spells). A skill references a template or its own sequence.
- **(2) Default turn view: B** (2026-10-26): **centred behind the acting character, a bit wider**, so the whole enemy team is visible. Settings offer **A** (close over-the-shoulder, Expedition 33) and **C** (wide tactical side-on). Skill cinematics still give the dramatic shots.
- **(3) When: A, a basic version soon** (2026-10-26): Turn view, pan-out and 2–3 template sequences (melee, ranged, spell) right after the current jobs (B-156, B-157).
**Notes for Claude:** written up in `docs/Design/CombatCamera.md`.

### D-076 — Hub controller: one class for interact and hub menus
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-003) · **Blocks:** B-003 hub part only (the combat HUD cut-over is done)
**Question:** the refactor's `AExplorationPlayerController` (E interacts with the nearest door / merchant / recruit; `OnPossess` makes sure the party exists) was meant to become `BP_HubPlayerController`'s parent. Since then `dev` gave that Blueprint a different C++ parent, `AWoRHubController` (hub modes and the CommonUI menu stack: `SetHubMode`, `PushMenu`/`PopMenu`). Both derive from `APlayerController`. How should they join?
**Context:** reparenting as the review notes say would drop `AWoRHubController`'s hub modes and menu stack. Today the Blueprint still does interact and `EnsureLocalParty` itself (its BeginPlay also adds the input mapping and the party display), so the hub works as before. The trial level's controller is not reparented either.
**Options:** A **fold the interact + party code into `AWoRHubController`** and retire `AExplorationPlayerController` (one hub controller) / B **make `AExplorationPlayerController` derive from `AWoRHubController`** and reparent the Blueprint to it (two layers) / C leave the hub on Blueprint interact for now.
**Recommendation:** A, because one controller owns the hub and nothing else uses `AExplorationPlayerController` yet; it's the simplest working shape. The deckbuilder has no hub controller to borrow from.
**Answer (Crown):** **A, one hub controller** (2026-10-26): fold the interact (E: door / merchant / recruit) and `EnsureLocalParty` code into `AWoRHubController`, retire `AExplorationPlayerController`; nothing changes for the player.
**Notes for Claude:** _optional_

### D-077 — Crystal tier caps: what counts as "a crystal"?
**Changed by D-141 (B-352):** fusions retire, so the fusion part of this counting rule no longer applies (OBSOLETE); crystals and evolutions are what can sit in an element socket.
**Status:** DECIDED (applied in B-155) · **Raised:** 2026-10-26 (B-155) · **Blocks:** — · **Changed by D-143 / B-354** (2026-11-04: the bands retire; one S-tier crystal per battle loadout is the only cap. D-143 is recorded on `docs/D-128-136-simplicity-round2`; this branch merges after it)
**Question:** D-072 caps how many crystals of each tier band a character can have equipped (S 1, A+B 2, C+D 3, E+F 4). A weapon or ring slot can hold more than a plain crystal (CL-30), so which of these count toward the caps, and at what tier?
**Context:** a slot holds one of: a **crystal**; an **augment stone** (stat stone or Ability Stone, weapons only, it has a tier); a **fusion** (two halves with at least one stat stone: stone + crystal, stone + stone, or stone + Ability Stone, CL-32); or an **evolution** (its own tier; the primary-slot evolution gives spells, CL-33). Plain crystals clearly count. The others aren't settled.
**Options:**
- **A** count **crystals and evolutions** (one each, at their tier); a **fusion counts once at its crystal half's tier** if it has one (stone-only fusions don't count); **augment stones don't count**.
- **B** count **plain crystals only**.
- **C** count **every attachment** (crystal, stone, fusion, evolution) at its own tier (a fusion at its higher half).
**Recommendation:** A, because it caps what channels elements and spells (crystals, the crystal half of a fusion, evolutions) and leaves stat stones, which are a different kind of gear, alone. The deckbuilder leaves crystals uncapped, so there's nothing to borrow.
**Answer (Crown):** (2026-10-26) **None of A–C: the caps are for crystals carried as items**, i.e. crystals in the character's **item slots** (thrown/used in a fight, `FCombatLoadout::ItemSlots`), not attachments. Crystals, stones, fusions and evolutions **attached to gear don't count**.
- **Counted per crystal (A):** a stack counts each crystal, so S = 1 means one S-tier utility crystal in total (a slot of 2 S-tier breaks it).
- **Naming:** crystals and stones used as items are called **utility crystals** / **utility stones** (player-facing; code names unchanged).
**Notes for Claude:** update D-072's note (it said "every crystal the character has equipped"); enforce in the one loadout rule set (B-028) on item slots, summing quantities per tier band. Utility stones: they're item-slot entries too, but D-072 named crystals; ask Crown before capping stones.
**Notes for Claude:** _optional_

### D-079 — The hub and the story
**Status:** ANSWERED · **Raised:** 2026-10-26 · **Blocks:** — (hub content, story, NPCs)
**Context:** the hub's function is designed (one hub, Nightreign Roundtable model; service NPCs Blacksmith, Jeweler, Stone Smith, Spiritualist, ability/spell shops: `Resources_Design.md` "SUPERSEDED — collapsed to ONE hub", "Hub NPCs", "Hub/Trial Merchants"). Not designed: the hub's place in the story and how the story unfolds.
**Answer (Crown):**
- **(1) The hub is fixed (A)** (2026-10-26). Progress-as-you-remember (B) shows up in other ways, not by rebuilding the hub.
- **(2) The premise:** the hub is **the Void Realm**. The characters went to a **bar**, passed out after drinking **void-spiked drinks**, and woke up in the Void Realm **with no memories**. **V is their guide.**
- **(3) Who V is** (Crown, 2026-10-26): **V is the Void**: the Void Realm itself, or the **Elemental Lord of Void**. **Void represents any and all concepts**, which is why V can appear as every mob enemy (D-069): the enemies are V taking on concepts.
  - **Hidden from players** (Crown, 2026-10-26): players are **not told** any of this. They have to **figure it out** from lore, dialogue and clues. Treat V's nature as a spoiler: nothing player-facing states it outright.
- **(4) Names** (Crown, 2026-10-26): the playable characters are **not actually lords**: "Elemental Lord" was a working label. Each will have a **real character name and lore** (to come). So there's no second "Void Lord" in the party; V is the Void. Read "lord" in D-032, D-033, D-069, `RunStructure.md` and `Enemies.md` as "the character tied to that element".
- **(5) How recovered memories show (D, all three)** (Crown, 2026-10-26):
  - **Memory journal**: every recovered memory, lore object and logged dialogue, rereadable in the hub.
  - **V reacts**: between runs V has new lines based on what's been remembered; the natural place for clues about who V is.
  - **Character conversations** (the heart of it): talks between characters unlock in the hub as memories return (Expedition 33 camp style); home of the cross-linked lore.
  All three key off the same unlock data as memories and reaction triggers (D-032 parts 4, 9).
- **(6) Hub NPCs: A, V in different forms** (Crown, 2026-10-26): every service NPC (Blacksmith, Jeweler, Stone Smith, Spiritualist, shops) is **V**, with a different outfit or prop per role. A quiet clue to V's nature (part 3). Lost-soul NPCs may come later.
  - So **V's look** (void material + clothing on Manny/Quinn, B-143/B-144) carries the guide, every mob and every hub NPC: Crown calls it **imperative** when the time comes.
- **(7) The opening: B** (Crown, 2026-10-26): the game **opens with waking up in the Void Realm**, no memories, V there. The bar night isn't shown; it's **recovered later as one of the first memories**.
- **(8) The goal is phased by the gate's theme** (Crown, 2026-10-26): the story advances **theme by theme**, following the trial variations (D-032 part 10). First you recover **lost Present memories**, next **memories of the Past**, and so on; what each phase is about depends on the trial theme. How a phase unlocks the next (e.g. enough memories recovered) isn't ruled.
**Notes for Claude:** the data assets keep their names for now (`DA_Character_FireLord` etc., D-058: existing names stay); rename when the real names exist. Player-facing text never says "Lord" for them. Written up in `docs/Design/HubAndStory.md`.

### D-080 — Loadout check in the editor: which spell discount?
**Status:** DECIDED (applied in B-161) · **Raised:** 2026-10-26 (B-028) · **Blocks:** —
**Question:** the fight lowers each spell's weight by a mastery discount from the character's world stats (Mind/Body/Spirit). In the editor there is no character progress. Which discount should the editor check use?
**Context:** `FSavedLoadout::GetValidationErrors` (`FSavedLoadout.cpp`) uses 0, the strictest budget. A Caster loadout that only fits with a high-mastery discount now shows an asset error, though in play the fight would accept it for a trained character (and cut it for a fresh one).
**Options:** A discount 0 (warns about what a fresh character would have cut) / B the biggest discount possible (warns only about what no character could use) / C skip the weight budget in the editor.
**Recommendation:** A, because authored loadouts are what new characters start with, so they should fit with no mastery.
**Answer (Crown):** **D** (2026-10-26, new option): the editor check uses **the authored stats of the character the loadout belongs to** (its authored world Mind/Body/Spirit) to compute the discount; **0 only when no character is attached**. So a high-stat boss can carry what its stats allow, and an under-stat starting character is warned. Players' in-game loadouts already use the live character.
**Notes for Claude:** the editor-side check (`FSavedLoadout::GetValidationErrors`, now in the B-028 rule set) needs the owning `UCharacterData` passed in (or looked up from the `UInventoryData` it sits on); fall back to 0 when absent. **Applied in B-161** (`UCharacterData::GetAuthoredSpellDiscount`).

### D-081 — Equipping: when is a pick refused, and when are other parts dropped?
**Status:** DECIDED (applied in B-159; gear-change drops are B-171) · **Raised:** 2026-10-26 (B-159) · **Blocks:** B-171
**Question:** D-073 says a loadout change that would break a rule is "refused or dropped right there". Which one, when?
**Context:**
- Some changes only add one thing: assign an ability or a spell, equip a weapon or ring. Refusing it is clean.
- Others make parts you already have invalid. Examples: swapping a weapon's crystal leaves its spells the wrong element; a weapon of another type leaves its abilities mismatched; a lower-tier evolution leaves too many spells.
- Today nothing is refused or dropped at equip time. The pre-fight cleaner (`ClearInvalidSlots`) empties bad slots when the fight starts.
- Where the cleaner runs in the code: `LoadoutComponent.cpp` `PrepareForBattle`; the equip paths are in `UInventoryComponent` (`AttachCrystalTo*` / `AttachEvolutionTo*`) and `ULoadoutComponent`.
**Options:**
- **A** refuse a pick that is itself invalid; let a change that breaks other parts go through and drop those parts, with a message naming them ("Fire Bolt removed: needs a Fire crystal").
- **B** refuse anything that would leave the loadout invalid; the player removes the clashing parts first.
- **C** never refuse; always drop what breaks, with a message.
**Recommendation:** A, because swapping gear is the common case and B makes it a chore of manual removals, while C lets a single bad pick (a Spear ability on a Sword) look like it worked. The deckbuilder has no loadout to borrow from (its decks are card lists).
**Answer (Crown):** **A** (2026-10-26): a pick that is itself invalid is **refused** with a reason ("Spear skills need a Spear"); a change that breaks parts you already have **goes through and drops them**, with a message naming each ("Fire Bolt removed: needs a Fire crystal").
**Notes for Claude:** _optional_

### D-082 — Weapon requirements reduce the weapon's output
**Status:** ANSWERED · **Raised:** 2026-10-26 (rules review, CL-40) · **Blocks:** — (B-162)
**Answer (Crown):** (2026-10-26) A weapon's Mind/Body/Spirit requirement is an **efficiency** rule: if you don't meet it, you **don't get the weapon's full output** ("if I don't have the requirements to use Excalibur, I won't get the maximum output from it"). Changes CL-40, which today only uses it for Broken Darkness strain.
**Notes for Claude:**
- Reuse the shipped **requirement-gap curve** (CL-39, per pillar, ±5) on the weapon's **own contribution** (its base damage and stats feeding attacks and abilities used through it), the same way skills use it (D-041). The skill's own requirement still scales the skill; they're two separate parts, so not a double penalty on the same number.
- **To confirm with Crown when building:** whether being *over* the weapon's requirement also gives the curve's bonus (skills do), or the weapon only caps at 100%.
- Fold into the stat-maths plan (B-146). Broken Darkness strain keeps using the weapon requirement as today.

### D-083 — A skill's source breaks mid-fight
**Status:** DECIDED (applied in B-163) · **Raised:** 2026-10-26 (rules review, page 01 gap) · **Blocks:** —
**Answer (Crown):** (2026-10-26)
- **A:** a skill whose source breaks **stays in the menu, greyed out**, with the reason ("Source broken"), as in the deckbuilder; it can't be used.
- **Broken crystal on a ring:** the ring is limited to **F-tier spells**; its higher-tier spells grey out.
- **Broken crystal on a weapon:** **no infusing** and **no elemental abilities** through that weapon; physical abilities and plain attacks still work.
**Notes for Claude:** today a broken attachment stays slotted and gives no spells (`AttachedItem.CanProvideSpells()`, `FCombatCapabilities.cpp`; `CrystalWear.md`). Change the menu to grey rather than hide, apply the F-tier allowance for rings, and block infusion / elemental abilities on weapons. Tests for each.
- **Crown, 2026-10-26 (clarified):** the F-tier allowance is only so the player can keep fighting. Once the fight ends, the broken crystal is **lost** (it leaves the ring), as built in `CrystalBreak` (`docs/Rules/05-economy-and-runs.md` ER-35). It still **pays out essence** like a dismantle (Crown, 2026-10-26: keep).

### Q-031 — What is "the ApplyDamage fallback" B-031 should delete?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-031) · **Blocks:** B-167
**Question:** the architecture review says "delete the `SubmitAction` sync router and the `ApplyDamage` fallback" with no detail. Which code is meant?
**Context:**
- `ApplyDamage` (`ActionExecutor.cpp` ~3085) is still called from four places. The likely "fallbacks" are the direct-damage paths that skip the defence window:
  - spells not yet converted to per-hit windows (AOE ~3635, Instant ~3740)
  - the "no DefenseSystem" branches (~1701 melee, ~3640 AOE, ~4011 projectile), which can't happen in a real game (it is always there)
- The "no DamageCalculator: deal at least 1" branches in `ApplyDamage`/`ApplyHit` are a third candidate.
- B-032 later merges `ApplyHit` and `ApplyDamage` anyway.
**Options:**
- **A** delete only the "subsystem missing" branches (no DefenseSystem / no DamageCalculator): dead in a real game, no content check needed.
- **B** also delete the unconverted-spell paths: needs an editor check that every spell asset is converted first (CC+UE).
- **C** leave all of it to B-032's merge.
**Recommendation:** A now, because it is dead code that hides setup errors (log an error instead), and leave the unconverted-spell paths to B-032, which has to touch them anyway.
**Answer (Crown):** **A** (2026-10-26): delete only the 'subsystem missing' fallbacks now (log an error instead); the unconverted-spell paths wait for B-032.
**Notes for Claude:** Applied in B-167 (refactor/B-167-remove-subsystem-fallbacks).

### Q-155 — Auto-equip and the utility crystal caps
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-155) · **Blocks:** — (B-155 shipped the check; this is the gap)
**Question:** auto-equip tops each item slot up to 3 crystals at the start of a fight, after the loadout check. Should it stop at the tier cap?
**Context:** `PrepareForBattle` (`LoadoutComponent.cpp` ~1460) checks and cleans the loadout, then `FCombatLoadout::ApplyAutoEquip` (`FCombatLoadout.cpp` ~609) refills every slot to `MAX_QUANTITY_PER_ITEM_SLOT` (3) from the inventory. So a loadout with 1 S-tier crystal passes the check and enters the fight with 3, unreported.
**Options:**
- **A** auto-equip stops at the band cap: it refills only as far as S 1 / A+B 2 / C+D 3 / E+F 4 allow (lowest slot first).
- **B** auto-equip refills as today, then the excess is dropped back to the inventory with a message.
- **C** auto-equip is exempt (it is a convenience; the cap is only for what you pick).
**Recommendation:** A, because the cap is a per-character rule (D-072) and refilling past it would undo it every fight; A never takes crystals out of the inventory that would then be handed straight back.
**Answer (Crown):** (2026-10-26) **Auto-refill happens only at rest spots**, not at the start of every fight; and it stops at the tier caps (A). Move `ApplyAutoEquip` out of `PrepareForBattle` to the rest-spot service; in fights you use what you carry.
**Notes for Claude:** _optional_

### D-084 — What a Perfect defense does (Block and Parry merged into Guard)
**Status:** DECIDED (applied in B-168) · **Raised:** 2026-10-26 (rules review, page 02 gap) · **Blocks:** —
**Answer (Crown):** (2026-10-26, revised the same day)
- **Block and Parry merge into one button, Guard** (Expedition 33 style). **Two defense buttons: Guard and Dodge.**
  - **Guard, normal timing:** a block, taking 50% (`BlockReduction`).
  - **Guard, Perfect timing** (ED-37 window): **a parry**: **takes less** (placeholder 25%, tune). **No built-in reflect** (revised by D-087): reflecting, healing etc. come from **effects attached to "on Perfect Guard"**.
  - **Dodge:** unchanged: takes nothing, no status buildup.
- "On perfect" triggers still fire, and Broken Darkness absorption still doubles on a Perfect (its block/parry absorption rates map to Guard / Perfect Guard).
- Counter-attacks (Expedition 33) can come later through "on perfect" gear effects.
**Notes for Claude:**
- The deckbuilder already calls its block "Guard" (`WoR_TCG_Pivot_Design.md`, "Block renamed Guard, 2026-10-09"). Player-facing "Guard"; code names can stay until touched.
- Input: one Guard action replaces the separate Block and Parry inputs (unique action names, D-063). Per-skill defense difficulty (ED-36) and allowed defenses (ED-38) collapse Block/Parry into Guard.
- Status through a defended hit (ED-34): Guard 50%, Perfect Guard 30%, Dodge 0% (today's Block / Parry / Dodge values).
- The menu's Defend action (D-050) is a separate turn action, unchanged.

### D-085 — Luck dodge
**Status:** DECIDED (applied in B-169) · **Raised:** 2026-10-26 (rules review, page 02 gap) · **Blocks:** —
**Answer (Crown):** **A, capped at 15%** (2026-10-26): Luck gives a chance to **automatically dodge** a hit, up to **15%** (lowered from the unused `LUCK_DODGE_MAX` 25%).
**Notes for Claude:** roll only when the hit would otherwise land (no successful Guard or Dodge press), so timing still matters most; use the per-battle random stream (B-010) so fights replay. Scale with Luck up to the 15% cap (curve `// TODO: tune`). Show it as a "Lucky dodge!" pop-up. Test with a fixed seed.

### D-086 — Ignore Defense: an amount, not all-or-nothing
**Status:** ANSWERED · **Raised:** 2026-10-26 (rules review, page 02 gap) · **Blocks:** —
**Answer (Crown):** **B** (2026-10-26): Ignore Defense becomes **an amount set per skill** (e.g. "ignores 30% of Defense"; 100% = today's full ignore), like the deckbuilder's Ignore Defense N.
**Notes for Claude:** **no separate job:** build it inside the GAS damage calculation (stat maths plan B-146 → B-041/B-042), not in today's `DamageCalculator`. Existing all-or-nothing skills map to 100%.

### D-087 — Reflection is an effect, not part of Guard
**Status:** DECIDED (applied in B-168) · **Raised:** 2026-10-26 (rules review, page 02 gap) · **Blocks:** —
**Answer (Crown):** (2026-10-26)
- **Guard and Perfect Guard only reduce damage.** Nothing is reflected by default.
- **Reflection is an effect you attach** to things (gear, skills, buffs), triggered e.g. **"on Perfect Guard: reflect damage"**; other on-Guard effects work the same way ("on Perfect Guard: heal", …).
- **Reflected damage is pure (B):** it hits for exactly the reflected amount, with no Defense, resistance or crit.
**Notes for Claude:**
- Already in code: `DamageReflect` / `ReflectPhysicalDamage` / `ReflectSpellDamage` effects (`ESkillEffectType.h:162-164`) and on-defense triggers `OnBlock`/`OnParry`/`OnPerfectBlock`/`OnPerfectParry`/`OnPerfectDodge` (`ESkillTrigger.h`). With Guard (D-084): add `OnGuard` / `OnPerfectGuard` **at the end** of the enum (append-only) and map the old Block/Parry triggers onto them (Block → Guard; Perfect Block, Parry, Perfect Parry → Perfect Guard); retire the old members with a comment.
- Remove the built-in `ParryReflect` from the Guard path; reflected damage skips Defense, resistance and crit.
- Fold into B-168 (Guard).

### Q-159 — Do dropped utility crystals go back to the inventory?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-159) · **Blocks:** — (B-159 shipped without returning them)
**Question:** when a loadout's item slots are trimmed (over a tier cap, a quantity above 3, a duplicate crystal type), do the removed crystals return to the character's crystal inventory?
**Context:** today they just vanish from the slot (`ULoadoutComponent::DropInvalidParts`, the existing duplicate-type rule did the same). Crystals a fight's auto-equip put in a slot were taken out of the inventory (`FCombatLoadout::ApplyAutoEquip`), so dropping them loses them. Crystals in an authored loadout were never taken out of the inventory.
**Options:**
- **A** always return them to the inventory.
- **B** never (today's behaviour).
- **C** return only crystals that came out of the inventory (needs the slot to remember where its crystals came from).
**Recommendation:** A, because losing crystals to a rule the player didn't break on purpose feels like a bug, and authored loadouts are a dev-time case where an extra crystal in the inventory is harmless.
**Answer (Crown):** **A** (2026-10-26): utility crystals **removed by a rule** (over a cap, invalid loadout, duplicate type) are not destroyed, so they **return to the inventory, or storage if it's full** (D-097). Separately: crystals **destroyed** through use or wear are **lost**, as today, **except evolutions**, which count as equipment and are never lost that way.
**Notes for Claude:** Applied in fix/Q-159-return-dropped-crystals: `DropInvalidParts` returns dropped utility crystals to the inventory (storage when full waits for D-097: logged as lost for now). Evolutions: a broken one is no longer dismantled at the end of a fight (`CrystalBreak`) or when removal wear breaks it (`InventoryComponent`); it stays, broken, until repaired. Follow-up: Q-159c.

### Q-159c — Where a broken evolution goes
**Status:** DECIDED · **Raised:** 2026-10-26 (Q-159 follow-up) · **Blocks:** — (shipped with A)
**Question:** Q-159 says evolutions are never lost to wear. Before, a broken evolution was dismantled for essence at the end of a fight (including a primary-slot one such as Broken Darkness's) and when removal wear broke it. What happens to it now?
**Context:** shipped: it stays where it is (on the weapon, ring or primary slot), broken, with its spells greyed out (D-083; a broken primary evolution greys its Breakthrough spells). One removed by wear goes to the inventory at 0 durability. **Nothing repairs an evolution today**: the between-fight +10 repair covers gems only (`ApplyBetweenCombatRepair`), and paid repair is B-178 (blocked on B-090). So until then a broken evolution stays broken for good; for Broken Darkness that means no Breakthrough spells. Before Q-159 it was dismantled for essence instead.
**Options:**
- **A** stays where it is, broken, until repaired (shipped).
- **B** goes back to the inventory, broken, freeing the slot.
- **C** as A, but a `BDBreakable` evolution worn out by Broken Darkness is still destroyed (a BD mechanic).
**Recommendation:** A, and let the between-fight repair (+10) cover evolutions too, so a broken one comes back (otherwise it waits for B-178). Gear doesn't vanish and the player gets it working again.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** applied (fix/Q-159c-repair-evolutions): A, plus the between-fight +10 repair covers evolutions, attached and primary slot, broken included (`CrystalBreak::RepairOn`, `ULoadoutComponent::RepairActivePrimaryEvolution`). Paid repair stays B-178.

### Q-159b — Which parts go when a loadout is over a cap?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-159) · **Blocks:** — (B-159 shipped with A)
**Question:** when a loadout has too many abilities, or too many utility crystals of a tier band, which ones are dropped?
**Context:** today the last ones go: abilities after the cap (`ULoadoutComponent::DropInvalidParts`), and the later item slots in the band lose crystals first (`FLoadoutRules::TrimUtilityCrystalsToTierCaps`). The message names what went. Related, also shipped without a ruling: a pick that repeats a part already assigned (the same ability, weapon spell, ring spell or innate spell twice) is refused.
**Options:**
- **A** drop the last ones (today).
- **B** drop the lowest-tier / cheapest first.
- **C** don't drop: refuse the load and ask the player to pick (needs the loadout screen).
**Recommendation:** A, because it is predictable and the player only meets it with an old save or a changed cap; the message tells them what went.
**Answer (Crown):** **A** (2026-10-26): drop the last ones in the list, as built, with the message naming what went.
**Notes for Claude:** A as built (B-159); nothing to change.

### D-090 — A full status bar is a one-turn "status break"
**Status:** ANSWERED · **Raised:** 2026-10-26 (rules review, page 03) · **Blocks:** —
**Answer (Crown):** (2026-10-26) A full status bar's effect lasts **one** of the holder's turns, not two: a short, sharp **status break**. Applies to **every** cap (all elements, Ice, physical Slash/Pierce/Impact, Void, Broken Darkness's EP drain).
**Changes:** D-030's "2 turns" → **1** (`STATUS_CAP_TURNS = 1`); D-038 Silenced seals EP for 1 turn; **Wind delays the target's turn by one** (pushed one place back in the turn order; D-014, the D-088 pip idea dropped). **Water's break slows Action Speed and Spell Speed** for 1 turn (replacing "lowers healing", D-030); **Ice's break does the same and also deals damage** ("a heavier Water"; damage size a named %, tune). Slower abilities and spells also widen the defender's timing window against them (ED-35) (Crown, 2026-10-26). The holder-turn counting (D-030, D-051) is unchanged. How *big* each break is stays a tuning question (rules page 03 gaps).
**Notes for Claude:** player-facing word for a full bar's effect: "break" (e.g. "Burn break") is Crown's direction; confirm exact wording when the UI text is written.

### Q-161 — An inventory asset validated on its own: which character's discount?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-161) · **Blocks:** — (B-161 shipped with A)
**Question:** validating a `UInventoryData` asset by itself (not through its character) still weighs spells with no discount, so a high-stat boss's inventory shows as **Invalid** while the boss itself validates clean. What should the inventory on its own use?
**Context:** one inventory asset can be used by several characters. D-080's notes suggested looking the owner up from the inventory; with several owners there is no single answer.
**Options:**
- **A** discount 0 on its own, as today (the character's Validate is the real check).
- **B** look up every character that uses it and pass if any of them can carry it.
- **C** the same lookup, but the strictest of them (fail if any can't).
- **D** on its own, report the budget as a warning instead of an error.
**Recommendation:** D, because it keeps the strict number visible without marking a valid boss inventory as broken, and needs no asset-registry lookup.
**Answer (Crown):** **D** (2026-10-26): an inventory asset validated on its own reports the spell budget as a **warning**, not an error; the character's own validation (with its authored stats, D-080) stays the real check.
**Notes for Claude:** Applied in fix/Q-161-inventory-budget-warning: `UInventoryData::GetStandaloneValidation` / `IsDataValid`.

### D-091 — Fleeing a fight
**Status:** DECIDED (applied in B-176) · **Raised:** 2026-10-26 (rules review, page 04 gap) · **Blocks:** —
**Answer (Crown):** **B** (2026-10-26): you **can flee normal fights**, **not mini-bosses or bosses**. Fleeing **costs something**.
**Notes for Claude:**
- The cost isn't set: propose **losing a share of the run's Gold** (named constant, e.g. 10%, `// TODO: tune`) and confirm with Crown when building.
- After fleeing, the enemy team stays on the map (not beaten) and you're placed back in the trial; your party keeps its HP/EP.
- Stunned characters can't flee (D-023). A fight ending by flee mid-action follows D-075 (no infusion HP cost).
- Today `Flee` is an action type that isn't offered and does nothing (ET-21).

### Q-163 — Can you infuse through a ring whose crystal broke?
**Status:** DECIDED (applied in fix/Q-163-broken-ring-infusion) · **Raised:** 2026-10-26 (B-163) · **Blocks:** — (B-163 shipped with A)
**Question:** D-083 keeps a broken ring's F-tier spells usable and says nothing about infusing. Is the ring still offered as an infusion source (for attacks, abilities and spells) once its crystal is broken?
**Context:** today it is (`UActionExecutor::GetAvailableInfusionSources` offers the active / primary ring whenever one is equipped). A broken **weapon** crystal is not offered (D-083: no infusing). B-163 also read D-083's "no elemental abilities" as "no ability infused through that weapon's crystal", since abilities have no element of their own.
**Options:**
- **A** still offered (today).
- **B** not offered, like a broken weapon crystal.
- **C** offered only for the F-tier spells the broken ring still casts.
**Recommendation:** B, because it matches the weapon rule (a broken crystal gives no element to push), and the F-tier allowance is about casting the ring's own spells.
**Answer (Crown):** **B** (2026-10-26): a ring whose crystal broke is **not** an infusion source (no element to push), matching the weapon rule; its own F-tier spells still cast.
**Notes for Claude:** Applied: `GetAvailableInfusionSources` drops a broken ring; the AI and the menu follow it (the menu pins the spell's charge at 0). Two follow-ups raised as Q-163b.

### Q-163b — A broken ring's F-tier spells: infused through Innate, and their Generic element
**Status:** DECIDED · **Raised:** 2026-10-26 (Q-163 follow-up) · **Blocks:** — (Q-163 shipped with B)
**Question:** Once a ring's crystal breaks, may its F-tier spells still be infused another way, and what element does a Generic (inherit) spell from it take?
**Context:** a broken ring offers no spells (`FRingInventoryEntry::GetSpells`), so `ResolveSpellSource` no longer finds its F-tier spells on the ring and treats them as **Innate**. For a Resonator or a Generic that means no infusion at all (they have no Innate source). For a **Caster** with a ring in the primary slot it means the spell can be infused through the Caster's **Innate** element. Separately, `GetElementForSourceOption` still returns the broken ring's element for a Generic spell that inherits its element.
**Options:**
- **A** keep it: a Caster may infuse a broken ring's F-tier spell with their own element; a Generic spell keeps the ring's element.
- **B** a broken ring's spells can't be infused at all (any source), and a Generic spell from it is non-elemental (None).
**Recommendation:** B. A broken crystal gives no element (Q-163), so its spells cast plain; it also keeps the spell's origin honest (it still comes from the ring).
**Answer (Crown):** **B, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it. **Confirmed by Crown in chat (2026-10-26).**
**Notes for Claude:** Applied in fix/Q-163b-broken-ring-spells-plain (`ULoadoutComponent::IsSpellFromBrokenRing`).

### D-092 — Shields, Wards and Barriers: the deckbuilder's absorb system
**Status:** ANSWERED · **Raised:** 2026-10-26 (rules review, page 04 gap) · **Blocks:** —
**Answer (Crown):** (2026-10-26) Use **the deckbuilder's Shield, Ward and Barrier**, **including its pooling system**.
**Notes for Claude:**
- Source: `wor-deckbuilder/docs/reference/04-effects.md` ("the absorbing family", the Shield / Ward / Barrier verbs and their fields) and its charge **Pool** mode (`ChargeMode.Pool`, Pivot §8 item 184). Port the rules as written there, translating names to this codebase; where the 3D game needs something the card game doesn't have (real-time defense order, element damage types D-037), raise a `Q-<job>`.
- Order with Guard/Dodge (D-084): proposed, the hit is reduced by Guard first, then absorbed; confirm in the job.
- Build inside the GAS effects work (B-044 review → B-042), not on today's `SkillEffectManager`.

### D-093 — Wear and repair are run-only
**Status:** ANSWERED · **Raised:** 2026-10-26 (rules review, page 05) · **Blocks:** —
**Answer (Crown):** (2026-10-26)
- **Wear, breaking and repair happen within a run.** Durability carries between fights in a run (D-013 note).
- **Outside a run it resets:** when a run ends, every item's wear is restored. No repair is needed in the hub.
- **Repair cost: A**, in a run it costs **Gold, scaled by the item's tier** (at rest spots and vendors, D-047).
**Notes for Claude:** today wear lives on the item instances (`CrystalWear.md`); reset it at run end alongside the other run state (B-090). Hub repair (the Spiritualist) is then not needed; keep the Spiritualist's other services. Price curve named constants, `// TODO: tune`.

### Q-174 — Which skills count as "support" for no status buildup?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-174) · **Blocks:** — (B-174 shipped with A)
**Question:** the rules review ruled that heals, buffs and support skills never build status. Which skills does that cover, and does it also stop an effect that adds buildup on purpose?
**Context:** B-174 counts a skill as support when it is a Restoration or Enhancement spell (even one that also deals damage), or any skill with no damage and at least one buff or heal effect (even if it also debuffs enemies). Only the skill's authored `StatusBuildup` is zeroed; an authored `StatusIncrease` effect on a support skill still adds buildup (`SkillEffectManager.cpp:1621-1631`).
**Options:**
- **A** as built: school (Restoration / Enhancement) or no damage + a buff/heal effect; `StatusIncrease` effects still work.
- **B** like A, but a damaging Restoration / Enhancement spell keeps its buildup.
- **C** like A, and `StatusIncrease` effects on a support skill are ignored too.
**Recommendation:** A, because a `StatusIncrease` effect is a deliberate design choice, and a damage-dealing heal is rare enough to tune by moving it to another school.
**Answer (Crown):** **A** (2026-10-26), as built: support = Restoration/Enhancement school, or no damage + a buff/heal effect; deliberate StatusIncrease effects still apply.
**Notes for Claude:** _optional_

### D-094 — Upgrade materials in a run; "Reality essence" becomes "Unknown essence"
**Status:** ANSWERED · **Raised:** 2026-10-26 (rules review, page 05 gap) · **Blocks:** — (B-073)
**Answer (Crown):** (2026-10-26)
- **B: all three upgrade materials drop in runs**: Gear Essence, Skill Essence and the upgrade co-cost essence, **small amounts from every fight**, **bigger amounts from mini-bosses, bosses and chests**. Tallied and **paid at run end** (D-006). Typed essences (element / pillar / ability) still come only from dismantling. **Dismantling in a run stays instant** (Crown, 2026-10-26), so a drop can be dismantled to fund an upgrade on the spot; it isn't tallied.
- **Rename:** "Reality essence" (the half-cost on every upgrade, `Resources_Design.md` §5.3) is now **"Unknown essence"**.
**Notes for Claude:**
- Player-facing name now; code identifiers keep their names until a rename job (enums append-only: add, don't renumber).
- **Correction (checked 2026-10-26):** it's **one wallet**, `EEssenceType::Reality`: the upgrade half-cost (`EconomyService.cpp:1040-1058`), the spell-purchase half-cost (`:644`), and the Reality element's essence / wildcard. The rename applies to that wallet (player-facing).
- Amounts by zone/difficulty: named constants, `// TODO: tune`. Fold into B-073 (rewards).

### Q-175 — Does a bonus turn get its own free switch?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-175) · **Blocks:** — (B-175 shipped with A)
**Question:** ET-19 allows one free weapon or ring switch per turn. Does a bonus turn (ET-15, a real extra turn) give a fresh switch, or does it share the switch of the turn it came from?
**Context:** B-175 resets the switch in `ACombatOrchestrator::ProceedWithTurnStart`, which runs for normal and bonus turns (not Execution turns).
**Options:**
- **A** a bonus turn gets its own switch (as built).
- **B** a bonus turn shares the switch of the turn that earned it.
**Recommendation:** A, because ET-15 makes a bonus turn a real extra turn, and the rule exists to stop endless re-equipping inside one turn, which A still prevents.
**Answer (Crown):** **A** (2026-10-26): a bonus turn gets its own free switch, as built.
**Notes for Claude:** _optional_

### D-095 — The Reality element is "Unknown" to players
**Status:** ANSWERED · **Raised:** 2026-10-26 (Crown, rules review) · **Blocks:** —
**Answer (Crown):** (2026-10-26) **Anything named Reality is shown to the player as "Unknown"**: the element is the **Unknown element**, its essence is **Unknown (element) essence** (one wallet: upgrades, spell purchases, Reality items; D-094 A), and a character or enemy of that element shows its element as **"Unknown"**.
**Notes for Claude:**
- Player-facing text only: code keeps `Reality` (`ESpellElement::Reality`, `EEssenceType::Reality`; enums append-only, D-058). Put the word in the shared game-words `LOCTEXT` table (D-062) so every screen says "Unknown".
- Colour stays indigo (D-024 note). Docs and code comments may keep saying Reality.
- Fits the story's "figure it out" theme (D-079); don't explain what Unknown is in player-facing text.

### D-096 — Changing rows in combat
**Status:** DECIDED (applied in B-180) · **Raised:** 2026-10-26 (rules review, page 06 gap) · **Blocks:** —
**Answer (Crown):** **A** (2026-10-26):
- **Move row:** a character can step one row forward or back on their turn, **free, once per turn** (like weapon switching), into an empty cell or swapping with an ally there.
- **Push / pull skills:** skills (and effects) can push or pull an enemy between rows (e.g. a shield bash knocks them back).
**Notes for Claude:** the grid already supports one-row moves and swaps (PA-32, `CombatGridSubsystem`); add the menu option (placeholder UI) and a push/pull skill effect type (appended). Row bonuses (PA-30) apply from the new row immediately. Tests for move, swap, refused-when-blocked and push/pull.

### Q-176 — What does fleeing cost?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-176) · **Blocks:** — (B-176 shipped with A)
**Question:** D-091 says fleeing costs something and asked to confirm the cost when building. What should it be?
**Context:** B-176 takes a share of each fleeing party member's Gold (`FleeRules::GOLD_LOSS_SHARE`, rounded down, so a small purse can lose nothing). Gold sits on each battle pawn's wallet today and doesn't yet carry across the battle swap (B-090), so in play the cost only shows once run Gold persists. Also as built: the cost comes from each member's own wallet (there is no shared party purse yet); a purse under 10 Gold loses nothing; any party member who isn't stunned can flee for the whole party. Technical note: the encounter's rank reaches the battle stage through a new `PendingRank` on `UTrialRunSubsystem`, next to `PendingDifficulty` (transport across the level swap, an accepted exception to D-064; it moves with `PendingDifficulty` for co-op, D-065).
**Options:**
- **A** 10% of each member's Gold (as built).
- **B** a different share (say which).
- **C** a flat amount, or something other than Gold (e.g. HP, or taking a hit while escaping).
**Recommendation:** A, because it is simple, scales with the run, and can be tuned later through the one constant.
**Answer (Crown):** **A** (2026-10-26): fleeing costs 10% of each member's Gold, as built (one tunable constant).
**Notes for Claude:** _optional_

### Q-177 — A merge whose change does not fit
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-177) · **Blocks:** — (B-177 shipped with A)
**Question:** A merge now gives back its overshoot (ER-28). What happens when the change can't fit in your crystals?
**Context:** Each tier holds at most 20 crystals, shared by every gem type (stones have their own 20). The change can land on a tier the merge did not spend from: 3 F + 2 D for a C gives back one E and one F. If your E tier is already full (say, of Sapphires), the E has nowhere to go. As built, the whole merge is refused and everything is refunded, with a warning in the Output Log.
**Options:**
- **A** refuse the whole merge and refund it (as built).
- **B** do the merge and drop the change that doesn't fit.
- **C** do the merge and give the change in smaller crystals that do fit, dropping only what still cannot.
**Recommendation:** A, because nothing is ever lost silently and the player can make room and try again.
**Answer (Crown):** (2026-10-26) **Moot once D-097 lands:** a merge's change goes to the inventory if there's room, otherwise to **unlimited storage**, so a merge is never refused for lack of space. Until D-097 is built, keep A (refuse and refund).
**Notes for Claude:** _optional_

### Q-179 — What a trial vendor rolls from
**Status:** DECIDED (A as built in B-179; C later) · **Raised:** 2026-10-26 (B-179) · **Blocks:** — (B-179 shipped with A)
**Question:** Trial vendors now roll a random stock each run. What do they roll from, how much do they show, and does their stock run out?
**Context:** The rule says the stock comes from the trial's or zone's item pool, but no trial or zone has an item pool yet. As built: a vendor in a trial shows 8 lines picked at random from its own authored list (the same list the home shop sells), rolled once per run and the same all run. Each vendor rolls its own (keyed by its asset path), shown in the order they are authored, the same on every visit during the run. Bought items still never run out (ER-20). In a trial the shop still charges Prisms, because Gold isn't wired to shops yet (B-073).
**Options:**
- **A** roll 8 lines from the merchant's own list; stock never runs out (as built).
- **B** as A, but each line can be bought only once (or a set number of times) per run.
- **C** give each trial (`UTrialData`) its own item pool to roll from, and say how many lines to show.
**Recommendation:** A for now, because it needs no new content; C once trials have their own loot, which is when B is worth deciding.
**Answer (Crown):** **A for now** (2026-10-26): 8 lines rolled from the merchant's own list, unlimited stock, as built. Later (C): each trial gets its own item pool once trials have their own loot; buy limits (B) decided then.
**Notes for Claude:** _optional_

### Q-180 — Row moves: the open details
**Status:** DECIDED · **Raised:** 2026-10-26 (B-180) · **Blocks:** — (B-180 shipped with A)
**Question:** D-096's row moves are in. A few details had no ruling. Are these right?
**Context:** As built (option A):
- A **push or pull into a taken cell** does nothing (it doesn't swap the two).
- Push and pull are **neither a buff nor a debuff**: status immunity, Cleanse and the AI's debuff scoring ignore them, and there is no resist roll or boss/size immunity.
- A **fallen ally** stays on the grid and **blocks** their cell: you can't step into it or swap with them.
- A **bonus turn** (Extra Action) also brings back the free step.
- The step is instant: the character jumps to the new cell, with no animation or camera move.
- The deckbuilder has no rule to borrow here (it is one-on-one, with no rows).
**Options:**
- **A** keep all of the above (as built).
- **B** change some (say which): e.g. a push into an ally swaps them, push is a debuff that Cleanse and immunity can stop, bosses resist it, a fallen ally's cell is free.
**Recommendation:** A for now, because it is the simplest; bosses resisting a push is the likeliest change once bosses exist.
**Answer (Crown):** **A** (2026-10-26), with one rule made explicit: **movement is only forwards and backwards (between rows), never sideways** (no column change), for stepping and push/pull. **Swapping places with an ally only happens outside battle** (formation, at rest spots or the hub, D-042); in battle you can only step forward or back into an empty cell (Crown, 2026-10-26). Everything else as built: a push into a taken cell does nothing; push/pull aren't buffs/debuffs (bosses resisting can come later); a fallen ally blocks their cell; a bonus turn gives another free step; the step is instant for now.
**Notes for Claude:** Applied in fix/Q-180-no-swap-in-battle: a step into a taken cell is refused (`GetRowMoveRefusedReason`), no swap; moves were already row-only.

### Q-168 — Guard: the open details
**Status:** DECIDED · **Raised:** 2026-10-26 (B-168) · **Blocks:** — (B-168 shipped with A)
**Question:** Guard is in (D-084 / D-087). These details had no ruling. Are they right?
**Context:** As built (option A):
- **Perfect Guard takes 25%** of the hit (`PerfectGuardReduction` 0.75, a placeholder to tune).
- **Interruptable hits** (a spell's choke point) are stopped by a **Perfect Guard or a Dodge**. Before, a parry of any timing or a dodge stopped them; now a normal-timing Guard doesn't, and a perfect block does.
- **Timing difficulty:** a Guard is judged on the skill's **Block** difficulty; a Parry difficulty already set on a skill is ignored.
- **Broken Darkness:** a Guard absorbs at the block rate (5%), a Perfect Guard at the parry rate (10%) and that still doubles on Perfect, so 20%.
- **Reflect amount:** a reflect effect sends back its % of the damage the target actually took (after the Guard and the target's Defense), landing as pure damage.
- **Reflect lifetime:** an "on Perfect Guard: reflect" effect grants a timed Reflect buff, so it also reflects later hits until it runs out, not just that one hit.
- **Animation:** every Guard plays the block animation; the parry animation is no longer used.
- **Input:** the Parry key still works and is also a Guard press, until its key is removed from the combat input mapping in the editor (that asset needs the editor).
- The deckbuilder has no real-time defense, so there is no rule to borrow.
**Options:**
- **A** keep all of the above (as built).
- **B** change some (say which): e.g. a different Perfect Guard share; any Guard stops an interruptable hit; a Perfect Guard plays the parry animation; reflect is one hit only; Broken Darkness does not double twice.
**Recommendation:** A, except the animation: a Perfect Guard should probably play the parry animation (needs the press to know it is perfect, a small follow-up).
**Answer (Crown):** (2026-10-26, detail by detail)
- **Perfect Guard takes 0%** (B, like Expedition 33's parry); normal Guard stays 50%. Change `PerfectGuardReduction` to 1.0.
- **Interruptible (choke) hits:** stopped by a Perfect Guard or a Dodge, not a normal Guard (A, as built). **Changed by D-161 (Crown, 2026-11-04):** a Perfect Guard or a **Perfect** Dodge only; built in B-367. **Corrected by Crown (2026-11-05):** a **Perfect Guard only**; a Dodge of any timing does not stop one; built in B-367b.
- **Approved by the reference-backed default (Crown, 2026-10-26: 'just go with them'):** Broken Darkness absorbs 5% on Guard / 20% on Perfect Guard (Expedition 33: +1 AP per parry); reflect effects send back their % of damage actually taken, as pure damage, as a timed buff (FF/Persona style); **Perfect Guard plays the parry animation**, normal Guard the block animation (Expedition 33 / Sekiro; small follow-up); the old Parry key works as Guard until removed in the editor.

**Notes for Claude:** Applied in fix/Q-168-perfect-guard-zero: `PerfectGuardReduction` 1.0. The parry animation on a Perfect Guard is B-182 (the animation plays at the press, before Perfect is known). The rest was as built. An "On Perfect Guard: reflect" is a timed buff, so it pays out on later hits that land.

### Q-168b — Status buildup through a Perfect Guard
**Status:** DECIDED (approved by the reference-backed default, 2026-10-26; Crown may change it) · **Raised:** 2026-10-26 (Q-168 review) · **Blocks:** —
**Question:** a Perfect Guard now takes no damage (Q-168). Does 30% of the hit's status buildup still land, as before?
**Options:**
- **A** 0%: a Perfect Guard negates the hit outright.
- **B** keep 30%.
**Recommendation:** A. Expedition 33's perfect parry cancels the hit and its effects entirely, one of its most praised mechanics; a hit that does no damage but still poisons feels wrong.
**Answer (Crown):** _A, approved by the reference-backed default; reply to change._
**Notes for Claude:** Applied in fix/Q-168-perfect-guard-zero (`PARRY_BUILDUP_MULTIPLIER` 0).

### Q-169 — Luck dodge: the open details
**Status:** DECIDED · **Raised:** 2026-10-26 (B-169) · **Blocks:** — (B-169 shipped with A)
**Question:** D-085's Luck dodge is in. A few details had no ruling. Are these right?
**Context:** As built (option A):
- **Curve:** the chance is Luck x 15%, reaching 15% at full Luck investment. Gear Luck past that adds nothing to dodging (it still lifts crits and crystal-wear skips).
- A lucky dodge **counts as a Dodge** for everything: no damage, no status, and it fires On Dodge triggers (and Broken Darkness treats it as a dodge, so absorbs nothing).
- It is rolled **per impact**, so a multi-hit attack can be partly lucky-dodged.
- It rolls for **everyone with Luck**, enemies included.
- As a Dodge it also **stops an interruptable (choke) hit**, and it applies to **AoE hits** too (AoE has no timed dodge).
- **Not rolled** for hits that skip the per-impact defense step: multi-entry spells, asset multi-hit spells, and abilities with no Impact notifies (their lumped hit). Adding it there is a small follow-up if wanted.
- The "Lucky dodge!" pop-up is a **placeholder** on-screen message (plus an Output Log line) until the combat HUD has floating text.
**Options:**
- **A** keep all of the above (as built).
- **B** change some (say which): e.g. gear can push the chance up to the 15% cap (the cap reached at the gear ceiling instead of full stat), a lucky dodge does not fire On Dodge or stop a choke hit, roll it for the lumped hits too, no lucky dodge against AoE, one roll per attack instead of per impact, enemies do not luck-dodge.
**Recommendation:** A. It is the simplest reading of D-085. The deckbuilder has no Luck dodge to borrow from.
**Answer (Crown):** **A, approved by the reference-backed default** (Crown, 2026-10-26: 'just go with them'): as built: counts as a full Dodge, rolled per hit, for everyone (enemies too), Luck x 15% capped at 15% (Fire Emblem / Darkest Dungeon style per-attack dodge chances, shown on screen).
**Notes for Claude:** As built; nothing to change.

### Q-147 — Does an evolution attached to a weapon or ring hold spells by its tier too?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-147) · **Blocks:** — (B-147 shipped without it)
**Question:** D-039 says crystals and evolutions hold spells by their tier. An evolution in the **primary slot** does (F 1 … S 6). An evolution **attached to a weapon or ring** still gets the holder's flat ceiling (6 for a weapon, the ring's cap for a ring). Should the attached one use its tier too?
**Context:** `CrystalEffectTable::ResolveSpellSlotCap` gives gem crystals their tier count and every other attachment (evolutions included) the caller's flat ceiling (`CrystalEffectTable.h`). D-039's answer did not separate attached from primary evolutions.
**Options:**
- **A** keep it: an attached evolution uses the holder's flat ceiling (as now).
- **B** by tier: an attached evolution holds its tier's count, like a primary one and a gem.
**Recommendation:** B, because it is the plain reading of D-039 and makes every container follow one curve. The deckbuilder has no separate rule.
**Answer (Crown):** **B, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it. **Confirmed by Crown in chat (2026-10-26).**
**Notes for Claude:** applied (fix/Q-147-attached-evolution-spells-by-tier): `CrystalEffectTable::ResolveSpellSlotCap` gives an attached evolution `SlotsForContainerTier(Evolution.Tier)`, the instance tier; every weapon and ring spell cap reads through it.

### D-097 — Storage (items), inventory (items you carry) and the pool (gear)
**Status:** ANSWERED (corrected 2026-10-26; details answered 2026-10-26) · **Raised:** 2026-10-26 (from Q-177) · **Blocks:** —
**Answer (Crown), Monster Hunter model (2026-10-26):**
| | Holds | Limit |
|---|---|---|
| **Storage** (MH Item Box) | **items**: crystals, stones, consumables | unlimited |
| **Inventory** (MH Item Pouch, carried on a run) | the items you take along | **10 slots** to start, raisable; one item type per slot, stacked to the item's max |
| **Pool** (MH Equipment Box, D-020) | **gear**: weapons, rings, evolutions, with upgrade levels | unlimited |
- **Equipped gear never takes inventory slots.** Essences/materials found in a run go to the run tally (D-006/D-094), not slots.
- **Found items** go **into the inventory if there's room, otherwise to storage**; the player can move items between them (at rest spots during a run). Nothing is thrown away.
- **Found gear** goes to the **run's gear list** (equip at rest spots), never to inventory slots.
- A merge's change goes to the inventory or, if full, to storage, so a merge is never refused for space (Q-177).
- **Restocking (Crown, 2026-10-26):** at rest spots, **auto-refill tops up the inventory from storage** (MH camp style), up to each item's stack and the crystal tier caps (Q-155). Rest spots in a run reach **home storage** (everything you own) (A). In a fight you use only what's in the inventory.
**Details (answered 2026-10-26):**
- **Found items are kept: B** (Crown, 2026-10-26): crystals, stones and consumables found in a run **stay after the run**; what doesn't fit the inventory goes to **home storage** for good.
- **Found gear is lost at run end, but its upgrades are remembered** (Crown, 2026-10-26): the upgrade progress a found weapon, ring or evolution reached is saved against that piece of gear, so when the player **finds it again in a later run, it comes back at the level they left it**. (Saved per gear definition, the item asset; part of the save keystone, B-090.)
- **Inventory growth: A** (Crown, 2026-10-26; Resident Evil 4's attaché case upgrades): extra inventory slots are **bought from a hub vendor with Prisms**, one upgrade at a time, rising price, up to a cap (`// TODO: tune`).
- Today: 20 crystals per tier shared by gem types, 20 for stones (Q-177 context); these caps go away for storage.

### D-098 — Boss phases
**Status:** ANSWERED (2026-10-26) · **Raised:** 2026-10-26 (Enemies §5 open) · **Blocks:** — (B-193 builds the shell)
**Answer (Crown):** (2026-10-26)
- **Overflow: B.** Damage carries past a phase point; a strong enough hit can push a boss through a phase. No damage cap at the line.
- **The changeover is smooth, not a cinematic.** The fight keeps going; the **weather** shows it:
  - In a normal fight the weather leans to whoever is winning (today's `UWeatherStateManager` HP blend), and a win turns it to your element.
  - **For a boss, each phase reached pushes the weather toward the boss's element and raises its intensity**: stronger weather = a more dangerous boss.
  - **The boss plays harder** from that phase on: more aggressive and more tactical (its AI steps up).
- **A phase, once reached, stays.** Healing the boss back above the line doesn't undo it (a one-way step).
- **Phase triggers aren't only HP.** Any condition can push a boss into its next phase, for example its absorption reaching max, one of its crystals breaking, being hit by infusions, and so on. These work as **hidden conditions**: the player isn't told and discovers them by playing.
- **What a phase changes is authored per boss** (2026-10-26): each boss has **phase entries**; each entry says its conditions and what changes when they're met: skills, element, AI aggression, weather intensity, and **optionally resistances / weaknesses**. Nothing changes unless the entry sets it, so one boss can shift its weaknesses and another keep them.
- **Boss styles (pillar 8), both ways** (2026-10-26): **mini-bosses** carry a **style tag** (*Planning*, *Timing* or *Both*) that picks a preset of phase entries (planning: statuses, element shifts, row pressure, easier-to-guard hits; timing: fast readable chains, tight Perfect Guard / Dodge windows). **Main bosses** are **hand-authored** phase by phase; the tag is only a guide for them. Hard timing windows stay on timing-styled content and higher difficulties.
- **Statuses on bosses: A** (2026-10-26; Elden Ring's rising status resistance): a boss's status bar can break it like any enemy, but **each break raises that bar's resistance for the rest of the fight**, so status builds stay useful without locking a boss down. The step per break is a named constant (`// TODO: tune`).
- **Long fights: A** (2026-10-26): no built-in enrage timer (hard timers punish careful play, pillar 8). **Turn count** is one of the conditions a phase entry may use, per boss, and can be hidden (pillar 10).
- **Hidden conditions as a wider principle (Shangri-La Frontier's secret quests and conditions):** Crown wants secret conditions for certain things across the game, not just bosses (see `Design/DesignPillars.md` pillar 10).
**Notes for Claude:** build on the reaction-trigger condition model (B-191, B-044, D-031): a phase is a condition list plus what changes (skills, element, AI aggression, weather intensity). HP threshold is one condition among many. Weather: add a boss override to `UWeatherStateManager` (boss element + intensity per phase) instead of the HP blend. (planning / timing), statuses on bosses, long fights.

### D-100 — Memories and boss triggers: two separate systems
**Status:** ANSWERED (2026-10-27, restructured the same day) · **Raised:** 2026-10-27 (Q-190 review) · **Blocks:** —
**Answer (Crown):** (2026-10-27; Shangri-La Frontier's hidden Unique Scenarios as the model, pillar 10) two systems that don't depend on each other:

**1. Boss triggers (the boss side): what changes a boss.**
- Each boss / mini-boss holds its own list of **"if these conditions, then this"** rules, e.g. *if the Garnet Lord fights this boss wearing their old sword → the boss is weaker*.
- Results: weaken, strengthen, skip a phase, add a phase, a dialogue line.
- **Not memory-based**: only what's true in the fight (who is there, what they wear and its level, hidden conditions). Same condition model as reaction triggers (B-191) and boss phases (D-098).
- Replaces "a memory changes the boss" (D-032 part 4, D-069 / Enemies §5).

**2. Memories (the story side): what you unlock.**
- Each memory has **unlock conditions; all must be met**. Any mix of: which character, gear equipped (and its upgrade level), where you are, what you beat, how you played (Shangri-La style, e.g. *beat a stronger enemy without being hit*), hidden conditions.
- **Not limited to bosses**: a memory can be earned anywhere (a map pickup, beating a boss, a moment, upgrading bound gear, NieR-style).
- **Per character**: the same situation can give each character a different memory, or none.
- **Memories can chain**: earning one can be a condition of the next (also a way for one story phase to unlock the next, HubAndStory §6).
- **One time only**: once in the journal, a memory isn't granted again (Q-190 changed).
- **Never missed for good** (Crown, 2026-10-27): conditions are checked again every run; failing them only means "not this run".
- **Co-op** (Crown, 2026-10-27): each player who meets the conditions gets the memory on their own save; character / gear conditions per player's character, shared conditions for everyone present; nothing first-come.
- **Rewards** (Crown, 2026-10-27): a hidden unlock can also grant a unique item, a skill, a title or a curse (penalty and key at once), set per unlock; different, not stronger.
- **Equip conditions** (Crown, 2026-10-27, clarified): a condition can be **a certain character equipping a certain skill, spell, ring, weapon or evolution**, optionally **relative to its requirements**: equipped while meeting them, above them by some amount, or **under** them (e.g. *this character equips this spell while below its requirements*). Upgrade level counts too.
- **Alternative routes** (Crown, 2026-10-27): an unlock can list several condition sets; meeting any one set opens it (all conditions within a set).
- **Never told, no hints** (Crown, 2026-10-27): the game doesn't show the conditions and gives no rumours, cues or "?" slots; they activate when they activate (pillar 10).

**Notes for Claude:** a memory = `UMemoryData` + a condition list (character, items + levels, location, beaten enemy, behaviour, prior memories, hidden). Sources (fragment pickups, boss defeat, trigger volumes, gear upgrades) are just *events that check* memory conditions; all grant through `CollectMemory` / the journal (B-190). B-191's `BossModifiers` on memories move to the boss's own trigger list (B-211). Design and research: `Design/HiddenQuests.md`.

### D-101 — Weapons have Power and scaling (Expedition 33 / Elden Ring)
**Status:** ANSWERED (2026-10-27) · **Raised:** 2026-10-27 (Crown, reviewing Q-162) · **Blocks:** —
**Answer (Crown):** (2026-10-27)
- **Each weapon has a Power value**, its base damage, growing with the weapon's upgrades.
- **Each weapon has scaling grades** on Mind, Body and Spirit (S..F, the existing `EScalingTier` ladder); your stats add damage on top of Power by those grades.
- **Attacks and abilities used through a weapon start from its Power** (today a weapon has no damage term of its own; the skill's base and stats make the hit). Spells keep their own skill scaling.
- **Requirements stay: A** (Elden Ring): being under a weapon's requirement still cuts its output (D-082; worst pillar decides, Q-162; no bonus over, Q-146c).
**Notes for Claude:** weapon data gets `Power` (per upgrade level) and a `StatScaling` list like skills (`ScalingSystem.md`); the damage maths core (`WoRDamageMath`, B-219) takes the weapon's Power + its scaling for weapon-delivered attacks and abilities, then the requirement factor. Placeholder numbers chosen so today's test fights stay close (`// TODO: tune`); fold into the stat-maths plan (`docs/analysis/StatMathsRedesign.md`).

### D-102 — How you gain Mind / Body / Spirit levels in a run
**Status:** ANSWERED (2026-10-27) · **Raised:** 2026-10-27 (Crown, baseline numbers) · **Blocks:** —
**Answer (Crown):** (2026-10-27) replaces the per-kill pool + 5-pick-3 draft (`Resources_Design.md` World Stats §3):
- **Cap: 7 per pillar, 21 total** in a run (`analysis/BaselineNumbers.md`).
- **Normal enemies: a chance** to drop a level; **tougher enemies (higher tier / rank) give better odds**.
- **Mini-bosses: a guaranteed 1 or more**, by their tier.
- **Vendors still sell a level** at a rising price (base + N × bought), as a backup.
- **You choose which pillar** each level goes to.
- Head-start (up to 4, per character) and the run-end reset stay.
**Notes for Claude:** reuse `AddEarnedWorldStat`; drop chance and mini-boss counts as tuning rows (`UCombatTuningData`, `// TODO: tune`); a placeholder C++ "choose a pillar" prompt (Backlog rule 4). Retire the pool / draft path (`PendingWorldStatPool`, `OnWorldStatDraftReady`) flagged obsolete until PIE. Also: nothing resets world stats at run end yet (rules 05 note), add it.

### D-103 — Co-op online: hosting and when to build it
**Status:** ANSWERED (2026-10-27) · **Raised:** 2026-10-27 (Crown) · **Blocks:** —
**Answer (Crown):** (2026-10-27)
- **Co-op plumbing starts now**, not after the new HUD (**changes D-065**): the network infrastructure (travel, replication, input RPCs, state ownership) doesn't need B-105; today's HUD and placeholder screens read the shared state. Order: `Design/CoopStateOwnership.md` "Suggested order".
- **Hosting: A, one player hosts** (listen server; Nightreign and most co-op indies): the host runs the run, friends connect; no servers to pay for.
- Already decided: invites by menus in the hub and **at rest spots** in a trial; players within the party radius join a fight (D-003); hidden memories per qualifying player (D-100); one wallet per player (D-046).
- **Online service: A, Epic Online Services (EOS)** (Crown, 2026-10-27): free, cross-platform (PC and consoles together, pillar 9), with Steam friends and invites on top; Unreal's EOS online subsystem.
- **Party in co-op: A** (Crown, 2026-10-27): up to **3 players**, each controlling their own character; empty spots can be filled by **AI allies, but only if recruited** (AI is optional, by recruitment, D-026). Same party size solo and co-op (pillar 7).
- **Joining and leaving: A** (Crown, 2026-10-27): friends can **join a run in progress at a rest spot**; a friend who leaves drops out and the run goes on; if the host leaves, the run passes to a friend (see "Passing on host" below); friends keep what their own save already earned.
- **Rewards: A, personal** (Crown, 2026-10-27): loot drops separately per player (instanced), Gold to each player's own wallet, level drops and hidden memories to whoever qualifies, the run-end payout paid to every player in full. **Hidden unlocks are private:** only the player who got a hidden memory / quest is notified; the party isn't told.
- **Passing on host** (Crown, 2026-10-27, replaces "the host leaving ends the run"): at each checkpoint (fight exit, rest spot) the host sends **a copy of the run save to every friend**. **Planned:** at a rest spot the host hands over to a chosen friend; the run carries on there. **Sudden drop, even mid-fight:** the next friend in party order becomes host from their copy; **the fight is exited** and the run resumes at the last checkpoint (enemies still on the map); everyone reconnects. No mid-fight host migration.
**Notes for Claude:** build order per `Design/CoopStateOwnership.md` "Suggested order", then EOS sessions / invites (hub menu, rest spots), join at rest spots, checkpoint save copies to clients and host hand-over, personal loot. Backlog jobs: B-227 onward.

### Q-244 — Stats, resistances and effects: the same gear
**Status:** DECIDED · **Raised:** 2026-10-28 (DRY audit 2, `analysis/DryAudit_2026-10-28.md`) · **Blocks:** —
**Answer (Crown):** **A** (2026-10-28): one rule for all three: the gear that counts (the weapon actually held, the rings in use) gives its stats, resistances **and** effects alike. Fixes today's Generic case where a primary weapon's stats count but its effects don't.
**Notes for Claude:** _optional_

### Q-245 — Crystal wear for abilities: which tier
**Status:** DECIDED · **Raised:** 2026-10-28 (DRY audit 2, `analysis/DryAudit_2026-10-28.md`) · **Blocks:** —
**Answer (Crown):** **A** (2026-10-28): every action uses **one tier** (`ResolveActionTier`) for both wear and tier-gap damage: an ability wears its crystal by **its own tier**, not the weapon's. Changes ability wear numbers where the weapon's tier differs (PIE note in B-245).
**Notes for Claude:** _optional_

### Q-246 — Every way a fight ends runs the same steps
**Status:** DECIDED · **Raised:** 2026-10-28 (DRY audit 2, `analysis/DryAudit_2026-10-28.md`) · **Blocks:** —
**Answer (Crown):** **A** (2026-10-28): one combat-finish path: however a fight ends (turn system, forced end, flee / draw as their rules allow), it runs the same end steps: broken crystals destroyed with their essence payout (ER-35), the between-fight repair, and the turn-count / async-wait reset.
**Notes for Claude:** _optional_

### Q-252 — Economy actions during combat
**Status:** DECIDED · **Raised:** 2026-10-28 (DRY audit 2, `analysis/DryAudit_2026-10-28.md`) · **Blocks:** —
**Answer (Crown):** **A** (2026-10-28): **every economy action is refused during a fight** (dismantle, level-up, revert, merge, buy / sell, repair), with a message; they work outside fights as today. Matches party swaps being outside battle only.
**Notes for Claude:** _optional_

### Q-298 — Adapter shortcut letter and durability tag
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-02 (B-298) · **Blocks:** —
**Question:** D-107 renames the player-facing Ring to Adapter. The command menu's Resonate shortcut said "(R)" for ring, and the durability header tagged rings "RD". What do they say now?
**Options:** A "Resonate (A)" and the tag "AD" / B keep "(R)" and "RD" (the letter no longer matches the word).
**Recommendation:** A. A shortcut letter or tag follows the item's name (Final Fantasy and Persona menus label by the shown word); "AD" matches the old "RD" (ring durability) form.
**Answer:** **A**, by the reference-backed default (2026-11-02). Crown may change it: `CombatCommandMenuSubsystem.cpp` (Resonate label), `CharacterPanelWidget.cpp` / `DurabilityHeaderWidget.cpp` (tag).

### Q-248 — What Water's break is called
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-28 (B-248) · **Blocks:** —
**Question:** D-090 says what Water's break does (an Action Speed slow), not its name. Its old name, "Frozen", was dead code; the screen showed "Action Speed Debuff". What does the player see?
**Options:** A "Frozen" (the old flavour word) / B "Slowed" / C keep "Action Speed Debuff".
**Recommendation:** A. Every other element's break has a one-word status name (Burn, Stunned, Silenced…), and Pokémon and Final Fantasy name their status conditions this way ("Frozen", "Slow"). A plain stat name reads as a bug next to them.
**Answer:** **A**, by the reference-backed default (2026-10-28). Crown may rename it; the word lives in one row, `WoRGameNames::GetElementBreakName`. After a Water break the panel shows "Frozen" plus the separate "Slowed Casting" effect (`SkillEffectManager.cpp:3060`).

### D-105 — Quartz essence: name and use
**Status:** ANSWERED (2026-10-28) · **Raised:** 2026-10-28 (simplification audit S3) · **Blocks:** —
**Answer (Crown):** (2026-10-28)
- The Generic typed essence (from dismantling Quartz crystals) is called **Quartz essence** in game (for now).
- **A: Quartz essence buys Generic spells**, as each element's essence buys its spells (one rule). This replaces the note that Generic spells are priced like abilities with no typed essence (`Resources_Design.md` §5, `EconomySystem.md` cost table). Reality essence keeps its roles: wildcard substitute, the ½ upgrade companion cost, shop rerolls.
**Changed by D-125 (2026-11-03, B-333):** Quartz essence folds into Elemental Essence; a Generic spell costs Skill + Elemental like any elemental spell (Q-333).
**Notes for Claude:** `EEssenceType::Generic` stays (append-only); only its display name and the spell-cost rule change. Price Generic spells like elemental ones (same typed-essence amount at tier) in B-269's cluster or a follow-up; update `docs/Rules/05-economy-and-runs.md`.

### Q-267 — Energy Cost modifier: buff or debuff?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-28 (B-267, SimplifyAudit S1) · **Blocks:** —
**Question:** "Energy Cost Up" (`ModifyEnergyCost`) makes skills cheaper but was classed as a debuff, so a cleanse stripped an ally's cost cut. How should it work?
**Options:** A same rule as D-054's Turn Speed: on an ally a buff (cheaper), on an enemy a debuff (dearer) / B always a buff / C leave it.
**Recommendation:** A. Final Fantasy and Persona count "MP cost down" as a buff, and D-054 already rules this way for Turn Speed.
**Answer:** **A**, by the reference-backed default (2026-10-28). It is authored as a size; aimed at an enemy (payload Target Enemy, or applied by the other side) it turns negative. The name is now "Energy Cost Down". Card text and tint follow the target ("cost N more" on an enemy). The cost maths, `ActionExecutor`'s multiplier, already read the sign.

### Q-268 — Legacy effect types nothing reads
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-28 (B-268) · **Blocks:** —
**Question:** `CritDebuff`, `EnergyDebuff` and `RandomDebuff` can be authored, but nothing reads them. Make them work, or refuse them?
**Options:** A alias the one with the same meaning (`CritDebuff` → `CritChanceDebuff`); others only warn / B alias `EnergyDebuff` to `EnergyDrain` too / C refuse all.
**Recommendation:** A. `EnergyDrain` is a per-turn payout, so an authored `EnergyDebuff` (a stat word) would start draining Energy every turn, a different effect. Warn, and let the designer pick the type.
**Answer:** **A**, by the reference-backed default (2026-10-28). All five legacy types are hidden in the editor. `SpeedBuff` / `SpeedDebuff` are refused by validation (D-056).

### Q-262 — Infusion charge timer: fixed step or real time?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-28 (B-262, PerfAudit P8) · **Blocks:** —
**Question:** The audit asked for real delta time instead of the fixed 1/60 step.
**Answer:** **Keep the fixed step** (2026-10-28). UE's looping timer calls the callback once per elapsed interval, so on a slow frame it runs several times and the total matches real time. Real time would need a timestamp on a GameInstance subsystem, which D-064 rules out. The step is now a named constant.

### D-106 — Element palette, colour-blind readability
**Status:** ANSWERED (2026-10-29) · **Raised:** 2026-10-29 (`analysis/ElementPalette_2026-10-29.md`) · **Blocks:** —
**Answer (Crown):** (2026-10-29) **A**: the tuned element palette (each element's identity kept, lightness spread so every pair reads under protanopia, deuteranopia and tritanopia), an **element gem beside every damage number and on every status bar** (on by default; a setting "Element markers: always / numbers only"), and **resisted hits shown by size, transparency and glow, not a darker shade**. **Darkness stays a darkened black** (Crown), drawn with a pale outline wherever it's text. Ice gets its own pale colour. The two contradicting code tables collapse into the one element table (B-271).
**Notes for Claude:** values in `analysis/ElementPalette_2026-10-29.md` §proposal (a) with Darkness kept near-black (#262626-ish, outline for text); apply in B-271's table, the HUD drafts (v3) and B-105's damage numbers / bars; the setting in the per-player settings struct (D-059). **Confirmed (Crown, 2026-10-29): the only purples are Void = violet (lighter) and Unknown / Reality = indigo (darker); Darkness is near-black with no purple tint.**

### D-107 — Rings become Adapters
**Status:** ANSWERED (2026-10-29) · **Raised:** 2026-10-29 (Crown, character planning) · **Blocks:** —
**Answer (Crown):** (2026-10-29)
- **The ring loadout becomes the adapter loadout.** An **adapter** is a specialised tool for channelling spells; a ring is one **form** of adapter, and others exist (Amethyst's dual pistols, which he casts resonance refractions through; Ares's trainer adapters; whatever the lore adds). **Weapons stay weapons** (physical attacks and abilities); an adapter never sits in a weapon slot.
- Same mechanics as rings today (crystal, element, spells, active adapter for the Resonator, infusion source, wear); the **form** sets look and casting animation only.
- **Rename: A.** "Adapter" is the player-facing word everywhere now (name tables, D-062); the code keeps its `Ring` names (~95 types) until a later move-only rename. A **slot cost for adapters** in the Resonator budget stays open.
**Notes for Claude:** B-298: `EAdapterForm` (appended enum: Ring, Pistol, Trainer, …) on the ring data asset, LOCTEXT "Adapter" / "Adapters" / "Active adapter" replacing "Ring" in every player string, rules pages and design docs updated (CL-24 etc.). Code rename is a later move-only job (B-299, after GAS stage 3 settles).

### D-108 — Weapon crystals grant their element's abilities
**Status:** ANSWERED (2026-10-29) · **Raised:** 2026-10-29 (Crown, character planning) · **Blocks:** —
**Answer (Crown):** a **crystal on a weapon allows the elemental abilities of its element**: the weapon's abilities can be used as that element's elemental abilities (the crystal is the element source). The same holds for adapters.
**Notes for Claude:** relates to D-007 (skill damage type = the infusion source's element) and B-098 (the crystal keys the weapon's abilities); fold into the unified-loadout analysis (D-110).

### D-109 — Trials revolve around the Imperial Blades (phased content)
**Status:** ANSWERED (2026-10-29) · **Raised:** 2026-10-29 (Crown) · **Blocks:** —
**Answer (Crown):** (2026-10-29)
- Content comes in **phases**: the characters available, the bosses, and the named mini-bosses (characters you can become: likely **just the bosses**).
- **Phase 1: the first trial, "Remember Yourself" / "Lost Memories".** Available characters: **Orthos and the Imperial Blades**. **Bosses: the Blades themselves** (the lost memories). **Mini-bosses: characters tied to those lost memories** (e.g. Aurora).
- **The game revolves around the Imperial Blades**: each trial's theme relates to a Blade and holds its bosses; the theme ties to that Blade's **element**.
- **Trial maps share one map** with slight visual differences per theme / element (as RunStructure §4 already says).
- **The Reality / Unknown trial picks a random trial.** Darkness has its own trial like the rest (Crown, 2026-10-29).
**Notes for Claude:** `RunStructure.md` §1-3 and `Enemies.md` §1 to update once the line is clarified; the gate's variation list (B-183) becomes the Blade / theme list.

### D-115 — One copy of an item per character (changes Q-310)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (B-310 review, Q-310) · **Blocks:** —
**Answer (Crown):** a character never keeps two copies of the same item. Getting an item you already own gives a choice: **convert the weaker copy to Gold, or dismantle it**. Q-310's "the copy in use wears first" lookup stays only as a safety net for data that still holds two.
**Notes for Claude:** job B-319 (the duplicate-received choice, with a placeholder C++ UI per Backlog rule 4). "Weaker" = lower instance tier, then quality; on a tie keep the one already owned. Gold value / dismantle yield use today's sell and dismantle rules.

### D-116 — There is always one valid primary (changes Q-304)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (B-304 review, Q-304) · **Blocks:** —
**Answer (Crown):** a character always has one valid primary in place. The primary slot can't be emptied: selling, stripping or dismantling the primary is refused unless a replacement is swapped in. Q-304's empty-primary fallback becomes a guard only.
**Notes for Claude:** job B-320 (enforce it in loadout validation, the sell / dismantle / strip paths and save loading; an old save with an empty primary gets the first usable owned piece, with a warning).

### D-117 — Each character has their own gear and pouch; home storage is shared (changes D-020, D-111)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (Q-319b) · **Blocks:** —
**Answer (Crown):** each character has their **own gear** and their **own item pouch**, which they can look into; characters **give** items to each other when needed. **Home storage stays shared**: one chest for the party (Baldur's Gate 3's camp chest).
**What it changes:** D-020's "one shared pool per player" (gear is per character again); D-111's solo rule "within your own party gear stays shared" (give now covers gear and items between your own characters too, as it already did between co-op players); D-097's 10-slot **party** pouch becomes one pouch per character. D-115's "one copy per character" now reads as worded: two members may each own the same sword.
**Defaults taken (reference-backed, Crown may change):** Q-321 (the shared chest also takes unworn gear, as BG3's camp chest does), Q-322 (each character's pouch has D-097's 10 slots).
**Notes for Claude:** jobs B-321 (per-character gear), B-322 (per-character pouch), B-323 (give between characters), B-324 (gear in the shared chest); store jobs B-312 to B-316 re-scoped; B-221b superseded. Code that assumes a shared gear pool, to retire behind B-321 (flag obsolete; delete after PIE):
- `UPoolSubsystem` wearers (`GetWearer` / `SetWearer` / `GetWearers` / `RestoreSharedGear`, `PoolSubsystem.h:184-215`), their save (`SaveSubsystem.cpp:456, 663-668`) and party use (`PartySessionSubsystem.cpp:416`).
- `UInventoryComponent::DrawSharedGear` (called at `CharacterDataComponent.cpp:65`), `ClaimActiveSharedGear` (clash-on-activate), `IsWornByOtherMember` / `IsWornByOtherMemberOf`, `GetSelectableWeapons` / `GetSelectableRings` (B-221).
- `UPartyControlWidget::CycleRunGear` (B-221b's worn-elsewhere skip).
- B-319's `FindDuplicateGear` counts the shared list each member sees; B-320's refill draws from it; Q-320b (dismantling gear another member wears) goes away once gear is per character.
- B-203's carried slots are one party list (`wor.Inventory.PrintSlots`).

### D-120 — Enemy HP: own HP × rank × Combat Tier power; zones place stronger enemies (audit §1)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 1) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** an enemy's max HP = its own HP × its rank × its Combat Tier power (D-118). The zone tier no longer adds HP; a harder zone places higher-tier enemies instead. Combat Tier keeps its HP boost.
**What it changes:** B-186's zone strength on HP (`AEnemyZone::GetTierStrengthMultiplier` in `ABattleGameMode` and the balance sim); zone damage is a separate question (not ruled: keep as is). Note: B-327 found the zone was counted once, not twice (MaxHPBuff percents add); its spec is updated by the job.
**Notes for Claude:** **widened the same day (Crown, via the brain): the zone adds no damage either**; a zone only decides which enemies are placed there, their strength is their Combat Tier. Applied in B-327 (desktop, 2026-11-03): `ABattleGameMode` and `FBalanceSimRunner` pass only the door's shares to `TrialGate::ApplyEnemyStrength`; `AEnemyZone::GetTierStrengthMultiplier` is OBSOLETE (kept for its log line until PIE); `WoR.Trial.ZoneHealthOnce` and `WoR.Trial.EnemyZone` pin it; Q-186 and ER-48 updated. What is left for B-328 is the placement half: harder zones place higher-tier enemies.

### D-121 — Finish GAS stage 3, then delete the enum effect path; new effects GAS-only (audit §2)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 1) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** finish GAS stage 3 (B-042i, B-042j2, B-042f, B-042g), then delete the enum effect path. Until then every new effect goes in as a GAS effect only, and no feature job touches both paths.
**What it changes:** B-042g is the deletion job (`FActiveSkillEffect` storage, the mirror, the sync and the enum branches); B-318 folds in.
**Notes for Claude:** a standing rule for every job; the CLAUDE.md rules section should say it (Crown to approve that edit).

### D-122 — Each character's inventory component is their store; the pool keeps only the home chest (audit §3; changes D-111's wording)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 1) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** each character's inventory component is their store; `UPoolSubsystem` keeps only the shared home chest. D-111's behaviour (GUIDs, references, the run layer) stays; its "one store per player" wording changes.
**What it changes:** B-312b becomes "readers onto the member's component"; B-313 and B-314 stay; **B-315 is dropped** (the owner is the component); B-316 (give) is simpler; B-317 deletes the pool wearers and the copies.
**Notes for Claude:** rows re-scoped in `Backlog.md`.

### D-123 — The player picks pillars only; sub-stats come from the asset and gear; one Speed (audit §4)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 1) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** the player picks pillars only. Sub-stats come from the character asset and gear (WoW-like); the 3-points-per-level sub-stat pool retires. ~~Action Speed and Spell Speed merge into one **Speed**.~~ **Changed by D-151 (Crown, 2026-11-04):** Action Speed and Spell Speed stay separate; the rest of this ruling stands.
**What it changes:** the level-up sub-stat pool; D-088's Ice → Action Speed wording (now Speed); `StatModifierTable`, the defense window maths, a stone kind.
**Notes for Claude:** jobs B-330 (pool retires) and B-331 (Speed merge).

### D-124 — One PIE sweep checklist; deletes batched per milestone (audit §6)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 1) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** one combined checklist, `docs/PIE/Sweep.md`, covers every retire-after-PIE delete; from then on deletes are batched into one sweep per milestone. Otherwise unchanged: nothing is deleted before Crown's PIE.
**Notes for Claude:** job B-332.

### D-125 — Seven balances (audit §7; changes D-105)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 1) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** seven balances: **Gold, Prisms, Diamond, Gear Essence, Skill Essence, Elemental Essence, Pillar Essence**. The 14 typed essences retire. Elemental pays for anything with an element; Pillar pays for stat stones; Skill pays for spells, abilities and ability stones. A spell costs Skill + Elemental; a non-elemental ability costs Skill only. Quartz folds into Elemental (changes D-105). Pre-release saves may be wiped (D-060).
**Notes for Claude:** job B-333.

### D-126 — Infusion keeps the source choice; EP = base × charge level; HP cost only at level 2 (audit §8)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 1) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** keep choosing the infusion source. The EP cost is the base × the charge level; the HP cost applies only at level 2. (The audit recommended dropping the source choice; Crown kept it, so D-007 and D-035 stand.)
**Notes for Claude:** job B-334.

### D-127 — Per-instance random rolls retire (audit §9)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 1) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** delete per-instance random rolls: flag them OBSOLETE now, delete them in the sweep (D-124). They are already off, so nothing changes in play.
**Notes for Claude:** job B-335.
(Audit §5: **no change** — evolutions and fusions keep their wear. §10 is Q-293d.)

### Q-331 — One Speed: how do the two old speeds map, which pillar, and how is the merge sliced?
**Status:** SUPERSEDED by D-151 (Crown, 2026-11-04: the two speeds stay separate; B-331r reverts B-331's merge) · was ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-331, D-123) · **Blocks:** —
**Question:** D-123 merges Action Speed and Spell Speed into one Speed. (a) An asset with points in both: how do they map? (b) Action Speed was Body, Spell Speed Mind: which pillar is Speed? (c) The merge touches about 60 files (sub-stat, window maths, play-rate, `StatModifierTable`, the stone kind, the effect pair, GAS attributes, gear bonus fields, `AddPillarPercent`, Ice, UI names): one job or two?
**Options:** (a) A add them (every authored point kept) / B take the larger / C average. (b) A Body / B Mind. (c) A two slices: B-331 the stat and every defense window, B-331b the authoring surface / B one job.
**Recommendation:** (a) A: when WoW's Warlords of Draenor stat squish folded hit and expertise into other stats, it carried the points over rather than dropping them, and players kept their gear's value; adding keeps `GetTotalSpent` and the authored budget (Q-330) unchanged. (b) A: the defender's Reflex is Body, and the window maths was built so equal Body points cancel (`WINDOW_PER_SPEED_POINT` = `REFLEX_WINDOW_PER_POINT`), as in Expedition 33 where one Speed stat against the enemy's sets the timing pressure. (c) A, by the 3-files rule and so each slice can be PIE-checked alone.
**Answer:** **A / A / A**, by the reference-backed default (2026-11-03). Crown may change any. B-331 ships: `UCharacterData::Speed` (Body), `GetTotalSpeed` = Speed + the old Action and Spell Speed points, one window penalty for every attack type, `SpeedWindowGearFactor` adding both old gear bonuses and stones and taking the **stronger** of the two old buff/debuff nets (one Water break debuffs both by 30%; adding them would slow the window 60%, against SB-22's 30%), clamped at 0. B-331b ships the rest: play-rate on Speed, `ESubStat::Speed` (appended), one stone kind, one effect pair (Ice and Water slow it), one gear bonus field, `StatModifierTable`, GAS attributes, `AddPillarPercent`, the tie-break's "action speed", UI names; assets and gear fold their old points into Speed with a save version bump (D-138).
**Notes for Claude (desktop review, 2026-11-04):** an old asset's Spell Speed points still count toward the Mind base (`GetBaseBody` adds Action Speed and Speed to Body) until B-331b moves everything onto the one `ESubStat::Speed`; `CalculateSpeedWindowPenaltyByType` is OBSOLETE with no caller (Sweep row 32).

### Q-328 — Which enemy tier does each zone ask for?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-328, cloud) · **Blocks:** —
**Question:** D-120: harder zones place higher-tier enemies instead of adding HP. Which Combat Tier per zone (0..4)?
**Context:** `Public/Combat/Encounter/EnemyZone.h` (`GetEnemyTierGuide`); five zone tiers, seven item tiers.
**Options:** **A** at least F, D, C, B, A (two letters at first, then one; S left for bosses and the last zone's best); **B** F, E, D, C, B (one letter each, S never asked for); **C** a fixed band per zone.
**Recommendation:** A. Diablo IV's world tiers and Elden Ring's regions both jump enemy level fastest early, so the first step out of the start area is felt, then rise evenly; leaving the top tier for set pieces keeps them special.
**Answer:** A (approved by the reference-backed default). It is an authoring guide (shown by `wor.Trial.PrintZones`), not enforced.
**Notes for Claude:** applied in B-328. **B-328b (2026-11-04, reference-backed default):** enforced as a *report*, not a block or a per-tier encounter table: `wor.Trial.PrintZones` lists every encounter placed below its zone's guide, judging each enemy by its asset's `EnemyTier` (the static proxy; a geared enemy's fielded Combat Tier can differ). A load-time warning waits until enemy tiers are authored (most assets still sit at the F default).

### D-128 — Nothing is DONE without Crown's PIE; one running list (audit §12)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** no job is marked DONE without Crown's PIE pass. `docs/PIE/Sweep.md` keeps a running list of every job waiting on PIE, and Crown plans one sweep when ready. CLAUDE.md's Backlog-mode rule 6 is unchanged.
**Notes for Claude:** folded into B-332 (the sweep file).

### D-129 — Per-fight subsystems become world subsystems; co-op as one working two-player fight first (audit §13)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** the per-fight `UGameInstanceSubsystem`s move to `UWorldSubsystem`, one system per cluster (D-064). Co-op is built as one working two-player fight first: B-228 to B-232 are re-scoped into that slice. Host hand-over (D-103) stays, built last.
**Notes for Claude:** job B-336 (world subsystems); the co-op rows re-scoped in `Backlog.md`.

### D-130 — One condition vocabulary (audit §14)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** one shared `FWoRCondition` / `FWoRConditionSet` and one evaluator, on the deckbuilder's trigger → condition → effect model (`CrownedDev/wor-deckbuilder` `docs/design/WoR_TCG_Pivot_Design.md` and its `docs/reference/05-triggers-conditions.md`). Built beside the old ones, memories first. D-100 still holds (memories and boss triggers stay separate systems).
**Notes for Claude:** job B-337 (memories; built on the desktop 2026-11-04, in dev); the rest is B-337b.

### D-131 — One placeholder inventory screen (audit §15)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** delete `wor.UI.ItemStorage` now. Then one placeholder inventory screen with verbs: **Give, Store, Take, Dismantle, Convert**, so the CommonUI screen (D-024) has one placeholder to replace.
**Notes for Claude:** jobs B-338 (delete) and B-339 (the screen). Crown's ruling is the PIE exception for the delete.

### D-132 — Docs: one rule source, archive the rest (audit §16)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** docs moves only, no rewrites. `docs/Rules/` is the single rule source; `docs/Mechanics/` folds in or goes to `docs/archive/`. The May overviews go to the archive. `DesignDecisions.md` splits into open and archive files. Finished backlog rows go to `Backlog_Done.md`; REVIEW rows waiting on PIE stay.
**Notes for Claude:** job B-340.

### D-133 — Keep the speed timeline; trim it (audit §17; closes D-088 for now)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** keep the speed timeline (D-088's latest). Trim the tie-break to 3 steps and make one bonus-turn rule. The reference is the deckbuilder's turn belt (`CrownedDev/wor-deckbuilder` `docs/design/WoR_TCG_Pivot_Design.md` §7c): round-robin; a bonus turn lands immediately after the current turn; a skip removes that player's next turn; death purges a player's turns, revive re-enters them.
**Notes for Claude:** job B-341.

### D-134 — Three rows, no columns, a bigger row effect (audit §18; changes D-042)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** three rows, no columns. Placeholder effect: the front row deals and takes +20%, the back row −20% (`// TODO: tune`). The D-096 row step stays. Changes D-042 (formation cells).
**Notes for Claude:** job B-342.

### Q-342 — Three rows, no columns: what stops a row step, and how is "takes +20%" applied?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-342, D-134) · **Blocks:** —
**Question:** with columns gone, Q-180's "only into an empty cell" rule has nothing to check. And the damage maths divides by a row's defence modifier.
**Options:** A an ally in a row never blocks a step or push (a row holds the whole side, at most 3); only the edge refuses. "Takes +20%" = the defence modifier is 1 / 1.20 / B keep a per-row cap of one character.
**Recommendation:** A. Final Fantasy's front / back row (FF I–VI, and FF IV's Row command) is exactly this: any number of characters per row, a row change is never blocked, and the back row deals and takes less physical damage; players read it at a glance. The defence modifier as 1 / the taken multiplier keeps `WoRDamageMath` unchanged and makes "takes +20%" exact.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it. The column (`FPartyMember::PreferredColumn`, `FGridStartPreference::Cell`, `POSITIONS_PER_TEAM`) is flagged OBSOLETE; the slot stays only to place characters in the world.

### D-135 — Guard and Dodge only (audit §19)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** only Guard and Dodge (D-084). Remove Parry and the left / right dodge split from the combat controller; removing the `.uasset` input actions is a later editor step. `docs/Design/InputMap.md` follows.
**Notes for Claude:** job B-343.

### Q-343 — Which dodge animation does the single Dodge play?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-343, desktop build) · **Blocks:** —
**Question:** D-135 keeps one Dodge key. The loadout still has a left and a right dodge montage; which one does the player's press play?
**Options:** **A** always the left dodge montage (the old Dodge Left key's); **B** alternate or pick at random; **C** a new single dodge montage per loadout.
**Recommendation:** A. One button, one readable animation: Expedition 33 and Sekiro play a fixed dodge for a plain press (direction comes only from a held stick), so the player learns one timing cue. B hides the timing under animation variety; C is an asset job for no rule gain.
**Answer:** A (approved by the reference-backed default). `CombatInputRouting::DODGE_MONTAGE_DIRECTION` = Left. The AI still rolls left or right for its own dodges (`AIDecisionManager.cpp`); B-345's one AI path drops the roll so AI dodges match. Renaming `DodgeLeftAction` is a D-124 sweep item (editor step).
**Notes for Claude:** applied in B-343.

### D-136 — Trial difficulty sets enemy damage and the AI tier; one AI path (audit §20)
**Status:** DECIDED (Crown, 2026-11-03, simplicity audit round 2) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md`, branch `chore/simplicity-audit`) · **Blocks:** —
**Answer (Crown):** the trial difficulty sets both enemy damage and the enemy AI tier; a per-encounter AI override stays (D-044). Spell and ability AI share one path, and the AI weights move into `UCombatTuningData`.
**Notes for Claude:** jobs B-344 (difficulty → AI tier) and B-345 (one path, weights to data).

### Q-341 — Which 3 tie-break steps stay?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-341, cloud) · **Blocks:** —
**Question:** D-133 trims ET-08's 8-step tie-break (base speed, action speed, the lower world-stat total, Body, Mind, Spirit, side, slot) to 3. Which 3?
**Options:** **A** higher base turn speed (buffs ignored), then your party before enemies, then the lower slot. **B** base speed, action speed, slot. **C** base speed, the underdog world-stat total, slot.
**Recommendation:** A. A tie should go to the stat players build for turn order (speed), and otherwise be readable and predictable on the timeline: Final Fantasy X's CTB, the reference D-133 keeps, is praised for a turn order you can read ahead, and Pokémon's coin-flip speed ties are a long-standing player complaint, so ties stay deterministic. Party-first gives the player the edge on a true tie and needs no hidden stat; the slot makes it total. Action speed and the world stats are hidden in a tie (nothing on the strip shows them).
**Answer:** A (approved by the reference-backed default). The 8-step chain stays in code, unused, until PIE.
**Notes for Claude:** applied in B-341 (`feature/B-341-turn-rules-trim`).

### Q-341b — Emerald's tiers under "a bonus turn lands next"
**Status:** ANSWERED (Crown confirmed A, 2026-11-04) · **Raised:** 2026-11-03 (B-341, cloud) · **Blocks:** —
**Question:** Emerald's tiers differed by delay (F 6 turns … S 0, S granting two turns). Under D-133's one rule every bonus turn lands immediately. What separates the tiers now?
**Options:** **A** every tier's bonus lands next; S still grants two back to back, F–A one; the delay table retires (kept unread until PIE). Tier value otherwise comes from cost and availability until a balance pass. **B** keep the delays as a "grant after N turns" variant (two bonus rules, against D-133). **C** scale the count by tier (F–B one, A–S two).
**Recommendation:** A. The deckbuilder's rule comes first (its `AddTurn` lands right after the current turn, `WoR_TCG_Pivot_Design.md` §7c), and D-133 asks for one rule; A keeps today's S behaviour and changes nothing else about the item. C is a balance question for the nightly sim, not a rules one.
**Answer:** A. Crown confirmed A (2026-11-04): Emerald stays as built, S gives two bonus turns and F to A one, all landing straight away; no code change. Crown may still want lower tiers to differ (count, or a cost); that's a tuning change, not a rule.
**Notes for Claude:** applied in B-341 (`GetEmeraldBonusTurnCount`).

### Q-341c — Does every bonus turn pass the 2:1 cap?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-341 review, cloud) · **Blocks:** —
**Question:** Q-297 let Emerald bonus turns pass the 2:1 cap (D-049). Extra Action used to be a normal owed turn, so it was capped. Now it grants a bonus turn under the one rule. Does it pass the cap too?
**Options:** **A** every bonus turn passes the cap, whatever grants it. **B** only Emerald's; other bonus turns wait for an opponent.
**Recommendation:** A. The deckbuilder's rule comes first: a bonus turn inserts right after the current turn (`WoR_TCG_Pivot_Design.md` §7c), with no exception. D-133 asks for one bonus-turn rule, and B would add a second.
**Answer:** A (approved by the reference-backed default). Extra Action now gives its turn straight away, even to a holder on a streak.
**Notes for Claude:** applied in B-341 (ET-15; `WoR.Turns.Belt` "passes the 2:1 cap").

### Q-341d — What does a revived fighter owe on the belt?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-341 review, desktop) · **Blocks:** —
**Question:** D-133 says "death purges, revive re-enters". Re-enters with what? Before B-341 a revived fighter kept its net turn debt from the moment it died (it could owe a catch-up turn, or still be yielding places).
**Options:** **A** a clean slate: nothing owed now (it acts from the next round), no streak toward the 2:1 cap, no leftover delay or skip. **B** keep the debt from death (a revive can mean an immediate catch-up turn, or a still-pending skip).
**Recommendation:** A. The deckbuilder's belt removes a fallen fighter's turns and re-adds it at the end of the belt (`WoR_TCG_Pivot_Design.md` §7c); Final Fantasy X's CTB does the same (a revived character is placed at the end of the timeline), and players read it as fair: a revive is a second chance, not a refund of lost turns.
**Answer:** A (approved by the reference-backed default).
**Notes for Claude:** built in B-341 (`UTurnManager::OnActorResurrected`; `WoR.Turns.Belt` "revive next round").

### Q-344 — Do boss arenas follow the trial difficulty too?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-344, cloud) · **Blocks:** —
**Question:** boss arenas (`ATrialMapFeature`) were authored Hard by default. Under D-136, do they follow the trial difficulty, or keep their own tier?
**Options:** **A** follow the trial unless overridden (bosses still harden by phase, B-193); **B** keep each arena's own tier.
**Recommendation:** A. Hades' Heat and Diablo's difficulty tiers change bosses with everything else, so one setting means one thing; set pieces stay special through their phases.
**Answer:** A (approved by the reference-backed default). An arena that should stay Hard sets `bOverrideAIDifficulty`.
**Notes for Claude:** applied in B-344.

### Q-345 — What "one AI path" merges, and which AI numbers move to data
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-345, cloud) · **Blocks:** —
**Question:** D-136 says spell and ability AI share one path and the AI weights move into `UCombatTuningData`. Should the Attack / Spell / Ability choice also fold into one "skill" list, and which numbers count as "weights"?
**Options:** **A** one scoring path for spells and abilities (one estimator, one status score, one affordability check, one infusion decision, one picker), keeping the Attack / Spell / Ability categories so the argmax and its ties are unchanged; the scoring weights, status tiers, thresholds, Emerald factors and the per-tier defence attempt chances go to data; think times, parry chance, the defence aim and the Emerald lookahead stay C++. **B** one candidate list for spells and abilities together (one category), every AI number in data. **C** A, plus think times and defence aim in data.
**Recommendation:** A. Utility AI as most games ship it (Dave Mark's *Behavioral Mathematics for Game AI*; his Infinite Axis Utility System, used for Guild Wars 2: Heart of Thorns, GDC 2015 "Building a Better Centaur") has one score function per action and its weights in data; the scored "considerations" are what designers tune, pacing knobs are not. Keeping the categories means "the AI picks the same action as before" holds exactly (B only differs in a corner: no affordable spell but an affordable ability with a zero score).
**Answer:** A (approved by the reference-backed default). Folding the categories (B) is a later step once the balance sim shows no change.
**Notes for Claude:** applied in B-345 (`feature/B-345-one-ai-path`).

### Q-356 — Which of the three does each old school map to?
**Status:** ANSWERED (Crown's D-146 correction, 2026-11-04, replaces the reference-backed default) · **Raised:** 2026-11-04 (B-356, cloud; D-146 is on `docs/D-128-136-simplicity-round2`) · **Blocks:** —
**Question:** D-146 keeps three schools. `ESpellSchool` has one more. Where does each old school go?
**Mapping (D-146 as corrected by Crown, 2026-11-04; built by B-356c):**

| Old school | Maps to | Why |
|---|---|---|
| Destruction | **Conjuration** | retired; Conjuration is the damage school now |
| Conjuration | Conjuration | kept (maps to itself) |
| Enhancement | Enhancement | kept |
| Restoration | Restoration | kept |

**Mapping as first built (B-356, superseded):** Destruction, Enhancement, Restoration kept; Conjuration retired onto Enhancement.

**Recommendation (superseded by the correction):** the first mapping. The Elder Scrolls folded a utility school into its nearest neighbour (Mysticism into Alteration and Conjuration, Oblivion → Skyrim) instead of keeping a thin school, and players took to the leaner list. The only rule that reads the school, "Enhancement and Restoration are support" (no status buildup), fits a summon.
**Answer:** the corrected mapping above (Crown, 2026-11-04). `ESpellSchool::Destruction` stays (append-only) and reads as Conjuration; Enhancement and Restoration are the two support schools; re-tag the Destruction-tagged assets in the editor once B-356c is in.
**Notes for Claude:** first mapping applied in B-356 (`SpellSchools::ToCurrent`); B-356c flips `ToCurrent`, the LOCTEXT name, the support-school rule (Enhancement and Restoration), the AI readers' comments, the validation baseline and `docs/PIE/B-356.md`. Do not re-tag assets on the first mapping.

### Q-356b — Seven caster loadouts hold 7 Enhancement innate spells once Conjuration counts as Enhancement
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-356, desktop build) · **Blocks:** —
**Question:** the per-school innate cap is 6 (`SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL`). With Conjuration reading as Enhancement (Q-356), data validation flags `DA_Inventory_Darkness / Earth / Light / Lightning / Reality / Void / Wind` at 7 of 6 Enhancement innate spells. Does the cap rise with three schools, or do the loadouts shrink?
**Options:** **A** the cap stays 6 per school (18 innate spells at most, down from 24); each of the seven loadouts drops or re-schools one spell in the editor (the Conjuration one, most likely). **B** the cap rises to 8 per school so the authored loadouts still fit (24 total as before).
**Recommendation:** A. D-146 changed the labels, not the budget; D-110's slot budget already bounds a loadout, and fewer, clearer picks is the simplicity round's direction (Expedition 33 fixes six skill slots and is praised for the choice it forces). B would widen a cap to fit test content.
**Answer:** A (approved by the reference-backed default). The seven lines sit in `Scripts/ue/validation_baseline.txt` until the editor step in `docs/PIE/B-356.md` is done; delete them then.
**Notes for Claude:** the cap check itself moved to the shown school in B-356 (`USpellData::GetSchool`).
**After the D-146 correction (checked in B-356c, 2026-11-04):** with Conjuration mapping to itself the seven Enhancement overflows are gone, and no loadout overflows Conjuration (data validation: 0 new errors, the seven lines reported FIXED and deleted from `Scripts/ue/validation_baseline.txt`). The editor step is gone; the cap stays 6. Nothing left for Crown here.

### Q-356c — The AI's effect reading: a drain is an attack, a status attack is an attack
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-356b, desktop) · **Blocks:** —
**Question:** D-146 says the AI reads a spell's effects, not its school. Two edge cases: a **drain** (damage at an enemy plus a HealthRestore payload) is both offensive and healing: may the AI pick it as its heal? And a **status attack** (no base damage, status buildup at an enemy, e.g. a burst-only spell): is it offensive?
**Options:** **A** a drain is an attack only (the heal pick skips any spell the offensive pick accepts); a status attack is offensive. **B** a drain may also serve as the heal (cast at an enemy when the caster is low); status attacks are offensive only if they also carry a debuff.
**Recommendation:** A. Final Fantasy's Drain / Osmose and Dragon Quest's drain spells are attack-menu spells in every entry; no mainline AI casts them "as a heal" at an ally (it would heal the enemy). Pokémon's Toxic / Will-O-Wisp are status moves the AI uses offensively; a 0-damage status attack is still an attack.
**Answer:** A (approved by the reference-backed default). A support-school spell's leftover buildup does not make it offensive (`SupportSkillRules` already reads it as 0).
**Notes for Claude:** applied in B-356b (`UAIDecisionManager::IsHealPick`, `IsOffensiveSpell`). Content found by the audit (empty damage spells, Enhancement-tagged attacks) is in `docs/PIE/B-356.md`.

### Q-21-audit — Party control: the deckbuilder's seat rule (audit §21)
**Status:** ANSWERED (Crown: follow the deckbuilder's rule) · **Raised:** 2026-11-03 (audit §21) · **Blocks:** —
**Question:** who commands each party member, solo and in co-op?
**Context:** PA-11 to PA-13 and PA-33 (`docs/Rules/`); the deckbuilder's seats: `CrownedDev/wor-deckbuilder` `docs/design/WoR_TCG_Pivot_Design.md` §8 items 23, 29 and 80.
**The deckbuilder's rule:** each seat is a player or an AI. An AI seat exists only when the table's owner adds it, its settings are fixed for the match (item 23, 80), and nothing is auto-filled. An empty seat's turns are taken by its side's players, rotating in seat order (item 29).
**This game's reading (as built):** a party member is commanded by its player. Solo, the player commands every member (Expedition 33 and Octopath do the same). In co-op, a member with no player of its own is commanded by its side's players in rotation. A member is AI only if the party leader sets it to AI before the fight; that setting is fixed during the fight. The per-member default Player / AI setting, the takeover rules and "Let AI finish" retire (flag obsolete); the switch command stays for debug. Ally AI difficulty becomes the AI seat's setting (default Medium, the deckbuilder's default).
**Answer:** as read above (Crown, 2026-11-03: follow the deckbuilder). Touches pillar 7's "ally AI" and D-026's wording.
**Notes for Claude:** job B-346 (built on the desktop 2026-11-04, in dev). Small choices made while building, all the deckbuilder's or the simplest reading (Crown may change any): an AI seat's *difficulty* is also fixed while a fight runs; seat settings persist across fights until the leader changes them; a claim by a player who has left the side falls back to the rotation. The co-op rotation is a headless rule (`SeatRules`) until B-232 brings the seats; an AI seat's difficulty isn't saved yet (B-348).

### D-137 — A run loadout is free (audit §22; changes D-021)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md` §22) · **Blocks:** —
**Answer (Crown):** you bring whatever fits the D-110 slot budget, free, as Hades does. Players already pay to upgrade gear. Gold is run money for in-run vendors only. B-116 (buying the loadout at run start) is dropped.
**What it changes:** D-021 and ER-16; Q-314's "every home piece goes on the run until B-116" becomes "the worn loadout within the slot budget goes on the run".
**Notes for Claude:** job B-347.

### D-138 — One save version while in dev (audit §23)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md` §23) · **Blocks:** —
**Answer (Crown):** while in dev there is one save version. `MIN_SUPPORTED` rises to `LATEST`; every old-shape reader (v3 / v4 gear lists, the party pouch and the rest) is deleted; older saves are wiped with a warning (D-060). The 14 `SaveGame`-tagged fields move into `FWoRSaveData` (D-059). From now on a save-format change bumps the version and the minimum together, with no migration code until the first public build.
**Notes for Claude:** job B-348. The CLAUDE.md Saves rule should carry the note (Crown to approve that edit).

### Q-348 — Which SaveGame tags move, and what happens to values that were tagged but never saved
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-348, cloud) · **Blocks:** —
**Question:** D-138 says "the 14 SaveGame-tagged fields move into FWoRSaveData". The code has 26 tagged class properties (pool 12, wallet 7 with B-333's Elemental and Pillar Essence, character 4, crystal inventory 2, evolution inventory 1), plus inert tags on struct fields. The pool's lists and the wallet's balances already travel in `FSavedPool` / `FSavedWallet`; the pool's own currency fields (`PoolGold` .. `PoolEssence`) are dead scaffolding with no writers (flagged OBSOLETE); the head-starts and the Broken Darkness flag were tagged but never saved.
**Options:** **A** remove every class-property tag; values already in the explicit structs stay as they are; the never-saved head-starts get a save home in a new **B-348b** (they have no persistent runtime holder today, so moving them needs one). Struct-field tags stay (inert: the save archive doesn't filter on them). **B** add the head-starts to `FWoRSaveData` now without a holder.
**Recommendation:** A. Unreal's own guidance (and D-059) is one explicit save path; Lyra and the Action RPG sample keep save data in explicit structs. Saving a field that nothing restores into would be a dead path.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built on the desktop 2026-11-04 (in dev) as save version 12 (B-333 took 11). Also saved there: B-346's AI seat difficulty (`FSavedPartyMember::AISeatDifficulty`, free inside the unreleased v12). The round-trip spec covers the wallet, pool and party fields; the character, crystal and evolution components had nothing saved to begin with (option A).

### Q-348b — Does a mid-fight Broken Darkness transformation outlast the fight or the session?
**Status:** ANSWERED (Crown, 2026-11-08; changed from the reference-backed default) · **Raised:** 2026-11-07 (B-348b, cloud) · **Blocks:** —
**Question:** B-348b asks whether a runtime Broken Darkness transformation (a Darkness caster's strain reaching 100% mid-fight, `UBrokenDarknessManager::TriggerTransformation`) should be saved. Today it lives on the fight's pawn (`UCharacterDataComponent::bIsBrokenDarkness`) and ends with it; a born Broken Darkness character comes from its asset and needs nothing saved.
**Options:** **A** the transformation lasts the fight only: nothing saved; the next fight starts the caster as Darkness with strain reset. **B** it stays until reverted, carried on the party member and saved.
**Recommendation:** A. A battle-only transformation is the well-liked pattern for a power state earned mid-fight: Final Fantasy VI's Trance and Final Fantasy IX's Trance end with the battle, as do Xenoblade's Talent Arts states; it keeps each fight's risk and reward inside the fight. The deckbuilder has no Broken Darkness transformation to compare.
**Answer:** **A**, by the reference-backed default (2026-11-07). Crown may change it. The head-starts are saved (B-348b); the transformation is not.
**Notes for Claude:** B-348b saves the head-starts only.
**Answer (Crown, 2026-11-08):** **B, and beyond the run.** Broken Darkness is persistent in and out of the run: a mid-fight transformation stays on the character across fights, across runs and in the save, until reverted (`UBrokenDarknessManager::RevertTransformation`, the un-transform path, gap 4.5). Built in B-348c (gap 4.4). The design line "strain accumulates across the whole run until it gives" is built with it: the run's strain carries fight to fight and clears at the run's end.
**As built (B-348c review, flag for Crown):** a transformation or revert writes the member's record at once. A **born** Broken Darkness character (`bBrokenDarknessInnate`) still starts every fight in Broken Darkness: its nature, so a revert lasts until the next spawn. If a born one should stay reverted too, the record needs a "reverted" mark; say so and it gets one.

### D-139 — One console naming rule (audit §24)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md` §24) · **Blocks:** —
**Answer (Crown):** every console command is `wor.<System>.<Verb>`, with one `Print` per system. Duplicates are removed outright, with no alias period. Every `docs/PIE/*.md` and Architecture doc naming an old command is updated, as is CLAUDE.md's debug-tools section (Crown to approve that edit).
**Notes for Claude:** job B-349, split by system (≤3 files per commit).

### Q-349 — Console names: what "one Print per system" allows, and the system names
**Status:** ANSWERED (confirmed by Crown, 2026-11-08) · **Raised:** 2026-11-07 (B-349, cloud) · **Blocks:** —
**Question:** D-139 wants `wor.<System>.<Verb>` and one `Print` per system. (1) Are verbs like `PrintState` / `PrintTiers` (already in the form, e.g. `wor.Combat.PrintState`) allowed beside a `Print`? (2) Which system names do the forty old flat names (`wor.PrintPool`, `wor.CompareStats`, `WoR.StrainSnapshot`…) go under?
**Options / as built (A):** (1) yes: one plain `Print` per system, other reads get their own verb (`PrintAll`, `PrintStarting`, `ShowStrain`, `Compare`); a true duplicate is removed (`wor.PrintCombatTuning`, the same print as `wor.Tuning.Print`). (2) the owning system's existing name where one exists (`Tuning`, `WorldStat`, `Elements`, `Pool`, `Inventory`, `Economy`, `Camera`, `Effects`, `Combat`, `UI`), else the class's subject (`BrokenDarkness`, `Scaling`, `Crystal`, `Attributes`, `Resistance`, `Stats`, `Tags`, `StatusBars`, `Grid`, `Turn`, `Stones`, `Weather`). Table in `docs/PIE/B-349.md`. **B** fold every `PrintX` into the system's one `Print` with arguments.
**Recommendation:** A. Unreal's own console groups by system with several verbs per group (`r.`, `stat`, `ShowDebug` sub-commands, `ai.debug.*`), and Lyra keeps `Lyra.<System>.<Verb>` with more than one read per system; merging reads behind arguments would change behaviour, which B-349 must not.
**Answer:** **A**, by the reference-backed default (2026-11-07). Crown may change any name.
**Notes for Claude:** built in B-349.
**Confirmed by Crown, 2026-11-08:** kept as built.

### D-140 — Legacy test actors go now; test-run hygiene (audit §25; changes D-067)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md` §25) · **Blocks:** —
**Answer (Crown):** remove `CombatOrchestratorTestActor`, `TurnManagerTestActor`, `SkillEffectManagerTestActor`, `HUDTestActor` and `SkillProjectileTestActor` now, with no PIE gate. Where an actor covers something no spec covers, the spec comes first in the same job. Any actor placed in a map or referenced by a Blueprint is listed for an editor step instead of deleted blind. The GAS parity specs are deleted with the enum path (D-121, B-042g). `test.sh` prints the 10 slowest tests. The quick balance sim runs in the nightly preset only. CLAUDE.md's Tests rule changes (Crown to approve that edit).
**Notes for Claude:** job B-350; the parity-spec delete rides with B-042g.

### Q-350 — Does the GAS parity check stay in the default test run?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-350 review, desktop) · **Blocks:** —
**Question:** D-140 moves the quick balance sim to the nightly preset. The cloud branch also gated `WoR.Balance.Sim.GASParity` (two seeds of the quick matchups on the enum path and on GAS) behind a preset, which D-140 doesn't ask for; the gating also crashed the default run (the status-break case used the runner the skip never built).
**Options:** **A** GASParity stays in the default run on the quick matchups (a preset widens it); only the targets sim is nightly. **B** gate both behind a preset.
**Recommendation:** A. D-140's reason is run time; the parity check is two short fights, and it is the one guard on the GAS migration until B-042g deletes the enum path (D-121). Lyra and the engine's own GAS test suites keep their parity / regression specs in the default run for the same reason.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** applied in B-350 on the desktop (the skip removed from `FBalanceGASParitySpec`).

### D-141 — Two sockets per weapon and adapter; fusions retire (audit round 3 §26; changes D-009, D-077)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md` §26, `chore/simplicity-audit` eb478300) · **Blocks:** —
**Answer (Crown):** every weapon and adapter has two sockets: an **element socket** (a gem or an evolution) and a **stone socket** (a stone). Fusions retire: the fusion items, their bonus formula, `FFusionId`, fusion wear and pricing, and D-077's counting rule. Enums are append-only, so their values are marked retired. Fusion wear goes with fusions; evolution wear stays (this narrows round 1's "§5 no change" note).
**What it changes:** D-009 (stones and fusions on rings), D-077 (what counts as "a crystal" for tier caps), the round-1 §5 note.
**Notes for Claude:** jobs B-351 (the two sockets: slot struct, loadout costs, validation, save bump with wipe per D-138) and B-352 (fusions retire); B-299's rename follows D-138 (no migration: a pre-rename save is wiped).

### D-142 — One stat stone kind (audit round 3 §27)
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (`docs/analysis/SimplicityAudit.md` §27) · **Blocks:** —
**Answer (Crown):** one `StatStone` kind with a sub-stat field. The old single-stat stone members map to it on load (append-only: old values marked retired). Damage, Ability and Healing stones stay.
**Notes for Claude:** job B-353, after B-351 / B-352.

### D-143 — Crystal tier caps retire, except one S crystal per battle loadout (audit round 3 §28; changes D-072)
**Status:** DECIDED (Crown, 2026-11-04) · **Raised:** 2026-11-04 (`docs/analysis/SimplicityAudit.md` §28) · **Blocks:** —
**Answer (Crown):** D-072's crystal tier caps retire. The only cap left: at most one S-tier crystal equipped in a battle loadout. Inventory, pouch, storage and owned crystals have no tier caps. Other limits stay: the D-110 point budget and item limit, skill slots by tier, the 10-slot pouch, D-115, D-116 and presets. Skills stay attached to gear; gear with built-in skills can be overridden (under review as audit §37).
**Notes for Claude:** job B-354 (loadout validation, constants, Rules 01). B-313's per-fight band counts (Q-313(2)) follow it.

### D-144 — Bosses: one rule list (audit round 3 §29)
**Status:** DECIDED (Crown, 2026-11-04) · **Raised:** 2026-11-04 (`docs/analysis/SimplicityAudit.md` §29) · **Blocks:** —
**Answer (Crown):** a boss has one rule list instead of separate phases and triggers. Each rule is when → condition → result; "go to the next phase" is one of the results. It uses D-130's shared condition set, on the deckbuilder's model.
**Notes for Claude:** job B-355 (built on the desktop 2026-11-04, in dev; Q-355 has the as-built choices); moments and the retirement in B-355b.

### D-145 — One skill-slot list per weapon or crystal; built-ins replaceable (audit round 3 §37; changes CL-20)
**Status:** DECIDED (Crown, 2026-11-04) · **Raised:** 2026-11-04 (`docs/analysis/SimplicityAudit.md` §37) · **Blocks:** —
**Answer (Crown):** each weapon or crystal has one skill-slot list (F 1 to S 6). Built-in skills pre-fill it and the player can replace any of them; a replaced built-in is remembered on the item and can be restored. An Ability Stone adds slots to the same list. The locked flags, the position merge and the separate stone list retire. Not the audit's "built-ins can't be replaced" version.
**Notes for Claude:** combined with B-351 (the two sockets).

### D-146 — Three spell schools: Conjuration, Enhancement, Restoration (audit round 3 §31; corrected by Crown, 2026-11-04) — **superseded by D-163 (six schools, 2026-11-05)**
**Status:** DECIDED (Crown, 2026-11-04; corrected by Crown, 2026-11-04) · **Raised:** 2026-11-04 (`docs/analysis/SimplicityAudit.md` §31) · **Blocks:** —
**Answer (Crown, corrected 2026-11-04):** spell schools stay as exactly three: **Conjuration** (the damage school, in Destruction's place), **Enhancement**, **Restoration**. Existing schools map onto them (enum append-only: the others marked retired): old Destruction and old Conjuration both map to Conjuration; Enhancement and Restoration stay. Schools are player-facing labels shown on spells (LOCTEXT name table). The AI decides from a spell's actual effects, not its school (folded into B-345). Re-tagging the spell assets is an editor step.
**Before the correction:** the three were Destruction, Enhancement, Restoration, and Conjuration was retired onto Enhancement (Q-356 as first built in B-356). B-356c applies the correction.
(Audit §30: **no change** — the class innate resistance table stays as class identity, D-005; the Resonator is the utility class with lower resistance; no class passives.)
**Notes for Claude:** job B-356 (built on the first wording); B-356c applies the correction; the AI part rides with B-345.

### D-147 — An evolution attaches to the character, a weapon or an adapter; one cost; one resolve path (audit round 3 §32; corrects the audit)
**Status:** DECIDED (Crown, 2026-11-04) · **Raised:** 2026-11-04 (`docs/analysis/SimplicityAudit.md` §32) · **Blocks:** —
**Answer (Crown):** an evolution can attach to the **character**, a **weapon** or an **adapter**. It has one D-110 cost wherever it goes (the separate cost rows retire). In code, "standalone" becomes "attached to the character's own slot", so every reader resolves one thing: an evolution attached to X. On a weapon or adapter it gives only its passive skills, and only while that item is infused at **level 2** (corrected by Crown, 2026-11-04; nothing at L0 or L1); on a weapon it sits in the element socket (D-141).
**The deckbuilder's rule (cited):** `CrownedDev/wor-deckbuilder` `docs/reference/02-enums.md:65` (an Evolution "attaching it to the Character costs 1 Action + its EN"), `:447` (`WhenAttached`: "an Evolution to a vessel or the Character … even on an Evolution on a vessel, whose other triggered rows stay off"), `:63` (an Evolution on the Character licenses spells of its element). The deckbuilder allows all three placements, which the audit missed.
**Notes for Claude:** job B-357, after B-351 (sockets) and B-356.

### Q-357 — An evolution's one cost, and B-357 in parts
**Status:** ANSWERED (Crown, 2026-11-08; part (1) changed from the reference-backed default) · **Raised:** 2026-11-07 (B-357, cloud) · **Blocks:** —
**Question:** D-147 gives an evolution one D-110 cost wherever it attaches. Today it adds 2 on a weapon (1 → 3), 1 on an adapter (1 → 2) and costs 2 on the character's own slot. Which one cost? And B-357 also asks for one resolve path and "only passives, only at infusion level 2" on gear: one job?
**Options / as built (A):** (1) **2**, the cost it already has on the character and on a weapon: an evolved adapter goes from 2 to 3, the gear's base cost on top as for every attachment. **B** 1 (weapon 2, character 1). (2) parts: **B-357** the one cost (this branch); **B-357b** the one resolve path ("an evolution attached to X") and the gear rule (only its passive skills, only while the item is infused at level 2).
**Recommendation:** A / A. The deckbuilder charges an Evolution its own cost wherever it attaches (`docs/reference/02-enums.md:65`, "1 Action + its EN"), and 2 already holds in two of the three places; the resolve path touches over two hundred reads and is checkable on its own, as Q-351 sliced B-351.
**Answer:** **A / A**, by the reference-backed default (2026-11-07). Crown may change either. Note for data: a Resonator loadout with an evolved adapter can now be over budget; data validation lists it. The same constant sets an owned adapter's storage size, so an evolved adapter also takes 3 storage slots (inventory cap, the shop's "no room" check), not 2.
**Answer (Crown, 2026-11-08):** part (1) **changed**: one rule, frame + attachment. A **weapon frame costs 1** (it brings abilities); an **adapter frame costs 0**; a **crystal / stone / fusion adds 1**; an **evolution adds 2 wherever it sits**, and costs 2 on its own in the slot. So bare weapon 1, weapon + crystal 2, weapon + evolution 3, adapter + crystal 1, **adapter + evolution 2 (not 3)**, evolution alone 2: today's numbers, now explained by one rule (the 2 → 3 change and its storage-size note are undone). Part (2), B-357b's slicing, kept. Also **Generic budget 6 → 5** (amends D-110): at most one evolved weapon, beside an evolved adapter (3 + 2) or a crystal weapon (3 + 2); two evolved weapons (6) are refused.
**Notes for Claude:** B-357 built the cost (constants `WEAPON_FRAME_COST`, `ADAPTER_FRAME_COST`, `CRYSTAL_ATTACHMENT_COST`, `EVOLUTION_SLOT_COST`); B-357b added under it in the backlog.
**Answer (Crown, 2026-11-08, final; supersedes the line above where they differ):** weapon frame **1** (it brings abilities); adapter frame **0**; a crystal / stone / fusion attached **+1**; an evolution attached to gear **+2** (evolved weapon 3, evolved adapter 2), where it gives its **passive** abilities (B-357b's gear rule); an evolution **on its own**, straight in the loadout slot, **3** (`EVOLUTION_PRIMARY_SLOT_COST` 2 → 3, the one value that changes from today). Budgets: **Refractor 3** (1 item: an evolution alone, an evolved weapon or an evolved adapter all fit), **Generic 5** (was 6; 2 items), **Resonator 5** (1 weapon, any adapters). **No one-evolution-per-loadout rule**: the budget is the only limit (an evolution alone + an evolved adapter = 5 is allowed).

### Q-357b — "Only while that item is infused at level 2": what that means, and B-357b in parts
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-357b, cloud) · **Blocks:** —
**Question:** D-147: on a weapon or adapter an evolution gives only its passive skills, "only while that item is infused at level 2". Gear has no infusion level of its own: infusion is a charge on one action (L0 / L1 / L2, D-126). (1) What does "the item is infused at level 2" mean? (2) The one resolve path touches about two hundred reads: one job?
**Options / as built:** (1) **A** per action: the gear evolution's passive skills act on an action **that item powers at charge level 2** (its crystal is the infusion source, or it is the weapon or adapter the action comes from), and on nothing else; at fight start (charge 0) a gear evolution adds no effects. **B** a lasting item state: the item counts as "infused at L2" for the rest of the fight after its first L2 action. **C** a gear upgrade level (+2) instead of the charge. (2) parts: **B-357b part 1** the resolve path (`ULoadoutComponent::GatherAttachedEvolutions`, `WoREvolutionPlacement`) and the effect readers on it (behaviour unchanged); **B-357c** the L2 action turning the gear evolution's passives on for that action, gear evolutions no longer giving stats or resistance (D-147: "only its passive skills"), and the remaining readers of the old weapon-socket read.
**Recommendation:** (1) A: it reads D-147 literally with the one infusion system the game has, and a fully charged hit waking extra effects is a well-liked pattern (Elden Ring's charged Ash of War and heavy attacks add effects only when held to full; Monster Hunter's charge blade empowers on full charge). The deckbuilder (`docs/reference/02-enums.md:447`) keeps an Evolution's `WhenAttached` rows on a vessel and its other triggered rows off; Crown's L2 gate (D-147) narrows when those rows act. B adds state to track; C reinterprets "infused". (2) A, as Q-351 sliced B-351.
**Answer:** **A / A**, by the reference-backed default (2026-11-08). Crown may change either; the level is a named constant (`WoREvolutionPlacement::GEAR_PASSIVES_CHARGE_LEVEL`).
**Notes for Claude:** B-357b part 1 built the resolve path; new row B-357c.

### Q-357d — An evolution in an apparel socket: which action does it power?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-357d) · **Blocks:** —
**Question:** Q-357b A gives a gear evolution's passive skills to an action **that item powers** at charge level 2. A weapon powers its own abilities and anything infused from its socket; an adapter, anything infused from its socket. Apparel (D-164) has a socket that can hold an evolution, but no action comes from it and it is no infusion source. When does an apparel evolution's passive act?
**Options:** **A** on every action its wearer charges to L2 (apparel is worn, so it is in on every action). **B** never (no action comes from apparel; the socket only gives its element). **C** at fight start, like the character's own slot.
**Recommendation:** A. Worn gear that adds effects to charged actions is a liked, familiar pattern (Elden Ring's talismans that boost charge attacks, e.g. the Axe Talisman; Monster Hunter's armour skills such as Focus that act on charged attacks). B makes the apparel evolution socket do nothing, against D-164 ("its passives"); C breaks D-147 (gear gives its passives only at L2).
**Answer:** **A**, by the reference-backed default (2026-11-09). Crown may change it: `WoREvolutionPlacement::PowersAction` (Apparel case).
**Notes for Claude:** B-357d. Only lasting passives (every payload permanent) come on for the action, as on a mid-fight gear swap (Q-081); a gear evolution's trigger-gated rows stay off on gear, as the deckbuilder keeps a vessel's other triggered rows off (`02-enums.md:447`).

### D-148 — One Physical resistance column (audit round 3 §33)
**Status:** DECIDED (Crown, 2026-11-04) · **Raised:** 2026-11-04 (`docs/analysis/SimplicityAudit.md` §33) · **Blocks:** —
**Answer (Crown):** one Physical resistance column. Slash, Pierce and Impact stay as subtypes (D-037); each subtype only picks its break (SB-19 to SB-21). Saves stay append-only.
**Notes for Claude:** job B-358.

### D-149 — Weather: one baseline (audit round 3 §34)
**Status:** DECIDED (Crown, 2026-11-04) · **Raised:** 2026-11-04 (`docs/analysis/SimplicityAudit.md` §34) · **Blocks:** —
**Answer (Crown):** the trial's element sets the weather on the map and in battle (B-189); in combat a boss phase change steps it (D-098). The leader-HP tug-of-war in `UWeatherStateManager` retires (flag OBSOLETE).
**Notes for Claude:** job B-359.

(Audit round 3 closing notes, Crown 2026-11-04: **§36** — the item-strengthening routes are upgrade, attach and merge (crystals only), which follows from D-141 and D-147, so nothing new to build; **downgrade stays** (ER-27) for essence back and respeccing. **§35** (skins / outfits) is **parked**, not to be built. **§30** no change. Round 3 = D-141 to D-149.)

### D-150 — Co-op party: three at most, your own character, no empty seats, a joiner takes an AI seat the host picks (amends B-232 / Q-232)
**Status:** DECIDED (Crown, 2026-11-04, via the brain; point 4's host choice added the same day) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):**
1. A party is **at most 3** characters (the code's cap matches: `PartyConstants::MAX_PARTY_MEMBERS` = 3).
2. Each player **picks their own character before joining**. Two players may bring the **same character**: separate copies with their own gear, not one shared instance. B-232's "two players can't claim one character" stays only as **one party member, one controller**.
3. **No unclaimed members in multiplayer**: every slot is a player's character or an AI seat. The unclaimed-member rotation (B-232, the Q-21-audit reading of the deckbuilder's item 29) is dropped.
4. A player **joining mid-run takes an AI seat's place; the host chooses which AI seat** (not automatic). That AI member's gear and inventory go to the **host's inventory** (it is the host's run; the host can hand gear to friends). If no AI seat is free, the party is full and the join is refused. Until the real screen exists, a plain C++ placeholder for the host's choice (the PIE sheet says how to open it).
**Reference check:** Q-360 (the deckbuilder keeps and rotates empty seats; this game does not: Crown's rule stands).
**Notes for Claude:** job B-360 (after B-328). Solo play is unchanged (one player commands every member; AI seats as B-346).

### D-151 — Action Speed and Spell Speed stay separate (reverses the "one Speed" part of D-123)
**Status:** DECIDED (Crown, 2026-11-04, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** Action Speed (Body) and Spell Speed (Mind) stay two sub-stats. A mage with fast spells should not get fast physical attacks: the two specialisations differ. The rest of D-123 (pillars only; sub-stats from the asset and gear) stands.
**What it changes:** B-331 (one Speed, slice 1, merged into dev 2026-11-04 as 61e8a26d) is undone by **B-331r**: a proper revert of the merge's effect (no history rewriting), so Action Speed narrows the attack defense windows and Spell Speed the spell windows, as before B-331; the Water break and the Ice wording (D-088) are re-checked against both. B-331b (one Speed, part 2) is dropped: every item of it was the speed merge. Q-331 is superseded.
**Notes for Claude:** B-331r after B-360.

### D-152 — A run-only recruit shares the host's inventory (amends Q-316b, Q-322, B-076)
**Status:** DECIDED (Crown, 2026-11-04, via the brain; the co-op holder corrected to the host the same day) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** a recruit found in a run (D-026, B-076) joins the party and is looked after by it, as in Final Fantasy XIII: **its inventory is the host's and the host's is its**. It has no pouch, gear or skills of its own: whatever it holds was always the host's. When it leaves at run end, everything it had **stays with the host**, nothing lost and nothing duplicated. It **can trade skills** like any member. In co-op, recruited AI teammates are handled by the **host** (their inventory is the host's; at run end everything stays with the host).
**What it changes:** Q-316b point 2 (recruits traded no skills: now they do); Q-322 (a recruit gets no 10-slot pouch of its own: it uses the host's); B-076's run-end handling (nothing a recruit held is dropped). Q-321 point 1 (a recruit draws the whole armoury, its pickups go to the party leader) already fits solo play. Built in **B-361**.
**Assumption (flag for Crown):** "the host's" inventory means the host's own character in the party (the party leader in solo play): its pouch is the one a recruit uses, and gear or skills a recruit holds at run end go to it.
**Notes for Claude:** B-361, at the top of the queue.

### D-153 — Trading between players: gear yes and for good, skills no (amends B-316b, Q-316b)
**Status:** DECIDED (Crown, 2026-11-04, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** players may trade **gear**: a traded piece is no longer yours (ownership moves to the receiver for good). **Skills cannot be traded between players.**
**What it changes:** B-316b's give / ask for a skill between two players' members goes (Q-316b point 3: "another player's member waits for the co-op screen" becomes "refused"). Recruits share the host's inventory (D-152), so they count as the host's.
**Assumption (flag for Crown):** moving skills between characters **one player** owns is unchanged (give and ask stay for them).
**Amended by D-154 (2026-11-04):** a player may still **teach** a learned skill to another player for Mentor Tokens (the learner gets its own copy, the teacher keeps theirs).
**Notes for Claude:** the code change is folded into B-361.

### D-154 — Teaching a skill to another player with Mentor Tokens (amends D-153)
**Status:** DECIDED (Crown, 2026-11-04, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** skills still can't be **given** between players (D-153), but a player can **teach** a skill they have learned to another player by spending **Mentor Tokens**, a new currency. The learner gets **its own copy**; the teacher **keeps theirs**. Mentor Tokens are earned **only by playing together**: finishing co-op runs and boss fights with other players. References: Monster Hunter's co-op rewards, Destiny's mentoring.
**What it changes:** an eighth balance next to D-125's seven (Gold, Prisms, Diamond, Gear / Skill / Elemental / Pillar Essence), so a save version bump (D-138). Exact earn and teach amounts: **Q-361b** (reference-backed default). Built in **B-361b** (after B-361: it needs D-153's player check).
**Notes for Claude:** B-361b. Teaching makes a new skill instance for the learner (a learn, not a move), so "one copy per character" still holds; it never moves the teacher's.

### Q-361 — A leaving recruit's own skills, and who "the host" is
**Status:** ANSWERED (Crown's ruling D-152 applied by the brain, 2026-11-04) · **Raised:** 2026-11-04 (B-361) · **Blocks:** —
**Question:** D-152 sends everything a recruit held to the host at run end. (1) Do the skills its asset started with count, or only skills it learned in the run? (2) Who is "the host"?
**Answer:** (1) **All of them**: its asset's starting skills stay with the host too (under D-152 everything a recruit had was always the host's). (2) The host's own character in the party: the party leader in solo play, the hosting player's character in co-op.
**Notes for Claude:** B-361.

### Q-361c — A recruit's skill the host already knows, and the items a recruit's preset carried
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-361) · **Blocks:** —
**Question:** (1) At run end a recruit's skill goes to the host, but the host may already know it (one copy per character, D-111) or have no room. (2) A recruit's authored preset listed fight items (B-313 put them in its own pouch); it has no pouch now. Do they join the host's?
**Options / as built:** (1) **A** the host keeps its own copy and the recruit's goes (logged); a full host loses the overflow the same way. **B** the copy passes to another of the host player's members. (2) **A** no: a recruit brings no items, as it brings no gear (D-026, "ungeared"); it fights with the host's pouch. **B** they join the host's pouch once.
**Recommendation:** (1) A: Final Fantasy XIII's party shares one inventory and a guest's departure never duplicates anything; the host still knows the skill, so nothing is lost to the player, and the 50-skill cap is not reached in a run. (2) A: Final Fantasy XIII and Persona 5 guests use the party's items and bring none of their own; it matches D-026's ungeared recruit.
**Answer:** **A, A**, by the reference-backed default (2026-11-04). Crown may change either.
**Notes for Claude:** B-361.

### Q-361b — Mentor Tokens: how many a co-op run or boss pays, and what teaching costs
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (D-154) · **Blocks:** —
**Question:** D-154 leaves the amounts open. (1) What earns tokens, and how many? (2) What does teaching cost? (3) Whose wallet holds them?
**Options / as built:** (1) **A** each player who finishes a co-op run (two or more players to the end) gets 1 token, and 1 more for each boss beaten with another player in the party; nothing in solo play. **B** tokens scaled by trial difficulty. (2) **A** a skill costs tokens by its tier: 1 at F, one more per tier above (S the most). **B** one flat price. (3) **A** the player's own wallet (`AWoRPlayerState`, banked like Prisms), never shared with the party. **B** per character.
**Recommendation:** (1) A: small fixed payouts for finishing together, as Final Fantasy XIV's roulette bonus pays extra when a first-timer is in the party, and Monster Hunter World's co-op hunts pay the same rewards to every hunter who carts home with the group; a run, not a single fight, so leaving early earns nothing. (2) A: the tier is already this game's price ladder for skills (B-333 prices a spell by its tier), so a stronger skill costs more to teach. (3) A: the tokens reward the player, as D-154 says ("playing together"), and D-153 treats skills between players as the player's business.
**Answer:** **A, A, A**, by the reference-backed default (2026-11-04). Crown may change any of them; the numbers sit in named constants for tuning.
**Notes for Claude:** B-361b.

### D-155 — Losing a fight: a wipe costs run pillar points; the run ends after 3 boss losses or 5 wipes (replaces D-002's "lose = back to the hub"); the cost amended by D-160
**Status:** DECIDED (Crown, 2026-11-04, the feel interview, `Design/FeelGuide.md` row 7, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** a party wipe costs **run pillar points only** (points gained in this run; never the asset's levels, the head start or anything kept): **up to 1** for a loss to a normal enemy, **up to 2** to a mini-boss, **0** to the main boss. You come back at the **last rest spot used**, with the enemy **still there**. The run ends, back to the hub, after **3 losses to the main boss or 5 wipes in all** (Hades' Death Defiance style: a few second chances per run, then the run is over).
**Reference check:** *deckbuilder*: no runs or wipes; its loss rule is "losing is discouraging, never punishing" (a defeat pays reduced gold, `wor-deckbuilder/docs/design/WoR_TCG_Pivot_Design.md` PvE section). D-155 fits that spirit (a small, run-only cost); no conflict. *Rulings*: replaces D-002's lose half (ER-12, Cx-2; B-072 never built it, BLOCKED on B-003). D-043 stands (a rest spot revives fallen members). *Code*: a loss returns to the trial like a win (`Trial/BattleGameMode.cpp` `HandleCombatEnd` -> `ReturnToTrial`); run pillar points live on `UCharacterDataComponent` (earned + bought on top of asset + head start, reset by `ResetRunWorldStats`); the rest spot is not built yet (B-187), so until it is the respawn point is the trial's start.
**Amended (Crown, 2026-11-04, D-160):** a wipe **no longer costs pillar points**: the run's whole Prism balance drops where the party fell instead (D-160). The rest stands: back at the last rest spot used, the enemy still there, the run ends after 3 main-boss losses or 5 wipes in all.
**Defaults taken (reference-backed, Crown may change):** Q-155.
**Notes for Claude:** job B-362 (built); the point loss is removed by B-362b.

### Q-155 — A wipe: whose points, which pillar, which enemy state, which wipes count
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (D-155) · **Blocks:** —
**Question:** D-155 sets the costs and limits. (1) Is "up to 1 / 2" per character or for the party? (2) Which pillar loses the point? (3) Is the enemy back at full health? (4) Does a main-boss loss count toward the 5 wipes? (5) Where do you come back before any rest spot is used?
**Options / as built:** (1) **A** per character: each member loses up to that many of **its own** run points (a member with none loses nothing). **B** the party loses that many in all. (2) **A** the pillar with the most run points (over-cap points first, D-157; a tie goes Mind, Body, Spirit). **B** random. (3) **A** the enemy team is back whole, at full health (the fight starts over). **B** it keeps its damage. (4) **A** yes: every wipe counts toward 5; a main-boss loss also counts toward its own 3. **B** separate counters. (5) **A** the trial's start. **B** the hub.
**Recommendation:** (1) A: Elden Ring Nightreign takes a level from each player who dies, each their own, not a shared pool; it matches B-223b's per-character levels. (2) A: taking from the highest pillar never empties a small one first and is predictable, which Nightreign's one-level loss is too. (3) A: Dark Souls' bonfire rule (the enemies are back whole when you return), widely understood. (4) A: Hades counts every death against one run; one counter is the clearest. (5) A: the trial's entrance is where a Nightreign expedition starts; the hub would end the run.
**Answer:** **A, A, A, A, A**, by the reference-backed default (2026-11-04). Crown may change any of them; the costs and limits are named constants.
**Superseded in part (D-160, 2026-11-04):** (1) and (2) no longer apply: a wipe takes no pillar points. (3), (4) and (5) stand.
**Notes for Claude:** B-362; B-362b removes (1) and (2).

### Q-155b — Losing a fight: the revive, the fight's rank, and the parts waiting on other jobs
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-362) · **Blocks:** —
**Question:** D-155 leaves four small things open. (1) The whole party is down after a wipe, and D-043 keeps a fallen member out until a rest spot revives it: who is up when it comes back? (2) A fight with a mini-boss and normal enemies: which rank sets the cost? (3) Is an Elite a normal enemy for the cost? (4) Over-cap points (D-157, B-364) and rest spots (B-187) do not exist yet: what does B-362 do meanwhile?
**Options / as built:** (1) **A** everyone, at full HP and EP (the rest spot's revive, D-043, applied to the whole party); **B** one member. (2) **A** the fight's hardest rank (`GetPendingRank`, as the fight's flee rule); **B** each enemy's own rank. (3) **A** yes, 1; **B** between normal and mini-boss. (4) **A** take run points only from what exists (earned and bought levels); the run remembers a last rest spot id (empty = the trial's start) for B-187 to set and place the party at; **B** wait for both.
**Recommendation:** (1) A: Hades and Dark Souls both bring you back whole after a death; a wipe that leaves the party unable to fight would end the run by softlock, not by D-155's limits. (2) A: it is already how the flee rule reads the fight (D-091). (3) A: an Elite is "a beefier normal fight" (Q-224). (4) A: both gaps are small hooks and each later job fills its half.
**Answer:** **A, A, A, A**, by the reference-backed default (2026-11-04). Crown may change any of them.
**Superseded in part (D-160, 2026-11-04):** (2) and (3) set the pillar-point cost by rank, which is gone (a wipe drops the run's Prisms whatever the rank); (4)'s over-cap half goes with it. (1) and the rest-spot half of (4) stand.
**Notes for Claude:** B-362. Left for B-364: over-cap points first (`DefeatRules::PickPillarToLose` has the TODO); for B-187: call `UTrialRunSubsystem::NoteRestSpotUsed` and place the returning party at `GetLastRestSpot()`. Levels dropped but not yet placed (`UnspentLevels`) are not taken by a wipe: only placed run points are (as built).

### Q-362b — The Prism drop (D-160): where it lies, whose wallet, and a fight with no map team
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-362b, desktop) · **Blocks:** —
**Question:** D-160 says the run's Prisms drop "where the party fell" and beating "that enemy" recovers them. Four small things are left: (1) what marks the place; (2) whose balance drops in co-op; (3) a fight that came from no map team (a debug or scripted fight); (4) a wipe with nothing in hand.
**Options / as built:**
- (1) **A** the drop is keyed to the fight's map teams (`PendingEncounterSources`); winning any later fight that includes one of them recovers all of it (the enemies come back whole after a wipe, D-155). **B** a spot on the map the party must walk to.
- (2) **A** the local player's wallet for now (the run balance lives there); every player's wallet once co-op fights land (TODO(D-103)). **B** wait for co-op.
- (3) **A** it still drops (D-160 has no exception), with a warning in the log that it cannot be recovered. **B** nothing drops.
- (4) **A** a wipe with no Prisms in hand still replaces the earlier drop, which is lost (the Souls rule: dying again before reaching the bloodstain loses it, whatever you carry now). **B** an empty wipe keeps the earlier drop.
**Recommendation:** A throughout. Dark Souls' bloodstain and Elden Ring's runes (widely praised) tie the loss to where you died, which here is the fight; Hollow Knight's Shade does the same by making you beat the thing that holds your money. (3) only happens outside the real trial flow.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-362b. The pillar-point rules (`DefeatRules::GetPointsLost`, `PickPillarToLose`, `UTrialRunSubsystem::LoseRunPoints`) are OBSOLETE with no game caller; delete in the sweep after PIE.
**Superseded by Crown (2026-11-04, D-160 change):** (1) the drop is a pickup at the spot where the party fell, not keyed to the fight's map teams; (2) in co-op every player drops their own Prisms and has their own pickup there (B-235), not only the local wallet; (3) a fight with no map team drops at the spot like any other and is recoverable. (4) stands (a wipe before the pickup loses the earlier drop). Job B-362c.

### Q-362c — The Prism pickup as built: whose spot, a fight off the map, and standing on it
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-362c, desktop) · **Blocks:** —
**Question:** three small things D-160's pickup leaves open: (1) which spot is "where the party fell"; (2) a fight started off the trial map (debug, scripted) has no spot; (3) the party can come back standing on the pickup (the fall spot at the trial's start).
**Options / as built:**
- (1) **A** the leader's pawn (the first local player's) on the trial map at the moment the fight starts (`UTrialRunSubsystem::EnterEncounter`). **B** the enemy team's spot.
- (2) **A** the pickup lies at the trial's start (the first PlayerStart). **B** it lies nowhere and is lost.
- (3) **A** a pawn that arrives on it takes it only after stepping out and back in, or with the interact key. **B** it is taken at once.
**Recommendation:** A throughout. Dark Souls and Elden Ring put the bloodstain where you stood, not on the enemy; Hollow Knight's Shade waits at the spot even if it is the bench room. Arriving on it and grabbing it unseen would hide the pickup the player is meant to walk to.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-362c. Co-op: one pickup per player in B-235.

### D-156 — Levelling in a run: points drop from enemies and are bought with Prisms at rest spots (Nightreign's runes and sites of grace)
**Status:** DECIDED (Crown, 2026-11-04, the feel interview, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** in-run levelling follows Elden Ring Nightreign's runes and sites of grace: **enemies have a chance to drop pillar points**, and **Prisms** (the run currency; called Gold before D-159) **buy extra pillar points at rest spots**. This changes today's "after a fight, choose where each level goes" flow.
**Reference check:** *deckbuilder*: no pillar levelling; nothing to compare. *Rulings*: amends D-102 / Q-223 / B-223b (drop odds and per-character drops stay; the after-fight prompt goes; the run vendor's level sale, ER-24, moves to the rest spot). *Code*: drops are rolled at the win (`Trial/TrialGate.cpp` `RollLevelDrops`), wait in the run and are placed by `wor.UI.LevelDrop` (`Trial/LevelDropPlacement.cpp` `TryPlaceLevel`); the vendor sale is `UEconomyService::BuyWorldStat` (50 Prisms, +25 each); the rest spot is B-187.
**Assumption (flag for Crown):** as at a Nightreign site of grace, a character's dropped points are **placed at a rest spot** (that is where you choose the pillar), not after each fight.
**Confirmed (Crown, 2026-11-04):** dropped points bank as a run balance per character (**unspent points**) and are placed only at a rest spot. **The rest-spot level screen:** it shows the character's current **Mind / Body / Spirit** and its **unspent point count**; a point is placed straight onto a pillar (a **+** next to each of Mind, Body and Spirit); one **Purchase point** button shows its Prism cost (Q-156's ladder) and adds an unspent point. B-363's placeholder screen is exactly that.
**Defaults taken (reference-backed, Crown may change):** Q-156.
**Notes for Claude:** job B-363.

### Q-156 — Drop rates and rest-spot prices for pillar points
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (D-156) · **Blocks:** —
**Question:** D-156 asks for drop rates and prices. (1) What drops, how often? (2) What does a point cost in Prisms (Gold before D-159) at a rest spot? (3) Does the run vendor still sell them?
**Options / as built:** (1) **A** Q-223's odds, per character (B-223b): a normal enemy 10 % at F rising to 30 % at S, an elite double; a mini-boss or boss 1 (F to D), 2 (C, B) or 3 (A, S). **B** new odds. (2) **A** ER-24's ladder at the rest spot: 50 Prisms for a character's first bought point this run, +25 for each one after, per character. **B** a flat price. (3) **A** no: points are bought only at rest spots (one place, as Nightreign levels only at a site of grace); the vendor's sale is flagged OBSOLETE. **B** both.
**Recommendation:** (1) A: the numbers are already tuned against the cap of 7 per pillar (about 6 to 10 levels over a 3-floor run, Q-223), the Hades / Dead Cells pattern (rare from normal enemies, guaranteed from bosses). (2) A: a rising price per level is Nightreign's (and Elden Ring's) rune cost curve, and the ladder already exists. (3) A: Nightreign's one levelling place makes rest spots matter.
**Answer:** **A, A, A**, by the reference-backed default (2026-11-04). Crown may change any of them; every number stays a tuning row.
**Notes for Claude:** B-363.

### D-157 — Over the pillar cap: more points still go into Mind, Body or Spirit and lift that pillar's sub-stats
**Status:** DECIDED (Crown, 2026-11-04, the feel interview, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** a character at the pillar cap who gets more pillar points can still put them into Mind, Body or Spirit. Each **over-cap point raises the value of every sub-stat point under that pillar**.
**Reference check:** *deckbuilder*: no pillars; nothing to compare. *D-118 (Combat Tier)*: no conflict: Combat Tier is the average tier of gear and skills and "changes nothing about Mind, Body and Spirit"; over-cap points don't enter it. *Pillar 6 (no level wall, `Design/DesignPillars.md`)*: unlimited over-cap points would widen the gap between a maxed and a low character with nothing gear can answer, so a **limit is needed** (Q-157). *Code*: the cap is 7 per pillar (`WorldStatConstants::LIVE_MAX` = `StatConstants::MAX_WORLD_STAT_LEVEL`, B-222), every add clamps at it; a pillar level gives no sub-stat points (D-123), sub-stats come from the asset and gear, so "the value of a sub-stat point" is a new multiplier on a pillar's sub-stats. Over-cap points are run points and reset at run end like the rest.
**Defaults taken (reference-backed, Crown may change):** Q-157.
**Notes for Claude:** job B-364.

### Q-157 — How far over the cap, and how much each point lifts
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (D-157) · **Blocks:** —
**Question:** (1) How many over-cap points can a pillar take? (2) How much does each raise the pillar's sub-stat points? (3) Do over-cap points count toward the 21 total?
**Options / as built:** (1) **A** at most 3 per pillar (a pillar reads 7 + 3). **B** no limit. (2) **A** +5 % to every sub-stat point under that pillar per over-cap point (at most +15 %). **B** +10 %. (3) **A** no: they sit on top of the 21 (the cap stays the 21 a normal run can reach).
**Recommendation:** (1) A: pillar 6 needs a ceiling; Diablo III's Paragon points past the level cap were liked for keeping every kill worth something, and its later caps on most Paragon categories kept the gap from running away. (2) A: small steps keep gear and build (pillar 6) the bigger lever: +15 % at most is less than one tier step of gear. (3) A: the cap of 7 per pillar and 21 in all stays the baseline (`analysis/BaselineNumbers.md`); over-cap is the reward past it.
**Answer:** **A, A, A**, by the reference-backed default (2026-11-04). Crown may change any of them; the limit and the step are named constants.
**Notes for Claude:** B-364. A wipe takes over-cap points first (Q-155); moot since D-160 (a wipe takes no pillar points).
**As built (B-364, flag for Crown):** the +5 % multiplies the pillar's composed value (`GetEvolutionModified{Mind,Body,Spirit}`), which every reader of that pillar uses: the sub-stats, and also the pillar's other uses (turn speed, `TurnManager.cpp`; the damage multiplier, `DamageCalculator.cpp`; the pillar's part of MaxHP / MaxEP). That is the simplest "one multiplier" (D-157); if only sub-stat points should rise, the multiplier moves into each sub-stat getter instead.

### D-158 — Flawless Parry: every hit of one enemy attack or spell perfectly defended
**Status:** DECIDED (Crown, 2026-11-04, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** **Flawless Parry** is the name for perfectly defending **every hit of one enemy attack or spell** (Expedition 33 has a similar idea: parrying every hit of an enemy's combo answers with a counter). It is a **condition** in the condition system (`Architecture/ConditionSystem.md`) that skills, reaction triggers and hidden conditions can check ("on Flawless Parry"). The name is a shared game word, so it lives in the C++ LOCTEXT name table (`WoRGameNames`, D-062).
**Reference check:** *deckbuilder*: no real-time defense; nothing to compare. *Rulings*: Guard on Perfect timing is the parry (D-084, B-168; a Perfect Guard takes nothing, Q-168); D-087 stands (nothing reflects); D-130 (one condition vocabulary) is where it goes. *Code*: each hit's defense is reported by `UDefenseSystem::OnDefenseResolved` (defender, attacker, type, `bPerfect`, impact index); nothing counts a whole attack's hits yet.
**Assumptions (flag for Crown):** (1) a **Perfect Guard** and a **Perfect Dodge** both count for a hit (any perfect defense, not only a parry); (2) **no built-in reward** comes with it: it is only the condition, and skills, reactions and hidden conditions give the payoff.
**Corrected by Crown (2026-11-05, via the brain):** assumption (1) is wrong: **only a Perfect Guard counts** for each hit. A Perfect Dodge does not count toward a Flawless Parry (and, per D-161's correction, does not stop an interrupt point). Built in B-367b.
**Notes for Claude:** job B-365 (after B-337b, which widens the condition context).

### Q-365 — Flawless Parry as built: what counts as one attack, and where it can be read
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-365, desktop) · **Blocks:** —
**Question:** D-158 makes the Flawless Parry a condition. Three things it leaves to the build: (1) what "every hit" is counted over; (2) which systems can read it now; (3) an attack cut short.
**Options / as built:**
- (1) **A** per defender per attack or spell: each hit judged for that defender counts; it fires at the attack's last hit when all were Perfect Guards or Perfect Dodges (a luck dodge is not perfect). A hit never judged (the defender fell first, a projectile dodged by moving, a multi-part spell resolved in one lump) means no Flawless Parry. **B** per hit streaks across attacks.
- (2) **A** now: `UDefenseSystem::OnFlawlessParry` and the shared conditions (`EWoRConditionTrigger` / `EWoRConditionSubject::FlawlessParry`, `WoRConditions::MakeFlawlessParryContext`). Skill effects (`ESkillTrigger`) and reaction moments (`FFightMoment`) are not on the shared conditions yet, so they read it once B-337c moves them; until then nothing in the game reads it (the log line shows it). **B** add an `ESkillTrigger` and a fight moment now as a second path.
- (3) **A** an attack that stops before its last hit (a perfect defense interrupts an interruptable attack) is not a Flawless Parry: the interrupt is that defense's own payoff. **B** report at the interrupt when every judged hit was perfect.
  **Changed by D-161 (Crown, 2026-11-04):** when a defender's perfect defense ends the skill at one of its interrupt points and every hit up to then was perfectly defended, it **is** a Flawless Parry. An attack stopped for any other reason still is not. Job B-367.
**Recommendation:** A throughout. Sekiro's deflect and Expedition 33's parry both judge a whole combo (every hit) and are widely praised for it; one path through the shared conditions avoids the five-vocabulary problem D-130 fixes.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-365. B-337c should wire `OnFlawlessParry` into the skill-effect triggers when it moves them.

### Q-366 — Converting a duplicate pays the currency of the place
**Status:** ANSWERED (approved by the reference-backed default; flagged for Crown) · **Raised:** 2026-11-04 (B-366, noticed on the desktop; the brain called it a bug) · **Blocks:** —
**Question:** converting the weaker copy of a duplicate pays `ECurrencyType::Gold` (the run currency, shown as Prisms) wherever it is done (`EconomyService.cpp` `ConvertOwnedGearToGold`). In the hub that money is wiped at the next run start. What should it pay?
**Options:** **A** the currency of the place, as shops do (ER-21: hub buys use the hub currency, in-run buys the run currency): converting in the hub pays the hub currency (code `Prisms`, shown as Gold); converting in a run pays the run currency (code `Gold`, shown as Prisms). **B** always the hub currency. **C** as today.
**Recommendation:** A. It matches the shop rule already in the game (ER-21), and the run currency is meant to be spent in the run (Hades' Charon's Obols vs Darkness: run money never leaks to the hub). The amounts stay the per-tier table (`GetDuplicateGoldForTier`) until tuning.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-366b (`UEconomyService::GetPlaceCurrency`: a trial run under way = the run currency; rule ER-63). The brain's message cited "D-005" for the place rule; D-005 is about elements, so this cites ER-21 / D-002's notes instead.
**Extended (brain, 2026-11-04):** shops follow the same rule (B-366c, ER-21), and so does **merging crystals**: its money cost (half the produced tier's buy price, ER-29) is paid in the currency of the place, hub Gold at home, run Prisms in a run. Merging is not essence-only (D-002's notes keep only *upgrading* on essence, never money), so the rule applies. Built in **B-366d**. Gear repair too (brain): `GearRepair::RepairParty` pays the place's currency (**B-366e**); pillar-point buying stays run Prisms only (rest spots in a run, D-156). D-093 still says there is no hub repair, and carried wear is cleared at run end, so a hub repair finds nothing to pay for; the rule keeps the code consistent.

### D-159 — The currency names swap: the run currency is Prisms, the hub currency is Gold
**Status:** DECIDED (Crown, 2026-11-04, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** the **run** currency (shown as "Gold" today) is called **Prisms**, and the **hub** currency (shown as "Prisms" today) is called **Gold**. Player-facing names only: the LOCTEXT name table, UI text and docs.
**Mapping (code stays, D-058):** `ECurrencyType::Gold` (run money, never banked) is shown as **Prisms**; `ECurrencyType::Prisms` (banked hub money) is shown as **Gold**. The enum values, save fields (`FSavedRun::RunGold`, the saved balances) and function names keep their old names: swapping two enum names is not a trivial rename and would read wrong in every old comment and save. A comment at the enum says so.
**Reference check:** *deckbuilder*: its gold is the match reward, not a run currency; nothing to compare. *Rulings*: D-125's seven balances unchanged; D-061 / D-062 (player text through the LOCTEXT table) is how the swap is done.
**Notes for Claude:** job B-366. A second rule about losing currency on a wipe is D-160 (B-362b). Docs written after this entry say Prisms for the run currency; older entries keep their wording.

### D-160 — A wipe drops the run's Prisms where the party fell; beating that enemy recovers them (amends D-155)
**Status:** DECIDED (Crown, 2026-11-04, via the brain; Dark Souls / Elden Ring Nightreign reference) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** a party wipe **no longer costs pillar points** (D-155's cost and Q-155 (1) / (2) go). Instead the run's **whole Prism balance** (the run currency, D-159) **drops where the party fell**. **Beating the enemy that wiped you recovers all of it.** Unchanged from D-155: you come back at the last rest spot used, and 5 wipes in all or 3 main-boss losses end the run.
**Reference check:** *deckbuilder*: no runs; its "losing is discouraging, never punishing" still fits (nothing permanent is lost). *Games*: Dark Souls' bloodstain (souls drop where you die; reach it to recover them; die first and they are gone) and Elden Ring's runes, both widely praised as tension without lasting punishment. *Code*: the run balance is `ECurrencyType::Gold` (shown as Prisms after D-159), saved as `FSavedRun::RunGold`; B-362's point loss is `WoRDefeat::ApplyWipe` / `UTrialRunSubsystem::LoseRunPoints`.
**Assumptions (flag for Crown):** (1) **wiping again before recovering loses the first drop for good** (the Souls rule: only the newest drop exists); (2) a **boss loss drops Prisms the same way** (beating the boss recovers them).
**Notes for Claude:** job B-362b (after B-337b): remove the point loss, add the drop and recovery.
**Changed by Crown (2026-11-04, via the brain): one rule for every fight.** The Prisms drop as a **pickup at the spot where the party fell**; **walking to it picks them up**. Where the team that beat you still stands there, you have to beat it to reach the pickup anyway, so there is **no separate "beat that team to recover" path** and no special case for a fight with no map team (debug, scripted, ambush). Wiping again before the pickup still loses the earlier drop for good. **Co-op:** every player drops their **own** Prisms at that spot under the same rule; each player has their own pickup there, recovered into their own wallet (no sharing, no stealing). One code path, not two.
**Notes for Claude (change):** B-362b (in dev) built the team-keyed recovery; **B-362c** replaces it with the pickup. The per-player drops land with co-op fights' personal rewards (B-235).

### D-161 — Interrupt points: a perfect defense on a skill's choke point ends it
**Status:** DECIDED (Crown, 2026-11-04, via the brain) · **Raised:** 2026-11-04 · **Blocks:** —
**Answer (Crown):** spells and abilities can carry **interrupt points** ("interrupt motifs"): marked points along the skill, **any number of them** (choke points), not just one. A **Perfect Guard or a Perfect Dodge** on one of them **ends the skill there**. Amends Q-365: when a defender's perfect defense ends the skill through an interrupt point and every hit up to then was perfectly defended, it counts as a **Flawless Parry**; interrupts from anything else still don't. Data shape: a list of interrupt marks per skill (or anim-notify marks).
**What exists (code):** the marks are already there, several per skill: each hit entry's `bInterruptable` (`Skills/Definitions/SkillDataBase.h:72`, the per-hit list) and each spell cast entry's `bInterruptable` (`Skills/Definitions/SkillCastEntry.h:89`), resolved per impact into `FResolvedHitFlags` (`Combat/Actions/ActionStructs.h:275-281`). An interruptable hit stops the rest of the attack when **every** target stopped it (`UActionExecutor::AllInterruptSucceeded`, `ActionExecutor.cpp:2644`; the abort at `ActionExecutorMontage.cpp:436-442`; the return montage plays if authored). What stops it is `GuardRules::StopsInterruptableHit` (`Combat/Defense/GuardRules.h:48`): a **Perfect Guard or any successful Dodge** (Q-168).
**Differences to build (B-367):** (1) D-161 says a **Perfect** Dodge; today any successful Dodge stops an interrupt point (Q-168). Built as D-161 reads (Perfect Dodge only); **flag for Crown**. (2) The Flawless Parry is reported when the attack ends through an interrupt point with every judged hit perfect (Q-365 (3)). (3) "Every target" stays: with several targets, the skill ends only when each of them stopped the point (Q-168, unchanged).
**Reference check:** *deckbuilder*: no real-time defense. *Games*: Sekiro's deflects and Expedition 33's parries (a full perfect counter ends the enemy's combo with a counterattack) are the well-liked examples of a perfect defense cutting an attack short.
**Corrected by Crown (2026-11-05, via the brain):** **only a Perfect Guard** stops an interrupt point; a Perfect Dodge does nothing there. Job B-367b. A Perfect Dodge does not count toward a Flawless Parry either (D-158 corrected).
**Notes for Claude:** job B-367. The player-facing word for an interrupt point, if one is shown, goes in the `WoRGameNames` table. Crown confirmed (2026-11-04, via the brain): Perfect Dodge only. Built in B-367 (`GuardRules::StopsInterruptableHit`; the Flawless Parry at an interrupt in `UActionExecutor::InterruptAsyncAction`; Q-367).

### Q-367 — Interrupt points: a luck dodge, and one report per attack
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-367, desktop) · **Blocks:** —
**Question:** (1) A luck dodge (D-085) makes a hit miss with no player timing; it can follow a Perfect-timed press that failed. Does it stop an interrupt point? (2) If the interrupt point is the attack's last hit, the Flawless Parry is already reported there; does the interrupt report it again?
**Options / as built:** (1) **A** no: only the player's own perfect timing stops one (as B-365 already keeps luck dodges out of the Flawless Parry). **B** yes. (2) **A** one report per defender per attack. **B** two.
**Recommendation:** A / A. D-161 says a *Perfect* Dodge, which a lucky miss is not; Sekiro's deflects and Expedition 33's parries reward timing only. One report per attack keeps D-158's "a condition, reported once".
**Answer:** **A / A**, by the reference-backed default (2026-11-04). Crown may change either.
**Notes for Claude:** built in B-367 (`FPendingDefenseContext::bResolvedLuckDodge`; `FlawlessParry::FTally::bReported`).
**Superseded in part (B-367b, D-161 / D-158 corrected by Crown 2026-11-05):** (1) is moot now that no Dodge stops an interrupt point or counts for a Flawless Parry; `bResolvedLuckDodge` stays as a guard. (2) is unchanged.

### Q-360 — D-150 against the deckbuilder's co-op rules
**Status:** ANSWERED (Crown's rule, D-150; the deckbuilder differs on one point) · **Raised:** 2026-11-04 (D-150 reference check) · **Blocks:** —
**Context:** `CrownedDev/wor-deckbuilder` `docs/design/WoR_TCG_Pivot_Design.md` §8: item 23 (the table's owner adds AI players and chooses or moves their seats; empty seats stay empty until a player sits or the owner adds an AI, nothing is auto-filled; a table can start with empty seats), items 29 and 53 (the side's players take an empty seat's turns, rotating in seat order; the rotation carries on across rounds), items 77 and 80 (AI seat settings are the owner's, fixed during a match).
**Comparison:** (1) a party of three: the deckbuilder has sides, no party cap of this kind; no conflict. (2) the same character twice: each deckbuilder player brings their own deck, nothing forbids two alike; no conflict. (3) **conflict**: the deckbuilder keeps empty seats and rotates their turns (items 29, 53); D-150 has no empty seat in multiplayer (every slot a player's character or an AI seat) and drops the rotation. (4) the host picks the AI seat a joiner replaces: the owner controls the seats there too (item 23); the deckbuilder has no mid-match join (rooms form before a match), so "gear to the host" has no counterpart; no conflict.
**Answer:** build D-150 as Crown ruled. The two games differ on empty seats and stay different: the deckbuilder keeps its rotation; here the rotation code (`SeatRules::UsesRotation`, `URunStateComponent::RotationIndex` / `NoteTurnTaken` / `ResetRotation`) is flagged OBSOLETE in B-360 and deleted after PIE.
**Notes for Claude:** B-360.

### Q-360b — D-150 in two slices: separate copies of one character come second
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-360, desktop) · **Blocks:** —
**Question:** D-150 point 2 lets two players bring the same character as separate copies with their own gear. Today a member's identity is its `UCharacterData` everywhere: the party refuses a duplicate (`InviteMemberInternal`, so that vitals carry and the formation stamp resolve one slot), and the pool keys pouches, owners, wearers and banked gear by `GetCharacterKey(CharacterData)` (its asset path). Build it with the rest of D-150, or slice?
**Options:** **A** slice: B-360 ships points 1, 3 and 4 (the cap check, no rotation, the host-picked join with gear to the host) and refuses a character already in the party; B-360b gives members their own id (`FPartyMember::MemberId`), moves every pool key and the claims onto it (save v14) and lifts the duplicate guards. **B** one job.
**Recommendation:** A, by the 3-files rule: the member-id change touches the party, the pool's five key maps, the save and every reader of `GetMemberSlotByData`; the join flow does not need it to be useful. Divinity: Original Sin 2 and Baldur's Gate 3 shipped co-op with one copy per origin character first and loosened later.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** B-360 (slice 1, built on the desktop); B-360b queued after it. As built (desktop review): the joiner's member keeps the seat's formation cell and run-only flag, its vitals start fresh; the seat's gear and pouch move to the host outside the give rules (D-115 / D-116: it is the host's run, D-150); a requester who already has a seat, or who asks during a fight, is refused; a joiner who left before the host chose takes no seat.

### Q-360c — Separate copies: which copy a character-only lookup means, and how the first copy keeps its key
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-360b, desktop) · **Blocks:** —
**Question:** (a) With two copies of one character in the party, a few callers still have only the `UCharacterData` (the level-drop screen and placement, the shop's buy-for list, hub interactions, `GetMemberSlotByData`): which copy do they mean? (b) The pool's keys (pouch, owners, wearers, banked gear) were the character's asset path; a copy needs its own. Re-key every member by id (every save and pool entry changes shape) or key only the later copies?
**Options:** (a) **A** the first copy (slot order), as `GetMemberSlotByData` always did; a caller that has the member or the pawn uses the member's key / slot. **B** refuse those actions while two copies are present. (b) **A** the first copy of a character keeps the asset-path key, a later copy is keyed `<path>#<member id>` (`FPartyMember::bKeyedByMember`, fixed for its life) / **B** every member keyed by id, save v14 migrates the pool's maps.
**Recommendation:** A / A. (a) Those screens are the host's own (solo until B-233+'s client screens); the host's copy is the first one. (b) Keying only the later copies leaves every existing pool entry, save and the solo game exactly as they were (Divinity: Original Sin 2 keeps the host's origin character untouched when a guest brings the same one; the guest's is the instance that differs), and a copy's key never changes when another copy leaves (the flag is fixed, not derived from slot order).
**Answer:** **A / A**, by the reference-backed default (2026-11-04). Crown may change either.
**Notes for Claude:** built in B-360b (desktop). As built: `UPoolSubsystem::GetCharacterKey(const UCharacterData*)` keeps the first-copy meaning; the member and component overloads give a copy its own key; `AWoRPlayerState` claims by member id (the claims by character stay for a roster the party did not build, OBSOLETE for the D-124 sweep); a stamped pawn whose member left resolves to no slot, never another copy's; a hub pawn (unstamped) claims the first copy only for a player with no seat yet; a claim on a member that left is released when the roster refreshes. Known edges (desktop review): when the first (plain) copy leaves while a keyed copy stays, the leaver's gear stays under the asset-path key as any dismissed member's does, and a character-only screen then names a key no member holds until a plain copy joins again; a copy's level drops are banked under the first copy's key until the level-drop screen takes the member (B-360c). A client's own screens for its copy are B-233+.

### Q-358 — Folding the old Slash / Pierce / Impact values into one Physical column
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-358, cloud) · **Blocks:** —
**Question:** D-148 makes one Physical resistance column; saves and assets keep their three old fields (append-only). How do three different old values become one?
**Options:** **A** their average, read live (no save or asset change; a new write sets all three to the one value). **B** the highest of the three. **C** add a new Physical field and migrate on load.
**Recommendation:** A. A rolled gear piece's resistance is a zero-sum pool (`FResistanceBonus`), and the average keeps its total; the highest would inflate every old piece and hide its weaknesses. Path of Exile and Diablo IV use one physical mitigation stat for every physical hit, which is the model D-148 picks. C would change save shapes for no player gain.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-358 (desktop build 2026-11-04). Authored class rows and profile assets with different physical values now read their average; re-authoring them to one value is editor work (CC+UE). The GAS mirror's `Resist_Slash` / `Pierce` / `Impact` attributes all carry the one value. Editing only one of the three fields of an asset row now moves the average, not that subtype alone.

### Q-358b — The gear roll's Physical share after one column
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-358, desktop review) · **Blocks:** —
**Question:** the gear resistance roll had three physical slots of twelve, each capped at ±10 (`RESISTANCE_CATEGORY_CAP`). With one Physical column it has one slot of ten, same cap, same per-tier budgets (`RESISTANCE_BUDGET_F..S`). Physical rolls less often and no higher than ±10, and each element column gets about a fifth more on average. Keep that?
**Options:** **A** one slot like each element, same cap, same budgets. **B** weight Physical three times (or cap it at ±30) to keep its old share. **C** shrink the budgets by the two slots lost.
**Recommendation:** A. One stat, one slot: Path of Exile and Diablo IV roll one physical / armour line beside the elemental ones with equal weight, and players read it as one stat among the resistances. The largest budget (S: 36, plus a negative pool up to 18) still fits ten slots of ±10. Tune with the other numbers in PIE (D-068).
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** nothing to build; `CombatConstants.h` names it next to the budgets. The nightly balance numbers may move a little (more elemental resistance on rolled gear).

### Q-359 — How a boss phase steps the weather baseline
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-359, cloud) · **Blocks:** —
**Question:** D-149 makes the trial's element the weather; D-098 says each boss phase pushes the weather toward the boss's element and raises its intensity. What exactly changes at a phase?
**Options:** **A** the element becomes the boss's own innate element (unchanged when the boss has none) and the intensity is the strongest phased boss's `GetWeatherIntensity`. **B** keep the trial's element and raise only the intensity.
**Recommendation:** A. It is D-098 as worded; Final Fantasy XVI's and Elden Ring's phase changes swap the arena's sky to the boss's theme, a widely liked cue that the fight escalated.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-359 (desktop build 2026-11-04). As built: the boss's element is the class-gated one (B-276); the stepped weather holds until the fight ends, a dead boss included (nothing recalculates on a death now; a fight with minions after the boss keeps its sky); outside a fight `GetBattleWeatherElement` is Generic and only `GetBaselineElement` carries the map's element (its consumer is B-189); the old blend is now 0 or negative, so a local leader's weather asset never shows a positive blend. The per-element weather look (sky, fog, light) is B-189's table (CC+UE); until then the battle reads the element through `GetBattleWeatherElement` / `OnBattleWeatherChanged`, and the old `OnWeatherChanged` keeps firing for its Blueprint listeners.

### Q-351 — Two sockets and one skill-slot list: how is B-351 sliced, and what does a stone socket cost?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-351, D-141, D-145) · **Blocks:** —
**Question:** (a) does the stone socket cost loadout slots (D-110 budget)? (b) D-141 and D-145 touch the socket struct, attach, stone readers, saves, the ability list, the spell list, the HUD, debug and the carried run state: one job or slices? (c) when does an item switch to the one skill-slot list?
**Options:** (a) A free / B one slot. (b) A slices / B one job. (c) A per weapon, the first time the player edits its list (old lists read until then) / B every weapon at once.
**Recommendation:** (a) A: Diablo II and Path of Exile sockets cost nothing beyond the item, and D-110's numbers stay as Crown set them. (b) A, by the 3-files rule. (c) A, build beside old: unedited gear plays exactly as before until Crown's PIE; B-351b switches every item and deletes the old paths after it.
**Answer:** **A / A / A**, by the reference-backed default (2026-11-04). Crown may change any. B-351 ships the two sockets (attach, stone readers, save v13 with wipe; 12 was B-348's) and the weapon's one skill-slot list (picks, replace / restore, Ability Stone slots, the combat menu). Once a weapon's list is active it shows only its tier's slots (plus a stone's): built-ins past the tier count drop out of the list, as D-145's slot count says; they stay on the weapon and come back if the tier allows. A stone-only weapon (no gem) costs the base D-110 slot, the stone socket adding nothing. B-351b: crystals' (spell) slot lists on the same rule, every item switched and the old lists deleted, stone removal, the carried run state's stone socket, authored stones on assets, HUD / debug readers.

### Q-351b — The one skill-slot list: how many slots does an Ability Stone add, and what happens to the old assignments on the first edit?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-351, desktop review) · **Blocks:** —
**Question:** (a) D-145 says an Ability Stone "adds slots" to the weapon's one list. How many? (b) When the player first edits a weapon's list, what happens to the abilities assigned under the old rule (`AssignedAbilities`, `AssignedAugmentStoneAbilities`)?
**Options:** (a) **A** the stone's tier on the same F 1 … S 6 curve the weapon uses (`ATTACHMENT_SLOTS`, what B-351 built) / **B** a flat one slot per stone. (b) **A** the list starts from the weapon's built-ins; old assignments are not carried (they stay readable while the list is inactive and go with the old lists in B-351b) / **B** seed the picks from the old assignments on the first edit.
**Recommendation:** (a) A: Diablo II's and Path of Exile's socketed items scale what they add with the item's quality, and the weapon's own count already follows this curve (one rule for both). (b) A: the old lists are OBSOLETE and few weapons carry assignments yet; a seed would copy a slot layout D-145 retires.
**Answer:** **A / A**, by the reference-backed default (2026-11-04). Crown may change either.
**Notes for Claude:** built in B-351 (`SkillSlotList::SlotCount`, `FWeaponLoadoutEntry::ReplaceSkill`). The PIE sheet says so.

### Q-351c — B-351b in two parts
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-07 (B-351b, cloud) · **Blocks:** —
**Question:** B-351b lists about ten pieces: the crystals' spell slot lists, switching every item to the one list and deleting the old lists (after PIE), stone removal, the authored-stone refusal, the carried stone socket, authored stones moved into the stone socket (an editor step), the readers still on the old slot or lists, the HUD and debug readers, and the gear screen replacing the `wor.Loadout.*Skill` commands (UI). One job or parts?
**Options / as built (A):** two parts by the 3-files rule and the editor / UI split, as Q-351 sliced B-351: **part 1** (this branch) the sockets' behaviour (removal, refusal, carry and run save); **B-351c** the rest (the spell slot lists, the old-slot readers `GetEquippedCrystals` / `FSavedLoadout::GetAllAbilities` / `UInventoryData`, HUD and debug, the gear screen, and the editor move of authored stones), the old-list deletion after Crown's PIE. **B** one job.
**Recommendation:** A, the same slicing Q-351 approved; each part is checkable on its own.
**Answer:** **A**, by the reference-backed default (2026-11-07). Crown may change it.
**Notes for Claude:** part 1 built in B-351b; B-351c added to the backlog under it.

### Q-353 — One stat stone: do the Max HP / Max EP stones fold in, and how is it shown?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-353, D-142) · **Blocks:** —
**Question:** the sub-stat field is an `ESubStat`, and Max HP / Max EP are pools with no `ESubStat` (D-123 keeps pools separate). Fold them in anyway, and what does a StatStone show as?
**Options:** A keep the two pool stones as their own kinds; a StatStone shows as its sub-stat's stone ("Defense Stone (F)") / B add a pool option to the field.
**Recommendation:** A. Path of Exile and Diablo name a socketed bonus by what it raises ("Defense"), so the player-facing name and the bonus stay exactly as before; the pools keep their own formula (D-123).
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.

### D-118 — Combat Tier: every combatant gets an F–S tier from its gear and skills
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (brain session) · **Blocks:** —
**Answer (Crown):** every combatant, players and enemies alike, has a **Combat Tier** from F to S: the average tier of its equipped gear and skills, rounded to a letter, recomputed when its loadout changes. (1) Combat Tier changes nothing about Mind, Body and Spirit; every pillar benefit (HP, EP, scaling, requirements) stays as it is for everyone. (2) The tier-power HP boost applies only to enemies, as B-224b has it; on players and party members the tier is shown but adds no stats.
**What it changes:** an enemy's tier-power HP (B-224b) and its level-drop tier (B-223) read its Combat Tier; `UCharacterData::EnemyTier` stays only as the fallback for an actor with no gear and no skills.
**Defaults taken (reference-backed, Crown may change):** Q-325 (rounding).
**Notes for Claude:** job B-325 (built 2026-11-03). D-120 / B-327 pair with it: enemy HP = own × rank × Combat Tier, the zone adds nothing. Existing enemy assets whose seed gear has no tier read F until the gear carries one (`EnemyTier` is the fallback only).

### Q-325 — How does the average round to a letter?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-325, cloud) · **Blocks:** —
**Question:** Combat Tier averages tier steps (F 0 .. S 6). Round to nearest, or down? Which items count?
**Context:** `Public/Combat/Tier/CombatTier.h`.
**Options:** **A** round down (C C B is C; B A is B); **B** round to nearest, a half up (B A is A). Counted: the gear that counts (B-306's `ForEachContributingGear`: the adapter in use and the weapon in hand, at their instance tiers), the primary evolution, and every ability and spell the loadout offers, each once.
**Recommendation:** A. Destiny 2's Power level is the plain average of the equipped items, rounded down ([Destiny wiki](https://www.destinypedia.com/Power)): the next level shows only once it's earned, and one stray high item doesn't lift the whole tier. Counting gear by B-306's rule keeps one answer for "what counts" across stats and tier.
**Answer:** A (approved by the reference-backed default).
**Notes for Claude:** applied in B-325 (`feature/B-325-combat-tier`). Skills count at their asset tier (`USkillDataBase::Tier`); a levelled skill instance's tier (`FAbilityInstance` / `FSpellInstance::Tier`) is not read yet: a follow-up if skills level.

### Q-330 — With the per-level pool gone, what bounds an asset's authored sub-stats?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-330, D-123) · **Blocks:** —
**Question:** the sub-stat pool was 30 + 3 per pillar level, and it was also the check on an authored asset's spread. With pillar levels granting no sub-stat points (D-123), what ceiling does an asset's authored spread get?
**Options:** A one fixed ceiling at every pillar level: the old 7/7/7 total, 93 (`StatConstants::MAX_AUTHORED_SUBSTAT_POINTS`), the same number the per-point maths already derives from (`CombatConstants::MAX_STAT_POINTS`) / B the old starting 30 for every asset / C no ceiling.
**Recommendation:** A. In WoW and Expedition 33 a character's base stats are authored per character with a fixed design ceiling and gear adds the rest; no player-spent budget. 93 keeps every existing asset valid and the per-point values unchanged, so nothing moves in play. B would flag every levelled enemy over budget; C drops the authoring check.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it. `GetTotalPool` (the old pool) stays live only as the enemy caliber (WSP per kill, a team's strongest member) until the D-124 sweep gives the caliber its own read.

### Q-334 — What is "the base" in D-126's infusion EP cost, and what does L1 cost?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-334, D-126) · **Blocks:** —
**Question:** D-126 says the EP cost is the base × the charge level. Today it is base × charge tax (x1.5 / x2.0) × (1 + Raw / Spell Damage above x1.0) × Efficiency × own-tier power × tier-gap cost, and an infused ability's base is x1.5 (D-035). Which factors are "the base", and is L1 x1?
**Options:** A "the base" is the action's own EP cost, the factors every action pays infused or not (base EP, D-035's x1.5 for an infused ability since D-035 stands, Efficiency, own-tier power, tier gap); the charge level replaces the x1.5 / x2.0 tax and the infusion-only stat surcharge retires; L1 x1, L2 x2 / B as A, but L1 x2 and L2 x3 (each level adds one base on top) / C keep x1.5 / x2.0, drop only the surcharge.
**Recommendation:** A, Crown's words read literally. Octopath Traveler's Boost (the audit's reference) prices each boost level as one flat step that players read at a glance, and the factors that apply to every action stay where every action has them. Consequence for Crown to check in PIE: an L1 infusion now costs the same EP as no infusion for a spell (and pays no HP, D-126); its price is the source's wear or the ability's D-035 x1.5. If L1 should cost more, B is the change.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.

### Q-335 — When the rolls are deleted, what happens to `bRandomGenerateOnPickup`, which also gates the Quality roll?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-335, D-127) · **Blocks:** —
**Question:** the same toggle that turns on the per-instance stat / resistance roll also turns on the per-instance Quality roll (`EconomyYield::RollQuality`, `InventoryComponent.cpp` `AddGearEntry`, `EvolutionInventoryComponent.cpp` `AddInstance`). D-127 deletes the rolls and keeps tier + quality.
**Options:** A keep the toggle; after the sweep it gates only the Quality roll (rename it then, e.g. `bRollQualityOnPickup`, with a redirect) / B delete it with the rolls and always roll Quality on a fresh pickup / C delete it and never roll Quality (always the C placeholder).
**Recommendation:** A. It keeps D-127 to "nothing changes in play" (assets that opt in keep their Quality roll; the rest keep C), and the change is a delete, not a new rule. Expedition 33 and Hades ship gear with fixed stats per item; how often quality varies is a separate tuning call for the drop tables (TierOnInstance.md).
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.

### Q-321 — Can the shared home chest hold gear, or only items?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (D-117) · **Blocks:** —
**Question:** D-097's storage holds items (crystals, stones, consumables); gear lived in the shared pool. With gear per character (D-117), can a character put an unworn weapon or adapter in the shared chest for another to take?
**Options:** A yes: the chest takes unworn gear and items, any character takes from it / B items only; gear moves only by give.
**Recommendation:** A. Baldur's Gate 3's camp chest (the model Crown named) holds anything and is the usual way to pass gear around; Monster Hunter's equipment box is likewise one shared box. Give stays for passing a piece directly.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.

### Q-322 — How many slots in each character's pouch?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (D-117) · **Blocks:** —
**Question:** D-097 gave the party one 10-slot pouch. With a pouch per character (D-117), how many slots each?
**Options:** A 10 each (D-097's number, per character), raisable as D-097 says / B split 10 across the party.
**Recommendation:** A. Monster Hunter's item pouch (D-097's model) is per hunter at a fixed size; BG3 gives each character their own inventory. Splitting would make a fourth member cost the others space.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.
**Amended (D-152, 2026-11-04):** a run-only recruit has no pouch of its own: it uses the host's (the host's own character, D-152's assumption). Built in B-361.

### Q-303 — A Generic's item limit: two weapons and an adapter at once?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-29 (B-303 review) · **Blocks:** —
**Question:** D-110 gives a Generic "up to 2 weapons, and keeps one adapter". May it carry both weapons **and** the adapter (three items), or two items in all?
**Options:** A two items (two weapons, or a weapon and an adapter, as today) / B three items.
**Recommendation:** A, the analysis's default (`UnifiedLoadout_2026-10-29.md` Q-5): two slots, at most two weapons and one adapter. It keeps every Generic build that works today and mirrors the deckbuilder's vessel rule. B would be a one-number change in `LoadoutClassTable::GENERIC`.
**Answer:** **A**, by the reference-backed default (2026-10-29). Crown may change it.

### Q-303b — The budget charges the gear the fight actually uses
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-303 review) · **Blocks:** —
**Question:** The old budget check read the primary slot's *type*; the D-110 budget reads the gear the fight uses. They differ in two rare Resonator cases: a primary weapon whose slot type is left None (as `AutoPopulateLoadout` leaves it) was free and now costs its weapon cost; a primary slot typed Weapon whose weapon was sold cost 1 and now costs 0. Keep the new reading?
**Options:** A charge what the fight uses (D-110, one cost for every class) / B keep the old type-based charge.
**Recommendation:** A. The fight attacks with that weapon, so it should count; D-110 makes one cost over the slots the fight reads. Effect: such a Resonator over 5 has adapters dropped by `ClearInvalidSlots`, as any Resonator over 5 does.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.

### Q-310 — Two identical copies: which one wears?
**Status:** CHANGED by Crown 2026-11-03 (D-115; the lookup / fallback stays as a safety net only) · **Raised:** 2026-11-03 (B-310 review) · **Blocks:** —
**Question:** In-fight wear and the crystal tools still find gear by its asset. With two identical copies equipped (two of one adapter, or a Generic's two of one weapon), which copy does an asset lookup land on?
**Options:** A the one in use first (the active adapter; the weapon the Generic is showing), then slot order / B slot order only (the old rule).
**Recommendation:** A (D-111: wear follows the item actually used). Side effect: debug and socket tools that ask for "the primary weapon" by asset get the copy in hand when both are the same weapon. B-304's `GetActiveSlot` carries the GUID and makes this exact.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.

### Q-319 — Duplicate gear: how much Gold, and when is the choice asked (D-115)?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-319) · **Blocks:** —
**Question:** D-115 says a second copy of an owned weapon or adapter converts the weaker copy to Gold or dismantles it. Gear has no Gold price yet. Also: which copy is weaker, and is the choice forced at once?
**Options:** A Gold = half the tier's buy price (the merge-cost half, `GetPrismsBaseForTier / 2`); weaker = lower instance tier, then quality, a tie keeps the copy owned first; the weaker copy's loadout slots move to the kept one; the choice waits in a list (`wor.UI.Duplicates` until the CommonUI screen) and both copies stay owned until chosen / B force the choice the moment it drops.
**Recommendation:** A. Selling back for a fraction of the buy price is the genre norm (Diablo / Path of Exile vendors, Skyrim ~1/3, Elden Ring), and half matches this game's merge cost. Letting the choice wait, as Monster Hunter's and Destiny's postmaster / duplicate prompts do, avoids interrupting loot mid-trial. With the shared pool, a duplicate is counted across the party's armoury (every member sees the same owned list).
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.

### Q-319b — With the shared armoury, is "one copy" per character or per party?
**Status:** ANSWERED by Crown 2026-11-03 (B; changes D-020 and D-111's "within your own party gear stays shared") · **Raised:** 2026-11-03 (B-319 review) · **Blocks:** — (B-319 ships counting the owned list each member sees until the rework lands)
**Question:** D-115 says a *character* never keeps two copies. Since B-091 the party shares one armoury: every member's owned list is the same pool, so B-319 counts duplicates across the party. Two members can't each own the same sword. Also, D-115's job said the inventory "never ends with two copies", but the choice waits in a list (Q-319), so two copies exist until the player chooses (and buying two of one weapon makes a duplicate on purpose).
**Options:** A one copy per party armoury (today's behaviour) / B one copy per member: a second copy is allowed while another member wears the first (needs a per-member owner on pool gear) / C force the choice the moment the copy arrives.
**Recommendation:** none: this reads D-115's wording, so it is Crown's call. A is the simplest and fits a shared stash (Diablo IV's shared stash keeps per-character equipped items only); B matches the wording.
**Answer (Crown, 2026-11-03):** **each character has their own separate inventory**, which they can look into, and characters **give each other things** when needed. So "one copy" is per character (D-115 as worded), and two members may each own the same sword.
**Decided:** D-117 (Crown, 2026-11-03): own gear and own pouch per character, give between characters, home storage shared.
**Notes for Claude:** this reverses D-020 (one shared pool per player) and D-111's solo rule "within your own party gear stays shared"; D-111's give / request (today: skills, and everything between co-op players) now covers gear between your own characters too. Affects the shared armoury (B-091, B-221 / B-221b clash and worn-by rules, `UPoolSubsystem` wearers) and the store plan (B-312 to B-316: B-315 "worn-by" and B-316 "give / request"). Needs a D-number and a rework plan from the brain session. Open detail for Crown: does "separate" also cover the carried items (D-097's 10-slot party pouch) and storage, or gear only?

### Q-320 — How far does "always one primary" reach (D-116)?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-320) · **Blocks:** —
**Question:** D-116 says a character always has one valid primary. Three edges: (1) which loadouts get an empty primary filled: only the active one, or every saved loadout? (2) should validation block an empty primary, or only flag it? (3) a member who owns nothing usable (a Caster or Resonator with no weapon) has no primary to give.
**Options:** A fill the active loadout only; validation logs a warning, doesn't block; nothing usable owned = stays empty (Q-304's fallback is the guard) / B fill every saved loadout and block an empty primary.
**Recommendation:** A. Spare loadouts in games with weapon sets (Diablo II / Path of Exile weapon swap, Elden Ring's empty hand slots) may sit empty until used. Filling every loadout would give each spare loadout the same shared piece, which stops B-221's "switch to another loadout to take the sword off". Blocking would lock out a member who owns nothing usable. Dismantling any loadout's primary is still refused.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.
**Notes for Claude:** follow-up Q-320b: with shared gear, member A can still dismantle a piece member B wears as primary (B's active loadout is refilled). Guard it with `IsWornByOtherMember` when a job touches dismantle again.

### Q-304 — When the active slot is empty, which gear is in use?
**Status:** CHANGED by Crown 2026-11-03 (D-116; the lookup / fallback stays as a safety net only) · **Raised:** 2026-11-03 (B-304 review) · **Blocks:** —
**Question:** D-110 says an empty or stale active slot falls back to the first usable one. Today's content reaches three cases: (1) a Generic showing an emptied primary (sold, or stripped before a fight) used to be unarmed and now fights with its secondary; (2) a Generic toggling to an empty secondary uses up the turn's switch but keeps its primary; (3) a Resonator with a stale active-adapter index used to have no adapter and now uses its first one. Also, a piece another member wears is skipped now (B-221b), not only stripped before a fight.
**Options:** A as above (D-110) / B keep the old "unarmed / no adapter" results.
**Recommendation:** A: D-110 removes the primary / secondary rule, and being unarmed with a weapon on the belt was a bug-shaped result. A Resonator's fallback stays inside its adapter loadout (never a stray primary ring). Case (2) is tidied by B-305's one switch (a switch that changes nothing shouldn't cost the turn's switch).
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.

### Q-044 — Re-applying the same effect: strength rule or replace?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** Re-applying the same effect: strength rule or replace? See `docs/analysis/EffectsOverhaul.md`.
**Context:** Today a stronger re-apply replaces the value and refreshes, an equal one refreshes, a weaker one is ignored (`SkillEffectManager.cpp:146-218`, ET-39).
**Options:**
- **A** replace, as the deckbuilder (`04-effects.md`, `Stat` duration row).
- **B** keep the strength rule.
**Recommendation:** A. It matches D-012 / D-053 and needs no strength comparison (GAS has none). Defend and on-hit Burn still refresh, because they re-apply the same value.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044b — What a stack is
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** What a stack is? See `docs/analysis/EffectsOverhaul.md`.
**Context:** Today a stack is value x stacks, keeping the strongest per-stack value, and a weaker stack does not refresh. In the deckbuilder a stack is the held magnitude once more, every arrival refreshes, and the default cap is 1.
**Options:**
- **A** deckbuilder stacks.
- **B** keep ours.
**Recommendation:** A. One simple rule: what a stack adds is exactly what its expiry takes off (`04-effects.md` `MaxStacks`).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044c — When damage and heals over time tick
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** When damage and heals over time tick? See `docs/analysis/EffectsOverhaul.md`.
**Context:** Today damage over time ticks at turn end and heals at turn start.
**Options:**
- **A** all payouts at turn start.
- **B** keep today's split.
**Recommendation:** A. One moment fits D-051's single counting rule and gives exactly N ticks (`04-effects.md` "Lasts"). A DoT that kills at turn start ends that turn (ET-17 already handles it).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044d — Execution turns and turn-start effects
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** Execution turns and turn-start effects? See `docs/analysis/EffectsOverhaul.md`.
**Context:** Today Execution turns skip turn-start effects (`CombatOrchestrator.cpp:882`, ET-16); D-055 says they count. The deckbuilder has no Execution turns.
**Options:**
- **A** an Execution turn runs the turn-start step (expiry and ticks) but still gives no choice.
- **B** it counts down durations but skips ticks.
**Recommendation:** A. B would give fewer than N ticks and break D-051.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044e — Where Barrier, Shield and Ward sit in a hit (D-092)
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** Where Barrier, Shield and Ward sit in a hit (D-092)? See `docs/analysis/EffectsOverhaul.md`.
**Context:** The deckbuilder applies absorbers before Defense and Guard. Our Defense and Guard are percentages, so the order changes the numbers. D-092's note proposed Guard first.
**Options:**
- **A** deckbuilder order (absorbers first).
- **B** absorbers last, on the damage left after Guard and Defense (where Absorb and Reflect sit today).
**Recommendation:** B, a deliberate difference from the deckbuilder: "negate the next 5 damage" means exactly 5 HP you would have lost, a Perfect Guard keeps a shield longer, and it is the smallest change. Inside the absorbers keep the deckbuilder order (Ward, Shield, Barrier; oldest first).
**Answer (Crown):** **B, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044f — Multi-hit skills and absorb charges
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** Multi-hit skills and absorb charges? See `docs/analysis/EffectsOverhaul.md`.
**Context:** A skill can land several impacts.
**Options:**
- **A** each impact is one damage instance and spends one charge.
- **B** one charge per skill.
**Recommendation:** A, the deckbuilder's rule (charges spend on every damage instance). Multi-hit skills become good shield breakers.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044g — "Doesn't stack" (D-053) on existing gear
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** "Doesn't stack" (D-053) on existing gear? See `docs/analysis/EffectsOverhaul.md`.
**Context:** D-053 adds a "doesn't stack" flag to effect definitions.
**Options:**
- **A** default off; Claude lists every Last Stand / Extra Action / fires-once definition for Crown to tick.
- **B** default on for those types in code.
**Recommendation:** A. Data decides (the deckbuilder's "authoritative data" rule) and Crown sees the list once.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044h — Conditions: "or", and % versus absolute HP
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** Conditions: "or", and % versus absolute HP? See `docs/analysis/EffectsOverhaul.md`.
**Context:** Our conditions allow Or and use % HP; the deckbuilder's nested conditions must all hold and use absolute numbers.
**Options:**
- Or: **A** retire Or for new data (a validator reports it; author two effects) / **B** keep Or and print "or".
- Numbers: **C** keep % / **D** absolute, as the deckbuilder.
**Recommendation:** A and C. A keeps D-031's tree honest; C differs on purpose because our HP grows with level and gear.
**Answer (Crown):** **A and C, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044i — Which effects a limited cleanse takes
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** Which effects a limited cleanse takes? See `docs/analysis/EffectsOverhaul.md`.
**Context:** Today Iolite's "up to N" has no stated order (`ItemExecutor.cpp:1014-1045`).
**Options:**
- **A** newest first, a stack whole, gear exempt (D-015).
- **B** oldest first.
**Recommendation:** A, the deckbuilder's rule (`04-effects.md` "The uses verbs and Remove effect"), with no picking UI for now.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044j — Triggers: our dispatcher or GAS abilities?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** Triggers: our dispatcher or GAS abilities? See `docs/analysis/EffectsOverhaul.md`.
**Context:** GAS abilities are stage 4 (B-043).
**Options:**
- **A** keep our dispatcher in B-042 and send GameplayEvents so B-043 can move triggers later.
- **B** move triggers to passive abilities in B-042.
**Recommendation:** A. Doing it in stage 3 doubles its size and risk.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-044k — Land B-062 (identity rules) before GAS, or inside it?
**Status:** ANSWERED · **Raised:** 2026-10-26 (B-044, effects overhaul review) · **Blocks:** — (shapes B-062, B-042)
**Question:** Land B-062 (identity rules) before GAS, or inside it? See `docs/analysis/EffectsOverhaul.md`.
**Context:** B-062 builds D-011 / D-012 / D-051 / D-053 / D-055 on today's code.
**Options:**
- **A** build B-062 now, with the shared turn-count helper; B-042 then ports the same tests.
- **B** fold B-062 into B-042.
**Recommendation:** A. Players get the rules sooner and B-042 becomes a pure port. Absorb stays in B-042, as D-092 says.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, deckbuilder rule or pillar fit as given above). Crown may change it.
**Notes for Claude:** _optional_

### Q-182 — When does a Perfect Guard show the parry animation?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-182) · **Blocks:** — (B-182 shipped with A)
**Question:** one Guard button gives a block or, on Perfect timing, a Perfect Guard (Q-168). The press happens before the game knows the timing. When does the parry animation play, and what does B-182's "one animation per press" mean?
**Context:** the press already plays the block montage (`UDefenseSystem::PlayDefenseAnimation`). Perfect is known only when the impact resolves (`MatchAndConsumeInput`).
**Options:**
- **A** block on the press; switch to the parry montage when the impact resolves Perfect (one montage visible at a time; never one added per impact).
- **B** play nothing on the press; play block or parry at the impact (the press feels laggy).
**Recommendation:** A. It is how Sekiro's single block/deflect button works: the guard pose on the press, the deflect animation and spark on a perfectly timed hit; it is widely praised for feeling responsive. Not lore.
**Answer (Crown):** **Changed by Crown** (2026-10-26): **one Guard animation**, the **block**, for every Guard, normal or Perfect; no parry montage, no switch mid-animation. A **Perfect Guard shows with a VFX flash and its own sound at the timing moment** (Expedition 33's parry flash; Sekiro's deflect sparks). Replaces the default A.
**Notes for Claude:** applied (fix/B-182-perfect-guard-parry-anim): `GuardRules::ImpactAnimationOverride`, called in `UActionExecutor`'s per-impact defense resolve. Crown's change applied in B-202 (fix/B-202-one-guard-anim-perfect-flash): every Guard (and a legacy Parry press) plays the block montage; a successful Perfect Guard calls `UDefenseSystem::PlayPerfectGuardFeedback` (flash + sound from the defender's `UCosmeticsData`, engine stand-ins until the art exists). The parry montage getters and `ImpactAnimationOverride` are flagged OBSOLETE. The flash and sound sit per character on `UCosmeticsData` (beside `BlockMontage`), every asset defaulting to the same stand-in, so the game has one shared Perfect Guard look, as Sekiro's deflect spark is the same for every fighter; a character can override it later.

### Q-040 — Switch the effect read sites to tags in stage 1?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-040) · **Blocks:** — (B-040 shipped with A)
**Question:** GASMigration stage 1 step 2 says the read sites (immunity checks, the AI's stunned/silenced checks, UI icons) switch to tag queries. With no Ability System Component yet, the tags are built from the same enum effects. Switch now or with the ASC?
**Options:**
- **A** ship the tags, the maps and `wor.CompareTags` now; switch the read sites in stage 2, when the ASC owns the tags.
- **B** switch the read sites now to a tag container rebuilt from the enum effects.
**Recommendation:** A. In GAS projects such as Epic's Lyra the owned-tag container lives on the ASC and every query reads it there; a stand-in container now would be a second code path to remove later. `wor.CompareTags` and `WoR.Tags` already prove the two answer the same. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-040-gas-tags). Stage 2 (B-041) switches the read sites when the ASC lands.

### Q-040b — Where do immunity and DOT tags sit in the tag tree?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-040) · **Blocks:** — (B-040 shipped with A)
**Question:** GASMigration §4 proposes `Effect.Family.{DOT, Immunity, …}`. B-040 needs tags a character *carries* while warded or burning. Use the family branch, or separate owned-state branches?
**Options:**
- **A** owned-state tags: `Status.DOT`, `Status.HealBlock`, and a top-level `Immunity.{All, Stun, Silence, DOT, Element.<element>}`. `Effect.Family.*` stays for what a GameplayEffect *is* (its asset tags), added with the GameplayEffects in B-042.
- **B** put everything under `Effect.Family.*` (one branch for both what an effect is and what a character has).
**Recommendation:** A. GAS keeps the two apart: a GameplayEffect has asset tags (what it is) and granted tags (what its target then owns), and immunity is checked against owned tags (Application Immunity). Lyra and the community GASDocumentation both name owned state separately from effect families. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-040-gas-tags); GASMigration §4 tree updated.

### Q-060 — What does a failed item use cost?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-060) · **Blocks:** — (B-060 shipped with A)
**Question:** an item use whose effect cannot land (no valid target) used to lose a charge. B-060 keeps the charge. Does the turn still end, and when does an area item count as used?
**Options:**
- **A** the turn ends (like a missed attack) and the charge is kept; an area item is used when it lands on at least one target. A use that reaches its target but is blocked there (heal-blocked, resisted) still counts as used.
- **B** a failed use is refused before it happens and the turn is not spent.
**Recommendation:** A. In turn-based RPGs a committed action that whiffs still spends the turn (a missed attack in Pokémon or Final Fantasy costs the turn), while the item itself is only spent when it is actually applied; an all-target item (Final Fantasy's Megalixir) is spent once for the whole group. B needs a pre-check in the menu, which is the UI's job (the command menu already filters invalid targets). Not lore.
**Answer (Crown):** **Changed by Crown** (2026-10-26): a failed use **loses the charge**, like a thrown item that misses; the turn ends. (An area item that lands on no one is a miss: charge lost.) The use still reports failure. Replaces the default A.
**Notes for Claude:** applied (fix/B-060-item-use-success). `OnItemUsed` no longer fires for a failed use (no C++ binds it; a Blueprint binding cannot be checked from code). Crown's change applied in B-201 (fix/B-201-failed-use-spends-charge): `UActionExecutor::ExecuteItem` spends the charge whenever the item is used from the battle loadout, landed or not.

### Q-041 — Should the stat getters read GAS attributes in stage 2?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-041) · **Blocks:** — (B-041 shipped with A)
**Question:** GASMigration stage 2 step 2 says the `UCharacterDataComponent` getters read from attributes and HP/EP writes go through the ability system. Until stage 3, nothing but the getters' own sources (gear, `SkillEffectManager` effects) can set those attributes. Switch now or with the GameplayEffects?
**Options:**
- **A** stage 2 mirrors: attributes are filled from the getters (`UWoRAttributeSyncComponent`) and proven equal (`wor.CompareAttributes`); the getters and HP/EP writes switch in stage 3, when GameplayEffects write the attributes.
- **B** switch the getters now to read the mirrored attributes.
**Recommendation:** A. In GAS the value an attribute holds comes from GameplayEffects (Epic's Lyra drives health and damage only through GEs and attribute sets); a getter reading a copy of itself adds a second path that can only go stale, with no gain until GEs exist. This keeps the project's incremental rule: build alongside, prove, then switch. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-041-gas-attributes). B-042 (stage 3) switches the getters, the HP/EP writes and Q-040's read sites. Two smaller choices in the same build: the Vitals set does not clamp (EP overloads above max for Broken Darkness; clamping comes with the GEs that write it), and every combat pawn uses Mixed replication for now; GASMigration §1's Minimal mode for AI pawns is set when co-op is built (replication is not exercised before then).

### Q-062 — Build the shared turn counter (D-051, D-055) in B-062 or B-063?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-062) · **Blocks:** — (B-062 shipped with A)
**Question:** Q-044k said B-062 could ship the shared turn counter (`FTurnSpan`, `docs/analysis/EffectsOverhaul.md` §4). B-062 is about who an effect belongs to; B-063 is the first job that needs the counter (every full bar lasts 2 of the holder's turns). Which job builds it?
**Options:**
- **A** B-063, with its first user; B-062 keeps today's counting.
- **B** B-062, before anything uses it.
**Recommendation:** A. Building a shared helper together with its first real user is the usual way to keep it honest (the "rule of three" / YAGNI practice); D-030 asks for one helper, and B-063's 2-turn tests are the fixtures that prove it. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-062-effect-identity). B-063 builds `FTurnSpan` with D-051 / D-055 and Q-044c / Q-044d.

### Q-062b — Who is the source of a skill's effect?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-062) · **Blocks:** — (B-062 shipped with A)
**Question:** D-053 makes the item or skill an effect's source. For a skill, is the source the skill alone, or the caster plus the skill? (Before B-062, the same effect from any caster or skill merged into one.)
**Options:**
- **A** caster + skill: two enemies casting the same Slow on you give two Slows; one enemy re-casting refreshes its own.
- **B** the skill alone: anyone's cast of that skill refreshes the one copy.
**Recommendation:** A. It is the deckbuilder's model (each card played is its own source, `04-effects.md` `Stat` duration row) and the familiar MMO one: in World of Warcraft each player's damage over time on a target is its own debuff, and per-caster debuffs are widely understood. It also matches D-012 (each attacker's full bar adds its own). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-062-effect-identity): `ApplyEffect` keys an unstamped effect on the source actor + ability name. Gear is keyed on the item object (`GetUniqueID` + name); on-defense gear adds the wearer, so two wearers of copies of one item stay two sources. `PersistentID` is not needed while one character can't hold two copies of the same item at once. Stacks: a stackable re-apply now takes the new per-stack value and always refreshes (part of Q-044b); the default cap of 3 stays until B-042. No effect definition sets `bDoesNotStack` yet (Q-044g: defaults off; Crown ticks it per definition). Once per match (D-011) is spent per character **and source**: one character with the same once-per-match effect on two items gets one use from each (two sources add, D-053); a doesn't-stack effect gives one use per character whichever item brings it.

### Q-063 — A Burn that lands on the holder's own turn: when does it pay?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-063) · **Blocks:** — (B-063 shipped with A)
**Question:** D-051 says the landing turn counts as turn 1 when it is the holder's own, and payouts happen at turn starts. A 1-turn break landing on the holder's own turn (a counter-hit, a reflected hit) then has no turn start left to pay at, so it would pay 0 times, while D-051 says exactly N. Which gives way?
**Options:**
- **A** it pays once on landing; it still ends as the holder's next turn starts.
- **B** it pays 0 times (the counting rule wins).
- **C** the landing turn doesn't count for payout effects; it lasts and pays through the next turn.
**Recommendation:** A. It keeps both halves of D-051: the landing turn counts and there are exactly N payouts. A damage-over-time that does nothing at all would read as a bug. Pokémon's poison and burn always deal their damage the turn they land, which players accept without thought. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-063-status-breaks): `ApplyTriggeredSkillEffect` clears `bDelayFirstExecution` when the target is the current turn's actor.

### Q-063b — Void's break: what is the "minimal" version?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-063) · **Blocks:** — (B-063 shipped with A)
**Question:** B-063 says Void's `RandomSkill` break is "minimal". A real loss of control (the holder's action picked at random for it) needs the command menu, the AI and the executor. Build that inside B-063, or keep the marker?
**Options:**
- **A** keep the 1-turn marker for now (counted by the shared rule, logged, no forced action); build the random action as its own job (B-199).
- **B** build the forced random action in B-063.
**Recommendation:** A. It is the incremental rule (CLAUDE.md: build alongside, prove, then extend); a forced action touches the player's menu, the AI and the executor, which is its own job with its own PIE check. When built, Final Fantasy's Confuse is the familiar model (the game picks for you for a turn). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-063-status-breaks). Two more choices made in B-063:
- Only full-bar effects use the shared counter (`FTurnSpan`) for now; every other timed effect keeps today's end-of-turn countdown until B-042 moves effects to the GAS tracker (D-051 "everywhere" lands there).
- Execution turns still skip the turn-start step (Q-044d A is built with B-042), so a break held across an Execution turn counts that turn but has no payout or expiry on it. So a Burn landed off-turn whose holder's next turn is an Execution turn pays 0 times (`CombatOrchestrator.cpp:899-903` skips the start step; `SkillEffectManager.cpp:999` still counts the turn); B-042 fixes it.
- Wind's delay hands the turn to the next in line even when that one has used its turns this round (otherwise Wind does nothing in a 1v1); this can exceed a speed ratio, which matters only if D-049 caps turns.

### Q-113 — Infused hits: is the Status Multiplier meant to count twice?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-113) · **Blocks:** — (B-113 shipped with A)
**Question:** B-113 (from rules review C3-3) read the double use of the Status Multiplier on infused hits as a bug. An infused hit's charge band is `band × (1 + StatFraction(Status Multiplier))` (`Combat/Actions/ActionExecutor.cpp:4781-4805`), and `AddStatusBuildup` then multiplies by the Status Multiplier again (`Skills/Effects/StatusBuildupManager.cpp:393`). But `docs/Architecture/InfusionSystem.md` (§ effect model, 6-5) sets this up on purpose: every charge band is "stat-scaled" by the same surcharge. Damage does the same: its charge band is scaled by the damage stat, and the damage formula applies that stat again. The EP cost carries the same surcharge. Keep it, or apply the stat once?
**Options:**
- **A** keep it as designed: the charge band's stat surcharge is a separate bonus for a character who invests in the stat; pin it in a test.
- **B** apply it once for status only: drop the surcharge from the status band (status then differs from damage and cost).
- **C** apply it once everywhere: drop the surcharge from damage, status and cost (a rework of the infusion rules).
**Recommendation:** A. It is what the infusion rework designed and documented, and it keeps status like damage (both apply their stat in the charge band and again in the base formula); the EP cost carries the surcharge once, so stacking the stat raises an infused hit's effect and its cost together. Stacked multiplicative bonuses that each multiply the whole are a well-understood build rule (Path of Exile's separate "more" multipliers). B would make status the one channel that behaves differently. C is a balance rework, not a bug fix. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (fix/B-113-status-mult-once): no game change. `WoR.Status.InfusedBuildup` pins each layer on its own (the charge band's surcharge; the Status Multiplier on landing), not the full hit path; the element-keyed Status Multiplier buff applies once, on landing only. And the `GetChargeStatusMultiplier` header says so. If Crown picks B or C, change `GetChargeStatusMultiplier` (and for C `GetChargeDamageMultiplier` and `ComputeInfusionCostMultiplier`) and flip the spec's expectations.

### Q-148 — Silenced's seal: do EP drains take sealed EP, and how does the seal round?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-148) · **Blocks:** — (B-148 shipped with A)
**Question:** D-038 seals half of max EP against *spending*. Two things it doesn't say: (1) EP *losses* (a Broken Darkness drain, an Onyx drain, an EP-drain effect) aren't spends; do they still take from the sealed half? (2) With an odd max EP (101), is the seal 50 or 51?
**Options:**
- **A** drains take from the whole pool, sealed part included (the seal only limits what you can spend); the seal rounds to the nearest point (101 seals 51).
- **B** drains take only the unsealed part (the seal also protects EP); round as A.
- **C** as A, but the seal rounds down (101 seals 50).
**Recommendation:** A. A seal that also shields EP from drains would make Silenced partly a buff. MP drains in Final Fantasy (Osmose, Rasp) take from current MP whatever the target's status, and players read "can't use it" and "can lose it" as separate things. Rounding to the nearest point is how the game rounds its other shares (`FMath::RoundToInt` throughout). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-148-silence-seal): drains still call `ServerSpendEnergy` on the whole pool (`SkillEffectManager.cpp` DrainEnergy/EnergyDrain, `BrokenDarknessManager.cpp:571`, `:777`); `GetSealedEP` uses `RoundToInt`. The command menu doesn't grey skills by EP yet, so "the menu reads spendable EP" (D-038) lands with the new HUD (B-111 / B-105).

### Q-071 — What level do AI-controlled party members play at, and how do you take over an AI member?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-071) · **Blocks:** — (B-071 shipped with A)
**Question:** D-044 says AI allies play at "a fixed, good level". Which of the four AI levels (Easy / Medium / Hard / Expert, `AI/EAIDifficulty.h`)? And D-026 lets you switch a member on its turn: an AI member's turn has no menu, so how do you take it over?
**Options:**
- **A** Hard (scores every choice, heals below 40% HP, tries to defend 85% of hits with good timing). Take-over of an AI member: a placeholder console command until the new HUD gives it a button.
- **B** Expert (95% defence, near-perfect timing): allies outplay the player.
- **C** Medium: allies make visible mistakes.
**Recommendation:** A. Ally AI in party RPGs is tuned to be competent but not better than the player: Persona 5's and Dragon Quest XI's AI tactics are praised for allies who heal and exploit weaknesses sensibly, while allies who play perfectly make the player's own turns feel optional. Hard is "optimal play" without Expert's perfect defence. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-071-party-into-battle): `AIConstants::ALLY_AI_DIFFICULTY = Hard` (TODO: tune), read through `UAIDecisionManager::GetDifficultyFor`. Handing a member to the AI is a command-menu button (Let AI Play); taking an AI member over on its turn is `wor.Combat.SwitchControl` until the new HUD (B-105) adds a button. The D-045 setting lives on the party and isn't saved yet (Settings screen, D-024).

### Q-071b — Does a gearless leader sit a fight out too?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-071 review) · **Blocks:** — (B-071 shipped with A)
**Question:** D-016 says a Generic or Resonator with no gear is left out of a fight and the fight starts with the others. The leader is always player-controlled (D-004). If the leader has no gear, do they sit out, and who do you play?
**Options:**
- **A** the leader sits out like any gearless member; you play the first member set to You (or the first who fights).
- **B** the fight can't start until the leader has gear.
**Recommendation:** A. It is D-016 read as written, and it never blocks a run. Dragon Quest XI dropped the old rule that a fallen hero ends the battle: the fight goes on while anyone stands, and players welcomed it. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-071-party-into-battle): `ABattleGameMode::BootstrapCombat` possesses the leader's pawn when it fights, otherwise the first Player-set member, otherwise the first spawned.

### Q-195 — What does each hub service NPC do before the service screens exist?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-195) · **Blocks:** — (B-195 shipped with A)
**Question:** HubAndStory §3 / D-047 / D-048: one V-as-service NPC each for the Blacksmith, Jeweler, Stone Smith, Spiritualist, ability and spell shops and the loadout vendor, each opening the existing placeholder screen. Only the shop window exists (buying); upgrade, repair, merge and the purchase loadout aren't built. What does each NPC open, and how is V shown?
**Options:**
- **A** Every service is the existing hub merchant NPC with a merchant type (Stone Smith and Loadout Vendor added); pressing E opens the shop window with that merchant's stock, and each later service screen hooks into the same NPC when it's built. V's look per service is one mesh slot on the merchant data (empty: the placeholder cube). A coverage check lists any service with no NPC in the hub.
- **B** A new NPC class per service.
- **C** One V NPC with a menu of every service.
**Recommendation:** A. Elden Ring's Roundtable Hold and Nightreign's hub put each service at its own fixed NPC (Hewg, the Twin Maiden Husks), and players find it easy to learn; Hades' House shows one familiar face per role. Reusing the merchant NPC keeps one interaction path, and one mesh slot is all V's outfits need until the meshes exist (B-143 / B-144). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-195-hub-services): `EMerchantType::StoneSmith` / `LoadoutVendor`, `UMerchantData::VOutfitMesh`, `AMerchantInteractable::GetMissingServices`, `wor.Hub.Services`. Known gaps: the NPCs only sell for now (upgrade, repair, merge, reroll and the purchase loadout screens come with their jobs); the merchant data assets and hub placement are authored in the editor.

### Q-194 — How do the journal, V's lines and conversations unlock and play?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-194) · **Blocks:** — (B-194 shipped with A)
**Question:** HubAndStory §4: recovered memories show up in a memory journal (memories, lore, logged dialogue), V's lines between runs and character conversations, all unlocked from the same memory data. How are they authored, when do they unlock, and how are they played?
**Options:**
- **A** Story assets (any number, gathered by the asset registry) list V's lines (in order) and conversations, each naming the memory ids it needs (none: from the start). A line or conversation unlocks once all its memories are in the journal. Talking to V plays the next unlocked line not heard yet, one at a time; a conversation plays line by line and is logged in the journal once played to its end, and can be replayed. Lore objects read on a trial map are kept in the journal at once (whatever happens to the run). The journal lists every memory, lore entry and played conversation to reread. One placeholder hub station opens all three pages. Speakers are written into the line text for now and not checked against the party.
- **B** Data tables (one row struct per kind) instead of data assets.
- **C** V says every unlocked line at once (a list) rather than one at a time.
**Recommendation:** A. Expedition 33's camp conversations and Hades' between-run lines unlock from story progress and play one at a time (players praise how each return home has something new); Hades' Codex and Hollow Knight's Hunter's Journal keep everything to reread. One asset type gathered like reaction triggers (Q-191) keeps one authoring path (data tables need a row struct and an asset per table, for no gain yet). Not lore (the lines themselves are Crown's to write).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it. **Pinned by Crown (2026-10-27): how often V says something new** (one per hub return, Hades, vs one per talk, as built) to revisit; as built until then.
**Notes for Claude:** applied (feature/B-194-memory-journal): `UStoryLinesData`, `StoryUnlocks`, `UMemoryJournalSubsystem` (lore, heard lines, played conversations; saved with B-090), `UMemoryJournalWidget` (placeholder, D-024), `AHubJournalStation`. Known gaps: not saved (B-090); a story phase unlocking the next (HubAndStory §6) is not modelled; speakers aren't checked against the party; no "new" marker on the station.

### Q-193 — How are boss phases reached, and what do they change?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-193) · **Blocks:** — (B-193 shipped with A)
**Question:** D-098: a boss has phases, each a condition list (an HP point, or hidden ones) and optional changes; a reached phase stays; the weather shifts toward the boss with intensity rising per phase; mini-bosses use a style preset; each status break raises resistance. Exactly which conditions, how the changes apply, how much resistance per break, and what the presets are?
**Options:**
- **A** A phase is reached in order once all its conditions hold, checked whenever the boss's HP changes, a turn starts or its status bar breaks; one hit can pass several phases. Conditions: HP at or below a percent, the boss's own turns taken, Broken Darkness absorption maxed, its weapon's crystal broken, status breaks (infusion hits later). Changes: effects put on the boss for the fight (counted as gear, no cleanse), AI one step harder per aggression step (Expert at most), the weather pulled toward the boss's side at least to the phase's intensity (the boss's own sky wins); dialogue, element and added skills logged until those exist. Each status break: +10% status resistance on every bar for the fight (`// TODO: tune`). Presets: Planning = HP 60% then 2 status breaks; Timing = HP 50% then 6 of its own turns; Both = HP 50% then 25%. Memory skip = the next phase not reached is removed; memory add = a last stand at 15% HP with full weather.
- **B** Phases by HP only (simpler, no hidden conditions).
- **C** Resistance per break on that bar only (the per-status kind).
**Recommendation:** A. Elden Ring's and Monster Hunter's bosses change at HP thresholds and stay changed, and players like phase two as the real test; Monster Hunter and Elden Ring raise status resistance after each proc so statuses stay useful without trivialising a boss (widely understood as fair). Final Fantasy XIV / Expedition 33 show the change through the arena and music instead of a cutscene, which matches the weather shift. Hidden conditions (Sekiro's posture breaks, Monster Hunter's part breaks changing behaviour) reward planning. One blanket step is simpler than per-bar tracking for now. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-193-boss-phases): `UBossData`, `UBossPhaseComponent`, hooks in `ABattleGameMode`, `ReactionTriggers::ApplyMemoryBossModifiers`, `UAIDecisionManager::GetDifficultyFor`, `UWeatherStateManager::RecalculateWeather`, `UStatusBuildupManager`. Known gaps: dialogue (B-194), element change and added skills logged only; infusion hits never met; phase effects only on the boss; boss revival still open (D-098). `FMemoryBossModifier::Boss` stays a `UCharacterData` (boss data is looked up from it).

### Q-192 — What form does a bound bonus take?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-192) · **Blocks:** — (B-192 shipped with A)
**Question:** D-033 (A): anyone can equip a bound item; only its lord gets the bound bonus, hidden unless the lord wears it. What is the bonus, and what does another wearer see?
**Options:**
- **A** The item names its owner (a character) and a list of effect bundles, authored like the item's own effects; they join the item's effects only when the owner wears it, so they work exactly like gear effects (start of combat, or armed with their trigger). Anyone else sees no line at all for it, not even that it is bound. Gear only for now (bound skills later).
- **B** A stat bonus (numbers) instead of effects.
- **C** Show "Bound to <lord>" to everyone, with the bonus hidden.
**Recommendation:** A. The deckbuilder's Bonded effects (`WoR_TCG_Pivot_Design.md`) are effects that only their Character gets; Fire Emblem's personal weapons and Xenoblade's character-specific gear give their owner an extra effect, and players like discovering them. Reusing effect bundles keeps one system. Hiding the whole line follows RunStructure §5's hidden rule. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it. **Confirmed by Crown (2026-10-27): fully hidden**, no bound mark for anyone else.
**Notes for Claude:** applied (feature/B-192-bound-gear): `UEquipmentDataBase::BoundOwner` / `BoundEffects` / `IsBoundBonusActive` / `GetBoundBonusText`; the loadout's gathered combat effects pass the wearer. Known gaps: no screen shows the bonus line yet (no description generator, D-031 / B-045; the text is the debug line, a D-061 gap until then); the flat `GetActiveEffects` used by the gear-effect debug dump's PRE list still leaves bound effects out (they appear in POST); evolutions can't be bound; ownership is the character asset, so a trial mirror enemy with its own asset won't match (decide with trial loot). B-081 must pass the wearer when a swap re-gathers effects.

### Q-191 — How do reaction triggers fire, and what do memories do to a boss now?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-191) · **Blocks:** — (B-191 shipped with A)
**Question:** D-032 / RunStructure §5: if these items (all equipped) are worn while facing this character, trigger effects, a quest or dialogue. Worn by whom, when is it checked, where do the effects go, and how do memory boss changes apply before boss phases exist (B-193)?
**Options:**
- **A** All the items worn by **one** party member (weapons and rings in use: primary and secondary weapon, primary and active ring); the character is anyone in the opposing team. Checked once, at encounter start; each reaction fires at most once per fight. Effects are ordinary skill effects: a payload aimed at Enemy lands on the faced character, any other on the wearer; they count as gear (no cleanse strips them, D-015). Quest and dialogue ids are logged until those systems exist. Effects with a target count (an ally, all enemies) still go to the wearer or the one faced character for now. A party member's max HP changes but current HP doesn't (the existing over-cap rule). Run memories naming a boss add up, weaken -1 and strengthen +1 step (15% max HP and damage per step, at most 3 steps, `// TODO: tune`), into one net change, and the boss starts at its new full HP; skip / add a phase waits for B-193. Gear the battle's loadout check later removes as invalid can still have fired a reaction (rare; checked before `StartCombat`).
- **B** The items may be spread across the party.
- **C** Checked every turn, so a mid-fight swap can start or stop a reaction.
**Recommendation:** A. Elden Ring and Dark Souls tie special boss dialogue and outcomes to what one character carries or wears (e.g. Ranni's ring, the Covenant items), and players like finding those hidden links; Persona and Fire Emblem's special battle conversations fire once at the start of a fight. One wearer keeps bound-gear stories (D-033) about one lord; a start-of-fight check keeps it predictable and cheap. Not lore (which items and characters to link is Crown's).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it. **Changed by Crown (2026-10-27): reactions can also fire mid-fight**, at any trigger the effect system has (a turn start, a hit, an HP threshold for either side, a boss phase change), still **at most once per fight** each. Boss triggers (D-100) use the same timing.
**Notes for Claude:** applied (feature/B-191-reaction-triggers): `FReactionTrigger`, `UReactionTriggerData`, `ReactionTriggers::FindFired` / `ApplyFired` / `ApplyMemoryBossModifiers`, called by `ABattleGameMode` before `StartCombat`. B-193 hooks phase changes into the same place.

### Q-190 — What does a memory fragment hold, and when is it kept?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-190) · **Blocks:** — (B-190 shipped with A)
**Question:** RunStructure §5: a fragment unlocks a memory, can weaken or strengthen a boss, means more to one lord than another, and gives no hint. What does the data hold, and is a memory kept when the run fails?
**Options:**
- **A** A memory has an id, a placeholder title and text, a depth per character (none, minor, deep) and a list of boss changes (weaken, strengthen, skip a phase, add a phase; used by B-191 / B-193). Picking up a fragment adds the memory to the run and, at once, to the journal, which keeps it whatever happens to the run. The pickup only says a fragment was found; the fragment is gone for the rest of the run, and is back in the next run (picking it up again adds it to that run; the journal already has it).
- **B** The journal only gets the memories of a run that is won.
- **C** Numeric depth (0-10) instead of three levels.
**Recommendation:** A. Hades keeps every story unlock when a run fails, and players praise that a failed run still moves the story on; Hollow Knight's and Elden Ring's lore items are kept the moment you pick them up and explain themselves only when read, matching the no-hint rule. Three depth levels are easy to author and read. Not lore (the memories themselves are Crown's to write).
**Answer (Crown):** A, approved by the reference-backed default (2026-10-26), **except, changed by Crown (2026-10-27): a collected fragment is gone for good**: once a memory is in the journal, its fragment no longer appears in later runs (D-100).
**Notes for Claude:** applied (feature/B-190-memory-fragments): `UMemoryData`, `AMemoryFragment` (a trial map feature, B-188), `UTrialRunSubsystem::CollectMemory` (run state, D-065), `UMemoryJournalSubsystem` (lasts while the game runs; saved with B-090). `FMemoryBossModifier::Boss` is a `UCharacterData` for now; B-193 may switch it to `UBossData`. Crown's change applied by B-210 (feature/B-210-collected-memories): `MemoryUnlock::Unlock` refuses a memory the journal has, `MemoryUnlock::IsCollected`; `AMemoryFragment::IsTaken` hides the fragment on load; `AMemorySpot` is spent. A collected memory is no longer in a later run's memories, so B-191's memory boss change applies only in the run it was found; D-100 (restructured) moves boss changes to the boss's own triggers (B-211).

### Q-188 — How do the trial map's chest, lore object and boss arena behave?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-188) · **Blocks:** — (B-188 shipped with A)
**Question:** RunStructure §4 lists a chest (rolls the zone pool), a lore object (a journal entry) and a boss arena (the boss fight, when the player chooses). What does each do exactly, with no journal screen and no loot weights yet?
**Options:**
- **A** *Chest:* opens once per run and gives one item from its pool: its own pool when set, else its zone's (`Resources_Design.md` §7.9: the tag picks the candidates, a roll seeded by the run seed and the chest picks one; unweighted for now, `// TODO`). An empty pool opens empty; with no room the chest stays closed so you can come back. *Lore:* shows its text; the first read goes into the run's found list (the placeholder journal; `wor.Trial.Print`). *Boss arena:* pressing interact at it is the choice; it fights the chosen variation's boss (else an authored fallback) as a Boss-rank fight, AI Hard by default, the arena's zone setting the strength; beaten for the rest of the run once won.
- **B** Chests come back after a rest, or show a confirm screen before the boss.
- **C** Weighted rolls and a journal screen now.
**Recommendation:** A. Hades and Dead Cells chests and rooms give their reward once per run and players like that a cleared room stays cleared; Elden Ring and Dark Souls put the boss behind a fog wall you choose to walk through, praised for making the fight the player's choice, and their item descriptions and notes are the lore you collect as you go. One press keeps the placeholder simple; the real screens come with D-024. Not lore (the lore text itself is placeholder; Crown writes it).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-188-map-features): `ATrialMapFeature` with `ATrialChest`, `ATrialLoreObject`, `ABossArenaTrigger`; `TrialLoot` (pool gather, roll, grant; `wor.Trial.Pool`); `UTrialRunSubsystem::RecordFound` (run state like `BeatenEncounters`, moves for co-op with it, D-065). Vendor reuses `AMerchantInteractable` (B-179 trial stock); recruiting waits on B-076.

### Q-186 — How do zones set enemy strength?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-186) · **Blocks:** — (B-186 shipped with A)
**Question:** Enemies §4 says the zone on the map sets enemy strength and the loot pool, nearer the boss is tougher, and nothing scales to the party. How is strength expressed, and how does it combine with the door's difficulty?
**Options:**
- **A** A zone has a tier, 0 to 4. Each tier has one named multiplier on enemy max HP and damage (1.0, 1.15, 1.3, 1.5, 1.75; `// TODO: tune`), multiplied with the door's difficulty. The fight takes the zone where it starts (the arena centre); where zones overlap, the highest tier. Outside every zone is tier 0. The loot pool is one source tag (`Resources_Design.md` §7.9; a pool is a tag query, so one tag per zone is enough to start) carried with the fight for chests and drops.
- **B** Each zone authors its own multiplier.
- **C** A zone swaps in a stronger version of each enemy.
**Recommendation:** A. Dark Souls and Elden Ring set enemy strength by area and never scale to the player, and players praise how getting stronger shows and how you can wander into a hard area early (Enemies §4 asks for exactly that). Diablo II's fixed area levels work the same way. A few named tiers keep zones comparable and easy to tune. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-186-enemy-zones): `AEnemyZone` (`FEncounterZoneInfo`), `AEnemyZone::FindZoneAt` from `UEncounterComponent`, `UTrialRunSubsystem::PendingZone` (the same transport exception to D-064 as `PendingRank` and `PendingFirstStrike`, moves with them for co-op, D-065), `ABattleGameMode` multiplies it in. The loot pool is not read yet (B-188 chests, B-073 drops). **D-120 (2026-11-03, B-327) changes this:** the zone scales no stats; it only places enemies, whose strength is their own Combat Tier (enemy HP = own x rank x Combat Tier).

### Q-185 — Placeholder first strike: what counts as a hit, and how long is the head start?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-185) · **Blocks:** — (B-185 shipped with A)
**Question:** First strike needs a field ability (GAS, not built). Until then, what decides it, and does "that side acts first" mean a free extra round or only going first?
**Options:**
- **A** Contact decides it. Touch a team from outside its notice cone (60° each side of where it faces or walks) and the party strikes first. A team that has seen you and reaches you while your back is turned (it is in your rear half) strikes first. Otherwise nobody does. Contact stands in for the field hit, so any touch from outside the cone counts. The side with first strike takes its whole first round (each member's normal turns; a fast member may take two or three) before the other side moves. Nobody gets extra turns. During that opening the waiting side's pinned turns wait too, and a Wind delay doesn't hand turns between openers. A walking team faces the way it walks; standing still (or at a patrol turnaround) it faces its placed direction.
- **B** A free extra turn for every member of that side, on top of the normal order.
- **C** Wait for the field ability.
**Recommendation:** A. Persona 5 and Dragon Quest XI judge the ambush by approaching an enemy from behind and being caught from behind, and players like it because it rewards sneaking up. Going first without extra turns keeps the speed schedule fair; Octopath Traveler's preemptive strike also only reorders the first round. It is a placeholder until the field ability (`GASMigration.md`). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-185-first-strike): `UEncounterComponent::JudgeFirstStrike` (`NoticeHalfAngleDegrees`), `UTurnManager::InitializeCombat(..., OpeningTeam)` with `bWaitsForOpening` (shown in `DebugPrintTurnOrder` as `[WAITS: first strike]`), `ACombatOrchestrator::SetFirstStrike`. `UTrialRunSubsystem::PendingFirstStrike` is the same transport exception to D-064 as `PendingRank`.

### Q-184 — Which teams count as "caught at once", and what happens to a team you don't beat?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-184) · **Blocks:** — (B-184 shipped with A)
**Question:** Enemies §3 says several teams caught at once send their strongest member each, max 3. Which teams are caught, what rank and AI level does the mixed fight have, and does a team you lost to or fled from stay on the map?
**Options:**
- **A** Caught = every armed team within the arena's full radius (`ArenaSphereMaxRadius`) of its centre when the join window closes; the touched team comes first and past three the rest wait. While one window is open no other team opens its own. Nearby single enemy pawns are caught the same way. The mixed fight takes the hardest rank (a boss among them can't be fled) and the hardest AI level. Only a win removes them, all of them; after a loss or a flee they are still there.
- **B** Only teams touching the player when the window closes.
- **C** A flee also removes the team.
**Recommendation:** A. Persona 5 and Dragon Quest XI show enemies on the map; escaping or losing leaves the enemy in the level, and only a win clears it. That is widely liked because the map shows your progress. Pulling in the teams near the fight matches Chained Echoes and Octopath, where nearby enemies join the battle. The arena radius is the area already shown to the player. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-184-field-enemy-teams): `UEncounterComponent::GatherCaughtEncounters`, `UEncounterData::BuildCaughtRoster`, `UTrialRunSubsystem::MarkPendingEncounterBeaten` (Victory only). Every placed encounter stays beaten, not only `AFieldEnemyTeam`; the key is the owner's level path without the PIE prefix. `PendingEncounterSources` carries the fight's sources across the OpenLevel like `PendingRank` (the same transport exception to D-064, moves with it for co-op, D-065).

### Q-183 — How many trial difficulty levels, and what does each change?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-183) · **Blocks:** — (B-183 shipped with A)
**Superseded in part by Q-293c (B-293c, 2026-11-03):** the difficulty now scales enemy damage only (0.8 / 1 / 1.2), not max HP. This changes Q-183's answer, not only a tuning value; Crown may revert it.
**Question:** RunStructure §3 says the door asks for a difficulty that scales enemy strength and the payout. How many levels, and what does "enemy strength" scale?
**Options:**
- **A** Three levels, Easy / Medium (default) / Hard, as in the deckbuilder. Strength scales each enemy's max HP and damage (Easy 0.8, Medium 1, Hard 1.25); payout scales by 0.75 / 1 / 1.5. Defense, speed and status are not scaled; each enemy starts the fight full at its scaled max, and the scaling can't be cleansed (it is part of the enemy, like gear, D-015). All values `// TODO: tune`. This run difficulty is separate from each encounter's AI difficulty (ER-44), which still sets how well the enemy plays.
- **B** Four levels, matching the AI's Easy / Medium / Hard / Expert, and the run difficulty also raises the AI level.
- **C** Strength scales HP only.
**Recommendation:** A. The deckbuilder has the same three levels (`Difficulty`: Easy = 0, Medium = 1, Hard = 2, `docs/deferrals.md`; its effect is deferred there, so the numbers are ours). Diablo III and IV scale monster HP and damage per difficulty tier and pay more for the harder tiers, and that is widely liked because the player chooses risk against reward. Keeping the AI level separate keeps each encounter's authored behaviour. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-183-gate-choice): `Trial/TrialGate.h` (`ETrialDifficulty`, the multipliers, `ApplyEnemyStrength`), `ABattleGameMode` scales each enemy before `StartCombat`. The payout multiplier is not read yet: no run-end payout exists (B-073 / B-096 read `UTrialRunSubsystem::GetPayoutMultiplier`).

### Q-115 — Which Broken Darkness state is "absorption" that carries between fights?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-115) · **Blocks:** — (B-115 shipped with A)
**Question:** D-013 says absorption carries over within a run. Broken Darkness keeps several kinds of state: the absorbed EP (above max = overload), the absorption stacks and absorbed elements, the strain toward a transformation, and the transformation itself for a Darkness caster who isn't born Broken Darkness. Which carry?
**Options:**
- **A** The absorption pool carries (absorbed elements, alignment, stacks and the consecutive-absorption streak, the EP above max, which re-enters overload at once); strain and a non-born caster's transformation start fresh each fight.
- **B** Everything carries, the transformation included.
- **C** Only the EP (already carried), nothing else.
**Recommendation:** A. It keeps what the player built up by guarding (the attrition D-013 asks for), while fight-tempo states reset: Darkest Dungeon carries HP and stress between battles but each battle's buffs end with it, and Slay the Spire ends every in-fight form at the fight's end. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-115-carry-gear-state): `FCarriedAbsorptionState`, `UBrokenDarknessManager::SnapshotCarriedAbsorption` / `ApplyCarriedAbsorption` (born Broken Darkness only).

### Q-115b — After a flee or a draw, does crystal wear carry?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-115) · **Blocks:** — (B-115 shipped with A)
**Question:** a won or lost fight runs the between-fight destruction and the +10 repair before its state is banked. A fled or drawn fight runs neither. Should its wear still carry?
**Options:**
- **A** Yes, as the fight left it: no +10 repair, and a gem broken at 0 stays broken (it is destroyed at the end of the next fight it reaches).
- **B** No: a flee or draw drops the fight's crystal state (the next fight starts from the last banked state).
**Recommendation:** A. HP and EP already carry after a flee, so wear does too; in Dark Souls running from a fight never restores durability, and Darkest Dungeon's retreat keeps the damage taken. The repair is the reward for finishing a fight. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied: `ABattleGameMode::HandleCombatEnd` banks on every result.

### Q-074 — Does an encounter's enemy team replace its map pawn or join it?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-074) · **Blocks:** — (B-074 shipped with A)
**Question:** an encounter on the map sits on one enemy pawn. When it names an enemy team (`UEncounterData`, up to three), does the team fight instead of that pawn, or alongside it?
**Options:**
- **A** The team replaces the pawn: the pawn is the team's marker on the map. No team (or an empty one) = the pawn fights alone.
- **B** The pawn always fights, and the team adds up to two more.
**Recommendation:** A. Symbol encounters work this way in Dragon Quest XI and Persona 5 (one shadow on the map opens a fight with a whole group), and players read the map symbol as "a fight", not as one of the enemies. It keeps the team's full make-up in one asset. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-074-encounter-data): `UEncounterData::BuildOpposingRoster`. B-184's `AFieldEnemyTeam` should hold a `UEncounterData` and call `BuildOpposingRoster` rather than carry a second list of enemies.

### Q-119 — Data validation in test.sh: what to check, and what to do with today's errors
**Status:** DECIDED · **Raised:** 2026-10-27 (B-119) · **Blocks:** — (B-119 built with A)
**Question:** The job says "fail on errors", but current content already has 13 validation errors (missing damage types, test inventories over the loadout caps, test characters without Cosmetics), and validating all of `/Game` takes over 200 s and 8 GB because of the vendor animation packs. `test.sh` runs from the Stop hook after every C++ change.
**Options:**
- **A** validate data assets only (`PrimaryDataAsset` subclasses, ~12 s); today's errors go in a committed baseline file that is listed but doesn't fail; any new error fails; fixing the 13 is its own editor job (B-206).
- **B** validate everything and fail on any error: every run fails until the content is fixed, and each run costs minutes.
- **C** validate but never fail: errors are only printed.
**Recommendation:** A. A committed "known issues" baseline that only lets new problems fail is how widely used checkers bring in a strict rule on an existing codebase (detekt and ktlint baselines, PHPStan's baseline, RuboCop's `.rubocop_todo.yml`); it keeps the check strict for new work without blocking everything on old debt. Data assets are what this game's `IsDataValid` overrides cover; the vendor packs have none. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** `Scripts/ue/test.sh` (end), `Scripts/ue/validation_baseline.txt`. When an asset is fixed, delete its baseline line in the same change.

### Q-111 — Combat HUD v2: damage colours, crack timing, overload look
**Status:** DECIDED · **Raised:** 2026-10-27 (B-111) · **Blocks:** — (B-111 drew A)
**Question:** The v2 drafts needed three looks Crown's notes didn't fix: the colours of the resistance gradient on damage numbers, when a status bar starts to crack, and how Broken Darkness overload darkens the EP bar.
**Options:**
- **A** damage numbers run warm gold (weak) → near-white (neutral) → cool steel-blue (resisted) → grey (immune); status bars stay clean below half, then crack more and more until they shatter on the break and lie in dimmed shards while it lasts; overload darkens the full EP bar with denser dark facets up to the 1.30 cap, the absorbed element still showing through.
- **B** a red-to-blue gradient; cracks from the first point of buildup; overload as a separate band past the bar's end.
**Recommendation:** A. Warm = good for you, cool/grey = wasted is how Honkai: Star Rail and Persona 5 read their weakness hits at a glance (both praised for readable feedback). A bar that visibly breaks is Octopath Traveler's shield break and Star Rail's toughness bar shattering, both widely liked. Keeping the overload on the bar follows Crown's note (one bar, EP above max). Not lore.
**Answer (Crown):** **Damage numbers changed by Crown** (2026-10-27): a number's **colour is the hit's element** (the element colour table; Physical = plain white), and **how well it landed is shown by size and brightness**: weak = bigger, brighter, a glow; neutral = normal; resisted = smaller, dimmer; immune = grey and small (Genshin Impact's element-coloured numbers). Still no Weak/Resist labels (rules 02 note). Crack timing and the overload look stay A (approved by the reference-backed default); Crown may change them in the v2 review (B-102).
**Notes for Claude:** applied in `Tools/ui_drafts/combat_hud_v2.py` (`DAMAGE_GRADIENT`, `crystal_bar`, `shards`).

### Q-103 — CommonUI base: small defaults
**Status:** DECIDED · **Raised:** 2026-10-27 (B-103) · **Blocks:** — (B-103 shipped with A)
**Question:** Three small defaults in the CommonUI base: where a modal goes while the root layout WBP has no modal layer, a new button's job, and the test screen's layer.
**Options:**
- **A** a modal goes on the menu layer (with a warning) until the WBP gains a ModalLayer; a new button is a Confirm button; the test screen opens on the menu layer.
- **B** a modal push fails until the WBP has a ModalLayer; a new button has no job until one is picked.
**Recommendation:** A. Lyra's CommonUI sample (Epic's reference project) pushes menus and dialogs to named layers and falls back gracefully; Confirm is the commonest button, so it is the least-surprising default. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-103-commonui-base): `UWoRRootLayout::GetLayerStack`, `UWoRButtonBase::Job`.

### Q-084 — Dismantling an equipped ring: what happens to the slot, and which loadouts does the warning check?
**Status:** DECIDED · **Raised:** 2026-10-27 (B-084) · **Blocks:** — (B-084 shipped with A)
**Question:** D-016 says an equipped item is taken out of its loadouts and dismantled. For a Resonator's ring slots, is the slot removed or left empty, and which ring is active after? Does the "can't fight" line look at every loadout or only the one you fight with?
**Options:**
- **A** the ring slot is removed (the rest close up); the ring that was active stays active, or the next one if it was the active one. The "can't fight" line checks the active loadout, the one a fight starts from. Not allowed during a fight.
- **B** the slot stays, empty; the active index is unchanged (it may point at an empty slot). The warning checks every loadout.
**Recommendation:** A. Removing the gone item and keeping the player's current pick is what inventory games do: Diablo and Path of Exile salvage an item straight out of its slot with no empty placeholder, and Final Fantasy XIV's gear sets simply drop a desynthesized item. Warning about the loadout you fight with keeps the message short. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-084-dismantle-equipped): `UInventoryComponent::StripFromLoadout`, `UEconomyService::GetDismantleWarning`.

### Q-082 — Does a ring fusion's bonus stat count too?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-082) · **Blocks:** — (B-082 shipped with A)
**Question:** D-009 says the stat-stone half of an elemental fusion counts on a ring. A fusion also has a bonus stat of its own (the average of its halves' tiers). Does that count on a ring, and which rings count?
**Options:**
- **A** the fusion counts on a ring exactly as on a weapon (stone half plus bonus stat); the counting ring is the Resonator's active ring, else a primary ring (the rings gear effects read); it adds to the weapon's stone.
- **B** only the stone half's percent; the bonus stat is weapon-only.
**Recommendation:** A. One item behaving the same wherever it is slotted is what players expect: Final Fantasy IX's and Diablo's socketed gems give the same bonus in any socketed item. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-082-ring-fusion-stone): `ULoadoutComponent::GetAttachedStonePercent`.

### Q-081 — On a mid-fight swap, which of the new gear's effects come on?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-081) · **Blocks:** — (B-081 shipped with A)
**Question:** D-008 says gear effects follow a swap (old off, new on). A starting effect can be a lasting passive, or a one-shot, timed or charged effect given at the start of the fight. With a free switch every turn, re-giving those on each swap back would farm them. Which come on?
**Options:**
- **A** only passives (every payload permanent) come on with a swap; one-shot, timed and charged starting effects are given once a fight. The old gear's effects always go off.
- **B** everything comes on fresh on every swap.
- **C** nothing new comes on mid-fight (effects locked at the start; against D-008).
**Recommendation:** A. Final Fantasy X lets you swap weapons and armor mid-battle: their passive auto-abilities follow at once, but start-of-battle ones (First Strike, Initiative) only count at the start; players liked that swapping is tactical, not a loop to farm. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-081-gear-effects-follow-swap): `USkillEffectManager::SwapEquipmentEffects`.

### Q-198 — Which way does a Luck dodge step?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-198) · **Blocks:** — (B-198 shipped with A)
**Question:** a Luck dodge (D-085) now plays the dodge montage, but no press chose a side. Left or right?
**Options:**
- **A** alternate by impact (right, then left), no random draw, so seeded fights replay the same; a mistimed Dodge press keeps its own side (no replay).
- **B** a random side from the battle random stream.
- **C** always the same side.
**Recommendation:** A. Expedition 33 and Sekiro play fixed, readable evade animations rather than random ones, and alternating sides makes a multi-hit flurry look like weaving. A cosmetic choice should not take a draw from the battle stream, which would change every later roll of a seeded fight (B-010). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (fix/B-198-luck-dodge-animation): `LuckDodge::Direction`, `UActionExecutor::ResolveImpactDefense`.

### Q-204 — A spell held by both a broken and an intact source: greyed or not?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-204) · **Blocks:** — (B-204 shipped with A)
**Question:** D-083 greys out a broken crystal's spells. When the same spell is also on another source (the other weapon, or a ring), is it still castable?
**Options:**
- **A** the source the cast would use decides, in the cast's own order (innate, then an intact ring, then the primary weapon, then the secondary): castable when that source is intact, greyed when it is broken.
- **B** castable whenever any intact source holds it.
- **C** greyed whenever any broken source holds it.
**Recommendation:** A. It keeps the menu, the AI and the cast agreeing on one source, so a spell is never shown castable and then channelled through a broken crystal. Elden Ring does the same with two weapons: the skill always comes from one fixed hand (the right), not whichever is fit; players read that rule easily. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (fix/B-204-broken-secondary-weapon): `ULoadoutComponent::GetBrokenSourceReason`, the order of `ResolveSpellSource` / `FindSpellCatalystHolder`.

### Q-199 — What can a Void-broken turn do?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-199) · **Blocks:** — (B-199 shipped with A)
**Question:** Q-063b says the Void break picks the holder's action at random from its usable actions. Which actions are in the draw, and who can it hit?
**Options:**
- **A** Defend, the basic attack, any usable spell or ability (each one the rules accept), aimed at a random target on the side it is made for (an attack at an enemy, a heal or buff at the holder or an ally). No items (a random throw would waste charges), no Flee, no weapon switch.
- **B** everything on the menu, items and Flee included, at any target, allies too.
- **C** the basic attack only, at a random target (Final Fantasy's classic Confuse).
**Recommendation:** A. Final Fantasy's Confuse and Persona's Confusion take the turn away but keep it a combat action, never Flee or an item spent on nothing, and players accept a lost turn but resent losing resources to it. A random pick over the holder's own kit makes the break about this character, as Q-063b asks. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-199-void-random-action): `UAIDecisionManager::BuildRandomAction`; aimed by the skill's `TargetType` (Self: the holder; Ally: the holder or a living ally, at random; Enemy and Anyone: a random living enemy). Switching who plays the member is refused while the break lasts. A break that lands during the holder's own turn is used up on that turn (the shared holder-turn rule, Q-063); one that lands off-turn takes the next one.

### Q-151 — Where does the player's one wallet live, and who spends from it?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-151) · **Blocks:** — (B-151 shipped with A)
**Question:** D-046 moves the wallet to player scope. An AI-played ally has no PlayerState, and a level change destroys the PlayerState. Which wallet does each actor use, and is the save/load part of B-151's test buildable now?
**Options:**
- **A** the wallet is a component on the player's PlayerState (`AWoRPlayerState`). The player's pawn uses it; any member of the player's party uses the party leader's; an actor with no player behind it (an enemy) keeps its own. Carrying it across level changes and to disk waits for the Pool persistence arc and the save structs (D-059), as the per-character wallet already wiped on every level change.
- **B** the wallet lives on a GameInstance subsystem now (survives level changes, but D-064 keeps new state off subsystems and co-op needs it per player).
**Recommendation:** A. Epic's own samples keep a player's persistent, replicated data on the PlayerState (Lyra's player-scoped state; ShooterGame's score), and an RPG party spending from one purse is the norm (Final Fantasy's and Dragon Quest's shared Gil and Gold). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-151-player-wallet): `CurrencyWallet::FindFor`, in this order: the pawn's PlayerState wallet; for a local party member, the party leader's (falling back to the world's local player when the leader pointer is stale after OpenLevel); else the actor's own component. An AI ally's spend and earnings are the player's. Flee now takes its Gold share once, from the one wallet (a party of three used to lose three shares of three purses; the total share is unchanged, 10% of what the player holds). The save/load check of B-151 is left for the save job (D-059); spec covers one shared balance. A Blueprint game mode that does not derive from `ATrialGameMode`/`ABattleGameMode` must set Player State Class to `WoRPlayerState`, or its party falls back to each character's own wallet.

### Q-149 — Which enemies start in the front row and which in the back, until enemies have authored cells?
**Status:** DECIDED · **Raised:** 2026-10-26 (B-149) · **Blocks:** — (B-149 shipped with A)
**Question:** D-042 says enemies use "tanks front, casters back" until their cells are authored. The game has no tank tag, only the three classes (Generic, Refractor, Resonator).
**Options:**
- **A** by class: a Refractor (Caster) starts in the Back row; a Generic or Resonator (weapon users) in the Front row. An enemy with no character data starts Front.
- **B** every enemy in the Middle row until authored (no row bonus).
- **C** by stats: the highest-HP enemy Front, the rest Back.
**Recommendation:** A. The classic row games put spellcasters in the back row and weapon fighters in the front (Final Fantasy IV to VI; Octopath Traveler's tank/mage roles), and players read it at a glance. A Resonator fights with a weapon, so it stands with the fighters. Not lore. Note: `UCharacterData` defaults to Caster, so an enemy asset whose class was never set starts in the Back row.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-26; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-149-formation-cells): `ACombatOrchestrator::GetPlaceholderEnemyStartRow`. Authored enemy cells replace it later.

### Q-091 — The shared pool: what is shared, who wears what, and what happens on a clash
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-091, D-020 = A) · **Blocks:** — (ships with A)
**Question:** D-020 gives the party one pool, and an item can sit in several characters' presets but is worn by one at a time. Building it raises four details: which items are shared, what "wearing" means, who keeps a piece when two members want it, and when the clash is settled.
**Options:**
- **A** **Gear is shared** (weapons, rings, evolutions): each character's starting gear is banked into the pool once, and every party member's inventory shows the whole armoury. **Wearing = in the active loadout**: other presets may name the piece. On a clash, **the member already wearing it keeps it**; the other's active loadout loses it with a "Removed: Fire Sword (worn by Ayla)" message, and the party panel lists the clash. The check runs when a member spawns, switches loadout, and before each fight. Skills (spells, abilities) stay with the character who learned them, and crystals stay per character until B-203 builds the D-097 shared item inventory.
- **B** As A, but the party panel asks you to pick the wearer on every clash (a choice screen before each fight; more UI, the same outcome when you pick the current wearer).
- **C** Share skills and crystals too (every character could use every learned spell, bypassing class gating; crystals would need the D-097 inventory first).
**Recommendation:** A. Final Fantasy IX and X share one bag for the party: a weapon on one character is shown as theirs and can't be put on another until it's taken off. Fire Emblem's convoy works the same way. Players read it as fair because nothing is ever duplicated or silently swapped. Skills that stay with their learner match Final Fantasy X and Dragon Quest, where each character keeps their own spells.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it, e.g. to B's pick-the-wearer screen. Also decided with it: the inventory caps (20 weapons, 20 rings, 5 evolutions) count the party's whole armoury until D-097's storage (B-203) replaces them; a preset piece a character's authored inventory doesn't list joins its starting gear instead of being dropped. **Changed by Crown (2026-10-27): equipping takes the piece out of the shared inventory**: it isn't listed or selectable for anyone else while worn (it's on the wearer, not in the inventory); unequipping puts it back. A saved loadout naming a piece someone else wears shows that slot empty until it's free. No clash step needed.
**Changed by Crown:** equipping removes the piece from the shared inventory: it isn't listed or selectable for other members while worn; unequipping returns it; a saved loadout naming a piece worn by someone else shows that slot empty until it's free (no clash strip). Built in parts: B-221 (the selectable lists and the worn-elsewhere check; the loadout pickers and equip setters switch to them with B-221b) and B-221b (saved loadouts).
**Notes for Claude:** applied (feature/B-091-shared-gear-pool): `UPoolSubsystem` wearers, banked characters and `OnPoolGearChanged`; `UInventoryComponent::DrawSharedGear` / `ClaimActiveSharedGear` / `PushGearToPool`; `ULoadoutComponent::ClaimSharedGear`; save `FSavedPool::Wearers` / `BankedCharacters`; party panel clash line. Limits: the per-inventory caps (20 weapons, 20 rings, 5 evolutions) now count the party's whole armoury; a saved weapon or ring still restores with its default crystal (B-124); the bought-loadout run start is B-116.

### Q-076 — A trial recruit: what gear it can use, and when it applies
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-076, D-026 = B) · **Blocks:** — (ships with A)
**Question:** D-026 makes a character found in a trial run-only and ungeared, using the party's run inventory. Building it raises four details: what of its own it keeps, which gear it can be given, when a choice applies, and whether a quit mid-run keeps it.
**Options:**
- **A** It brings **no gear** into the shared armoury (its authored weapons, rings and evolutions stay out). Its **skills stay its own** (its authored preset keeps its innate spells and item slots), as for every member (Q-091); its authored crystals and evolutions don't come. It joins at **full HP/EP**, like the rest of the party at trial entry. The party panel gives it a **weapon and a ring** from the armoury (each click steps to the next piece, then none); the choice applies **from the next fight**. A Resonator wears the ring in its ring loadout; a Generic or Caster wears it as its primary only when given no weapon (the weapon takes the primary slot). A piece another member wears is offered too, and B-091's one-wearer rule keeps it with the wearer (whoever spawns first wears it). A recruit dismissed mid-run can be recruited again. A run saved mid-trial **keeps the recruit** and its chosen gear; it still leaves when the run ends.
- **B** As A, plus evolutions and a full loadout editor for the recruit (needs the real loadout screen, D-024).
- **C** The recruit keeps its authored gear for the run (contradicts D-026's "ungeared").
**Recommendation:** A. XCOM 2's armoury: a new soldier arrives with basics and you kit them from the shared stock, each item on one soldier at a time; Darkest Dungeon's trinkets work the same from a shared stash. Players liked that a new member costs the team gear, which makes the choice matter. Keeping a mid-run quit's recruit matches Slay the Spire's save-and-quit keeping the whole run (Q-208). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it, e.g. to B once the loadout screen exists.
**Notes for Claude:** applied (feature/B-076-trial-recruits). Trial maps have no recruit spots yet (placing a recruitable pawn in a trial level is editor work): B-215. Until then, `wor.Party.RecruitForRun <CharacterData path>` recruits in a trial. Evolutions for a recruit wait for B with the real screen.

### Q-032 — Reflect when the hit overkills: the hit's damage or the HP the target lost?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-032 review) · **Blocks:** — (B-032c builds A)
**Question:** Reflect (`DamageReflect`, the physical and spell reflects) returns a share of the hit's computed damage, before the target's HP drops. So a hit that overkills reflects its whole number, and DoubleHit's second hit on a target the first hit killed deals 0 but still reflects (and fires a second `OnDamageDealt` of 0). Which should reflect read?
**Options:**
- **A** The HP the target actually loses (capped at its remaining HP); DoubleHit skips its second hit when the first one killed.
- **B** Keep today's: the hit's computed damage, whatever the target had left.
**Recommendation:** A. Pokemon's Counter and Mirror Coat return a multiple of the damage the user actually took, so a finishing blow can't be inflated into a huge return; players read reflect as "you get back what you dealt to me". The deckbuilder leaves the amount undecided (`wor-deckbuilder/docs/reference/10-known-gaps.md`, "reflected damage is the attack's amount or the charge's"). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B.
**Notes for Claude:** B-032c: `ReflectShareOfHit` (ActionExecutor.cpp) gets min(FinalDamage, target CurrentHP); ApplyHit's DoubleHit block returns early when the target is dead. Tests: an overkilling hit reflects the HP lost; DoubleHit on a killed target deals no second hit. Built (B-032c): reflect reads min(hit, HP before) after the hit lands, so a Last Stand save still reflects the HP the target had; DoubleHit also needs a living attacker (a reflect can kill it). TODO: a Last Stand save makes `DamageDealt` negative for `OnDamageDealt`.

### Q-034 — Where does the pending infusion level live?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-034) · **Blocks:** —
**Question:** B-034 moves the infusion level of the action being picked off the actor's `InfusionVFXComponent`. Where should it live, given D-064 (no new per-fight fields on a `UGameInstanceSubsystem`)?
**Context:** the other pending-pick fields (`PendingActionCategory`, `PendingActionData`, `PendingTargetType`…) already sit on `UCombatCommandMenuSubsystem`, and the level is stamped onto the `FAction` when the pick is confirmed. Deleting `UInfusionChargeManager` needs an editor check for Blueprint callers, so it is split off to B-034b.
**Options:**
- **A** `PendingInfusionLevel` beside the other pending-pick fields on the menu subsystem; an accepted exception to D-064 (it is UI state for one pick, reset on every picker entry/exit and at fight end), and it moves with the pending-pick fields for co-op (D-065). (As built.)
- **B** a new per-player component holding the whole pending pick (bigger change, only needed for co-op).
**Recommendation:** A. Keep the pending pick together until co-op moves it all at once; the same call as `PendingRank` (Q-176).
**Notes for Claude:** B-034 built A. When co-op is scheduled, move every `Pending*` field on the menu subsystem together.

### Q-080 — Which infusion sources give an ability their element?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-080) · **Blocks:** — (B-080 ships with A)
**Question:** D-007: an ability starts Physical and "Generic gets elements on its abilities only through a crystal". An ability can be infused through a weapon crystal, a ring (its crystal), an evolution, the Innate source (Casters) or Raw. Which give the ability their element, and does a Caster infusing through a crystal deal the crystal's element or its own?
**Options:**
- **A** Every source gives its own element: weapon crystal, ring, evolution and Innate; Raw gives none. A Caster through a crystal deals the crystal's element.
- **B** Only crystals (weapon or ring) give an element; evolution and Raw give none; Innate keeps the innate element.
**Recommendation:** A. The deckbuilder's Generic ability "takes its source's element" (`wor-deckbuilder/docs/reference/01-card-model.md`, "Cast through"), whatever the source; Final Fantasy XII's and Elden Ring's weapon infusions likewise give the element of the infusion chosen, and players read the choice of source as the choice of element. The status path already used the selected source (`ActionExecutor.cpp`, effects element). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B.
**Notes for Claude:** Built in B-080 (`PreviewActionDamage`, `GetElementForSourceOption`); an unbound source (Generic) becomes None with a warning. Not changed: `UDamageCalculator::CalculateAttackDamage` (Blueprint-only, still innate; TODO there). Not tested here: D-007's "Generic with a ring can cast its spells" (covered by D-027's ring-spell paths, `BrokenSourceSpec`).

### Q-064 — Element resistance and damage that isn't a hit: DoT ticks, Reality Burst, reflect
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-064) · **Blocks:** — (B-064 ships hits only; B-064b builds A)
**Question:** Since B-064, element resistance scales every hit's elemental damage (D-036). Three kinds of damage don't go through the damage maths: status DoT ticks (Burn, Chill… `SkillEffectManager.cpp`, `ESkillEffectType::DOT`), Reality Burst (25% of max HP) and reflected damage. Should element resistance cut them?
**Options:**
- **A** Elemental DoT ticks are resisted like hits (the effect's element, the same 1:1, +-50% cap); Reality Burst (a share of max HP) and reflect stay unresisted.
- **B** Only hits; nothing else is resisted.
- **C** Everything with an element, Reality Burst and reflect included.
**Recommendation:** A. In Path of Exile, ignite (burning) damage is reduced by fire resistance, and in Diablo 4 burning damage over time is reduced by fire resistance; players expect a fire-resistant enemy to burn less. Max-HP-percentage effects are usually left unresisted so they stay a reliable answer to tough enemies, and reflected damage returns what the attacker dealt. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B or C.
**Notes for Claude:** B-064b: the DoT effect needs its element (check `FActiveSkillEffect`); apply `WoRDamageMath::GetElementMultiplier(GetTypeResistance(target, element), false)` to the tick (a Water DoT also reads Ice, Q-145b, as `GatherDamageMathInputs` does); tests: a Fire DoT on a Fire Caster ticks less. Built (B-064b): `USkillEffectManager::GetDotTickDamage` (`WoRResistance::GetElementDamageResistance`). The status-bar cap DOT (8% of max HP, `FActiveSkillEffect::bShareOfMaxHP`) is left unresisted like Reality Burst: it is a share of max HP, and resistance already cut the buildup that capped the bar. DoT ticks don't fire `OnElementDamageDealt` (hits only).

### Q-217 — Requirements in combat: the character's authored world levels, or the live run levels?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-217) · **Blocks:** — (B-217 ships with A)
**Question:** In a run, each world pillar has a live level: the authored level + the head start + levels earned or bought (CL-37). The stat getters read the live level, but the requirement gap (CL-39), the weapon requirement factor (CL-40), Broken Darkness strain and its exact-attunement waiver read the authored level, so a pillar raised during the run doesn't count. Which should they read?
**Options:**
- **A** The live level: a pillar raised in the run meets requirements at once.
- **B** The authored level (today): raising a pillar changes the stats but not the requirements.
**Recommendation:** A. In Dark Souls and Elden Ring, a level-up counts toward weapon and spell requirements at once; that is what makes levelling a stat for a weapon feel rewarding. The live value was built as the combat value (`CharacterDataComponent.h`: "C2 repoints readers here"). Numbers change only for a character with a head start or levels bought or earned this run. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B.
**Notes for Claude:** B-217: `FWorldPillarLevels::FromComponent`; the combat readers in `ActionExecutor` pass it. Not changed: the memory requirement fit (`MemoryConditions.cpp`, reads the party snapshot's asset, TODO there), `URequirementGapDebug::GetRequirementGapString` (takes an asset; `GetLiveRequirementGapString` reads the live levels), and the Blueprint-only `UBrokenDarknessManager::DoesSpellExceedRequirements` / `DoesAbilityExceedRequirements` (asset levels, no C++ caller now). TODO: an executor-level test of the strain and attunement reads (`CheckBrokenDarknessBreak` is private; they use the same `GetLiveWorldLevels` helper the weapon factor test covers). `FWorldStatRequirements::CalculatePenalty` stays as recorded: Blueprint-only, not applied to damage (B-117).

### Q-162 — A weapon asks for more than one pillar: which gap sets its damage factor?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-162) · **Blocks:** — (B-162 ships with A)
**Question:** D-082 / Q-146c: under a weapon's requirement it gives less (the requirement-gap ladder, capped at 100%). A weapon can require Mind, Body and Spirit at once, so up to three gaps. How do they make one factor?
**Options:**
- **A** The worst pillar decides: the factor is the lowest of the three pillars' ladder values (each clamped to [floor, 1]).
- **B** Multiply them: each pillar you're short on cuts again (two pillars at gap +2: 0.78 x 0.78 = 0.61).
**Recommendation:** A. In Elden Ring, missing any of a weapon's stat requirements gives one flat attack penalty, not one per missed stat; being one point short on several stats isn't punished more than being short on one, which players found fair. B compounds quickly toward the floor. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B.
**Notes for Claude:** `FWorldStatRequirements::GetWeaponRequirementFactor` (`Min3`); the floor `WeaponRequirement::WEAPON_REQ_FACTOR_MIN` is 0.25 (`// TODO: tune`; the ladder's lowest rung is 0.32, so it doesn't bite today). Two readings built with the plan (`StatMathsRedesign.md` 2.9, "a separate damage factor on attacks and abilities"), for Crown to change if wanted: the factor scales the whole pre-defense damage of the attack or ability (the skill's base too, not only a weapon-only share, since this game has no separate weapon damage term), and it scales **damage only**: status buildup from the hit is unchanged.

### Q-220 — Weapon Power on a multi-hit skill: every hit, or once?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-02 (B-220 review) · **Blocks:** —
**Question:** B-220 adds the weapon part (Power + scaling, times the requirement factor) to each hit's damage, so a three-hit ability gets it three times; it also sits outside the charge band and the infusion boost. Keep that, or add it once per action?
**Options:**
- **A** (as built) every hit gets the weapon part; charge and infusion don't scale it.
- **B** once per action, split across the hits.
**Recommendation:** A. In Elden Ring and Expedition 33 a weapon's attack rating applies to every hit of a combo or multi-hit skill; skill designers balance hit count through the skill's own multiplier. Power defaults to 0, so nothing changes until Crown authors Power. Not lore.
**Answer:** **A**, by the reference-backed default (2026-11-02). Crown may pick B.
**Notes for Claude:** `ActionExecutor.cpp` `PreviewActionDamage` / `GetWeaponPart`. Under the requirement the cut now applies to the weapon part only, so with Power 0 being under a requirement costs nothing until Power is set (PIE B-220).

### Q-222 — Head-start points on a pillar already at the cap
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-02 (B-222 review) · **Blocks:** —
**Question:** With the run cap at 7, a character authored at 7 in a pillar gains nothing from head-start points put there. Should the head-start allocation refuse those points, or accept and clamp them?
**Options:**
- **A** (as built) accept and clamp: the live value stops at 7; the allocation is respec-able, so the player can move the points.
- **B** refuse the allocation that would pass the cap.
**Recommendation:** A for now, B when the head-start screen is built: the screen greys out a maxed pillar, as Hades' Mirror and Dead Cells' stat picks never offer a level past the cap. No head-start screen exists yet (only the console / save), so A loses nothing a player can see. Not lore.
**Answer:** **A**, by the reference-backed default (2026-11-02); the head-start screen greys out a pillar at the cap. Crown may change it.
**Notes for Claude:** `UCharacterDataComponent::SetHeadStartAllocation`; `Resources_Design.md` World Stats 6.

### Q-218 — Which single tuning values move into the tuning data now?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-218) · **Blocks:** — (B-218 ships with A)
**Question:** B-218 puts the ladders into curve tables and "single tuning values (caps, per-point bases, Broken Darkness rates)" into `UCombatTuningData`. The stat caps and per-point bases (`UNIVERSAL_STAT_CAP`, `RESISTANCE_PER_POINT`, `PCT_STAT_PER_POINT`, …) feed compile-time formulas (`STAT_DERIVE_DENOM` and the derived per-point values in `CombatConstants.h`) read in many places. Which single values move now?
**Options:**
- **A** Now: the infusion charge bands and the Broken Darkness strain values (one reader each). The stat caps and per-point bases stay C++ until B-042, where they become MMC inputs.
- **B** Now: everything, including the caps and per-point bases (turns the derived constants into runtime values across every stat reader).
**Recommendation:** A. The plan already lists structural values derived from the caps as staying in C++ (`StatMathsRedesign.md` §3). In GAS the caps belong in the MMCs that compute the sub-stats (Epic's GASDocumentation: MMCs read their coefficients from scalable floats), so B-042 moves them once, in their final shape. Doing B now would touch every stat reader twice. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B.
**Notes for Claude:** B-042: the MMCs read the caps and per-point bases from `UCombatTuningData` (add the fields then, defaults = the constants).

### Q-216 — A hit or a resistance buff left with the Generic element: which resistance is it?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-216) · **Blocks:** — (B-216 ships with A)
**Question:** Resistance is now one value per damage type (`EWoRDamageType`). `ESpellElement::Generic` means "inherit the caster's element" and is resolved at cast time, so a hit should never reach resistance as Generic. If one does (or a resistance buff is authored with Generic), which type is it? Before B-216 a Generic hit only matched Generic-keyed resistance buffs, and the class table and gear gave it 0.
**Options:**
- **A** Non-elemental, like `None`: it reads the non-elemental bucket (`Resist_NonElemental`), and a Generic-keyed buff counts there too.
- **B** Its own fourteenth resistance, kept only for Generic.
**Recommendation:** A. No outside game has this case; it follows this game's own rule that Generic is "inherit" and never a real element (`ESpellElement.h:28-31`), and it keeps one resistance per damage type. Nothing in the game sends a Generic hit to buildup today (every caller passes a resolved element), so no number changes. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B.
**Notes for Claude:** `WoRDamageType::ElementToDamageType`; `wor.CompareResistance` leaves Generic out because it differs from the old composition by design.

### Q-146 — The stat maths plan: approve it, and where do the tuning numbers live?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-146) · **Blocks:** — (B-218, B-219 ship with A)
**Question:** `docs/analysis/StatMathsRedesign.md` maps every stat-maths system to the GAS shape (attributes, modifiers, MMCs for stat-derived bases, one damage and one buildup execution) with the same numbers, in steps: tuning data (B-218), one damage core shared with the AI (B-219), then GAS stage 3 (B-042). Approve it, and where should the ladders and caps live (all C++ `constexpr` today)?
**Options:**
- **A** Approve; ladders as curve tables (`FScalableFloat`), single tuning values in one `UCombatTuningData` data asset, read through one accessor that falls back to the C++ value.
- **B** Approve; keep every number in C++ (`CombatConstants.h` etc.).
- **C** Change the plan (say what).
**Recommendation:** A. Curve tables and `FScalableFloat` are Epic's standard for values by level in GAS (GASDocumentation, attribute init and scalable floats), and Lyra keeps its tuning in data assets; designers tune without a rebuild. The C++ fallback means a missing asset can't change the game. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** curve interpolation must be constant (step), not linear; a spec checks every key. Broken Darkness stays custom (D-P01) but reads its rates from the same data.

### Q-146b — Ignore Defense as an amount (D-086): what does it ignore?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-146, D-086) · **Blocks:** — (B-042 ships with A)
**Question:** D-086 makes Ignore Defense an amount per skill ("ignores 30% of Defense"), like the deckbuilder's Ignore Defense N. There, N is **one budget**: it removes the hit's element Resistance first, then plain Defense with what's left; a hit with no element only reaches Defense (`wor-deckbuilder/docs/reference/04-effects.md`, `IgnoreDefense`). Here Defense and elemental resistance are both percentage reductions, so a shared budget doesn't translate directly. Which does the amount reduce?
**Options:**
- **A** Both (an adaptation of the deckbuilder's budget to percentages): the amount scales down the target's **positive** elemental resistance for that hit and its Defense (a 30% ignore keeps 70% of each); weaknesses (negative resistance) are untouched; a hit with no element only reaches Defense.
- **B** Defense only (D-086's example wording).
**Recommendation:** A, the closest percentage form of the deckbuilder's rule (it comes first where it has one): there, an ignore reaches the element's resistance as well as Defense. Path of Exile's penetration works the same way on resistances. Weaknesses stay, so ignoring never makes a hit weaker. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B.
**Notes for Claude:** today's all-or-nothing skills map to 100% (Defense only, as now; resistance didn't touch damage before B-064). The Defense half is built in the damage execution (B-042); the resistance half with B-064 (its row says so).

### Q-146c — Being over a weapon's requirement (D-082): a bonus, or capped at 100%?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-146, D-082 "to confirm") · **Blocks:** — (B-162 ships with A)
**Question:** D-082: under a weapon's requirement you don't get its full output (the ±5 requirement-gap ladder). Skills also get the ladder's bonus when you're over their requirement. Does the weapon?
**Options:**
- **A** The weapon caps at 100%: under the requirement the ladder's penalty applies, over it nothing extra.
- **B** The full ladder both ways, as skills do (up to ×1.40 at +5).
**Recommendation:** A. In Dark Souls and Elden Ring a weapon's requirement only removes a penalty; extra stats help through the weapon's scaling, not the requirement. Here the skill's own requirement and its per-skill stat scaling already reward being over (D-041), so B would pay the same stats twice. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may pick B.
**Notes for Claude:** B-162 builds it as a separate damage factor on attacks and abilities through the weapon (not ActionMods, which spreads a pillar percent to every sub-stat and has no floor), `clamp(ladder, WEAPON_REQ_FACTOR_MIN, 1)` (the floor a named constant, `// TODO: tune`). Broken Darkness strain keeps reading the weapon requirement as today.

### Q-145 — The resistance plan: approve it, and does physical resistance cut physical damage?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-145) · **Blocks:** — (B-216 ships with B)
**Question:** `docs/analysis/ResistanceRedesign.md` puts resistance in the standard GAS shape: a damage type beside the element (D-037), one resistance attribute per damage type fed by modifiers (class table, gear, buffs), and the damage and buildup calculations reading them, with every buildup number unchanged. One rule isn't settled: D-036 says per-element resistance scales elemental damage, but the class table and gear also carry Slash / Pierce / Impact. Does a physical subtype's resistance scale physical damage?
**Options:**
- **A** Approve the plan; physical subtype resistance scales physical damage the same way (1:1, capped ±50%), with Defense still applied after it. A Generic takes 15% less physical damage, a Resonator 15% more.
- **B** Approve the plan; physical damage is reduced by Defense only (subtype resistance stays buildup-only, as today).
- **C** Change the plan (say what).
**Recommendation:** B. D-005's notes already say to leave the physical columns out of damage if they double-count with Defense, and they do: resistance (up to 50%) then Defense (up to 85%) could reach about 92.5% reduction, the stacking toward immunity D-036 avoided. Path of Exile and Diablo 4 do the same split: elemental resistances per element, physical damage reduced by armour. B changes no balance. A (Elden Ring's per-subtype negation on top of armour) stays open for Crown. Not lore.
**Answer (Crown):** **B, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may pick A.
**Notes for Claude:** the plan keeps a `Resist_<subtype>` attribute either way (buildup reads it), so A later is one step in the damage execution.

### Q-145b — Does Ice resistance also resist Water?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-145, D-029) · **Blocks:** — (ships with A)
**Question:** Ice is a Water damage type (D-029, which took the deckbuilder's model). Confirming the reach for the plan: which resistance does each read, for damage and buildup?
**Options:**
- **A** The deckbuilder's rule (`wor-deckbuilder/docs/reference/02-enums.md`, "Ice — a damage type"): Ice resistance resists **Ice and Water**; Water resistance resists **Water only**.
- **B** Each reads only its own resistance.
**Recommendation:** A, the deckbuilder's rule (it comes first where it has one). It makes Ice resistance the stronger, rarer pick, matching Ice as "a heavier Water". Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may change it.
**Notes for Claude:** a Water hit reads `Resist_Water + Resist_Ice` (damage and buildup); an Ice hit reads `Resist_Ice`. Built in B-064a.

### Q-145c — Build the resistance seam now, or wait for GAS stage 3?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-145) · **Blocks:** — (ships with A)
**Question:** B-064 (damage resistance), B-080 (damage type) and B-064a (Ice) wait on this plan. GAS stage 3 (B-042) also waits on B-146. Build them on the new shape now, or after stage 3?
**Options:**
- **A** Now: B-216 adds the damage type, one per-type resistance query, the class table as a data asset and a mirrored resistance attribute set (no behaviour change); B-064 / B-080 / B-064a build on that query; stage 3 later swaps the query's inside to read the attributes.
- **B** Wait: build them inside B-042.
**Recommendation:** A. CLAUDE.md's "Incremental" rule (build new beside old, prove it, then switch), and it's how B-041 mirrored stats before stage 3 (`GASSystem.md`). Lyra and GASDocumentation set up attributes before effects use them. Waiting would hold three jobs behind the largest one. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27). Crown may change it.
**Notes for Claude:** B-216's proof is "every buildup number identical" (`wor.CompareResistance`, `wor.CompareStats`, a spec).

### Q-144 — V's clothing: painted on, bought, or custom-made
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-144) · **Blocks:** — (ships with A, then B)
**Question:** V's black suit, gold tie, elite look and the hub NPCs' role outfits need clothing on the UE5 Manny/Quinn skeleton (`docs/analysis/MobClothing.md`). Paint it in V's material, buy a rigged pack, or have one made?
**Options:**
- **A then B** Paint the suit, tie and element trims as masks in B-143's one V master material, with the tie as a small attached mesh (free, ships with B-143). Then add one bought suit pack rigged to the UE5 skeleton (Fab Standard License, about $20–40) as a Leader Pose child for a real suit silhouette. Elite V and the hub roles add one piece each (a coat, an apron) and socketed props.
- **B only** Buy a pack first; V waits on the purchase. (C, single pieces from a collection, is B in smaller parts; E, a retargeted character pack, is a parts source only.)
- **D** A custom suit (Marvelous Designer or a commission), weight-transferred to Manny in-engine; matches the turnaround sheet exactly, highest cost.
**Recommendation:** A then B. Destiny's majors (the stronger version of a common enemy, read at a glance; [Destinypedia](https://destinypedia.com/Major)) and Expedition 33's Chromatic Nevrons (recoloured, stronger versions of normal enemies; [guide](https://www.next-stage.fr/2025/06/guide-clair-obscur-expedition-33-comment-battre-boss-bourgeon-chromatique.html)) give tough variants from a shared model: that is D-069's one-body rule with an elite add-on. Monster Hunter's subspecies (a new colour and element on one model; [GameSpot](https://gamespot.com/articles/monster-hunter-rise-sunbreak-new-monsters-guide/1100-6505092/)) show element recolours are accepted when the colour means something. Not lore.
**Answer (Crown):** **A then B, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Which pack to buy (and any later commission, D) is Crown's: Claude doesn't buy. **Pinned by Crown (2026-10-27):** the pick waits for a character design session; picks go in `Design/CharacterDesigns/`.
**Notes for Claude:** A is built in B-143 (CC+UE): suit/tie/trim masks in the master material, element instances, tie mesh. B needs Crown's purchase first: only UE5-skeleton listings (some project content is UE4 mannequin), and confirm the pack's bone names match `SK_Manny_HTS` before buying (Leader Pose matches by name). B-143's material also needs a body opacity mask so the body doesn't poke through bought clothing. Hub props attach to hand sockets (B-195's outfit/prop slot).

### Q-203 — The item inventory: what one item type is, and how big a stack is
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-203, D-097) · **Blocks:** — (ships with A)
**Question:** D-097 gives the party an inventory of item slots (one item type per slot, stacked to the item's max) and unlimited storage. Building it needs: what one "item type" is, each item's stack size, whether the old per-tier crystal cap still applies, and who shares the slots.
**Options:**
- **A** One item type = **crystal type and tier** (Garnet F and Garnet E take two slots). Every stack holds up to **10** for now (`ITEM_STACK_MAX`, one value until items carry their own). The slots **replace** the old cap of 20 per tier for the party (the loadout's own tier caps, Q-155, still apply in a fight). The **whole party shares** one set of slots and one storage (D-020); a character's starting items go in once; a trial recruit brings none (Q-076). Found items, a merge's change and dropped crystals fill the slots and overflow to storage, so nothing is refused for space. A fight's auto-equip takes from the slots, and what the fight doesn't use goes back after it. Moving items between slots and storage is the placeholder `wor.UI.ItemStorage` until rest spots (B-187) and the hub screen.
- **B** One item type = crystal type only (all tiers in one slot; fewer slots used, but a slot then mixes tiers).
- **C** Keep the per-tier cap as well as the slots (two limits on one inventory).
**Recommendation:** A. Monster Hunter's item pouch, which D-097 follows, gives each distinct item its own slot and stack limit; a potion and a mega potion are two slots. Resident Evil 4's attaché case and Diablo II's belt make the same trade: a small carried space and a big stash at home. One limit (slots) is easier to read than two. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it, e.g. the stack size per item.
**Notes for Claude:** applied (feature/B-203-item-inventory-storage). Still to come: auto-refill at rest spots (D-097, with B-187); buying more slots with Prisms (D-097 growth, a hub vendor job); found gear in a run's gear list. An authored loadout's item slots still start with their authored crystals each spawn (free crystals, as before; only crystals taken from the carried items go back after a fight). Known limit: crystals auto-equipped for a fight that never ends (the level closes mid-fight) are not given back.

### Q-208 — Resuming a saved run: where the player lands, and what comes back
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-208, Q-090 = A) · **Blocks:** — (ships with A)
**Question:** Q-090 resumes a quit run at the last fight's exit. Three details: where in the trial the player stands, whether the run's Gold comes back (B-178 keeps Gold in memory only, never banked), and what happens to a save loaded somewhere other than the game's start.
**Options:**
- **A** The save written at each fight's exit holds the run: the trial, seed, gate choice, beaten encounters, found features, run memories, the party's HP/EP, crystal wear and absorption, and the run's Gold (with the run, not the wallet; still lost when the run ends). Loading it at the game's start (the hub) reopens the trial level without a fresh start: the map comes back as it was (beaten fights gone, found chests open) and the player stands at the trial's start point, as after any fight. A trial's exit writes "no run". Loaded in any other level (a PIE test map), the run is not resumed and is dropped at the next save, with a warning. The memory journal is not part of it.
- **B** Drop the run's Gold on a resume (Gold strictly never written).
- **C** Save the player's position too (needs a position snapshot every save point; fights already return to the start point).
**Recommendation:** A. Slay the Spire's save-and-quit keeps the floor, the deck and the gold, and Hades resumes the chamber with its obols; losing the run's money on a quit would feel like a penalty for closing the game. Landing at the start point matches how the game already returns from every fight. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** the shutdown save also captures the run, so a quit keeps chests opened after the last fight, and a quit mid-fight keeps the vitals from before that fight. Applied (feature/B-208-save-trial-run): `FSavedRun`, `FSavedCarriedGear`, `FSavedPartyMember::CarriedGear` / `CarriedAbsorption`, save version 2 (version-1 saves load with no run). `UTrialRunSubsystem::RestoreRun` / `ResumeRun`; `USaveSubsystem::CaptureRun` / `RestoreRun`.

### Q-171 — A gear change's drops: how much is dropped, and during a fight?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-171, D-081 = A) · **Blocks:** — (ships with A)
**Question:** D-081 drops the parts a gear change breaks. A loadout can also hold problems the change didn't cause (an unlearned innate spell, a duplicate item slot), and a socket can in principle change mid-fight. Does the change drop those too, and does it drop during a fight?
**Options:**
- **A** Drop only what a socket can break: the weapon's or ring's spells, the weapon's abilities, and the evolution / ring / ability overflows, in every loadout holding that gear, at once, with a message. Other problems wait for the pre-fight clean (`ClearInvalidSlots`), as today. During a fight nothing is dropped; the pre-fight clean handles it before the next one.
- **B** Clean the whole loadout on any gear change (drops things the player didn't touch, with no obvious cause).
- **C** Refuse socket changes during a fight (no path makes one today; a later choice if one appears).
**Recommendation:** A. Path of Exile and Diablo II drop a gem's skill the moment it leaves the socket, and only that skill, which players read as cause and effect; Final Fantasy VII's materia does the same. Leaving the fight's loadout alone mid-battle follows Persona and Fire Emblem, where equipment is settled outside the fight. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applied (feature/B-171-gear-change-drops): `UInventoryComponent::OnGearSocketChanged`, `ULoadoutComponent::HandleGearSocketChanged`, `DropInvalidParts(Index, OnlySlotTypes)`. The message is today's `Removed: <rule reason>` (reason text still a built string, D-061 TODO).

### Q-085 — Owned gear and loadouts: which copy is the truth, and when they sync
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-085) · **Blocks:** — (ships with A)
**Question:** A loadout holds its own copy of each weapon, ring and primary evolution. Combat wear lands on the active loadout's copy; a level-up, an attached crystal or a dismantle lands on the owned gear. Neither reaches the other, so the same sword can be worn in one place and fresh in another. Which is the truth, and when do they meet?
**Options:**
- **A** The **owned gear is the truth**. Each loadout slot points at an owned piece by its ID (weapons and rings by `PersistentID`, the primary evolution by its `InstanceID`) and keeps a copy only as a cache. An owned change (level-up, downgrade, a crystal / evolution / fusion attached or removed) refreshes every loadout holding that piece at once; a dismantled piece leaves every loadout. **During a fight the active loadout leads** (wear, breaks and repairs land there as today) and is written back to the owned gear when the fight ends, when the active loadout is switched, and when a trial run's carried state is applied. A loadout slot whose authored ID matches nothing owned is linked to an owned piece of the same gear. What a loadout picks (a Resonator ring slot's spells, a weapon's assigned abilities) stays the loadout's own. Carried gear between a run's fights (B-115) stays as it is.
- **B** Remove the copies: every slot reads the owned entry each time (about a hundred call sites; a larger, riskier change for the same result).
- **C** Keep copies and sync only at fight start (a level-up in the hub still shows the old tier in the gear screen until a fight).
**Recommendation:** A. Diablo, Path of Exile and Final Fantasy XIV's gear sets are references to items in the inventory, never copies: upgrading or breaking an item shows in every set that uses it, which players expect (FFXIV's gear-set "item not found" handling is the familiar case of a set losing a piece). Writing combat state back at the fight's end follows Darkest Dungeon's and Fire Emblem's durability, which is settled per battle. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** owned changes are made out of a fight (the gear screen, the merchant, the hub); a mid-fight owned change to a piece would win and drop that piece's wear from the fight so far (no path does this today). One evolution, one slot: a second loadout naming an evolution already linked keeps its own copy, with a warning. Dismantling an evolution also takes it off any weapon or ring holding it. Applied (refactor/B-085-owned-gear-truth): `UInventoryComponent::LinkLoadoutsToOwned`, `RefreshLoadoutsFromOwned`, `RefreshEvolutionInLoadouts`, `WriteLoadoutToOwned`, `GetOwnedGearSyncString`.

### Q-212 — Mid-fight reactions and boss triggers: when they fire and what a mid-fight change does
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-212, Q-191 changed by Crown) · **Blocks:** — (ships with A)
**Question:** Reactions and boss triggers can now fire mid-fight, at a turn start, a hit, an HP threshold for either side or a boss phase change, still once per fight each. How is the moment authored, whose turn / hit / HP counts, and what does a mid-fight weaken or strengthen do to the boss's HP?
**Options:**
- **A** Each reaction and boss trigger gets **When**: a moment (**Fight start** (the default, as today), **Turn start**, **Hit** (deals damage), **Damage taken**, **HP below %**, **HP above %**, **Boss phase**) and a side (**Ours** / **Theirs**). For a reaction, Ours is the wearer and Theirs the faced character; for a boss trigger, Ours is any party member and Theirs the boss. Who matches (the worn items, the party, the gear) is still decided at fight start; only the firing waits. An HP threshold fires when it is **crossed** (true now, false before), never at the start. Boss phase fires when the boss (or, for a reaction, the faced character) reaches any phase. A mid-fight weaken or strengthen keeps the boss's **share of HP** (a boss at 60% stays at 60% of its new max); every step this fight adds to one net change, still capped at 3. Skip / add phase stay at most once per boss per fight.
- **B** Reuse every effect-system trigger (crit, dodge, status applied...) as a moment (many never reach the battle).
- **C** A mid-fight change refills the boss's HP (a free heal for the boss, or a free kill when weakened).
**Recommendation:** A. Final Fantasy XIV and Monster Hunter bosses change at HP thresholds and phase changes ("at 50% it enrages"), which players read as the fight's rhythm; Persona and Fire Emblem's mid-battle lines fire once when a set moment happens. Keeping the HP share follows how Elden Ring's and FFXIV's boss transitions preserve progress, so a change never undoes the player's damage. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** a per-fight `UFightTriggers` owned by `ABattleGameMode` (D-064) holds the waiting triggers and listens to the turn manager, the action executor's damage and the combatants' HP changes, and the bosses' phase delegates. Applied (feature/B-212-mid-fight-triggers): `Reaction/FightMoment.h`, `Reaction/FightTriggers.h`, `BossTriggers::ApplyResults` / `FBossFightState`, `ReactionTriggers::ApplyBossSteps(..., bBeforeFight)`. Details settled with A: nothing fires on a killing blow or for a downed wearer, faced character or boss (it keeps waiting); a mid-fight reaction unlocks its memory only when it fires; a boss phase is always the boss's (or the faced character's), whatever the side.

### Q-209e — Equip conditions relative to requirements: how "above" and "under" are measured
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-209, D-100 "Equip conditions", clarified by Crown) · **Blocks:** — (ships with A)
**Question:** Crown clarified that an equip condition can ask for a character equipping a skill, spell, ring, weapon or evolution **while meeting its requirements, above them by some amount, or under them**. How is "above by N" / "under by N" measured across the three pillars (Mind, Body, Spirit), and what of things with no requirements?
**Options:**
- **A** Each gear or skill condition gets **Requirement Fit** (Any / Met / Above / Under) and **Requirement Margin** N, measured on the wearer's world levels against the item's or skill's `Requirements` (the same numbers as the D-082 / CL-39 requirement gap). **Met**: every pillar meets it. **Above by N**: met, and every pillar the item asks for is at least N over (N 0 = met). **Under by N**: some pillar is at least N short (N 0 counts as 1). Something with no requirements (evolutions have none) is always **Met**, never above or under. A level-up with an unknown wearer can't satisfy a fit other than Any.
- **B** Sum the three pillars' gaps (one number; hides which pillar is short).
- **C** Use the gap's damage multiplier as the threshold (hard to author).
**Recommendation:** A. Dark Souls and Elden Ring judge requirements per stat (one short stat is "under", shown in red), which players read at a glance; measuring the same way keeps the hidden condition consistent with the requirement gap players already feel in damage (D-082). "Under" quests follow Elden Ring's and Dark Souls' low-level challenge runs, which players celebrate. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** applies to GearEquipped, EvolutionEquipped and SkillSlotted. Crown's clarification is about **equipping**; the **used** kinds from Q-209d (skill used, Breakthrough, finishing blow) stay as extra kinds (Crown, B-213). Applied (feature/B-209-requirement-fit): `EMemoryRequirementFit`, `FMemoryCondition::RequirementFit` / `RequirementMargin`, `MemoryConditions::FitsRequirements`. It reads the character asset's world levels, as the D-082 gap does today; a pillar raised during the run doesn't count yet (TODO: both move to the live stats, `UCharacterDataComponent::GetWorldStat`).

### Q-209d — Memory conditions on gear and skills: equipped, levelled, used
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-209, D-100 "gear and skills can trigger them") · **Blocks:** — (ships with A)
**Question:** Crown added gear and skills as memory triggers: evolutions, weapons and skills equipped or slotted, their upgrade level, and **used** (a skill cast, an evolution's Breakthrough, a finishing blow with a certain weapon). Which condition kinds, and when does "used" count?
**Options:**
- **A** Five new kinds, appended: **EvolutionEquipped** (the evolution in the primary slot, at least UpgradeLevel tiers above its authored tier; an evolution level-up counts it as equipped), **SkillSlotted** (the skill is in the wearer's loadout: attacks, abilities, spells), **SkillUsed** (the skill was used in the fight just won), **BreakthroughUsed** (a Breakthrough spell was cast from that evolution in the fight just won), **FinishingBlow** (a kill in the fight just won by whoever held that weapon). Each takes an optional Character (empty: anyone). Weapons and rings keep GearEquipped. "Used" is recorded per fight on the battle (D-064) from the action executor's start and kill events, and checked at the fight-won event, so a fight lost or fled counts nothing.
- **B** One generic "Used" kind with a target object (harder to author, harder to read in `wor.Memory.Print`).
- **C** Count use across the whole run (needs a saved tally; no event to check it at).
**Recommendation:** A. Destiny 2's exotic catalysts and weapon quests (kills with a given weapon) and Monster Hunter's weapon-specific requests unlock by using the thing itself, and players like them because they reward playing with the gear, not grinding a counter; checking at the fight's win follows Bloodborne's and Elden Ring's questline flags, which are set at an event, never by a menu. One kind per thing keeps each condition readable. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** usage lives on `ABattleGameMode` for one fight; `MemoryConditions::RecordAction` / `RecordKill` fill it so specs can drive it without a fight. Applied (feature/B-209-gear-skill-conditions): the five kinds in `Memory/MemoryData.h`; `FMemoryFightUsage` on `FMemoryEventMember`; `ABattleGameMode::FightUsage` / `WatchFightUsage`; `EconomyService::LevelUpEvolution` is an upgrade event. A deferred spell counts as used once armed (committing it is the use), even if the fight ends before it fires; a finishing blow counts only on an enemy; kills from damage over time don't reach `OnTargetKilled`, so they aren't finishing blows (TODO); an evolution level-up counts as equipped even when not slotted (as A says).

### Q-209c — Memory alternative routes and rewards: data and placeholder grants
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-209, D-100 rewards and alternative routes) · **Blocks:** — (ships with A)
**Question:** Crown added two things to memories: several condition sets (any one opens it) and rewards (a unique item, a skill, a title or a curse). How are they authored, and what does a reward do before titles, curses and the item grant path exist?
**Options:**
- **A** `UMemoryData::UnlockConditions` stays the first set; `AlternativeConditionSets` adds more (each a list, all within it needed). A memory opens when any non-empty set fully holds; with no non-empty set, only a source naming it opens it (as before). `Rewards` is a list of `FMemoryReward` (kind Item / Skill / Title / Curse, with the item, skill or id). For now every reward is **logged** when its memory unlocks (`[MemoryUnlock] reward: ...`), with a `// TODO` per kind: the item goes to the party's inventory once out-of-fight gear is reachable (B-085), skills once learning from rewards exists, titles and curses once they are systems. `wor.Memory.Print` lists both.
- **B** Replace `UnlockConditions` with a list of sets (breaks memories already authored with conditions).
- **C** Grant the item now into the leader's inventory.
**Recommendation:** A. Shangri-La Frontier's Unique Scenarios and Destiny 2's exotic quests open by more than one route and hand out unique, sidegrade rewards, which players praise for rewarding curiosity without power creep. Keeping the first set where it is leaves anything already authored working. Logging until the grant systems exist follows the dialogue / quest placeholders already in the game. Not lore (which rewards is Crown's).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** grants go in `MemoryUnlock::Unlock`, the single unlock path, so every source gives the rewards once. Applied (feature/B-209-condition-sets-rewards): `FMemoryConditionSet`, `UMemoryData::AlternativeConditionSets` / `GetConditionSets` / `HasConditions`, `FMemoryReward` / `Rewards`; `MemoryConditions::AreMet` any route; rewards logged in `MemoryUnlock::Unlock`.

### Q-211 — Boss triggers: conditions, results and how they add up
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-211, D-100 part 1) · **Blocks:** — (B-211 ships with A)
**Question:** D-100 part 1 gives each boss / mini-boss its own "if these conditions, then this" rules, using only what's true in the fight. Which conditions and results exist now, when are they checked, and how do several add up?
**Options:**
- **A** `UBossData::Triggers`: each trigger has conditions, all needed: **Party member** (a character in the party), **Gear worn** (an item worn, by a given character or anyone, at least N tiers above its authored tier), **Hidden** (never met for now, TODO). Its results are any of **weaken**, **strengthen**, **skip a phase**, **add a phase** and a **dialogue line** (an id, logged until the dialogue system, B-194). Checked once at fight start, after the boss's phases are set up. Weaken / strengthen from every fired trigger add up to one net change (−1 / +1 step each, the same 15% max HP and damage step and ±3 cap memories used). Skip a phase and add a phase each happen at most once per boss per fight, however many triggers ask (no doubled last stand, no boss stripped of every phase; Hades' Pact of Punishment likewise offers each modifier once). Memories no longer change bosses: the fight-start hook stops reading run memories; `UMemoryData::BossModifiers` stays, marked obsolete, until Crown's PIE.
- **B** Each trigger authors its own percentage instead of steps.
- **C** Re-check triggers during the fight (a swap of gear mid-fight).
**Recommendation:** A. Elden Ring's Rykard (the Serpent-Hunter makes the fight winnable) and Sekiro's Divine Confetti show the right gear changing a boss fight, and players remember those moments; Hades' bosses greet you with lines about the weapon aspect you bring, widely praised. Steps keep triggers comparable and capped so stacking can't trivialise a boss; checking once at the start matches reaction triggers (B-191) and fixed-loadout fights. Not lore (which bosses react to what is Crown's).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** conditions reuse the memory condition check (`MemoryConditions::IsMet` on a fight-start event), with only the fight-true kinds exposed (D-100: not memory-based). Applied (feature/B-211-boss-triggers): `UBossData::Triggers` (`FBossTrigger`), `Combat/Boss/BossTriggers.h`, `ReactionTriggers::ApplyBossSteps` (shared with the obsolete memory path), `ABattleGameMode` fight start.

### Q-209b — Memories by conditions: how the conditions are checked
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-209, D-100 restructured) · **Blocks:** — (B-209 ships with A)
**Question:** D-100 part 2 gives each memory a list of unlock conditions, all needed, checked on events. Which condition types exist now, what does each event know, and what does a source do when its memory's conditions aren't met?
**Options:**
- **A** A memory's `UnlockConditions` is a list of typed conditions: **Character** (in the party), **Gear equipped** (an item worn, by a given character or anyone, at least N tiers above its authored tier), **Location** (an id: the trial, or the fragment / spot where it happens), **Enemy beaten** (in that fight), **No damage taken** (the fight was won with no party member below their HP at its start), **Prior memory** (already in the journal; this is how memories chain), **Hidden** (never met for now, TODO). The events are a fragment pickup, reaching a map spot, a gear upgrade (the levelled item counts as equipped) and a fight won (a beaten boss is that event's source). Each event checks every memory that has conditions, plus the memory the source itself names (which needs its own conditions, and none means always). A memory earned in an event can satisfy the next one's Prior memory in the same event. A fragment or spot whose memory isn't unlocked stays where it is (come back with the right party); pressing at a fragment shows "Nothing happens." Out of a fight, an event knows the party's characters but not their worn gear (loadouts live on combat pawns until B-085), so gear conditions are met there only by the upgraded item.
- **B** One condition struct with every field (all set ones must hold), no kinds.
- **C** Conditions only on the source (the fragment, the boss), not on the memory.
**Recommendation:** A. Shangri-La Frontier's Unique Scenarios (Crown's model) start from hidden mixes of who you are, where you go and how you fought; Hollow Knight and Elden Ring NPC questlines chain one discovery to the next, and players praise working them out. A typed list is the boss-phase condition model already in use (D-098, `FBossPhaseCondition`), so it reads the same in the editor. Not lore (which memories and conditions to author is Crown's).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** building on B-209's first pass (in dev): `MemoryUnlock::Unlock` stays the single grant (journal once, B-210). The old per-source fields (`MemoryOnDefeat`, `UnlockMemory`, fragment / spot `Memory`, `BoundMemories`) stay as the memory the source names, until Crown's PIE; B-211 moves boss changes off memories. Applied (feature/B-209-memory-conditions): `Memory/MemoryConditions.h` (`FMemoryEvent`, `CheckEvent`, `wor.Memory.Conditions`), `FMemoryCondition` / `UMemoryData::UnlockConditions`, `EMemorySource::FightWon`; events in `AMemoryFragment::Interact`, `AMemorySpot::Reach`, `UEconomyService::LevelUpWeapon` / `LevelUpRing`, `ABattleGameMode::CheckFightWonMemories`. The Backlog's "entering a trigger volume" is `AMemorySpot`, and "per character" is the Character condition (one memory per character). Still outside the conditions until Crown's PIE: reactions' `UnlockMemory` and `BoundMemories` (B-209's first pass) unlock without checking the memory's own conditions. Each event loads every memory asset (TODO: cache).

### Q-209 — How the new memory sources behave
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-209) · **Blocks:** — (B-209 shipped with A)
**Question:** D-100 adds four memory sources: bosses, reactions, map spots and bound gear. When does each one unlock, and how often?
**Options:**
- **A** (built):
  - **Bosses and mini-bosses:** the boss data (`UBossData`) names an optional memory; **winning** the fight unlocks it. A mini-boss drops one only if it has boss data, which it already needs for its phases.
  - **Reactions:** a reaction can name a memory; it unlocks when the reaction fires at the start of the fight, and **counts in that same fight** (a memory that weakens this boss weakens it now).
  - **Map spots:** an unseen spot; **walking into it** unlocks the memory at once, with the line "A memory surfaces." (no key, no hint; the interact key in it works too). Once per run.
  - **Bound gear** (D-100 as Crown answered it): each memory on a bound item names an **upgrade level** (tiers above the item's authored tier) and/or **trigger conditions**: its owner wearing it, and/or facing a certain character (hidden conditions: TODO). It needs every one set. A memory with only an upgrade level unlocks when the item is levelled that far (in the shop); one with a trigger is checked when the item is worn into a fight, using the owned item's level. One with nothing set unlocks the first time it's levelled or worn into a fight.
  - Every source puts the memory in the run and the journal. The journal keeps it for good, with the **first** source it came from. Since B-210 (Q-190 changed by Crown), no source grants a memory the journal already has.
- **B** map spots need the interact key and show a hint.
**Recommendation:** A. Hollow Knight's and Dark Souls' lore spots trigger when you walk into them, so finding them by exploring is the reward; a boss memory on the win matches how Hades gives story beats after a boss. Bound gear follows Crown's D-100 answer (NieR: Automata's weapon stories). Not lore (which memory and what it says stays Crown's).
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above); bound gear is Crown's D-100 answer.
**Notes for Claude:** applied (feature/B-209-memory-sources): `Memory/MemoryUnlock.h`, `Memory/MemorySpot.h`, `FBoundMemory` (`Equipment/EquipmentDataBase.h`), `ABattleGameMode` (fight start, Victory), `UEconomyService::LevelUpWeapon` / `LevelUpRing`. A fight reads the owned gear's level by its id, since loadouts hold copies until B-085.

### Q-093 — Which keys do Defend and infusion use, and how do they behave?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-093) · **Blocks:** — (B-093 shipped with A)
**Question:** B-093 adds keys for Defend, the infusion source and the infusion level next to the command menu. Which keys, when do they work, and does infusion cycle or charge?
**Options:**
- **A** (built):
  - **Keys** (fixed for now, D-063): Defend **G** / gamepad **Y**; infusion source **R** / **LB**; infusion level **T** / **RB**. Each has its own action name (`IA_Combat_MenuDefend`, `IA_Combat_MenuInfusionSource`, `IA_Combat_MenuInfusionLevel`) so rebinding can come later.
  - **Same as the buttons:** a key presses the menu's own button, so it follows the button's rules. Defend works on your turn from the main menu **and from a submenu** (a shortcut out of it). The infusion keys work in the target picker when it offers them (not for items, a stunned actor or an immune action). While a target is being picked, Defend does nothing; on the Allies / Enemies step, no key does anything.
  - **Infusion cycles**, like the menu's button (level 0, 1, 2, 0). Hold-to-charge is not used (its dead `InfusionChargeManager` is set for removal, B-034).
  - **Defense keys win too:** the menu keys don't consume the press, so if a real-time Guard or Dodge key shares one of these keys, it still works on an enemy's turn.
- **B** no Defend from a submenu (the button isn't shown there).
- **C** hold-to-charge infusion on the key.
**Recommendation:** A. Divinity: Original Sin 2 and Baldur's Gate 3 give every action-bar command a key that does exactly what clicking it does, which is how players expect a menu shortcut to behave; letting Defend skip out of a submenu saves a Back press. Cycling keeps one behaviour for the button and the key. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Change any key you like.
**Notes for Claude:** applied (feature/B-093-menu-keys): `UCombatCommandMenuSubsystem::PressMenuKey`, `ACombatPlayerController::BuildMenuKeys`. The editor-authored defense context's keys can't be read here: PIE check 6 looks for a clash.

### Q-178 — How a run's paid repair works
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-178) · **Blocks:** — (B-178 shipped with A)
**Question:** D-093 says repair in a run costs Gold scaled by tier, at rest spots and vendors. How is it priced and bought?
**Options:**
- **A** (built):
  - **Price:** each worn item costs its tier's price (F 5, E 10, D 15, C 25, B 40, A 60, S 90 Gold, `GearRepair::GOLD_BY_TIER`, TODO tune) times the share of durability it is missing, rounded up. A scratch costs at least 1. A fusion is priced at the higher tier of its two halves.
  - **What:** one repair brings the whole party's worn gems, fusions (with a gem half) and evolutions to full, broken evolutions included. Augment stones and unbreakable evolutions never wear and cost nothing.
  - **Paying:** all or nothing. With too little Gold nothing is paid or repaired.
  - **Gold:** the run's Gold now carries across level changes (it used to reset on each one), and is cleared when a run starts and ends. It is never saved.
  - **Where:** rest spots and vendors don't exist yet, so the placeholder party screen (`wor.UI.PartyControl`) offers the repair anywhere. The real rest-spot and vendor screens call the same `GearRepair::RepairParty`.
- **B** a flat price per item, whatever its wear.
- **C** repair item by item.
**Recommendation:** A. Diablo's blacksmith charges by item level and missing durability, and players read it as fair: small wear is cheap. One button for the whole party matches Darkest Dungeon's and Diablo's "repair all", which players use far more than single repairs. Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above).
**Notes for Claude:** applied (feature/B-178-run-repair): `Equipment/Durability/GearRepair.h`, `USaveSubsystem::ClearRunGold`. Vendor and rest-spot screens: with the run map (D-047).

### Q-090 — Quitting mid-trial: resume the run, or abandon it?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-090) · **Blocks:** — (B-090 shipped with A now, B-208 for the rest)
**Question:** The save keystone saves the party, the banked wallet and the pool. The run itself (trial, beaten encounters, seed, carried HP, crystal wear) is not saved. What happens when the player quits mid-trial?
**Options:**
- **A** resume the run where it was left (at the last fight's exit), like Slay the Spire and Hades. Until that save exists, quitting abandons the run: the save writes no carried HP/EP, and a reload starts in the hub at full health.
- **B** quitting always abandons the run.
**Recommendation:** A. Slay the Spire (save and quit, resume the floor) and Hades (resume the chamber) both keep a run across a quit, and players expect it of a run-based game; losing a run to closing the game reads as a bug. Building it is its own job (B-208); B-090 does the abandon half safely now, so no damaged HP is carried into the hub.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). B-208 builds the run save.
**Notes for Claude:** applied (feature/B-090-save-keystone): `USaveSubsystem::CaptureParty(Party, false)`. `docs/Architecture/SaveSystem.md`.

### Q-045 — How this game's triggers, conditions and effects read as text
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-045) · **Blocks:** — (B-045 shipped with A)
**Question:** D-031 takes the deckbuilder's nested text. This game's effect data differs: its triggers and HP/Energy checks sit in one list joined by AND/OR, it has its own effect kinds (immunities, row moves, buildup, reflect...), and its skills have no card opener. How do those read?
**Options:**
- **A** (built), read exactly as the game evaluates them (all AND entries, and one of the OR entries):
  - Headings: your own event named ("On Hit"), another side's as a sentence ("When a Team Member takes damage"). Every AND event, then the either-or set: "On Critical Hit and either On Hit or On Dodge". A lone OR entry must hold, so it reads "and". An either-or set mixing an event and an HP/Energy check is one heading: "On Hit or while your HP is below 30%".
  - Each AND HP/Energy check is its own "While ..." level; all OR checks share one level ("While your HP is below 30% or your Energy is below 20%"). Thresholds print as percents.
  - An untriggered effect sits under **Passive** on gear and **Activate** on a skill (the deckbuilder's active-block word); Activate comes first and Passive last, as in the deckbuilder.
  - The deckbuilder's verbs where one exists (gain / lose / give, deal / take damage, heal, negate, reflect, drain); plain verbs for the rest ("become immune to Fire for 2 turns", "push an Enemy back one row", "add 10 Fire buildup to an Enemy").
  - What the effect really does: Skip Turn reads "delay an Enemy's next turn" (Wind's break pushes it back, D-014); Extra Action reads "take an extra turn" (one per use); a positive Energy Cost change reads "your Refractions and Abilities cost 20% less" (the cost change applies to both) and lights as a buff (the type's debuff classification is left as is). Gear that applies Skip Turn directly doesn't delay a turn yet; only Wind's break does. Flagged as a TODO in `docs/Architecture/EffectText.md`.
  - Stats keep this game's stat names ("Spell Damage", not the deckbuilder's "Refraction Damage"); spells are "Refractions" in sentences ("When you cast a Refraction"), as the deckbuilder names them; a Generic element reads "Elemental" (it takes the caster's element); a Double target reads "2 Enemies".
- **B** write a custom sentence per item.
**Recommendation:** A. Generated text that cannot drift is D-031's point; Slay the Spire and Hearthstone template every card from its data the same way, and players read the shared verbs at a glance. Mirroring the AND/OR evaluation keeps the text truthful. Not lore. New player-facing words in it ("Team Member", "the attacked Enemy", "Passive", "Activate") are the deckbuilder's.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change any word: they are `LOCTEXT` entries in `Private/Skills/Effects/EffectText.cpp`.
**Notes for Claude:** applied (feature/B-045-effect-text). `docs/Architecture/EffectText.md`.

### Q-042 — Build GAS stage 3 now, or after the B-145 / B-146 plans?
**Status:** ANSWERED · **Raised:** 2026-10-27 (B-042) · **Blocks:** B-042 (until B-145 and B-146 are approved)
**Question:** B-042 (GAS stage 3: effects on GameplayEffects, the getters reading attributes) became pickable when B-134 landed. B-145 (resistance) and B-146 (all stat maths) are plan jobs whose results are to be folded into B-041 to B-043: one Execution Calculation for damage and buildup, every bonus a modifier, constants in data tables. Build stage 3 first, or wait for those plans?
**Context:** `docs/Design/GASMigration.md` stage 3 has six steps and touches the whole combat core (its Risks section asks for a feature freeze). B-145 and B-146 say "no code until Crown approves", and they decide how the GameplayEffects and the damage calculation that B-042 builds are shaped.
**Options:**
- **A** write the B-145 / B-146 plans first; B-042 waits until Crown approves them, then builds the agreed shape once.
- **B** build B-042 now to the current GASMigration plan; B-145 / B-146 later rework it.
**Recommendation:** A. Plan the data model before the large port: Epic's Lyra and the GASDocumentation community guide both settle the attribute sets, the modifiers and the one damage Execution Calculation before moving effects onto GameplayEffects, because reshaping effects after they are ported is the costly part. B would build stage 3 twice. It also keeps the feature freeze short (one pass through the combat core). Not lore.
**Answer (Crown):** **A, approved by the reference-backed default** (2026-10-27; Claude's recommendation, reference above). Crown may change it.
**Notes for Claude:** B-042 is `BLOCKED (B-145, B-146; Q-042)`. Unblock it when Crown approves both plans; the plan docs list what changes in B-042.

### Q-042b — How do stat buffs sit on GAS before the stat MMCs exist?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042b) · **Blocks:** —
**Question:** B-042b builds the first family GameplayEffects. A stat buff could modify its attribute directly, or carry its value for a reader to sum. Which, before B-042e builds the stat MMCs?
**Context:** today every stat buff is a percent that `GetTotalStatModifier` sums per type and the getters apply in groups (cap, then gear, stones, buffs; `StatMathsRedesign.md` §2.1). GAS modifiers can't express that grouping, and the plan has the buffs feed one MMC-backed modifier per stat. The attributes are still mirrored from the getters (Q-041) until B-042c.
**Options:**
- **A** one `UWoRGE_StatModifier` class that modifies no attribute: the effect type rides in the effect context, the value in `SetByCaller.Magnitude`, and `FWoREffectSpecBuilder::SumMagnitude` adds them up exactly like `GetTotalStatModifier`. B-042e's MMC reads that sum. (As built.)
- **B** a class per stat that modifies the attribute directly (MultiplyAdditive).
**Recommendation:** A. It keeps one source of truth for the grouping maths, is provably equal to today's sum (spec `WoR.GAS.EffectBuilder`), and is the pattern GASDocumentation describes for values that need custom aggregation (an MMC reading tagged effects) rather than plain modifiers. B would apply buffs with GAS's own grouping, which differs from ours.
**Notes for Claude:** B-042b built A. DOT and HOT pay at holder turn start through the tracker (Q-044c); a DOT tick is its flat stacked value until B-042e moves `GetDotTickDamage` into the damage execution.

### Q-042c — Switch effects to GAS in one move, or mirror first?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042c) · **Blocks:** —
**Question:** B-042c's row asked for the whole switch-over in one job: `ApplyEffect` routes ported families to the ASC, every read moves, and `wor.Effects.UseGAS` flips back. That touches most of the effect manager at once. Do it in one move, or mirror first?
**Context:** the effect manager has ~20 places that change stored effects and many readers (damage, turn order, the AI, the HUD). The done-when is the B-134 baseline identical on both paths.
**Options:**
- **A** mirror first (as built): the enum path keeps storing effects and owning their lifetime; a component copies each stored effect of a ported type onto the ASC, and `wor.Effects.UseGAS 1` makes the manager's type and total reads use the copy. The baseline runs on both values. The write side (routing lifetime to GAS, cleanse by query, fires-once on the tracker, HP/EP through the ASC) is B-042h, after the remaining families and maths (B-042d, B-042e).
- **B** one move: route writes and reads together in B-042c.
**Recommendation:** A. It is the parallel-run pattern GitHub used to replace its merge and permissions code (the Scientist library, "Move Fast and Fix Things", 2015): run the old and new paths side by side, compare, and switch reads only once they agree. It is widely cited as the safe way to swap a core system. It already paid off here: the UseGAS 1 baseline run found a stun that the GAS path missed (a holder-turn span stored with 0 turns), before anything depended on it. Default stays **0** until Crown's PIE pass with it set to 1.
**Notes for Claude:** B-042c built A. A GAS read resyncs that actor's mirror first, because turn order (`NotifySpeedChanged`) and the HP/EP pool read before or beside the event the mirror listens to. The GAS reads count every WoR GE on the ASC, so B-042d's directly applied GEs must not land beside the mirror without B-042h, or they count twice.

### Q-042d — Split B-042d?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042d) · **Blocks:** —
**Question:** B-042d held three large pieces: triggers onto GAS with GameplayEvents (step 9), the absorb family (step 10, D-092) and the remaining families (step 11). Two of them put GameplayEffects on the ASC directly, which the B-042c mirror would count twice (Q-042c). Split it?
**Options:**
- **A** split (as built): B-042d sends the `Event.Combat.*` GameplayEvents only (Q-044j A, additive); B-042k ports the remaining families onto the mirror (next); B-042i (triggers onto GAS) and B-042j (absorb) wait for B-042h, when GAS becomes the store.
- **B** do all three now, applying GEs beside the mirror.
**Recommendation:** A. It keeps each job inside the plan's ≤3-file clusters and the game playable after each (`EffectsOverhaul.md` §10.2), and keeps the UseGAS reads exact. It is the strangler-fig order (Martin Fowler, "StranglerFigApplication", 2004; widely used for replacing a core system piece by piece): add the new seam beside the old code first (the events), move work onto it later, as with Q-042c's parallel run.
**Notes for Claude:** B-042d built A.

### Q-042k — One GameplayEffect class per effect type, or per role?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042k) · **Blocks:** —
**Question:** about 45 effect types had no GAS class (reflects, Last Stand, on-hit riders, attack modifiers, control, restores and drains, cleanses and pushes). One class per type, or one per role?
**Options:**
- **A** one class per role (as built): Reflect, LastStand, OnHit, AttackModifier, Control, Periodic, Action, each with its `Effect.Family.*` asset tag; the type rides in the effect context and the value in `SetByCaller.Magnitude`, as Q-042b did for stat buffs.
- **B** one class per type (~45 more classes).
**Recommendation:** A. It is the shape `GASMigration.md` §3 already chose (about 35 family classes, not one per effect) and the pattern the GAS community documentation (tranek's GASDocumentation, "Gameplay Effects") recommends: few GE classes, data in SetByCaller and tags. Asset tags let a cleanse or a UI query a whole role at once.
**Notes for Claude:** B-042k built A. CritDebuff, EnergyDebuff, RandomDebuff (all resolved to a stat debuff before they're stored) and ModifyHealing are summed values, so they joined the stat-modifier list. ExtraAction is in Control (it changes turns).

### Q-042e — Which damage inputs does the execution take from attributes?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042e) · **Blocks:** —
**Question:** the damage execution can read every input from attributes, or only those that are already attributes, with the rest (base damage, action mods, scaling, grid and status modifiers, the crit roll) carried in from today's gather. And B-042e held four large pieces (damage, buildup, sources as GEs, tick maths). Which inputs now, and split the job?
**Options:**
- **A** (as built) the execution reads what is an attribute today (attacker CritChance and CritDamage, defender Defense and element resistance) and takes the rest from `UDamageCalculator::GatherDamageMathInputs` in the effect context; the job is split into B-042e (damage), B-042l (buildup), B-042m (sources as GEs), B-042n (tick maths).
- **B** move every input onto attributes first (all the MMCs), then build the execution.
**Recommendation:** A. It is the shape of Lyra's damage execution (`ULyraDamageExecution`, Epic's sample game): it captures the attributes it needs, takes the per-hit damage from the spec (SetByCaller) and the hit data (hit result, distance, physical material) from its effect context, and it keeps the game playable after each step (`StatMathsRedesign.md` §4: "no big bang"). B-042m moves the rest onto attributes later without changing the execution's shape.
**Notes for Claude:** B-042e built A. The execution reads the attributes directly (no capture definitions) because they only hold base values today; add captures with B-042m, when modifiers land. The attributes are trusted only on an actor with the attribute sync and character data; otherwise the gathered value stays. The check looks at the ASC's owner, right while the ASC sits on the character; if co-op moves it to the PlayerState, check the avatar instead. A sync that found no damage calculator would leave Defense and crit at 0; that can't happen in a real world. The request is authority-only (not net serialized), like Lyra's server-side damage. The execution writes Health on the ASC only; `CharacterDataComponent::CurrentHP` is untouched and the next sync overwrites it, so nothing in play may apply `UWoRGE_Damage` before B-042h (which also adds the Health floor and death).

### Q-042l — What does the buildup execution own, and split the bar off?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042l) · **Blocks:** —
**Question:** B-042l held the buildup maths, the cap firing the status break, decay and the immunities. One job, or the maths first? And which inputs does the execution read from attributes?
**Options:**
- **A** (as built) the execution owns only the maths: it reads the source's StatusMultiplier and the target's StatusResistance, `Resist_<element type>` (+ `Resist_<physical type>`) and StatusResistBonus from attributes; the element-keyed StatusMultiplier buff and the Broken Darkness stack factor ride in the effect context; it adds to the Buildup attribute. The bar (cap, status break, decay, immunity tags) is a new job, B-042o, after the write side (B-042h): while the attribute sync mirrors the bar, a GE writing Buildup would be overwritten. Immunities already read tags at `wor.Effects.UseGAS 1` through the facade (B-042c).
- **B** all of it in one job.
**Recommendation:** A. An execution that computes one number and writes it to an attribute, with the reaction (the status break) handled where the attribute changes, is the GAS pattern Epic's Lyra uses for damage (`ULyraDamageExecution` writes the Damage meta attribute; `ULyraHealthSet` turns it into Health loss and death) and the one tranek's GASDocumentation describes for meta attributes ("Damage" processed in `PostGameplayEffectExecute`). Keeping the maths step alone keeps the game playable after each step (`StatMathsRedesign.md` §4, "no big bang").
**Notes for Claude:** B-042l built A. The hit-type read follows today's code (`GetHitTypeResistance`: no Ice for Water on buildup); `ResistanceRedesign.md` §3.3 lists Water buildup as reading Ice too. Nothing grants Ice resistance, so no number differs; flagged for B-042o, not changed. The read gate (`ReadSyncedAttribute`) needs the ASC owner's sync and character data; if co-op moves the ASC to the PlayerState, check the avatar instead. The target side is all-or-nothing (all three resistance layers from attributes, or all gathered) so one sum never mixes sources; the source side is one field. The GE writes Buildup while `UStatusBuildupManager` still owns the bar and the next sync overwrites it, so nothing may apply `UWoRGE_Buildup` in play before B-042o.

### Q-042m — Ignore Defense amounts: how do a skill's and effects' amounts combine, and split the job?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042m) · **Blocks:** —
**Question:** D-086 makes Ignore Defense an amount and Q-146b (A) says it cuts Defense and positive element resistance alike. Three things the rulings leave open: (1) a skill's amount and the attacker's IgnoreDefense effects together: add, or take the larger? (2) an IgnoreDefense effect: its value is the amount (its text already reads "ignore N Defense"), but what about one authored with no value? (3) B-042m also held all of "sources as GEs" (L): split it?
**Options:**
- **A** (as built) (1) add, capped at 100%; (2) the value is the amount, and no value (or a 1 = on flag, as other flag effects are authored) means 100% (D-086: old all-or-nothing maps to 100%); (3) Ignore Defense ships now as B-042m, the sources-as-GEs work is B-042p.
- **B** take the larger of the skill's and each effect's amount.
**Recommendation:** A. Path of Exile adds every source of resistance penetration together (one total per element, read easily as "+30% more ignore"). The cap at 100% keeps a full ignore the most it can do. Splitting keeps the game playable after each step (`StatMathsRedesign.md` §4).
**Notes for Claude:** B-042m built A in the shared damage core (B-219), so the GAS damage execution and today's calculator both use it (D-086 asked for the GAS calculation; the core is that calculation). Behaviour change: an IgnoreDefense effect authored with a value above 1 now ignores that share, not all Defense; its text now reads "ignore 30% Defense" (or "all"). `Result.DefenderFlatDefense` still reports the full Defense under a partial ignore (the blocked amount is right). `USkillDataBase::IgnoreDefensePercent` is a new field (default 0), so no existing skill changes; a skill tooltip line for it is for the new HUD (B-105).

### Q-042p — Stat sources on GAS: one effect per stat fed by the sync, or the loadout and buffs apply their own?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042p) · **Blocks:** —
**Question:** `StatMathsRedesign.md` §2.1 puts each source group on GAS as one aggregated modifier (the loadout applies a gear GE and a stone GE, buffs feed an MMC). While the enum effects and the loadout still own those sources (until B-042h), who applies them? And B-042p held every stat (L): split it?
**Options:**
- **A** (as built) one `UWoRGE_StatSources` effect per stat, applied by the attribute sync, with the three group factors (gear, stone, transient) as SetByCaller magnitudes on MultiplyCompound modifiers over the capped-stat base; re-applied when a factor changes; the attribute set clamps. The four Pattern P stats now; the rest is B-042q.
- **B** the loadout applies gear / stone GEs and buffs an MMC now, beside the getters.
**Recommendation:** A. SetByCaller is GAS's documented way to pass magnitudes computed outside the effect (tranek's GASDocumentation, "SetByCallers"; Lyra's damage uses it), and MultiplyCompound is the engine's op for multipliers that compound rather than add (GameplayEffectTypes.h: `((Base + AddBase) x MultiplyAdditive / DivideAdditive x MultiplyCompound) + AddFinal`), which is exactly the §2.1 shape (sum within a group, multiply between groups). A keeps one source of truth (the getter's layers) while the enum path owns the sources, so nothing is counted twice; B-042h moves each group's applier to its owner (loadout, buffs) without changing the effect.
**Notes for Claude:** B-042p built A. The current value equals the getter (spec + `wor.CompareAttributes`); the base is the capped stat. The executions read current values, so nothing changes for them.

### Q-042q — The rest of the stats on GAS: all in one job, or the base-times-factors stats first?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042q) · **Blocks:** —
**Question:** B-042q held every remaining stat (L). Three of them (StatusMultiplier, Defense, crit damage) have exactly B-042p's shape (a capped stat times gear, stone and buff factors) but different clamps; the rest don't (Efficiency is a reduction the attribute inverts, crit chance is Luck-driven, pools add gear flat, resistance has its own buckets). Do them together, and where do the per-stat clamps live?
**Options:**
- **A** (as built) the three same-shape stats now, each clamp carried by the layers (`FWoRStatLayers::ForStat`) so the getter and the attribute set clamp from one place; the others split into B-042r, each designed for its own shape.
- **B** all stats in one change.
**Recommendation:** A. Ship the identical-shape cases first and keep the odd ones for their own design: the strangler-fig pattern (Fowler, "StranglerFigApplication") moves one slice at a time with the old path still answering, which is how this GAS migration has gone since stage 1. GAS itself clamps per attribute in `PreAttributeChange` (Lyra's health set; tranek's GASDocumentation, "PreAttributeChange"), so one bounds table per stat is the engine's own pattern.
**Notes for Claude:** B-042q built A. Seven composed stats share `UWoRAttributeSet_Stats::GetComposedStats`. B-042r takes the rest.

### Q-042r — Which stats share the stat-sources shape, and how do the others go on GAS?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042r) · **Blocks:** —
**Question:** B-042r held every remaining stat. Only Luck and the Reflex window factor are a capped base times gear, stone and buff factors. Crit chance is derived from Luck, Efficiency's attribute is 1 minus a capped reduction, pools add gear flat, resistance adds buckets, and turn speed's real value (the turn manager's rounded int base x stone x buff) isn't what the sync mirrors today. Build them all now on the stat-sources effect, or split?
**Options:**
- **A** (as built) Luck and Reflex on the stat-sources effect now; the rest in B-042s, each on the GAS shape that fits it: an MMC for a derived stat (crit chance from Luck, Efficiency from its reduction), AddBase modifiers for flat gear and additive resistance buckets, and turn speed only after its base, stone and buff are read in one place.
- **B** force every stat into base x three factors.
**Recommendation:** A. GAS's own answer for a derived attribute is a Modifier Magnitude Calculation reading the attributes it depends on (tranek's GASDocumentation, "Modifier Magnitude Calculation"; Lyra derives its damage magnitudes the same way), and flat additions are the AddBase op, so B would bend each stat into a shape the engine doesn't use for it. Shipping the two same-shape stats keeps this migration's one-slice-at-a-time path (strangler fig, as Q-042q).
**Notes for Claude:** B-042r built A (nine composed stats). B-042s designs each remaining stat's shape; turn speed first needs one getter for the turn manager's value.

### Q-042s — Derived stats on GAS: the built-in attribute-based magnitude, or a custom calculation?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042s) · **Blocks:** —
**Question:** Q-042r put crit chance (from Luck) and Efficiency (1 - its reduction) on "an MMC reading the attributes it depends on". Both formulas are linear in one attribute. Write a custom Modifier Magnitude Calculation class, or use the engine's built-in attribute-based magnitude? And split the pillars, pools, turn speed and resistance off?
**Options:**
- **A** the built-in attribute-based magnitude: crit chance = base + Luck x bonus (Luck captured live), times its buff layer (SetByCaller); Efficiency = 1 - EfficiencyReduction.
- **B** (as built) the same formulas through one small custom calculation class (`UWoRMMC_ClampedStatTerm`) that captures the source live and clamps it as the getter does before scaling it. EfficiencyReduction is a new composed attribute on the stat-sources shape. The rest goes to B-042t.
**Recommendation:** B. A capture reads the source attribute's aggregator, and the attribute set's clamp (PreAttributeChange) only clamps the stored current value, never what a capture sees (tranek's GASDocumentation, "PreAttributeChange": clamping there doesn't change the aggregator, so later reads recompute from the unclamped value). With A, Luck past its 2.0 ceiling gave a higher crit chance on GAS than the game's getter. A custom calculation class is GAS's tool for a formula the built-in magnitude types (Scalable Float, Attribute Based, Set By Caller) can't express, which a clamp is. Same live tracking, one shared class.
**Notes for Claude:** B-042s built B (A first; the reviewer caught the clamp gap). Crit chance and Efficiency derive live (a Luck change moves crit chance with no re-sync). B-042t takes the pillars, pools, turn speed and resistance.

### Q-042t — The pillars on GAS: how to clamp a cap that is on the modifier, not the value?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042t) · **Blocks:** —
**Question:** `GetEvolutionModified*` caps the pillar's modifier (crystal x equipment x buff) at [0, 2] and never clamps the world base, so the bound on the value depends on each character's base. The other composed stats have fixed bounds (`FWoRStatLayers::ForStat`). How does GAS clamp the pillars? And split the pools, turn speed and resistance off?
**Options:**
- **A** (as built) the stat-sources shape over the world base, and the attribute set clamps the pillar to [0, 2] x its own base value (the world base the sync sets). For a non-negative base that is the same number as capping the modifier.
- **B** one custom calculation computing the whole modifier, so the clamp lives in code next to the layers.
- **C** no clamp on GAS until something reads it.
**Recommendation:** A. Clamping one attribute against another value in `PreAttributeChange` is the standard GAS pattern: Lyra's health set clamps Health to [0, MaxHealth] there (`ULyraHealthSet::ClampAttribute`), and tranek's GASDocumentation recommends `PreAttributeChange` for clamps of this kind. It reuses the shape nine stats already use, and nothing captures a pillar, so the capture gap of Q-042s doesn't arise. B adds a class for the same number. C leaves `wor.CompareAttributes` wrong under a big buff. The pools need a whole-number round and turn speed needs one getter first, so they go to their own jobs: B-042u (pools) and B-042v (turn speed, resistance).
**Notes for Claude:** B-042t built A. If anything ever captures a pillar (an MMC), clamp the captured value the way `UWoRMMC_ClampedStatTerm` does.

### Q-042u — The pools on GAS: follow the live layers, or the last recompute?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042u) · **Blocks:** —
**Question:** The game's MaxHP / MaxEP are stored numbers, rebuilt by `RecomputeMaxPools` only at the start, on an equipment change, on a max-HP / max-EP buff and on a boss phase. So a Body or Spirit buff mid-fight doesn't move the max today, and some code and tests write the max directly. Should the GAS pools follow the layers live, or the layers of the last recompute?
**Options:**
- **A** (as built) the last recompute's layers: `RecomputeMaxPools` keeps the layers it built the max from, and the GAS pool composes from them. While they still give the stored max; a max set another way (a direct write) is mirrored with no pool effect.
- **B** the live layers, so a Body buff moves MaxHealth on GAS at once (a gameplay change: today it doesn't).
**Recommendation:** A. This stage is a parallel run: GAS must give the game's numbers until B-042h switches the readers over (the "parallel change" / strangler-fig migration pattern, Martin Fowler's ParallelChange and StranglerFigApplication). B would change when max HP moves, which is a gameplay decision of its own, not part of a migration, and would make `wor.CompareAttributes` report a difference after every pillar buff.
**Notes for Claude:** B-042u built A. Whether a Body / Spirit buff should move max HP / EP during a fight is a separate gameplay question; raise it with Crown if it comes up (not changed here).

### Q-042v — Turn speed on GAS: which number is "turn speed"?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042v) · **Blocks:** —
**Question:** The TurnSpeed attribute mirrored the Spirit stat x the buff, but turn order runs a combatant at a different number: the stat capped, its gear multiplying up to the ceiling, rounded and cached at the start of the fight, then x the attached stone x the buff, rounded again, at least 1. Which number should the GAS turn speed be? And split the resistance sources off?
**Options:**
- **A** (as built) the number turn order uses: one getter (`UTurnManager::GetEffectiveTurnSpeed`) that turn order and the attribute both read; on GAS the cached base with one sources effect (stone, buff), rounded and floored at 1 by the attribute set. Outside a fight the base is worked out the way the fight would cache it.
- **B** keep the stat x buff estimate and compose that on GAS.
**Recommendation:** A. A parallel run is only useful if it checks the number the game really uses (Martin Fowler, ParallelChange: compare the old and new paths on the same output before switching readers). With B, the GAS turn speed would match a number nothing plays with, and the switch-over (B-042h) would change turn order. The resistance sources are a different shape (additive buckets), so they go to their own job, B-042w.
**Notes for Claude:** B-042v built A. The cached base still refreshes only when turn order recaches (fight start, weapon / ring switch), as today; the sync also runs on `UTurnManager::OnSpeedChanged`. GAS multiplies the stone and buff together before the base (MultiplyCompound) while turn order multiplies base x buff x stone: the last float bit can differ, which only matters on an exact .5 before the round (rare; the compare would show it).

### Q-042w — The resistances on GAS: one effect per source, or one for all?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042w) · **Blocks:** —
**Question:** Each damage type's resistance is a sum of buckets (typed buffs and debuffs, the class table, gear rolls), and the status bonus a sum of the curse / ModifyStatusResist and boss rising resistance. How should GAS hold them? And general status resistance (the capped Spirit stat x gear points x stones)?
**Options:**
- **A** (as built) one Infinite effect per source (effect, class, gear, boss), each adding (AddBase) its bucket to every damage type's resistance by a SetByCaller keyed by the type's `DamageType.*` tag; the attributes' base is 0, so GAS's sum is the getter's sum. General status resistance on the stat-sources shape the other stats use (capped stat as the base, gear and stone multiplied in), clamped to [0, RESISTANCE_MAX] by the attribute set.
- **B** one effect carrying the summed resistance per type (a mirror, not a composition).
**Recommendation:** A. In GAS, additive modifiers from separate effects sum in the attribute's aggregator, and each source as its own effect can later be removed or inspected on its own (tranek's GASDocumentation, the community GAS reference, Gameplay Effect Modifiers). B would hide which source moved a number, and the switch-over (B-042h) wants the sources apart. General status resistance is the same shape as the other capped stats, so it reuses that path.
**Notes for Claude:** B-042w built A. Each source effect's magnitudes are updated in place (by tag) and skipped when unchanged. The getters stay the game's source of truth until B-042h; their numbers are unchanged (they now sum `GetTypeResistanceSources` / `GetStatusResistBonusSources`).

### Q-042n — DOT and HOT ticks on GAS: where does a DOT's status buildup go?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042n) · **Blocks:** —
**Question:** A DOT tick on the enum path does two things: damage through the holder's element resistance, and (for some DOTs) a little status buildup (`BuildupPerTick`) that fills the status bar, which can trigger a break. The damage and heal maths move onto GAS now. Should the per-tick buildup move with them, or with the status bar (B-042o)?
**Options:**
- **A** (as built) ticks pay damage and heals on GAS now, through one tick execution reading the holder's attributes at each payout (as the enum path reads them at each tick); the per-tick buildup moves with the status bar in B-042o, where the bar, cap and break trigger become GAS's own.
- **B** also send the per-tick buildup through the buildup execution now, into a GAS bar that nothing caps or triggers yet.
**Recommendation:** A. In GAS a periodic damage effect reads its target's attributes when it executes, not when it was applied (Epic's GAS documentation: executions capture target attributes at execution time; tranek's GASDocumentation, Execution Calculations), which is what the enum path does. Moving the buildup without its bar (B) would add to a number that can't break yet, and B-042o has to rebuild the bar's path anyway; doing them together is one change instead of two (Martin Fowler's ParallelChange: migrate one consumer path at a time).
**Notes for Claude:** B-042n built A. `WoRTickMath` is shared by both paths, so the numbers can't drift. The B-042o row now includes the per-tick buildup. A holder whose attributes aren't synced keeps the resistance its DOT landed with (the request's gathered value), where the enum path reads it each tick; every combatant in play has the sync, so this only affects bare test actors.

### Q-042h — The facade's write side: can it match today's timings?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042h) · **Blocks:** —
**Question:** B-042h moves the effects' lifetime onto GAS (the turn tracker), and its done-when is "the baseline is identical with UseGAS 1 and 0". The tracker follows your rulings: every timed effect counts the holder's own turns, ends as the holder's turn starts after N, and pays at turn start, exactly N times (D-051, Q-044c). The game's effect code still does the old thing for most effects: durations tick down at turn end, damage over time pays at turn end, and a new over-time effect pays once on landing too (a 2-turn DOT ticks 3 times, the problem D-051 fixed). Only the status-break effects use the ruled counting (B-063). And Execution turns skip the turn-start step (Q-044d said they shouldn't). So moving lifetime to GAS would change timings instead of matching them. What first?
**Options:**
- **A** (as built) a new job first, B-225: the game's effect code follows D-051 / Q-044c / Q-044d for every timed effect (its baseline moves to the ruled timings; Crown play-tests it), then B-042h moves lifetime to GAS with the baseline identical on both paths. B-042h is also split, since it held four changes: lifetime and removal (B-042h), the tag read sites (B-042x), the getters and HP / EP writes (B-042y), fires-once and conditionals on the tracker (B-042z).
- **B** make the GAS tracker copy today's timings, and do the rulings later on both paths.
**Recommendation:** A. The rulings are decided (D-051 is Crown's answer; Q-044c and Q-044d approved), and the deckbuilder gives exactly N ticks (`04-effects.md`, "Lasts"). Changing the behaviour and the engine underneath it in one step would make a difference in play impossible to place; one change at a time with the comparison on is the standard way to migrate (Martin Fowler, ParallelChange / Strangler Fig). B would build the old timings into GAS only to change them again.
**Notes for Claude:** applied: B-225 inserted above B-042h; B-042h narrowed; B-042x / y / z added; B-042f also needs them.

### Q-225 — What the one timing rule covers
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-225) · **Blocks:** —
**Question:** Building D-051 / Q-044c / Q-044d into the game's effect code left three small choices. (1) Which effects are "payouts" that pay at turn start: damage over time, heal over time, EP restore and drain (the rulings), and also HP drain and self-damage over time? (2) Is the Broken Darkness overflow (its aura damage, self-damage and EP drain at turn start) part of an Execution turn's turn-start step? (3) An effect landing on its holder's own turn now counts that turn as turn 1 and lasts through the others' turns until the holder's next turn starts (so Defend, 1 turn, now covers the enemies' attacks until your next turn instead of ending at your own turn end). Keep that?
**Options:**
- **A** (as built) (1) yes, every type that pays something each turn, including HP drain and self-damage; (2) yes, an Execution turn's start is a normal turn start minus the choice; (3) yes, as D-051 says.
- **B** (1) only the ruled types; (2) skip the overflow on Execution turns; (3) end own-turn effects at that turn's end.
**Recommendation:** A. (1) and (2) follow from one rule for every timed effect and Q-044d ("runs the turn-start step"); fewer exceptions is what the deckbuilder does (`04-effects.md` "Lasts": an effect lasts N of the holder's turns, ticks at its start). (3) is D-051 itself, and it matches Slay the Spire, whose defence is widely praised as easy to read: Block gained on your turn protects you through the enemy turn and goes at the start of your next turn.
**Notes for Claude:** applied in B-225: `USkillEffectManager::IsPayoutType` / `ApplyTimingRule`; the Execution branch of `ACombatOrchestrator::HandleTurnStarted`. Known gap: the AI's lethal-DOT guess (`AIDecisionManager.cpp`, TickDamage x RemainingTurns) is one tick high during the holder's own turn; harmless (it only over-fears a DOT), fix with B-042y's getters.

### Q-042hb — Effect lifetime on GAS: do the damage and heal ticks move now too?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042h) · **Blocks:** —
**Question:** B-042h moves how long effects last onto GAS (behind the `wor.Effects.UseGAS` switch). Its plan also moved the damage-over-time and heal-over-time payouts to GAS's ticks. But a GAS tick changes GAS's copy of HP, not the game's own HP (that link is B-042y), so moving the ticks now would make burns and heals stop working with the switch on. Move them in B-042y instead?
**Options:**
- **A** (as built) B-042h moves the lifetime only; the payouts stay on the game's own code, and B-042y moves them once a GAS tick writes the real HP (through the death path).
- **B** do B-042y's HP link first, then B-042h with the ticks.
**Recommendation:** A. It keeps each step one change with the comparison on (Martin Fowler, ParallelChange / Strangler Fig): lifetime now, the HP write and the ticks together later. B would hold the lifetime work back for a bigger job. Also as built: an effect GAS ends early (nothing does that in play yet) keeps its game copy until the holder's next turn start, where the copy goes; the reads already see it gone. A same-source re-apply before then restores it (on the refreshed span, or its old one when that effect doesn't refresh), as the game's own record would.
**Notes for Claude:** applied: B-042h narrowed; B-042y also moves the payouts onto the tracker's tick specs (superseded by Q-042y: the turn pass pays through `PayTick`).

### Q-042o — The status bar on GAS: does Water buildup read Ice resistance?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042o) · **Blocks:** —
**Question:** With the status bar moved onto GAS (behind `wor.Effects.UseGAS`), each hit's buildup is cut by the target's resistance to the hit's type. The design note (`ResistanceRedesign.md` §3.3) says a Water hit's buildup should also be cut by Ice resistance, as Water damage is; the game's code today doesn't do that for buildup (Q-042l flagged it). Change it now?
**Options:**
- **A** (as built) keep today's read: Water buildup reads Water resistance only, on both paths.
- **B** Water buildup also reads Ice resistance.
**Recommendation:** A. This job moves the bar without changing a number, so the two paths can be compared (Martin Fowler, ParallelChange). Nothing grants Ice resistance yet, so B changes nothing in play today; it belongs with the resistance work that adds Ice sources, as one visible rule change.
**Answer (Crown):** **B, changed by Crown (2026-10-27): buildup matches damage**: a Water hit's status buildup is also cut by **Ice resistance** (Q-145b, the deckbuilder's rule), on both paths (B-226).
**Notes for Claude:** applied (B-226, fix/B-226-water-buildup-ice): `WoRResistance::GetHitTypeResistance` and `UWoRBuildupExecution::ReadAttributes` add Ice to a Water hit. No Ice source exists yet, so play is unchanged until one is added.

### Q-042x — Tag reads on GAS: where do a status's numbers come from?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042x) · **Blocks:** —
**Question:** With `wor.Effects.UseGAS 1`, every "does the character have Stun / Silence / Heal block / a burn / an immunity" check now reads GAS's tags. Some code also reads an effect's numbers: a burn's tick size and turns left (the enemy AI's kill checks), the debuff count (AI), the effect list on the character panel. Move those now too?
**Options:**
- **A** (as built) the yes/no checks read tags now; the numbers stay on the stored copies until B-042y moves the payouts and getters onto GAS.
- **B** move the numbers in this job as well.
**Recommendation:** A. One read family per step keeps each step comparable on both paths (Martin Fowler, StranglerFigApplication / ParallelChange). The numbers are exactly what B-042y moves; moving them twice would need a second parallel-run check.
**Notes for Claude:** applied: B-042ye (split from B-042yb / B-042yc) covers `GetDotTickDamage` / `RemainingTurns` reads in `UAIDecisionManager`, `GetDebuffCount`, and the character panel's effect list (Q-042ye).

### Q-042y — Burns and heals on GAS: who decides when a tick pays, and whose HP is the truth?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042y) · **Blocks:** —
**Question:** B-042y moves the burn and heal-over-time payouts onto GAS (behind `wor.Effects.UseGAS`). GAS's tick calculation now gives each tick's number. Two choices came with it: (1) does GAS's turn tracker also decide *when* to pay, or does the game's turn pass keep that? (2) does GAS's Health become the HP, or does the game's own HP stay the truth with GAS handing its change over?
**Options:**
- **A** (as built) the game's turn pass keeps the timing: same order, the landing payout (Q-063), the heal-block check, a burn's per-tick buildup and the "effect triggered" event. At each tick it asks GAS to pay. The game's HP stays the truth: GAS's Health change goes through the normal damage / heal / death path, and Health is set back to the HP.
- **B** the tracker pays at the turn start itself, and Health becomes the HP, with everything reading it.
**Recommendation:** A. Epic's Lyra keeps death in a health component: the attribute set only reports the change, and the component runs death and its events. Keeping the timing in one place also keeps the comparison with the switch off exact, one change at a time (Martin Fowler, ParallelChange). B would move the order, the landing rule and the buildup together with the number. The tracker takes the timing when the stored copies retire (B-042g), and Health takes over when the getters move (B-042yb).
**Notes for Claude:** applied: `PayTickThroughGAS` falls back to the enum write when the actor has no live GE with a tick spec, no Health set, or no character data. B-042yb also moves energy, drains and self-damage. Watch: at UseGAS 1 every Health-changing GE execution reaches the HP path, so a GE applied with its tick spec through `FWoREffectSpecBuilder::Apply` (only specs today) would pay on top of the turn pass; B-042i must keep such effects off the enum store or pass no tick spec (TODO at `Apply`).

### Q-042yb — Stats read from GAS: can the value be stale?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042yb) · **Blocks:** —
**Question:** With `wor.Effects.UseGAS 1`, spell / raw damage, action / spell speed and the three pillars now come from GAS's attributes. GAS's copy is refreshed on events (an effect, a loadout change, a turn start). Some changes have no event (weather, a crystal breaking mid-turn), so a plain read could return last turn's number. What should a read do?
**Options:**
- **A** (as built) each read first refreshes that one attribute from the character's gear, stones and buffs, then returns GAS's value. It is never stale, and with the switch off nothing changes.
- **B** read GAS's value as it is, and add the missing events later.
**Recommendation:** A. The game's effect reads already resync before reading (B-042c), and the step must keep the two paths identical to be checked (Martin Fowler, ParallelChange). B could show a different number for a turn after a weather change. A costs one layer check per read (no GE work when nothing changed). It goes away once the gear and stones are GameplayEffects themselves (B-042f), as in Lyra, where the attribute is the truth.
**Notes for Claude:** applied: `UWoRAttributeSyncComponent::ReadComposedOnGAS`; `ReadSourceValues` composes on the game side (a guard), so `wor.CompareAttributes` still checks GAS against the game's maths. A client returns the replicated attribute (no refresh). With the switch on, a getter returns whatever GAS holds, including a GE only GAS knows about. `FWoRStatLayers::Compose` now multiplies the factors first, in GAS's MultiplyCompound order, so both paths match exactly (at most an ulp from before). Split: the other getters, the other payouts and the per-effect reads are B-042yc.

### Q-042yc — The other stats read from GAS: which ones, and how exact?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042yc) · **Blocks:** —
**Question:** With `wor.Effects.UseGAS 1`, luck, reflex, efficiency, status multiplier, Defense, crit chance and damage, turn speed and the resistances now come from GAS (each refreshed before the read, as Q-042yb). Three getters were left out: (1) max HP / EP, (2) the wear "control" resistance (`GetEffectiveResistance`), (3) and the per-type resistances are a sum of three sources that GAS may add in a different order after a source changes. Keep it that way?
**Options:**
- **A** (as built) (1) max HP / EP stay the game's fields: they cap the HP / EP the game still owns (Q-042y), and move with them when the stored copies retire (B-042g); (2) the control resistance stays on the game side: no GameplayEffect composes it, so GAS would only hold a copy of the getter; (3) accept that a resistance can differ in the last bit after a source update.
- **B** read all three from GAS now.
**Recommendation:** A. In Lyra the health set holds both health and max health and they move together; moving the cap alone would split one pair across two owners. (2) A getter reading a copy of itself adds a path that can only go stale (the Q-041 reasoning). (3) A resistance never feeds a rounding directly; the damage it scales is rounded once, so a last-bit difference changes a number only on an exact half, and the debug compare uses a tolerance. One read family per step, comparable on both paths (Martin Fowler, ParallelChange).
**Notes for Claude:** applied (feature/B-042yc-gas-getters, UNBUILT). The other payouts are B-042yd, the per-effect value reads B-042ye.

### Q-042yd — The other payouts on GAS: do one-shots go through GAS too?
**Status:** DECIDED: A, confirmed by Crown 2026-11-02 (applied in refactor/B-042yd-gas-payouts, built and merged into dev 2026-11-03) · **Raised:** 2026-11-02 (B-042yd) · **Blocks:** —
**Question:** With `wor.Effects.UseGAS 1`, energy restore / drain, HP drain, self-damage and the percent restores now pay through GAS, as burns and heal-over-time did (Q-042y). Some of these land as one-shots (a zero-turn effect such as Lunge's self-damage) that are never stored, so they have no mirrored GameplayEffect to pay from. Two smaller points came with it: (1) the percent restores read the max HP / EP at the tick from the game's character data (max pools stay the game's, Q-042yc); (2) an energy change goes through the game's EP path (the Broken Darkness and Resonator gain rules), with GAS's Energy set back to the EP, as Health is. Should a one-shot pay through GAS?
**Options:**
- **A** (as built) yes: a one-shot builds its own tick spec and applies it once (an Instant GameplayEffect with the tick execution); a stored payout pays from its mirrored effect's tick spec. Points (1) and (2) as above.
- **B** one-shots stay on the game's write until the stored copies retire (B-042g).
**Recommendation:** A. An Instant GameplayEffect with an execution is GAS's own form for a one-off change (Epic's GAS docs; Lyra's damage and heal effects are Instant executions), so the number comes from one place whether the payout ticks or not, and both paths stay comparable (Martin Fowler, ParallelChange). B would leave two writers for the same type until B-042g. (1) and (2) keep the Q-042yc and Q-042y rulings. Not lore.
**Notes for Claude:** applied (refactor/B-042yd-gas-payouts, in dev 2026-11-03). An instant DOT / HOT now also pays through GAS at UseGAS 1 (same numbers). The percent HP restore's GAS branch reports its heal (HP after - HP before), as the HOT's GAS branch does (B-247); near full HP that reports the HP gained, while the game path reports the full amplified heal (known limitation, GASSystem.md).

### Q-042ye — Per-effect reads on GAS: what does the list show for an effect GAS has just ended?
**Status:** DECIDED: A, confirmed by Crown 2026-11-02 (applied in refactor/B-042ye-gas-effect-reads, in dev 2026-11-03; the client half is B-318) · **Raised:** 2026-11-02 (B-042ye) · **Blocks:** —
**Question:** With `wor.Effects.UseGAS 1`, the character panel's effect list, the buff / debuff counts and the enemy AI's burn checks now read what GAS holds (Q-042x): each effect's turns left come from GAS's turn tracker, and a burn's tick size from its GameplayEffect's tick calculation. Between GAS ending an effect at the holder's turn start and the game dropping its stored copy, the two can differ for a moment. What should the reads show then, and do they need anything on a client?
**Options:**
- **A** (as built) show what GAS holds: an effect whose GameplayEffect GAS ended is left out, even if its stored copy hasn't gone yet; a type GAS doesn't hold yet stays as stored. A client (GAS's copy is the server's) reads the stored list, as today. The buff count moves with the debuff count.
- **B** keep showing the stored copy until the game drops it.
**Recommendation:** A. The step is "read GAS, compare both paths" (Martin Fowler, ParallelChange: migrate the readers before removing the old store at B-042g); B would keep the stored list as the reader, so the step would move nothing. In Lyra the UI lists active GameplayEffects from the ability system component. The client rule keeps today's replicated path until the stored copies retire. Not lore.
**Notes for Claude:** applied (refactor/B-042ye-gas-effect-reads, in dev 2026-11-03): `USkillEffectManager::GetHeldEffects`, `PreviewDotTickDamage`; `UWoREffectMirrorComponent::ReadHeldEffects`, `PreviewDotTick`. Follow-up B-318: co-op guests read effects from GAS too, before the switch goes (B-042g).

### Q-042i — Triggered effects onto GAS only: now, or after the payouts move?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042i) · **Blocks:** B-042i (now after B-042yd, B-042ye)
**Question:** B-042i makes a trigger's effect (a defender trigger, a starting effect) go straight onto GAS instead of the game's stored effect list. With `wor.Effects.UseGAS 1` the game's turn pass still pays from the stored list: the landing payout (Q-063), the heal-block check, a burn's buildup per tick, energy restore / drain and the "effect triggered" event (Q-042y, B-042yd). The AI and the character panel still read the stored list too (B-042ye). A triggered effect kept only on GAS would lose all of that with the switch on. Do it now or later?
**Options:**
- **A** later: B-042i waits for B-042yd (the other payouts on GAS) and B-042ye (the per-effect reads on GAS), so nothing reads the stored list for a triggered effect any more when it moves. The "if the target is Burning" conditions already read GAS tags at UseGAS 1 (`HasEffectOfType`, B-042x), so that half needs no work.
- **B** now, with the turn pass also walking GAS-only effects.
**Recommendation:** A. Move the readers before the writer, so each step keeps both paths comparable (Martin Fowler, ParallelChange: expand, migrate the readers, then contract). B would build a second turn-pass path only to remove it at B-042g. Not lore.
**Notes for Claude:** applied: B-042i Needs + B-042yd, B-042ye. Watch the TODO at `FWoREffectSpecBuilder::Apply` (a tick spec there pays on top of the turn pass) when it is picked.

### Q-042j — Barrier / Shield / Ward and Reflect: which comes first?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-042j) · **Blocks:** —
**Question:** Q-044e put the absorbers last in a hit, after Guard and Defense. Our Reflect (Q-032) sends back a share of the HP the hit took, and comes after that. The deckbuilder runs Reflect *before* its absorbers. With an absorber up, does Reflect see the hit before the absorber or only what got through?
**Options:**
- **A** (as built) only what got through: absorbers, then the HP drop, then Reflect on the HP the hit took.
- **B** the deckbuilder's order: Reflect works out its share from the hit before the absorbers.
**Recommendation:** A. Q-032 defines our Reflect as a share of the HP the hit took (an overkill reflects only the HP the target had), and Q-044e B already made the absorbers a deliberate difference from the deckbuilder ("negate 5" is exactly 5 HP you would have lost). Under A a fully stopped hit reflects nothing, and it keeps one reading of "what the hit did" for every after-hit effect. Not lore.
**Notes for Claude:** applied (feature/B-042j-absorb-family, UNBUILT). "Reflect on the same shape" (one GE by tag and element, like the absorbers) moves to B-042j2 with the rest of D-092.

### Q-042j2 — Absorbers, part 2: the slice, the Ward scopes, the authored verbs' name, buildup after a stopped tick
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-042j2, desktop) · **Blocks:** —
**Question:** (a) B-042j2 bundles §2.5 rules 1, 7, 8, the Ward scopes, the authored payloads and "Reflect on the same shape". Reflect's merge touches the three reflect kinds, the GE builder and the hit path: one job or two? (b) The deckbuilder's "All" Ward blocks physical too (rule 52) and "Elemental" every element but not physical: port as written? (c) What do the authored payloads print and how are they named, given our existing `AbsorbDamage` (damage to EP)? (d) A DoT tick the absorbers stop entirely: does its status buildup still land?
**Options:** (a) **A** two slices: Reflect is B-042j3 / **B** one job. (b) **A** as written (`EWoRWardScope` Element / Elemental / All) / **B** one element only. (c) **A** "Negate …" types and text ("negate the next 5 Fire damage you take"), the deckbuilder's verb body, `AbsorbDamage` untouched / **B** rename `AbsorbDamage`. (d) **A** buildup still lands (the tick happened; only its damage was negated) / **B** a stopped tick builds nothing.
**Recommendation:** A / A / A / A. (a) by the 3-files rule and because no content needs an element-scoped Reflect yet; (b) D-092 ports the family as written, and the deckbuilder's text grammar already distinguishes the three; (c) the deckbuilder prints "negate" for all three verbs (`07-text-grammar.md`), and EffectsOverhaul §2.5 keeps `AbsorbDamage` for the EP conversion; (d) Pokémon's Substitute blocks the damage but status moves still apply through it, a widely understood reading of "the hit landed, the damage didn't".
**Answer:** **A / A / A / A**, by the reference-backed default (2026-11-04). Crown may change any.
**Notes for Claude:** built in B-042j2 (desktop). As built: a Negate payload's Value is the damage negated, Charges the uses (0 unlimited), Duration the turns (0 until spent), Element the Ward's (Generic / None on a spell = the cast element); a re-cast from the same source replaces its charge (Q-044 A) and fires-once holds; the absorbers' stop fires On Guard only when the defender did not guard the impact itself and is alive. B-042j3 holds Reflect and the conditional-effect side of rule 8.

### Q-042j3 — Reflect's shape, and when On Take Damage fires
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-042j3, desktop) · **Blocks:** —
**Question:** (a) D-092 asks for Reflect "on the same shape" as the absorbers (one GE by tag and element). The three reflect kinds (any / physical / spell) are already one GE family (`UWoRGE_Reflect`, told apart by type tag); what does the element add, and does a spell-cast reflect take the spell's element? (b) Rule 8 says a hit the absorbers stop entirely is a hit, not damage. The On Take Damage trigger fires from the defense outcome (no guard), which resolves before the damage is known. Fire it after the hit, only when the hit did damage? That also moves every On Take Damage conditional to after the HP drop, and a hit that did 0 for any other reason (full resistance) fires none.
**Options:** (a) **A** the reflect's authored Element scopes it to hits of that element (none: every hit of its kind), like a Ward's; the cast element never scopes it (a Fire spell's "reflect" payload reflects everything unless it names Fire) / **B** a new "Reflect Element" type. (b) **A** the unguarded outcome waits for the hit and fires only when it did damage / **B** keep the outcome at defense time and add a separate "absorbed" flag the conditionals read.
**Recommendation:** A / A. (a) The deckbuilder's reflect verb takes an element the same way its wards do (`04-effects.md`); one type with a scope keeps the authored assets as they are. (b) Final Fantasy XIV and Guild Wars 2 fire "when you take damage" procs on damage taken, not on being targeted; a hit absorbed whole procs nothing, which is what players expect of a shield. B would leave a 0-damage hit firing "on damage".
**Answer:** **A / A**, by the reference-backed default (2026-11-04). Crown may change either.
**Notes for Claude:** built in B-042j3 (desktop). As built: `SkillEffectClassification::IsReflect`; `BuildRuntimeFromPayload` keeps the payload's own element on a reflect; `ReflectShareOfHit` sums the reflects whose element is unscoped or the hit's; the text names the element. The unguarded impact's `OnDefenseResolved(None)` is broadcast by `ApplyOneImpact` after `ApplyHit`, only for `DamageDealt > 0` (`FPendingDefenseContext::bTakeDamageOutcomePending`); guards still fire at defense time. Known gap, as before: only melee impacts resolve a defense outcome, so a spell hit never fires On Take Damage (B-043's event tags are where that lands). `PreviewDotTickDamage` returns the next tick after the holder's absorbers (`UWoRTurnEffectTracker::PreviewAbsorb`, spending nothing); the AI's lethal checks read it, so a DoT whose first tick a Ward eats is not "lethal" while the Ward stands. `BuildupPerTick` after a stopped tick is unchanged (Q-042j2 A) until PIE says otherwise. **Desktop review notes:** no headless spec drives the melee impact flow (`ResolveImpactDefense` / `ApplyOneImpact` are private, inside an execution context), so the deferred outcome is PIE checks 3-5 of `docs/PIE/B-042j3.md`, as rules 7 and 8 were for B-042j2. Consequences of A(b) to know: any impact that did 0 damage (a status-only moment, a hit the floor or resistance took to 0) fires no On Take Damage, not only an absorbed one; a partial absorber stop fires both On Guard (rule 7) and On Take Damage; an On Take Damage shield no longer catches the very hit that woke it. A reflect's Generic element means unscoped (a Ward's Generic means the cast element, Q-042j2); a reflect granted by a Fire spell is no longer tagged Fire. The AI's cleanse check reads the next tick after the absorbers and the later ticks bare.

### Q-273 — Does the Ice damage tag sit under Water?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-273) · **Blocks:** —
**Question:** The native tag was `DamageType.Ice`, a sibling of the elements. Should it be `DamageType.Element.Water.Ice`, so anything listening for Water damage also hears Ice?
**Options:** **A** (as built) nest it under Water. **B** keep it on its own.
**Recommendation:** A. The deckbuilder makes Ice "a damage type of Water" (`wor-deckbuilder/docs/reference/02-enums.md`), and D-029 / ED-04 key Ice to Water. Pokemon-style sub-types and Path of Exile's damage conversion both let a sub-type count as its parent for "on hit" effects, which players read as expected. Nesting is free now (no content uses the tag) and costly later. Resistance is unaffected: an Ice hit still reads Ice resistance alone (Q-145b). Not lore.
**Notes for Claude:** applied in B-273 (`refactor/B-273-hit-kind`). If any asset referenced `DamageType.Ice` it needs a tag redirect; none is known (C++ and Config checked, Content not searchable).

### Q-275 — Element-keyed effects: which elements, and whose element?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-275) · **Blocks:** —
**Question:** The new keyed members `GrantElementImmunity` and `ApplyDOTOnHit` carry an element. (1) May an on-hit DoT be of an element with no old member (Earth, Wind...), or only Fire (Burn) and Water (Chill)? (2) When the authored effect names an element and the spell has another, which wins?
**Options:** **A** (as built) any element: Fire and Water become the old Burn / Chill members, any other stays keyed and deals a DoT of its element; the authored element wins, and None or Generic (inherit) takes the spell's element. **B** only Fire and Water; others refused by validation.
**Recommendation:** A. Divinity: Original Sin 2 and Path of Exile let damage over time come in any element and both are praised for build variety; the deckbuilder keys its effects by `Affinity` the same way (`wor-deckbuilder/docs/reference/02-enums.md`). The authored element winning matches Generic meaning inherit (`ESpellElement.h`). The old per-element members stay usable until content moves. Not lore.
**Notes for Claude:** applied in B-275 (`refactor/B-275-keyed-effects`). Size and length of a non-Fire/Water on-hit DoT are named constants in `SkillEffectManager.cpp` (`ON_HIT_DOT_DEFAULT_DAMAGE`, `ON_HIT_DOT_TURNS`). Retiring the old members waits for content to move.

### Q-294 — One palette for HUD and VFX, or a brighter one for VFX?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-294) · **Blocks:** —
**Question:** D-106's palette is tuned for text and bars. `ElementColors` also feeds world colour (infusion glow `InfusionVFXComponent.cpp`, trial doors `TrialDoor.cpp`, the arena tint `EncounterComponent.cpp`, hybrid blends `HybridSpellColors.cpp`). Fire drops from pure red to a deep red (L* 40), Earth from yellow to ochre, so those may look dimmer. Keep one palette, or add a separate VFX colour set?
**Options:** **A** (as built) one palette everywhere; if a glow reads too dim, raise its emissive intensity, not its hue. **B** a second, brighter VFX palette.
**Recommendation:** A. The analysis (§3a caveats, §3b) advises against forked palettes: every material and VFX would need both, and the hue is what players learn. Games that read well for colour-blind players (Honkai: Star Rail, Persona 5 Royal) keep one element colour and carry the rest with icons and brightness. Not lore.
**Notes for Claude:** applied in B-294. If Crown's PIE pass finds a glow too dim, raise `EMISSIVE_INTENSITY_*` (`HybridSpellColors.cpp`) or the material's emissive multiplier for that element.

### Q-297 — Do Emerald bonus turns wait at the 2:1 cap?
**Status:** ANSWERED · **Raised:** 2026-11-03 (B-297) · **Blocks:** —
**Question:** D-052 says an Emerald bonus turn still respects the 2:1 cap (D-049). ET-12 says an S Emerald grants two turns back to back at once. Used on the holder's own turn, that is 3 turns in a row before the opponent acts, past the cap. Which wins?
**Options:**
- **A** bonus turns ignore the cap (as built): an Emerald is a spent consumable, so it buys turns past the speed limit. ET-12 stays as written.
- **B** a bonus turn waits at the cap: it fires once an opponent has acted. An S Emerald's two turns come one before and one after the opponent's next turn (ET-12 changes).
- **C** an S Emerald grants one bonus turn plus one turn of delay removed, so it never makes 3 in a row.
**Recommendation:** A. Items that grant extra actions beyond the speed system, such as Octopath Traveler's Boost and Final Fantasy X's Quick Hit / Haste stacking, are well received because they feel like a payoff for spending a resource. The cap's job (D-049) is to stop stacked speed stats locking enemies out, and a one-off consumable can't do that. It keeps ET-12 and the current specs unchanged. Not lore, but it changes a ruling either way (D-052 or ET-12), so it's Crown's call.
**Notes for Claude:** B-297 caps speed picks and Wind yields; pinned turns (Bonus and Execution) already count toward the streak (`TurnsSinceOpponent`), so a ritual's Execution turn can push the caster's next normal turn after an opponent's. The cap is read per combatant: at most 2 turns in a row, restarting when anyone on the other side acts, plus ratios capped at 2 (the long-run share per turn of the slowest). For B, skip a ready Bonus entry whose holder is at the cap in `AdvanceSimState`'s winner scan.
**Answer (Crown):** **A** (2026-11-03): bonus turns ignore the cap; ET-12 stays (an S Emerald's two turns are back to back). This changes D-052's "still respects the 2:1 cap". Applied in B-297b (`fix/B-297b-bonus-cap`): no scheduler change, the ruling replaces the TODO and `WoR.Turns.TurnCap` locks it in.

### Q-297b — A Wind delay the cap blocks: spent, or kept?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-297) · **Blocks:** —
**Question:** In a 1v1 where the opponent is twice as fast, the delayed one's next-in-line is always at the cap when the delay would apply. Does the delay wait (and land suddenly later, e.g. when speeds change) or is it spent?
**Options:** **A** (as built) spent: the place is used up without moving, so the cap wins and nothing lingers. **B** kept until it can apply.
**Recommendation:** A. D-049 says Wind acts within the cap. Turn-delay effects in CTB games such as Final Fantasy X's Delay Attack and Honkai: Star Rail's action delay are read on the timeline when they land and don't bank for later; a delay that fires many turns later would read as a bug. Not lore.
**Notes for Claude:** applied in fix/B-297-turn-cap (`AdvanceSimState`, the Wind yield block). Spec `WoR.Turns.TurnCap`.

### Q-279 — Character-form meter: who counts, and how untiered pieces credit
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-279) · **Blocks:** —
**Question:** A won fight fills a form's meter from what the party wore. Whose pieces count, and do skills (which carry no tier yet) need a tier match?
**Options:**
- **A** (as built) every local party member counts, AI companions included; the fight credits the **best-matching** member (not the sum, so splitting a set across members doesn't beat wearing it). Pieces without a tier (spells, abilities) match on the asset alone.
- **B** only the player-driven character counts.
- **C** sum the party's matches.
**Recommendation:** A. Final Fantasy IX teaches abilities from equipped gear to any party member after each won battle, and players liked that the whole party made progress; Mortal Shell's shells also unlock through use, not a single carrier. Best-not-sum keeps the meter about wearing one character's whole loadout. Skill tiers join when loadouts carry them. Not lore.
**Notes for Claude:** applied in feature/B-279-character-forms (`UCharacterFormSubsystem::RecordFightWonWith`, `CharacterFormMeter::GetFightFill`).

### Q-227 — Co-op travel: can a client move the group to another level?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-10-27 (B-227) · **Blocks:** —
**Question:** On a listen server, level changes now take every player along (seamless server travel). What happens when a client walks into a trial door or a fight starts on their screen?
**Options:**
- **A** (as built) only the host moves the group. A client's own travel call is refused with a warning, and its requests reach the host through the input RPCs (B-229).
- **B** let any player's trigger move everyone.
**Recommendation:** A. Unreal's server-authoritative model only lets the server travel (`ServerTravel`). Co-op games with a host such as Deep Rock Galactic and Divinity: Original Sin 2 let clients vote or ready up, and the host's game moves the group. That keeps one source of truth for the run state. Not lore.
**Notes for Claude:** applied (feature/B-227-seamless-travel, UNBUILT). The hub's Blueprint game mode still needs "Use Seamless Travel" and `AWoRGameState` set in the editor before hub <-> trial keeps clients.

### Q-229 — Co-op: is the infusion commit its own server message, or part of the menu pick?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-229) · **Blocks:** —
**Question:** B-229 sends defense presses, the infusion commit and the menu pick to the server. Today the infusion source and level are chosen in the target picker and stamped on the action at confirm (B-034); the hold-to-charge `UInfusionChargeManager` is not on any live path (`InfusionConstants.h:44`). Does the infusion commit need its own Server RPC?
**Options:**
- **A** (as built) the infusion commit rides inside the pick (`FCombatPickRequest::InfusionSource` / `InfusionLevel`); the server clamps the level to 0..2 and keeps it only on spells and abilities. One reliable message per command.
- **B** a separate `Server_CommitInfusion` before the pick.
**Recommendation:** A. The project's co-op network defaults (perf audit, Backlog co-op section) are "reliable server RPCs only for commands", and the usual Unreal shape is one validated server RPC per player order: the command carries everything needed to run it, so the server never holds half an order. Two messages could arrive with a stale level between them. If hold-to-charge comes back, its release becomes the level in the same pick. Not lore.
**Notes for Claude:** applied in feature/B-229-input-rpcs (UNBUILT): `FCombatPickRequest`, `ACombatPlayerController::Server_SubmitMenuPick`.

### Q-232 — Run state and party on the GameState / PlayerState: what this slice does
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-232, cloud) · **Blocks:** —
**Question:** B-232 moves the run state to the GameState and the party to PlayerState + GameState, with Q-21-audit's seats. The run lives across level travel and a GameState lives for one level; the host's HUD opens the command menu for every player-driven member. How far does this unbuilt slice go, and which character is "a player's own"?
**Options / as built:**
- (1) **A** the subsystems stay the run's owner across travel; the GameState's `URunStateComponent` copies the run and the side's roster when each level starts (server) and replicates them; reads go through its `Get*` helpers, which answer from the subsystem when there is no GameState (standalone, specs). The command menu's routing to the commanding machine, the other run readers, found features / memories / run levels / Gold and the recruit filling a spot move to **B-232b**. **B** everything now.
- (2) **A** a player's own character is the one its pawn plays (claimed when the pawn is set, carried by seamless travel); every other non-AI member is unclaimed and rotates. Solo: one player, so it commands every member, as before. **B** each player picks characters in a lobby.
**Recommendation:** (1) A: Unreal's own split (Lyra, the ShooterGame sample): GameInstance subsystems survive travel, the GameState replicates what the current level's players share. (2) A: it is the deckbuilder's seat rule as Q-21-audit reads it (a player's own seat, empty seats rotate in seat order) with no new screen; a lobby can come with B-233's invites.
**Answer:** **A, A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-232 (unbuilt); B-232b added. Until B-232b, a 2-player host still sees the menu for a client's member; its pick is refused (`NotControlled`) and the client answers with `wor.Net.SendDefendPick`. The roster's AI seat is B-346's `FPartyMember::bAISeat` (dev merged in on the desktop); the roster follows the party through `OnPartyChanged`.

### Q-232b — Seats in practice: a fight restarts the rotation; a character has one claimant; a pawn swap moves the claim
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-232, desktop review) · **Blocks:** —
**Question:** B-232 left three edges open: when does the side's rotation counter reset (the header said per fight, the code reset it per level); can two players claim one character (identical pawn classes share a `CharacterData`); does a player keep a character after its pawn changes?
**Options:** (a) **A** the rotation restarts at every `StartCombat` / **B** it runs on across a level's fights. (b) **A** a claim another player already holds is refused (first come, logged) / **B** the newest claim wins. (c) **A** a pawn swap releases the old pawn's character and claims the new one / **B** claims are sticky until travel.
**Recommendation:** A / A / A. Board games restart seat order each round of play (Gloomhaven, Spirit Island: the turn marker resets per scenario / round), so a fight starting fresh is what players expect; one owner per piece is every tabletop's rule; and a swap of character means the old one is back on the table for the rotation.
**Answer:** **A / A / A**, by the reference-backed default (2026-11-04). Crown may change any. Seat order is ascending player id (the same on every machine).
**Notes for Claude:** built in B-232's desktop review (`URunStateComponent::ResetRotation` from `StartCombat`, `AWoRPlayerState::ClaimCharacter` / `ReleaseCharacter`, `HandlePawnSet`).

### Q-229b — Co-op before B-232: which characters may a player command?
**Ended for the roster by B-232** (2026-11-04): a roster member follows the seat rule (Q-232); off the roster the interim rule stays.
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-229) · **Blocks:** —
**Question:** The server must check that a pick or a Guard comes from a player who controls that character. Characters aren't assigned to players until B-232. What does the check accept until then?
**Options:**
- **A** (as built) the player's own pawn, an actor it owns, or any player-driven combatant (shared party control). Enemies and AI allies (bot-driven pawns) are always refused, and the character must have the turn.
- **B** only the player's possessed pawn (a client possesses nothing in battle, so a client could never act before B-232).
**Recommendation:** A, as a stopgap. B-229's done-when needs a client's pick and Guard to work, and B would block both. Baldur's Gate 3 and Divinity: Original Sin 2 assign each party member to one player, which is what B-232 builds (`ControlsActor` then drops the shared rule). Not lore.
**Notes for Claude:** `ACombatPlayerController::ControlsActor` (`TODO(B-232)`); the defense press uses the first open-window player defender (`UDefenseSystem::GetActiveDefenderForLocalPlayer`) until B-232 picks the sender's own.

### D-162 — Cinematic window, then a camera that lets you defend
**Status:** ANSWERED (Crown, 2026-11-05, via the stand-in brain) · **Raised:** 2026-11-05 · **Blocks:** B-370, B-371
**Answer (Crown):** a skill's montage carries a **cinematic notify with a range**: inside the range a cinematic camera plays; when it ends, the camera passes to a normal camera. The reason is co-op: the camera must leave each player **ready to retaliate** (defend in time).
**As designed (`Design/SkillPresentationPipeline.md` §4):** the range is an anim notify state. At its end, every machine whose own character is a target gets the **Defence view** (behind that character, the attacker in front); machines with nothing to defend get the wide watch view. The window must end at least `MinDefenseReadSeconds` before the first defendable moment (first Impact or Cast, minus its Telegraph lead). A viewer with nothing to defend may keep the cinematic to the end. Changes `Design/CombatCamera.md` §2 "Defence: probably none, play-test first".
**Reference check:** *deckbuilder*: no real-time defense, no rule. *Games*: Expedition 33's enemy-turn camera keeps the defending party member in front of the attacker, and its parry / dodge timing is widely praised as readable; its showy skill cameras play when nothing has to be defended.
**Notes for Claude:** jobs B-370 (window and hand-off), B-368 (the rule as a spec). The per-viewer hand-off on a client needs the action replicated to it (B-228b).

### Q-369 — Impact VFX: who chooses them, and what each outcome shows
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-05 (B-369) · **Blocks:** —
**Question:** (1) Is the visual on a melee Impact frame placed by the animator (a VFX notify) or chosen by code from the outcome? (2) What does each outcome show?
**Options:** (1) **A** code chooses by outcome; animators place timing only. **B** animators place a VFX notify per hit. (2) **A** Hit: element burst · Crit: larger · Guard: steel spark · Perfect Guard: the existing flash · Dodge: a small whiff or nothing. **B** one hit visual for every outcome.
**Recommendation:** A / A. Lyra's GameplayCues pick an effect per result; Sekiro and Expedition 33 owe much of their feel to a distinct spark or flash per defense result. B needs work on every montage and can't know the outcome in advance.
**Answer:** **A / A**, by the reference-backed default (2026-11-05). Crown may change either. Fallback: skill's Impact entry → element default → generic; spawned at the target's `HitPoint` socket.

### Q-369b — Impact visuals as built: whose defaults, and a spell's own impact
**Status:** ANSWERED (Crown, 2026-11-08; changed from the reference-backed default) · **Raised:** 2026-11-07 (B-369, cloud) · **Blocks:** —
**Question:** Q-369 puts the element and outcome defaults in `CosmeticsData`, but every character has its own. (1) Whose: the attacker's or the target's? (2) A projectile / AOE already draws the skill's Impact-role entry when it lands; does the outcome add a second hit visual? (3) A melee skill whose montage already plays its Impact entry through a VFX notify would now show it twice.
**Options / as built (A):** (1) the **target's** CosmeticsData, where the Perfect Guard flash already lives (a Guard spark and a Dodge whiff belong to the defender); (2) no: a projectile arrival's Hit / Crit adds nothing (the projectile plays the Impact entry; AOE and Instant arrivals get the chain), its Guard / Dodge visual still shows; (3) flagged in `docs/PIE/B-369.md`: such a VFX notify should be removed (timing only, Q-369 (1)). **B** the attacker's CosmeticsData.
**Recommendation:** A. Lyra's GameplayCues play hit and block effects on the receiving actor; Sekiro's deflect spark and Expedition 33's parry flash are the defender's. One impact visual per hit keeps it readable.
**Answer:** **A**, by the reference-backed default (2026-11-07). Crown may change it.
**Notes for Claude:** built in B-369 (`ImpactVisuals::Choose`, `SpawnForImpact`, called from `UActionExecutor::ApplyOneImpact`).
**Answer (Crown, 2026-11-08), changed:** three layers. (1) The skill's **effect** (cast, projectile, slash) is on the skill. (2) The **impact**, Hit and Crit included, is **on the skill**: every delivery (melee, projectile, AOE, instant) plays the skill's Impact entry (its CritImpact entry on a crit if it has one), with the **element default as the fallback** (`UImpactVisualDefaults`), so a fireball's impact is always fire. (3) The **defence outcome** (Guard, Perfect Guard, Dodge) comes from the **defender's** CosmeticsData and is a **cosmetic slot**: a cosmetic can swap it (Crown's example: a transmutation circle appears when you land a parry); part of the parked skins / cosmetics work. Before: the hit and crit defaults lived on the target's CosmeticsData too.

### Q-370 — Cinematic window details
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-05 (B-370) · **Blocks:** —
**Question:** (1) The least time between the window's end and the first defendable moment. (2) A montage with no range placed. (3) Several of my characters targeted.
**Options / defaults:** (1) **0.75 s**, `TODO: tune` in PIE. (2) **A** start to wind-up end, clamped by (1); **B** no cinematic. (3) **A** frame all my targeted characters and the attacker; **B** frame the first only.
**Recommendation:** A where offered: a skipped reaction is worse than a shorter cinematic; seeing every one of your threatened characters is what lets you choose who to guard.
**Answer:** **0.75 s / A / A**, by the reference-backed default (2026-11-05). Crown may change any.

### Q-370b — "Wind-up end" before the bone analysis exists
**Status:** ANSWERED (confirmed by Crown, 2026-11-08) · **Raised:** 2026-11-07 (B-370, cloud) · **Blocks:** —
**Question:** Q-370 (2) runs a montage with no range from its start to the wind-up end. The wind-up end comes from the bone analysis (`SkillPresentationPipeline.md` §1, B-373), which is not built. What counts until then? And does the Defence view come when no cinematic sequence plays (none exist yet)?
**Options / as built (A):** (1) the end of the skill's `RitualCastMontage` leg (the authored wind-up) when it has one; with none, the window is bounded by the read rule alone (ends 0.75 s before the first defendable moment). (2) yes: a defending viewer gets the Defence view at the window's end whether or not a sequence played, so solo PIE shows the hand-off today. **B** no window without a placed range or an analysed wind-up; no hand-off without a sequence.
**Recommendation:** A. Expedition 33 frames the defending character behind its back for every enemy attack, cinematic or not, and its readable parries are praised for it; the ritual leg is already the authored lead-in, so it is the nearest true wind-up.
**Answer:** **A**, by the reference-backed default (2026-11-07). Crown may change it. B-373's analysed wind-up end replaces (1) when it lands.
**Notes for Claude:** built in B-370 (`FCombatCameraRules::ReadWindowTiming`, `UCombatCameraDirector::ScheduleDefenceHandOff`).
**Confirmed by Crown, 2026-11-08:** kept as built: "every enemy attack on you gets a Defence view, an angle that lets you see the attack properly, like Expedition 33."
**Reference fight (Crown, 2026-11-08):** Expedition 33, **Maelle vs Painted Maelle**, a mirror match (the same moveset on both sides), so it shows every camera moment: the attack, the enemy attack on you, the parry, the counter. Study what the camera does at each moment and build our own rules: camera behaviour only, never copying its shots, scene or assets.
**Cinematic sequences are optional (Crown, 2026-11-08):** the Defence view on every enemy attack plus B-371's shot patterns cover normal skills; a hand-made `CameraSequence` is only for big moments (ultimates, boss finishers).

### Q-372 — What a shot must show, and how much edge to keep free
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-372, cloud) · **Blocks:** —
**Question:** B-372 checks that each code-built shot frames the action. Which points must each moment show, and how close to the screen's edge may they sit?
**Options / as built (A):** wind-up and cast: the caster and every target; impact: its (first) target, which the shot is about; spread: every target. A 5 % margin of the half-width / half-height stays free (TV-safe framing, the broadcast "action safe" area that games keep HUD and focus inside). **B** every moment shows the caster and every target.
**Recommendation:** A. Expedition 33's impact shots frame the struck enemy close, with the attacker out of frame, and its spread shots pull back to the whole group; checking the caster on an impact would refuse the look B-371 is built for. The action-safe margin is standard practice for anything that must read on a TV.
**Answer:** **A**, by the reference-backed default (2026-11-08). Crown may change it; the margin is a named constant (`CameraFraming::SCREEN_MARGIN`).
**Notes for Claude:** built in B-372 (`CameraFraming::GetRequiredPoints`, `IsOnScreen`). Review fix: the wind-up's height scales with the style (a Close wind-up framed the caster below the screen).

### Q-371 — Skill cameras: code-built shots instead of template sequences
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-05 (B-371) · **Blocks:** —
**Question:** D-074 chose template sequences by skill type. Build those templates as code-built shot patterns timed by the notifies (no Level Sequence asset), keeping hand-made sequences for signature moves?
**Options:** **A** code-built patterns plus per-skill tuning; sequences for signature moves only. **B** template Level Sequences, as B-157 planned.
**Recommendation:** A. It keeps D-074's split (shared patterns, hand-made signatures) as Persona 5, Octopath Traveler and Honkai: Star Rail use it, but needs no editor work per pattern, fits any animation length, and can be checked by specs. It unblocks B-157.
**Answer:** **A**, by the reference-backed default (2026-11-05). Crown approves the look of the patterns in PIE (B-157).
**Note (Crown, 2026-11-08):** cinematic sequences are optional: the Defence view on every enemy attack (B-370) plus these shot patterns cover normal skills; a hand-made `CameraSequence` is only for big moments (ultimates, boss finishers). Reference fight for the look: Expedition 33, Maelle vs Painted Maelle (camera behaviour only).

### Q-373 — Notify placement tool
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-05 (B-373) · **Blocks:** —
**Question:** Build automatic notify placement as Unreal Animation Modifiers or as an editor Python script?
**Options:** **A** Python script under `Scripts/editor/`, run through unreal-mcp. **B** Animation Modifier classes (need a new editor module, or a Blueprint `.uasset`).
**Recommendation:** A: plain text in git, re-runnable, no new module (the project has one runtime module). Move to B later if designers want it inside the animation editor.
**Answer:** **A**, by the reference-backed default (2026-11-05). Crown may change it.

### Q-064a — Ice break: what it slows, how big, which immunity
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-064a, cloud) · **Blocks:** —
**Question:** D-029 said a full Ice bar slows turn speed; D-090 later said Ice's break does what Water's does (Action Speed and Spell Speed slow for 1 holder turn) **and deals damage**, its size a named %. What exactly does the Ice break apply, how big, and which immunity stops Ice?
**Options / as built (A):** **A** Water's slow (Action Speed + Spell Speed, 30%, `ICE_BREAK_SPEED_SLOW_PERCENT`) for `STATUS_CAP_TURNS` (1 holder turn), plus **10% of the holder's max HP once, on landing** (`ICE_BREAK_DAMAGE_MAX_HP_FRACTION`; can kill, like Reality Burst); no immunity of its own: an Ice hit is keyed Water, so **Water immunity blocks Ice buildup** (SB-13), and no break in this game grants an immunity afterwards. / **B** D-029's first idea, a Turn Speed debuff (moves turn order). / **C** the damage as a tick each turn, like Burn.
**Recommendation:** A. D-090 already rules the slow (it supersedes D-029's turn-speed note, and D-056 keeps turn order on Turn Speed alone), and the deckbuilder's guideline is "Ice is a heavier, slower Water" (`02-enums.md`, "Ice"). For the damage, Elden Ring's **Frostbite** is the closest well-received model: a full frost bar deals 10% of max HP (plus a flat amount) at once and leaves a debuff (20% more damage taken), and it is one of its most-used statuses (Fextralife Elden Ring wiki, "Frostbite"). Pokémon Legends: Arceus also turned freezing into **Frostbite**, chip damage plus a weakened offense, replacing the all-or-nothing freeze players disliked (Bulbapedia, "Frostbite (status condition)"). (Its Frostbite is a per-turn tick, so it argues more for C than A; Elden Ring's one-off burst is the model taken.) A one-off hit keeps Ice distinct from Burn's tick (C), and B would undo D-056.
**Answer:** **A**, by the reference-backed default (2026-11-09). Crown may change it; both sizes are named constants marked `// TODO: tune`.
**Notes for Claude (as built):** B-064a: `ESkillEffectType::IceBreak` (appended) is the Ice row's `BreakTrigger` (`ElementTable.cpp`); its `BreakTable` row applies `ActionSpeedDebuff` + `SpellSpeedDebuff` and `FBreakRow::DamageShareOfMaxHP`, dealt by `USkillEffectManager::ApplyTriggeredSkillEffect` through the same helper as Reality Burst. The brief's "Ice row's Immunity = GrantWaterImmunity" was **not** built: that column is what an item grants and what blocks an element's buildup, the Ice row's element is None (Ice is no element axis), and setting it breaks `WoR.Effects.Keyed`; Water immunity already blocks Ice through the hit's Water key. The player-facing name is Q-064a2. The break damage ignores resistance, as Reality Burst's does (Q-064). The Ice flag follows the deckbuilder's rule 75 (Water or Generic key; another key is a validation note), after review.
**Review notes (desktop, 2026-11-09, as built; Crown may change):** the break's 10% max-HP damage ignores the holder's Ice resistance and lands even when the slow is refused (like Reality Burst's share: the full bar is the gate); an Ice break's slow shares Water's break id (both keyed Water), so the two refresh each other rather than stack (D-012).

### Q-333 — Seven balances: the prices D-125 left open
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-333, cloud) · **Blocks:** —
**Question:** D-125 names the seven balances and which essence pays for what, but not: (1) whether buying a crystal or stone now costs its essence (stones were Prisms-only, and with spells no longer charging pillar essence per scaling grade, Pillar would have no use otherwise); (2) what a spell with no element (None) costs; (3) what replaces the half "Unknown" (Reality) co-cost on every upgrade, now that Reality essence retires; (4) what an evolution's purchase co-cost becomes; (5) conversion of old typed balances.
**Context:** `Public/Currency/EconomyYield.h` (`GetCrystalEssence`, `SpellHasElement`, `GetElementalCoCost`, `ELEMENTAL_CO_COST_DIVISOR`); `Private/Currency/EconomyService.cpp` (`BuildCartCost`, `TryLevelUpEntry`).
**Options / as built:** (1) **yes**: a crystal costs Prisms + its essence at tier (`TYPED_ESSENCE_BUY_*`): a gem (Quartz too) Elemental, a stat stone Pillar, an ability stone Skill. (2) **Skill only**, as D-125 rules for a non-elemental ability; Generic counts as elemental (it takes the caster's element). (3) the co-cost becomes **half the step in Elemental, charged only on items with an element** (evolutions; spells with an element). Weapons, adapters and abilities level on Gear / Skill alone. Downgrades still don't refund it. (4) **Elemental at tier + half again** (the old ½ Reality folded into Elemental). An element-agnostic evolution (None, e.g. Quartz) has no element: Prisms only to buy, Gear only to upgrade, and it dismantles into Gear essence (review fix). (5) **none**: the same numbers carry over (the typed ladders become the Elemental / Pillar / Skill ladders) and pre-B-333 saves are wiped (save version 11, D-060), so nothing converts.
**Recommendation:** as built. Monster Hunter crafting costs zenny plus the material of the item's kind, and Genshin Impact's talent upgrades cost Mora plus an element/region-specific book while weapon levels use generic ore: an element-tied item takes the element material, generic gear doesn't. Elden Ring's weapon upgrades need smithing stones and runes, no element material. That is D-125's "Elemental pays for anything with an element" applied to buying and upgrading.
**Answer (Crown, 2026-11-03, via the brain):** accept it until B-073 (approved by the reference-backed default): a pre-release build, `wor.Wallet.Add` covers testing, and run drops (B-073) become the essence source. **No starting grant.**
**Note for Crown:** with (1), gems cost Elemental, and a fresh v11 save starts every balance at 0, so the first gem can only be bought after dismantling something (or with `wor.Wallet.Add` in testing). Say if a starting grant or Prisms-only gems are wanted.
**Notes for Claude:** applied in B-333. This changes D-105 (Quartz essence now Elemental) and the old "crystals are Prisms-only" note (`EconomySystem.md`). To undo (1), drop the `AddEssence` line in `BuildCartCost`'s crystal branch; to put the co-cost back on every upgrade (3), pass `true` for `bHasElement` in every `TryLevelUpEntry` call. D-094's run drops of "the upgrade co-cost essence" (B-073, not built) now mean Elemental Essence.

### Q-307 — A broken evolution seat: still an infusion source?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-307) · **Blocks:** —
**Question:** B-307 makes a broken crystal or evolution push no element (CL-24). A broken adapter crystal is also not offered as a source (Q-163 = B). Should a broken primary evolution likewise stop being offered, or stay offered as an elementless infusion?
**Options:** **A** (as built, today's behaviour) still offered, pushes no element. **B** not offered, like a broken adapter.
**Recommendation:** A for now: no behaviour change beyond CL-24, and the evolution seat is the Resonator's core, so taking the option away mid-fight is harsher than a broken ring. Revisit with B-309 if PIE shows it confuses. (Games that keep a broken tool usable at reduced effect: Breath of the Wild's last hit, Monster Hunter's sharpness.)
**Notes for Claude:** applied in B-307 (`ResolveInfusionSource`, Evolution case, `bUsable = true`).

### Q-308 — B-308's in-memory one store: now, or with B-312?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-308) · **Blocks:** —
**Question:** B-308 asks for `UInventoryComponent::OwnedGear` with weapon / adapter views plus save v5. Today ~130 call sites read and write `Weapons` / `Rings` directly (and Blueprints may), so an `OwnedGear` list now needs a two-way sync with them, and B-312 then replaces the per-member copies with views over the pool store anyway.
**Options:** **A** (as built) B-308 does save v5 (one gear list, v3 / v4 still load); B-312 builds the one in-memory store with weapon / adapter views over the pool. **B** add `OwnedGear` now with a sync to `Weapons` / `Rings`, removed again in B-312.
**Recommendation:** A: build new alongside old without a throwaway layer (the strangler-fig pattern, Fowler; CLAUDE.md "incremental"). No player-facing difference.
**Notes for Claude:** applied in B-308; B-312's row now carries `OwnedGear`.

### Q-311 — Custom loadouts: the open details
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-311) · **Blocks:** —
**Question:** D-111 keeps up to 5 custom loadouts per character and makes lore loadouts read-only. Three details: (1) a lore loadout can still be edited in play; are those edits blocked, or just not kept? (2) Is the active loadout remembered across spawns? (3) A loadout made during a run?
**Options / as built:** (1) **not kept**: edits to a lore loadout last until the next spawn; copying it (Duplicate) makes a kept custom one. (2) **not remembered**: each spawn starts on the asset's default loadout. (3) **dropped** at the run's end (the run uses its own preset).
**Recommendation:** as built. Monster Hunter's equipment sets: the gear you wear changes freely, a set is kept only when you save it; Destiny 2's loadouts likewise save on an explicit action. Remembering the active loadout is a small follow-up if PIE shows players miss it.
**Notes for Claude:** applied in B-311. If Crown wants lore loadouts locked, gate the loadout edit calls on `bLore`.

### Q-224 — Elite rank: where it sits and whether it can be fled
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-224, cloud) · **Blocks:** —
**Question:** The Decided list gives Elite enemies x1.5 HP, but `EEncounterRank` (D-091) only had Normal / Mini-boss / Boss. Elite had to be appended after Boss (the enum is authored on encounters, so the old values can't move). Does an Elite fight count as a normal fight for Flee, and does it rank below a mini-boss when several teams are caught in one arena?
**Context:** `Public/Combat/Encounter/EEncounterRank.h` (Elite appended; `EncounterRankSeverity` orders Normal < Elite < Mini-boss < Boss); `Public/Combat/FleeRules.h` (`CanFleeRank`); `Private/Combat/Encounter/EncounterComponent.cpp` (`HarderEncounterRank`, "the hardest rank rules the fight"); `TrialGate::ApplyEnemyRankHealth`.
**Options:** **A** (as built) Elite is a beefier normal fight: fleeable, below a mini-boss, x1.5 HP. **B** Elite can't be fled, like a mini-boss.
**Recommendation:** A. Hades' elite rooms and Slay the Spire's elites are stronger normal encounters, not bosses; D-091's "flee a normal fight, not a mini-boss or boss" wording keeps its meaning. No encounter is authored Elite yet, so nothing changes in play until one is.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-224. If B, flip `CanFleeRank` and ET-21.

### Q-224b — Base crit x1.25: how fast the crit-damage stat reaches x1.5
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-224, cloud) · **Blocks:** —
**Question:** With `CRIT_DMG_BASE` 1.0 -> 1.25 and the stat cap kept at x1.5, the stat ramp has half the room. Keep the old per-point rate (the cap is hit at half investment, the rest is wasted) or derive the rate from (cap - base) so full investment lands on the cap, which also halves what each gear crit-damage point gives?
**Context:** `Public/Combat/CombatConstants.h` (`CRIT_DMG_BASE`, `CRIT_DAMAGE_STAT_CAP`, `CRIT_DAMAGE_PER_POINT`); `Private/Character/CharacterDataComponent.cpp` `GetStatLayers` (CritDamage: the same per-point for the stat ramp and the gear factor).
**Options:** **A** (as built) `CRIT_DAMAGE_PER_POINT = (CRIT_DAMAGE_STAT_CAP - CRIT_DMG_BASE) / STAT_DERIVE_DENOM`: full investment = x1.5, no wasted points; a gear crit point gives half what it did. **B** keep `STAT_MULT_PER_POINT`: gear unchanged, the stat caps at half investment. **C** raise the stat cap to x1.75 and keep the rate (changes the Decided "x1.5 stats" cap).
**Recommendation:** A: the header's own rule ("per-point constants derive from (cap − base) so max investment hits the cap exactly") and the Decided caps both hold. Monster Hunter's Critical Boost likewise adds a fixed +15% in three steps over the 1.25 base.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-224. If B or C, change one constant.

### Q-321 — Per-character gear: who owns what nobody owned

**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-321) · **Blocks:** —
**Question:** D-117 gives each member its own gear. Three cases have no owner: (1) a run-only recruit (B-076) brings no gear; what does it draw, and who owns what it picks up? (2) a piece in an old save that nobody wears; (3) gear banked by a debug command.
**Options / as built:** (1) the recruit draws the **whole armoury** (it would otherwise fight empty-handed); what it gets goes to the **party leader**. (2) and (3) go to the **party leader** (the first member), logged.
**Recommendation:** as built. Final Fantasy X-2 / Dragon Quest guest members borrow from the party's stock and leave nothing behind; a temporary member owning gear would lose it when they leave. The leader is the player's own character, the natural default holder (Dragon Quest's bag).
**Notes for Claude:** applied in B-321. B-323's give can move a piece to anyone; if Crown wants the recruit to own its pickups, drop the `bDrawsWholeArmoury` branch in `PushGearToPool`.

### Q-279b — Skins: who wears one, and where the base body changes

**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-279b) · **Blocks:** —
**Question:** (1) In a party of several characters, which one wears the player's skin and gets its bound bonus? (2) Where can the player switch Manny / Quinn after the start? (3) With no skin and Manny, should the game re-dress the pawn?
**Options / as built:** (1) **the player's own character**: the local party's first permanent member (a run-only recruit never). (2) **where skins switch**: the hub or a rest spot, never in a fight. (3) **no**: the authored pawn is left as it is; only a skin or Quinn re-dresses it. Combat actors aren't dressed yet (TODO with the HUD / co-op work).
**Recommendation:** as built. Mortal Shell: only the player's Foundling takes a shell; companions don't. Elden Ring changes the body only at the Roundtable Hold's mirror, a safe hub spot, which matches Crown's skin rule here (2026-10-28: hub and rest spots); one rule for both is simpler to learn.
**Notes for Claude:** applied in B-279b. A co-op host trusts a client's unlocked skin (TODO B-233+). If Crown wants the base body fixed after the start, drop the Manny / Quinn buttons from `wor.UI.Forms`.

### Q-224c — Rank HP: the whole fight, or each team

**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-224 desktop build) · **Blocks:** —
**Question:** B-224 multiplies every enemy's HP by the fight's single rank. When B-184 catches a Boss team with a normal team, the normal enemies get x6 too; a form's mini-boss teammates get x3. Should the rank's HP apply per team (or per mini-boss) instead?
**Options:** (A) per team: each caught team's own rank sets its members' HP; (B) as built: the hardest rank for everyone.
**Recommendation:** **A**. Final Fantasy XVI / Persona 5 boss fights with adds keep the adds at normal toughness; the boss alone carries the boss HP. BaselineNumbers' round targets (8-10 / 12-14) assume one boss, not a whole team at boss HP.
**Notes for Claude:** queued as B-224b (with the enemy HP by tier power TODO). The fight's rank still rules fleeing (D-091).

### Q-322b — Pouch details D-117 / Q-322 left open
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-322, cloud) · **Blocks:** —
**Question:** Three details of the pouch per character: (1) where a save from before B-322 puts the party's one pouch and any slots bought for it; (2) where an item added with no character (an enemy's drop into the pool, a debug add) goes; (3) whether a run-only recruit has a pouch.
**Context:** `Private/Pool/PoolSubsystem.cpp` (`AdoptLegacyCarriedItems`, `CarryOrStore` with `NAME_None`); `Private/Inventory/InventoryComponent.cpp` (`DrawSharedGear`, `InitializeFromPool`); B-321 sent an old save's unowned gear to the leader the same way (Q-321).
**Options / as built:** (1) **the party leader's pouch**, with the bought slots (B-321's rule for gear); (2) **straight to the shared storage**; (3) **yes, 10 slots** (a run-only recruit carries items like anyone; at run end its pouch goes to the shared storage (D-097: items are never thrown away), as its gear goes back to the pool; it stays banked, so recruiting it again brings no second set of starting items).
**Recommendation:** as built. Baldur's Gate 3 gives every companion, temporary ones too, a full inventory; what the party owned before goes to the character the player controls.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-322. If (3) should be "no pouch", bind run-only recruits to the leader's pouch instead.

### Q-323 — Giving: evolutions, and a giver who isn't in the level
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-323, cloud) · **Blocks:** —
**Question:** (1) D-117 says gear (weapons, adapters, evolutions) can be given. An evolution may be attached to a weapon or adapter, or sit in a loadout's primary evolution slot (D-116), so giving one needs a detach step. Give evolutions in B-323, or later? (2) The D-116 primary check reads the giver's spawned `UInventoryComponent`; when the giver isn't in the level (no pawn), nothing can check it. Refuse the give, or let it through and let the giver's next draw refill its primary?
**Context:** `Private/Inventory/GearGive.cpp` (`TryGiveGear`); `Private/Inventory/InventoryComponent.cpp` (`RefillActivePrimary`, `StripUnownedGear` at the draw); `Private/Pool/PoolSubsystem.cpp` (`GiveGear`).
**Options / as built:** (1) **weapons and adapters only**; an evolution gives "Evolutions can't be given yet" (TODO: with B-324's chest, which needs the same detach rule). (2) **let it through**: the owner changes; the giver's next draw strips the piece and refills its primary with a warning (B-320's guard), as an old save does.
**Recommendation:** as built. (1) keeps B-323 to one instance kind moving; (2) matches how B-321 treats gear that changed hands while a member was away. BG3 only allows trades between present companions, which the CommonUI screen can enforce later.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-323. If (2) should refuse, `TryGiveGear` returns a refusal when `FindMemberInventory` is null. Desktop build added two defaults: (3) a pouch stack **can** be given to a run-only recruit (gear can't): its pouch goes to storage at run end (B-322 `ReleasePouch`), so nothing is lost; (4) a receiver that isn't in the level gets no D-115 duplicate prompt at its next draw (the piece still arrives; the prompt comes from the live give). TODO: check for duplicates at the draw if Crown wants it.
**Added by B-324 (same defaults):** a run-only recruit can't be given gear nor take it from the chest (Q-321: it owns nothing, and `DismissRunMembers` releases wearers, not owners), and its whole-armoury draw skips chest gear; a put from an unspawned member releases any stale wearer.

### Q-312 — The store's views: switch every reader in one job, or prove the views first?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-312, cloud) · **Blocks:** —
**Question:** B-312 asks for the per-member armoury copies and ~700 lines of sync to become views over the pool store. Today 39 game-code reads in 12 files and 108 test reads use a member's `Weapons` / `Rings` copies directly, many of them writing (adds, removes, loadout links). Switching them all in one unbuilt job would touch far more than 3 files per step and could not be checked before the desktop build.
**Context:** `Private/Inventory/InventoryComponent.cpp` (`DrawSharedGear`, `HandlePoolGearChanged`, `PushGearToPool`, `MirrorShared`); `Private/Pool/PoolSubsystem.cpp` (`GetOwnedGearOf`); CLAUDE.md "Incremental: build new alongside old … remove old code only after the new path is proven in PIE"; B-317 deletes the copies after PIE.
**Options / as built:** **A** B-312 builds the store side beside the copies: the GUID index, per-owner views, one finder, and `CompareWithStore` / `wor.Inventory.CompareStore` proving each member's copies equal its view. A new **B-312b** moves the readers to the views in ≤3-file steps, guided by the compare. B-317 deletes the copies. **B** switch every reader in B-312.
**Recommendation:** A. It is the strangler-fig pattern (Fowler) already chosen for the store in Q-308, and it keeps every step buildable; the compare command makes the switch measurable in PIE.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-312; B-312b added to the Backlog after B-312. Two small rules the index adds (desktop build): an unset ID finds nothing (the old scan could match an entry with no ID; every pool entry has one, so no change in play), and when two entries share an ID the first wins (as before). Reviewer notes for B-312b: never change an entry's ID through a `Find*InPool` pointer.

### Q-354 — One S crystal per battle loadout: what counts as equipped
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-354, cloud) · **Blocks:** —
**Question:** D-143 keeps one cap: at most one S-tier crystal equipped in a battle loadout. What counts, and what happens to a second?
**Options:** **A** every S attachment on the loadout's gear (crystal, augment stone, fusion with an S half, evolution, the evolution seat) plus S gems in its item slots; a second is a validation finding, and only the item slots' gems are trimmed automatically (an attachment lives on the item, so the player changes it). Pouch items are carried, not equipped: uncapped. **B** count gems only.
**Recommendation:** A. World of Warcraft's "unique-equipped" gems and Diablo III's one-of-each legendary gem cap what is socketed in your gear, not what sits in your bags; counting every socketed S piece keeps the rule one line.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-354 (desktop build 2026-11-04). `InventoryConstants::CRYSTAL_PER_TIER_CAP` (an actor without a pouch, e.g. an enemy) is D-097's older per-tier stack cap, not D-072, and stays. Reviewer notes applied: the count is gated by class as `CollectFindings` is (a Caster's secondary and a non-Resonator's ring loadout are stale slots and don't count). The finding's reason is an `FString` like every other finding in `LoadoutRules.cpp` (log / debug text, not shown to the player); the whole file moves to `FText` together when a screen shows findings (D-061).

### Q-355 — The boss rule list: what D-144 left open
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-355, cloud; recorded on the desktop) · **Blocks:** —
**Question:** D-144 says one rule list, when → condition → result, "next phase" a result. Five things it doesn't say: (1) when a rule may fire again; (2) a rule with no conditions; (3) how old phases and triggers read across; (4) the order rules are checked in and how far one check goes; (5) where the three kinds of "when" fire.
**Options / as built:**
- (1) **A** an authored rule fires at most once per fight; a phase's "next phase" rule holds only while the boss is at that phase, so it fires once too. **B** fire every time the condition holds.
- (2) **A** no conditions: never fires (as phases and triggers were). **B** no conditions: always fires.
- (3) **A** each phase with conditions becomes a "next phase" rule that also asks "phases reached = my index" (phases go in order, D-098); each trigger becomes a rule at fight start or its moment; an HP percent rounds, a turn or break count rounds up. Assets unchanged. **B** re-author every boss asset.
- (4) **A** authored rules first, then the phases' rules, one firing per pass, repeating while any fires (one big hit can pass several phases, D-098), with a fixed guard on passes. **B** one pass.
- (5) **A** fight-start rules fire from `BossTriggers::ApplyTo` (as the fight-start triggers did), state-change rules from `UBossPhaseComponent` (HP, own turn, status break), moment rules still from the old trigger list in `UFightTriggers` until B-355b.
**Recommendation:** A throughout. The deckbuilder's boss rows work this way (each row says when it fires and runs once unless it says otherwise, `docs/reference/05-triggers-conditions.md`); Slay the Spire's boss phase scripts fire once at a threshold and never re-check, which players find predictable.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-355 (desktop build, in dev). B-355b moves the moment rules and retires the old types after PIE.

### Q-337 — The one condition evaluator: the defaults D-130 left open
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-337, desktop review) · **Blocks:** —
**Question:** D-130 says one vocabulary, memories first. Four small rules are in the code and not in a ruling: (1) how a condition's trigger matches the event; (2) what an empty route list means; (3) how an authored memory condition converts; (4) the first trigger list and the operators.
**Options / as built:**
- (1) **A** `Any` matches every event; a named trigger must equal the event's trigger (`WoRConditions::IsMet`). **B** a named trigger also matches `Any` events.
- (2) **A** no routes: the condition holds (nothing to meet; a memory with no conditions opens when its source names it, Q-209c). **B** no routes: never holds.
- (3) **A** `FromMemory` pins `Trigger` to `Any` (memories were checked at every event before; no gameplay change) and reads `UpgradeLevel` as "at least Value". **B** derive a trigger from the condition kind.
- (4) **A** triggers: `Any`, `FragmentFound`, `BossBeaten`, `ReactionFired`, `MapSpotReached`, `BoundGearUsed`, `FightWon` (the memory sources); operators `AtLeast` / `AtMost` / `Equal`. Append-only.
**Recommendation:** A throughout. The deckbuilder's trigger → condition model (`docs/reference/05-triggers-conditions.md`) works the same way: a row says when it fires, nested conditions are state checks, an empty list is "always", and conversions keep the old behaviour. Slay the Spire's relic triggers (fire on an event, check a state) are the well-liked example of the same shape.
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-337 (desktop build, in dev). B-337b widens the trigger list with fight events; B-355 adds the boss subjects.

### Q-337b — One condition vocabulary, part 2: what moved, and the fight subjects
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-337b, desktop) · **Blocks:** —
**Question:** B-337b moves "reactions and equip conditions" onto the shared conditions and adds the fight subjects they need. Four things the rulings leave open: (1) what "equip conditions" covers; (2) how HP is read; (3) whose HP; (4) how old reaction data reads across.
**Options / as built:**
- (1) **A** the equip conditions (a character equipping a skill, spell, ring, weapon or evolution, against its requirements: D-100, Q-209e) are memory conditions and moved with memories in B-337 (`GearEquipped` / `EvolutionEquipped` / `SkillSlotted` + `RequirementFit`); B-337b moves reactions. A bound item's own memory conditions (`FBoundMemory`) and the skill-effect triggers (`ESkillTrigger`, conditional effects) are their own job, **B-337c**. **B** move all of it in one job.
- (2) **A** `Hp` is an absolute amount, never a percent (the deckbuilder: "HP checks are absolute", Crown 2026-10-12). **B** a percent.
- (3) **A** `Who` = `Self` (a reaction's wearer, a boss rule's boss) or `Target` (the faced character); the deckbuilder's group values (Ally / Enemy, with counts) wait until a rule needs them. **B** all of them now.
- (4) **A** `RequiredItems` / `FacingCharacter` read across on load (one `GearEquipped` per item, worn by the wearer, plus `FacingEnemy`); facing alone with no items never fires, as before; the old check stays as `MatchesOld` until the PIE pass. **B** convert the assets in the editor now.
**Recommendation:** A throughout. The deckbuilder (`docs/reference/05-triggers-conditions.md`: absolute HP; `Who` Self / Target) is the first reference; Slay the Spire's relics (fire on an event, check a state) are the well-liked example of the shape; reading old data across keeps every authored reaction working (as B-337 did for memories and B-355 for bosses).
**Answer:** **A**, by the reference-backed default (2026-11-04). Crown may change it.
**Notes for Claude:** built in B-337b. Boss rules do not fill `Self` yet (their HP subject stays `BossHPAtMostPercent`); B-337c, or the first boss rule that needs it, sets it. B-337c sets it.

### Q-337c — One condition vocabulary, part 3: the job in two, and percent thresholds on skills
**Status:** ANSWERED (approved by the reference-backed default; (2) flagged for Crown) · **Raised:** 2026-11-04 (B-337c, desktop) · **Blocks:** —
**Question:** B-337c's row moves a bound item's memory conditions and the skill-effect triggers onto the shared conditions. (1) The skill side is the whole skill-effect condition system (`FSkillCondition`: about 25 triggers, AND/OR groups, owner / target sides, thresholds), far more than an M job. (2) Its HP and EP thresholds are **percent** ("When HP below 30%"), while the shared `Hp` subject is an absolute amount (Q-337b, the deckbuilder's rule).
**Options / as built:**
- (1) **A** two jobs: B-337c moves the bound memories, has boss rules fill `Self`, and adds the skill trigger **On Flawless Parry** (B-365's first reader); **B-337d** (new row, L) moves `FSkillCondition`. **B** all in one job.
- (2) **A** keep skill thresholds in percent as authored and give the vocabulary percent subjects for them (the two games already differ here: flagged, not "fixed"). **B** convert them to absolute amounts.
- (bound memories, as built) an old item's trigger fields (owner wearing, a facing enemy) read across as conditions checked at the new trigger **FightStart** only, so, as before, they never hold on a level-up; the upgrade level alone holds at either.
- (3) **A** On Flawless Parry is its own trigger: the last hit still fires its own On Perfect Guard / Dodge, and a Flawless Parry fires only On Flawless Parry effects (an attack-scaled payload grants 0 on it, there being no one impact's cost). **B** it also fires the perfect-defense triggers again.
**Recommendation:** A throughout. Slicing as B-337 / B-337b did keeps each step provable by a parity spec. Percent thresholds are how the best-liked RPG passives read (Expedition 33's Pictos "below 50% HP", Dark Souls' Red Tearstone Ring "HP below 20%"); a flat number stops meaning anything as HP grows. (3) avoids double rewards for one defense (Sekiro's deflect and its counter are separate events).
**Answer:** **A**, by the reference-backed default (2026-11-04). (2) confirmed by the brain as the default (2026-11-04): the shared conditions get an **`HpPercent`** subject (Who Self / Target) beside the absolute `Hp`, so skill conditions keep their percent thresholds (most games write HP conditions as percent, "below 50% HP"); an EP percent subject alongside. Crown may change it.
**Notes for Claude:** B-337c built (1)'s first half and (3); B-337d builds the rest, with `HpPercent`.

### Q-337d — One condition vocabulary, part 4: what a skill condition becomes
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-337d, desktop) · **Blocks:** —
**Question:** B-337d moves the skill-effect conditions onto the shared conditions. (1) Do the effect assets get a new authored condition field now, or do their `FSkillCondition` groups read across at check time? (2) The shared `Value` is a whole number; a skill threshold is a float percent. (3) At exactly the threshold (7 of 10 HP, "below 70%"), the old float check could read 69.99999% and hold.
**Options / as built:**
- (1) **A** read across at check time (`SkillConditions`): every check goes through `WoRConditions`; the authored field and the re-authoring of the effect assets come with B-337e (editor). **B** a new authored field now, with nothing in it until the editor re-authors.
- (2) **A** whole percents: a fractional threshold rounds to the nearest (every authored default is whole). **B** a float value on the shared condition.
- (3) **A** exact: at the threshold is neither below nor above. **B** keep the float reading.
**Recommendation:** A / A / A. (1) The same slicing as B-337 / B-355: each step provable by a parity spec, old data removed after PIE. (2) Games write HP conditions as whole percents (Expedition 33's Pictos "below 50% HP", Dark Souls' Red Tearstone Ring "HP below 20%"). (3) "Below 70%" means strictly below in every such game; a float rounding error should not decide it.
**Answer:** **A / A / A**, by the reference-backed default (2026-11-04). Crown may change any of them.
**Notes for Claude:** built in B-337d. As built: `SkillConditions` (Skills/Effects) reads a group across (event trigger = condition Trigger, thresholds = `HpPercent` / `EpPercent` with Below / Above, the side = `Who` incl. the new `SelfTeam` / `TargetTeam`, AND / OR = sets any one of which holds); `ESkillCheck` State / Defense / ActionResult says which events count. An actor with no character data is no fighter: an HP / EP check on it fails, as before; a target-side or team **event** condition (e.g. On Hit, Target Team) no longer needs the side to have character data (every fighter has it, so nothing changes in play). `Defender` (25) = the side defended the event; `Disabled` (26) = a condition authored None, never holds. `IsSingleTriggerMet` is OBSOLETE (no caller). B-337e: the authored field, re-authoring, then `FSkillCondition` / `EvaluateConditionGroup` retire.

### Q-337e — The migrated skill condition field: one set, or All of / Any of
**Status:** ANSWERED (Crown, 2026-11-08) · **Raised:** 2026-11-07 (B-337e, cloud) · **Blocks:** —
**Question:** B-337e's row asks for "an authored `FWoRConditionSet` field" on `FSkillEffect`. One set is an AND of conditions; the old skill groups mix AND and OR rows ("hit, and either HP below 50% or EP above 70%"). Which shape keeps every authored group's result?
**Options / as built (A):** two sets, `FSkillConditionGroup` **All of** and **Any of** (`AllOf` must all hold, and one of `AnyOf` when it has any): the old rows condition for condition, so the result is exact (the parity spec covers every check). Until the sweep the group is shown read-only and rebuilt from the old rows on each edit, so the two never drift. **B** one `FWoRConditionSet` as the row says, which loses the OR rows. **C** a list of sets (any one holds), harder to author by hand.
**Recommendation:** A. It is the same "all of / any of" shape as the shared condition lists (`WoRConditions::IsAnyMet` over sets) and the familiar authoring form in Unreal's own Gameplay Tag queries (All / Any) and Path of Exile's item filters; B would change some authored effects' results.
**Answer:** **A**, by the reference-backed default (2026-11-07). Crown may change it.
**Notes for Claude:** built in B-337e. After the sweep the group becomes the edited field (EditAnywhere) and the rebuild-on-edit goes.
**Answer (Crown, 2026-11-08):** follow the deckbuilder's shape (`wor-deckbuilder` `docs/reference/05-triggers-conditions.md`, "Nested conditions"): **one trigger on top, the All of checks nested under it**, shown as an indented tree; that is the default authoring and display (the Details panel, `wor.Conditions.Tree` and the skill debug prints show trigger → indented checks). **Any of stays, hidden** (collapsed, `AdvancedDisplay`), only so migrated old OR rows keep their result; new skills author All of only. The content sweep lists every skill using Any of (`wor.Conditions.ListAnyOf`); if each can be rewritten without "or", Any of is deleted so we match the deckbuilder. **Difference from the deckbuilder:** it has no OR at all; ours keeps Any of until that sweep.

### Q-355b — A boss's moment rule: when are its conditions read?
**Status:** ANSWERED (confirmed by Crown, 2026-11-08) · **Raised:** 2026-11-07 (B-355b, cloud) · **Blocks:** —
**Question:** an old boss trigger checked its party conditions once at fight start and then waited for its moment. A rule from the one list (D-144) may test the boss's own state too (HP, phases reached, status breaks). Are its conditions read at fight start, or when its moment comes? And if they don't hold then?
**Options / as built (A):** read **when the moment comes**; if they don't hold, the rule keeps waiting for the moment to come again (still at most once per fight). Party-only conditions give the same answer as before (the party doesn't change mid-fight). **B** at fight start only, as the old triggers did (a rule on the boss's state could then never fire as written).
**Recommendation:** A. Boss scripts in Final Fantasy XIV and Elden Ring check their conditions at the trigger point ("at 50% HP, if the add is alive"), which is what makes them read as reactions; the deckbuilder's triggers also check on the event.
**Notes for Claude:** built in B-355b (`BossTriggers::FireMomentRule`, `UFightTriggers::Fire`).
**Confirmed by Crown, 2026-11-08:** kept as built.

### Q-233 — Sessions before EOS is configured
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-233, cloud) · **Blocks:** —
**Question:** B-233 wants EOS sessions with Steam friends on top. EOS needs Crown's product, sandbox and deployment ids from the Epic developer portal (and a client id / secret), which the code can't make up. Build nothing until then, or build the session layer now on another subsystem?
**Options / as built (A):** build `UWoRSessionSubsystem` on the online subsystem's generic session interface now, running on the **Null** subsystem (LAN, works in PIE and between two machines on one network); switching to EOS is the config change in `DefaultEngine.ini` plus the EOS plugin and Crown's ids, with no code change. **B** wait for the EOS ids.
**Recommendation:** A. Epic's own guidance (the online subsystem's design and the Lyra sample's session flow) is to write against `IOnlineSession` and swap the platform in config; most UE co-op projects prototype on Null / LAN first.
**Answer:** **A**, by the reference-backed default (2026-11-08). Crown may change it. **Crown action for B-233b:** create the EOS product in the Epic developer portal and share its ids (never in chat or git: as environment secrets / local config).
**Notes for Claude:** B-233 part 1 built the subsystem and `wor.Session.*`; B-233b: EOS config, Steam on top, the hub-menu invite (placeholder C++ UI), joining a run at a rest spot, a leaving friend dropping out.

### Q-234b — Who hosts after a host drop, whose save the new host plays, and how long the others look
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-234b, cloud) · **Blocks:** —
**Question:** (1) Who is "next" when the host drops? (2) The new host plays the old host's run from its checkpoint copy: what happens to the new host's own save? (3) How long do the others look for the new host before they give up?
**Options / as built:** (1) **A** the next player in **join order** (the host first, then each player as they joined; the host replicates it). **B** the best connection (Halo 3 / Reach host migration measured it). (2) **A** the new host plays from the copy (its party, armoury and run) but keeps its **own wallet and look**; while it does, saves go to the **copy's slot** (and to the others as their copy), **never its own slot**; a restart comes back to its own save. **B** merge the run into its own save. (3) **A** a search every 3 s, 10 tries (30 s), then stay put with a message (`wor.Session.Find` to look again).
**Recommendation:** A, A, A. (1) Halo 3's host migration was widely praised for keeping a match alive when the host left; a fixed, replicated order makes every machine agree on the successor without a vote (the Backlog row already says "party order"). (2) Borderlands 2 / Diablo III: a guest's character save is its own and the host's world never overwrites it; keeping the copy apart does the same. (3) Long enough for a new listen server to open and advertise on LAN or EOS; short enough that a failed hand-over doesn't hang.
**Answer:** **A, A, A**, by the reference-backed default (2026-11-08). Crown may change any; the timings are named constants (`WoRHostSuccession`).
**Notes for Claude:** B-234b part 1 built it. B-234c: the planned hand-over at a rest spot (a rest-menu button, B-187), and a pool reset so the new host's hub after the run shows only its own armoury.

### Q-313 — The pouch in a fight: how far B-313 goes, the tier caps, and a recruit's items
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-313, cloud) · **Blocks:** —
**Question:** B-313 makes each member's pouch its only carried-items list (D-111 "per-loadout item lists retire", D-117). Three things the rulings don't say: (1) switch every reader of the per-member mirror and the per-preset item slots in one unbuilt job, or the combat side first? (2) D-072 caps how many utility crystals of each tier band a character has "equipped" in its item slots (S 1, A/B 2, C/D 3, E/F 4); with no item slots, what does the cap count? (3) a trial recruit (run-only, D-026) brings no pouch of its own; its authored preset's items were a free supply in the preset's slots. Where do they go?
**Context:** fights read and spend `FCombatLoadout::ItemSlots`, filled from the pouch at each fight's start by auto-equip and handed back after (B-203); Q-155 already said "auto-refill happens only at rest spots … in fights you use what you carry". Readers: `ActionExecutor::ExecuteItem`, `CombatCommandMenuSubsystem` (Items submenu), `FCombatCapabilities`, AI and orchestrator debug (via `GetUsableItems`), plus the mirror's many non-combat readers and the item-slot rules.
**Options / as built:**
- (1) **A** combat side now: one accessor (`ULoadoutComponent::GetUsableItems` / `UseCarriedItem`) over the pouch; the combat readers move to it; fights stop filling the preset's slots; the mirror and the slots are flagged obsolete and kept for enemies and the readers B-313b moves. **B** everything in B-313.
- (2) **A** the D-072 caps count what a member **uses per fight** from its pouch (the fight lists at most the band's room; the next fight starts afresh). **B** cap what the pouch may carry. **C** drop the cap for pouch items.
- (3) **A** banked into the recruit's own pouch once, on its first draw (as a regular member's starting crystals are since B-203); what's left goes to the shared storage at run end (B-322, D-097 "nothing is thrown away"). **B** the recruit fights with no items unless given some (B-323).
**Recommendation:** (1) A: the strangler-fig split already used for the store (Q-308, Q-312); each step stays buildable and ≤3 files. (2) A: it keeps D-072's numbers and Crown's ruling that a character can't bring more than the band allows into a fight, while D-097's stack of 10 and Q-155's rest-spot refill stay as decided; B would contradict D-097's stacks and C would drop a ruling. Monster Hunter's pouch works the same way: you fight with what the pouch carries, and per-item carry limits (not a separate loadout) are what keep consumables in check. (3) A: Baldur's Gate 3's companions join with their own starting inventory, which is the party's to use; and D-097 keeps every item.
**Answer:** **A, A, A**, by the reference-backed default (2026-11-03). Crown may change any of them.
**Notes for Claude:** applied in B-313; B-313b added after it for the remaining mirror readers, the preset item picks and rules, and an enemy-side item list before `ItemSlots` is deleted. Behaviour changes: a party member's lore (authored) loadout items are no longer a free supply each fight (D-111: a loadout carries no items); a fight no longer tops anything up (Q-155); the D-072 cap now limits uses per fight rather than slots. **Reviewer notes (2026-11-03):** the Items menu caps each stack by its own band's room, but stacks in one band share it (3 F Garnets and 3 F Sapphires each show 3x while only 4 F uses fit a fight); the use itself is refused correctly. Showing the shared room is left for the real CommonUI menu. `OnItemUsed` now fires with SlotIndex `INDEX_NONE` for a pouch member; a Blueprint listener that reads `GetItemRemainingUses(SlotIndex)` gets 0 (PIE step added).

### Q-313b — The rest of the pouch move: the give-back, the enemies' item list, and the item rules for a member
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-313b, desktop) · **Blocks:** —
**Question:** B-313b's row asks for three things beyond moving the readers: (1) give back, once, the item quantities custom loadouts saved before B-313 still hold; (2) give enemies their own item list off `FCombatLoadout::ItemSlots`, then delete `ItemSlots` / `UseItem` / `ApplyAutoEquip` / `BattleItemsTaken`; (3) stop the item-slot rules applying to members. Does an S gem a member carries in its pouch count toward D-143's one S equipped?
**Options / as built:** (1) **A** drop it: B-313 merged while the save version was below 13, and D-138 wipes every save below the latest (now 14), so no custom loadout from before B-313 can load; since B-313 a member's picks never take from the pouch. **B** build it anyway. (2) **A** move it to B-317 with the deletions: an enemy's items are authored in its preset assets, which only the editor can move, and nothing is deleted before Crown's PIE. **B** a C++ enemy list now, data later. (3) **A** a member's item slots are skipped by the item rules (`FLoadoutRuleContext::bItemsInPouch`); its attached S crystals still count, the S gems in its pouch don't (carried, not equipped; B-354 already lets each be used). **B** count the pouch's S gems toward the one-S rule.
**Recommendation:** A / A / A. (1) There is no data left to fix. (2) The strangler-fig steps of Q-308, Q-312 and Q-313: each step buildable, old paths removed after PIE. (3) Monster Hunter keeps consumables in the item pouch under their own carry limits, never against the equipment rules; D-143 speaks of crystals equipped, and Q-313 / B-354 already settled the pouch side.
**Answer:** **A / A / A**, by the reference-backed default (2026-11-04). Crown may change any of them.
**Notes for Claude:** built in B-313b (desktop). As built: `UCrystalInventoryComponent` reads the bound pouch (`GetPouchStacks`, `GetHeldStacks`); the Crystals / Stones mirror is still filled for Blueprint readers and goes with B-317. `ULoadoutComponent::BuildRuleContext` sets `bItemsInPouch` from `UsesPouchItems`; `CheckItems` then only runs the one-S check without the item slots (`CountEquippedSTierCrystals(..., bCountItemSlots=false)`). The data-asset validation of an authored preset (`FSavedLoadout::GetValidationErrors`) has no owner, so it keeps every item rule: an authored lore preset with duplicate or S item picks still reports in the editor, on purpose. No C++ item-preset screen exists to change; the real one is CommonUI work (D-024).

### Q-314 — The run layer: how far B-314 goes, what goes on the run, what "upgrade progress" is
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-314, cloud) · **Blocks:** —
**Question:** B-314 builds D-111's run layer (run-only flag, "on the run" mark, reset at run end, found gear dropped with its upgrades remembered per definition, D-097). Four things the rulings don't say: (1) the save and the found-items half in this unbuilt job, or the store side first? (2) B-116's run purchase (choose what to take) is blocked; until it lands, what goes on the run? (3) where the marks live: fields on the gear entry structs, or in the store beside the entry by ID? (4) what "upgrade progress" is, and two runs leaving one definition at different tiers?
**Context:** `Private/Pool/PoolRunLayer.cpp`; `Private/Trial/TrialRunSubsystem.cpp` (`EnterTrial`, `ExitTrial`, `RestoreRun`); `Private/Inventory/InventoryComponent.cpp` (`PushGearToPool`: members push whole entries back to the store); B-116 (BLOCKED, B-073); B-238 (BLOCKED).
**Options / as built:**
- (1) **A** store side now (the layer, run start / end, found gear marked, upgrade memory, spec); a new **B-314b** saves the layer and the memory (save v10) and closes B-238's found-items half. **B** everything in B-314.
- (2) **A** every home piece goes on the run as it is (D-097: rest spots in a run reach everything you own); B-116 later calls `TakeOnRun` per bought piece. **B** only the pieces worn at run start. **Changed by D-137 (B-347):** the worn loadout within the D-110 slot budget goes on the run, free; B-116 is dropped; a home piece changed during the run joins the run then, so it resets too.
- (3) **A** in the store beside the entry, by ID (`FPoolRunMark`). **B** fields on `FWeaponInventoryEntry` / `FRingInventoryEntry` / `FEvolutionInventoryEntry`.
- (4) **A** the piece's tier (the one thing leveling changes on an instance; quality and rolls are fixed at drop); the highest tier a definition reached is kept. **B** the latest run's tier, even if lower.
**Recommendation:** (1) A: the strangler-fig split used for the store (Q-308, Q-312, Q-313); each step buildable. (2) A: Monster Hunter's equipment box and Hades' run start both let you take anything you own; B would make a rest-spot change to unworn gear permanent. (3) A: a member pushes its whole copy back to the store, so a flag on the entry could be wiped by a stale copy; the ID-keyed side table can't be. **D-122** (each character's inventory component becomes its store; the pool keeps only the shared chest; recorded on `docs/D-120-127-simplicity-round1`) drops B-315, so the run marks and the upgrade memory move with the store when D-122 is built (B-314b notes it). (4) A: roguelite meta-progress never goes backwards (Hades' mirror, Dead Cells' blueprints keep what you unlocked).
**Answer:** **A, A, A, A**, by the reference-backed default (2026-11-03). Crown may change any of them.
**Notes for Claude:** applied in B-314; B-314b added after it. Behaviour changes: gear found or bought in a trial is gone when the run ends (it used to stay; D-111 / D-097 say it goes); home gear's attachments and wear go back to their state at run start, so a crystal attached during a run is used up (D-111 "items are consumables"); a home piece on the run can't be sold or dismantled until the run ends (Q-314b). In-session only until B-314b: a quit-and-resume run starts a fresh layer from the saved gear, so gear found before the quit stays, and run wear and attachments added before the quit become permanent. A layer still open when a new one begins is discarded, not applied (the store may have been reloaded under it); `EnterTrial` ends the last one itself first. Reviewer notes for the desktop: a found piece that is a member's primary at run end leaves the primary empty until the next draw refills it (D-116 / B-320); a regular member's first-ever draw during a run banks its starting gear unmarked (kept, not reset).

### Q-316 — Give / request and buy-for: how far B-316 goes, and how buy-for hands goods over
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-316, cloud) · **Blocks:** —
**Question:** B-316 asks for skill give / request, learned skills with an owner, buy-for any party member, and co-op give-only movement. Today a member's skills are rebuilt from its asset at every spawn (`UInventoryComponent::LearnSpell` is lost on travel; the pool's `OwnedSpells` has no owner), so "give a skill" has no per-character store to move between, and co-op stores don't exist yet (B-317). (1) What does B-316 build now? (2) How does buy-for pay and hand goods over? (3) What can't be bought for another member yet?
**Context:** `Private/Currency/EconomyService.cpp` (`Purchase`, `PurchaseFor`); `Private/Inventory/GearGive.cpp` (`WoRGive::TryGiveGear`); `Private/UI/Shop/ShopWindowWidget.cpp`; D-111 (buy for an AI character, the buyer's wallet), D-117, D-122, D-131 (one inventory screen with verbs, B-339).
**Options / as built:**
- (1) **A** buy-for now (gear and pouch items, any member, AI included) with a shop verb; a new **B-316b** gives skills an owner and a per-character store (saved), then builds skill give / request as verbs on the give placeholder, and buy-for for skills and evolutions; co-op's give-only rule is checked when co-op stores land. **B** everything in B-316.
- (2) **A** the payer's wallet pays, then the goods move as a give does: gear through `WoRGive::TryGiveGear` (the receiver's duplicate choice fires, D-115), crystals and stones into the receiver's pouch as far as they fit, the rest left where the purchase put them (the payer's pouch or the shared storage, D-097 nothing thrown away). **B** a separate purchase path straight into the receiver.
- (3) **A** spells, abilities and evolutions for another member are refused before paying (no per-character skill store; evolutions can't be given yet, Q-323), and so is gear for a run-only recruit (it owns nothing, Q-321). **B** buy them for the payer instead.
**Recommendation:** (1) A: the strangler-fig split used throughout the store jobs (Q-308 to Q-314); skills need their own store first, a save change. (2) A: one move rule for give and buy-for, as Baldur's Gate 3's trade-to-companion does (the item simply lands in that companion's inventory, with its normal rules); D-111 names the buyer's wallet. (3) A: refusing before paying never leaves the player charged for something the wrong character got. Placeholder: a "Buying for" verb on the shop (optional WBP binds and `wor.Shop.BuyFor`), not a new screen (D-131).
**Answer:** **A, A, A**, by the reference-backed default (2026-11-03). Crown may change any of them.
**Notes for Claude:** applied in B-316; B-316b added. As built (desktop review, 2026-11-04): the purchase itself still checks the payer's armoury room, so a payer with a full armoury can't buy gear for a roomy receiver (the gear only passes through); and gems the purchase sent to the shared storage (payer's pouch full) stay there, with a warning in the log. Both are B-316b's to lift if Crown wants. The shop WBP can add a `BuyForButton` and a `BuyForText` (BindWidgetOptional) in the editor; until then `wor.Shop.BuyFor` cycles the receiver. Under D-122 the moves become "between two members' components" when the store moves; the call sites stay the same.

### Q-316b — Skills per character: where they live, who can trade them, and how a request is answered
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-316b, desktop) · **Blocks:** —
**Question:** B-316b gives learned skills an owner. (1) Where do they live until D-122's per-member components? (2) Can a run-only recruit trade skills? (3) How is a request answered before the co-op screens exist? (4) What happens to a given skill the giver had equipped? (5) What can be bought for another member?
**Options / as built:**
- (1) **A** in the pool, keyed by character (as gear and pouches are, B-308 / B-322), banked once from the asset at the first draw, saved. **B** on the character asset (shared by every copy).
- (2) **A** no: a recruit owns nothing (Q-321), so it keeps its asset's skills and trades none. **B** it trades, its skills lost at run end.
- (3) **A** granted at once unless the holder is another player's member (that waits for the co-op request screen). **B** always granted.
- (4) **A** skills change hands between fights only, and a given equipped skill leaves the giver's loadouts in the pre-fight clean (`ClearInvalidSlots`). **B** a give of an equipped skill is refused.
- (5) **A** spells and abilities are learned straight into the receiver's store (the payer may know it already); evolutions stay refused until an evolution give exists (Q-323). **B** skills only for a payer who doesn't know them.
**Recommendation:** (1) A: one store for everything a character owns, as the store jobs before it. (2) A: Q-321's rule, unchanged. (3) A: an AI companion simply hands over, as in Divinity: Original Sin 2's party trade (no prompt for your own companions); a co-op friend must agree, as in its multiplayer trade. (4) A: the same as a given worn gear piece comes off (B-323); a refusal would make the player unequip first for no gain. (5) A: buying for someone is buying for them, as in Baldur's Gate 3's buy-to-companion; the payer's own copy has nothing to do with it.
**Answer:** **A, A, A, A, A**, by the reference-backed default (2026-11-04). Crown may change any of them.
**Amended (2026-11-04):** point 2 is replaced by **D-152** (a recruit shares the host's inventory and trades skills like any member); point 3 by **D-153** (no skill trading between players: a request to another player's member is refused, not held for a screen). Both built in B-361.
**Notes for Claude:** applied in B-316b. Under D-122 the store's skills move onto each member's component. The request's "another player's member" check reads `AWoRPlayerState::ClaimsMember` and is a TODO for the co-op request screen (B-233+). As with the rest of the pool, nothing clears the skills for a new game in the same session (the save wipe and a restart do). The skill names on the give placeholder are built strings (TODO with B-127, D-061).

### Q-347 — With a free run loadout, what can a member equip during the run?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-347, cloud) · **Blocks:** —
**Question:** D-137 makes the run loadout the worn loadout, free. Today a member's armoury in a run still shows every home piece it owns, so it can swap to gear it didn't bring. Should the run armoury hold only the brought loadout and what the run finds?
**Options:** **A** only the brought loadout + run finds (a draw filter during a run; a run-only recruit is given brought or found gear). **B** keep today's whole armoury; a home piece changed during the run joins the run then and resets at run end.
**Recommendation:** A, as Hades does (D-137's own model: you pick your weapon before the run and can't change to an unbrought one mid-run; Dead Cells likewise only offers what you find). B-347 ships B's safety net now (a touched home piece joins the run and resets), so nothing leaks either way; the draw filter and the recruit's gear rule are a new job, **B-347b**, since they change `DrawSharedGear` and the recruit path (Q-076).
**Answer:** **A**, by the reference-backed default (2026-11-03); built in B-347b. Crown may change it.
**Notes for Claude (B-347b, desktop 2026-11-04):** `UPoolSubsystem::IsInRunView` filters the draw and the owns-checks (so loadout validation refuses a loadout using a piece left home). Defaults taken with it, for Crown to change: (1) a custom loadout naming a piece left home stays as it was stored, and edits to it during the run are not kept (it can't be equipped in the run anyway); (2) the home chest can't be used while a run is open (Hades' House storage is only at the House). Rule ER-64.

### Q-314b — Selling or dismantling a home piece during a run
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-314 review) · **Blocks:** —
**Question:** D-111 says gear brought from home comes back restored at run end. If the player sells or dismantles a home piece during the run (or converts it as the weaker duplicate, D-115), should that be allowed, and permanent?
**Options:** **A** refuse it during the run: a home piece on the run can't be dismantled or converted to Gold until the run ends (run-only gear can). **B** allow it; the piece is gone for good.
**Recommendation:** A. It keeps D-111's promise that home gear comes back, and roguelites keep the run and the meta inventory apart: Hades' and Dead Cells' runs never touch what you own outside them; Monster Hunter's equipment box is only changed at camp / in the hub. B would let a run quietly cost the player a home piece.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.
**Notes for Claude:** applied in B-314 (`EconomyRefusesOnRun` in `UEconomyService::DismantleOwnedGear`, `DismantleEvolution`, the duplicate's convert-to-Gold). If the weaker copy of a D-115 duplicate is the home piece, the choice is refused until the run ends; the found copy can still be converted or dismantled. **Widened by B-347 (desktop review, 2026-11-04):** while a run is open *every* home piece is held, worn or not (nothing at home can be dismantled, converted or have its primary evolution removed until run end); only run finds can go. A design choice open to Crown until the real hub screens.

### Q-314c — A run-only piece sold or dismantled before the run ends
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-314 review) · **Blocks:** —
**Question:** D-097 remembers a found piece's upgrade progress at run end. If the player dismantles or converts it during the run, is its progress remembered?
**Options:** **A** remember its tier when it leaves the store (as at run end). **B** forget it: only pieces still held at run end count.
**Recommendation:** A. The progress was reached in a run, and roguelite meta-progress never goes backwards (Hades' mirror and Dead Cells' blueprints keep what was unlocked however the run ended); B would punish turning spare gear into essence.
**Answer:** **A**, by the reference-backed default (2026-11-03). Crown may change it.
**Notes for Claude:** applied in B-314 (`UPoolSubsystem::RemoveGear` calls `NoteRunGearRemoved` first).

### Q-293 — Balance targets the Decided list doesn't give
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-293, cloud) · **Blocks:** —
**Question:** `docs/Design/BalanceSimulator.md` §3 lists targets beyond `BaselineNumbers.md`'s Decided list: the boss win-rate band at Medium, the hits-to-kill bands for Elite / Mini-boss / Boss, the crit bands, and the worked-example hit medians (which assume Mind 8 and 14 where the sim's archetypes clamp to 7). Which of these may fail a nightly run, and which only warn?
**Context:** `Private/Balance/BalanceSimReport.cpp` (`EvaluateTargets`); `Private/Tests/BalanceTargetsSpec.cpp`.
**Options / as built:** **errors** (fail nightly / full): stalls, normal-fight party turns 2.5–5.5, mini-boss rounds 7–11, boss rounds 11–15.5, win rate vs normal at Medium 85–99 %, the pillar-6 bands (35–65 %; reverse still clears). **Warn only:** p90s, the hits-to-kill bands (±20 %), the worked-example medians (±10 %), crit rate 3–8 % and crit / uncrit 1.2–1.3, boss win rate at Medium 50–80 %. `quick` (3 fights) never fails on a band.
**Recommendation:** as built. The error set is exactly the Decided numbers; the boss band follows Expedition 33 / Hades (a first boss attempt is lost more often than a normal fight, never a coin flip at Normal), and the example medians stay warn-only until the examples are redone at the pillar cap of 7.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-293; flip `bError` per target in `EvaluateTargets` to change a band's severity. Desktop build: the sim's spell costs **0 EP** (sim-only; the AI may cast it every turn its EP allows); set `BaseEnergyCost` in `BalanceSimRunner.cpp` when B-293c tunes. The first nightly fails 19 bands (B-293c).

### Q-224d — Enemy HP by tier power: where the enemy's tier comes from
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-224b, cloud) · **Blocks:** —
**Question:** BaselineNumbers' Decided list puts enemy HP "on top of the stat formula and the enemy's tier power, zone and difficulty", but a character asset has no tier. Where does an enemy's tier come from, and does it stack with the zone tier (B-186)?
**Context:** `Public/Character/CharacterData.h` (`EnemyTier`); `Private/Trial/TrialGate.cpp` (`GetEnemyTierHealthMultiplier`, `ApplyEnemyRankHealth`); `Private/Combat/Encounter/EnemyZone.cpp` (`TIER_STRENGTH`).
**Options / as built:** **A** a new `EnemyTier` field on the character asset, default F (x1.0), read through the TierPower ladder and multiplied with rank, zone and difficulty (all four stack, as the Decided list says). **B** take the tier from the enemy's weapon. **C** use the zone tier instead.
**Recommendation:** A. Elden Ring and Dark Souls author each enemy's strength on the enemy and let the area add on top; defaulting to F keeps every existing enemy as it is (the same pattern as weapon Power defaulting to 0). The zone tier stays a separate, small step (x1.0 to x1.75).
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-224b. Authoring `EnemyTier` on the enemy assets is editor work (CC+UE).

### Q-318 — How a co-op guest reads another character's effects from GAS
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-318, cloud) · **Blocks:** —
**Question:** B-318 asks a client to read effects "from the replicated GAS state (its ASC's active GEs with their WoR context, and the tracker's turns left)". Player characters use the Mixed replication mode, in which other players' characters (simulated proxies) receive **no** GameplayEffects, only tags and cues; and active-GE handles differ between server and client, so the tracker's turns can't be keyed by them. How does a guest get the list?
**Context:** `Private/Character/CombatCharacter.cpp` (`SetReplicationMode(Mixed)`); `Private/GAS/WoREffectMirrorComponent.cpp` (`ReadHeldEffects`, `BuildHeld`, `HeldSnapshot`).
**Options / as built:** **A** the server replicates its own GAS read (`ReadHeldEffects`' answer, turns included) as a snapshot on the effect mirror; a client returns it. **B** switch every character to Full replication and replicate the tracker's turns keyed by effect identity, so a client rebuilds the list itself. **C** Mixed for owners, read the owner's own ASC, and the snapshot only for others.
**Recommendation:** A. Epic's GAS guidance keeps Mixed for player characters and Minimal for AI to save bandwidth (Full is for single-player); Lyra shows other players' state through replicated tags / attributes, not their GEs. One snapshot is the same data on every client and keeps the server's read as the single truth until the stored list retires (B-042g).
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-318. The snapshot is refreshed by each sync; a guest's view is as fresh as the server's last sync.

### Q-279c — Outfits: the details B-279c needed
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-279c, cloud) · **Blocks:** —
**Question:** `CharacterCustomisation.md` leaves four details open for the build: (1) where outfit pieces may be swapped; (2) whether taking a skin off keeps its outfit; (3) what wearing an outfit with no skin does to the body; (4) slot names in player text.
**Context:** `Private/Character/Forms/CharacterFormSubsystem.cpp` (`TryWearForm`, `TryWearOutfitPiece`); `Private/Player/WoRPlayerState.cpp` (`ApplyFormLook`); `Private/Character/Outfit/OutfitPieceData.cpp` (`GetSlotName`).
**Options / as built:** (1) **where skins switch**: the hub or a rest spot, never in a fight; (2) **kept**: only putting a skin on replaces the outfit with its authored one; (3) the body becomes the player's base form (Manny / Quinn) under the outfit; (4) the design doc's names (Helmet, Jacket, Shirt, Waist, Trousers, Footwear) as `LOCTEXT` placeholders.
**Recommendation:** as built. Monster Hunter changes equipment (and layered armour) only at the house or camp's box; Final Fantasy XIV's glamour plates too only work in towns / inns, so a rest-spot rule matches players' expectations. (4) is Crown's wording; the placeholders change in one table.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-279c.

### Q-293c — Balance tuning: what to move first (Expedition 33)
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-293c, cloud; Crown asked that it follow Expedition 33) · **Blocks:** —
**Question:** The first nightly balance run failed 19 targets. Which values move, and which way?
**Context:** `docs/analysis/Expedition33Balance.md`; `Public/AI/AIDecisionConstants.h` (defence attempts, parry, aim); `Private/Trial/TrialGate.cpp` (difficulty multipliers); `Private/Balance/BalanceSimReport.cpp` (the normal-fight metric).
**Options / as built:** (1) count normal fights in party rounds, as BaselineNumbers §2.9 defines them; (2) AI defending in even steps, and Hard no longer turns most hits away (attempts 0.30 / 0.45 / 0.60 / 0.75, parry 0.25 / 0.5, aim 2.6 / 1.9 / 1.3 / 0.8); (3) trial difficulty scales enemy damage only (0.8 / 1 / 1.2), HP x1 at every level.
**Recommendation:** as built. Expedition 33 scales enemy damage and the defence windows with difficulty, not HP ([Sportskeeda](https://sportskeeda.com/esports/clair-obscur-expedition-33-difficulty-settings-explained-which-one-go-for)); keeps fights short with the threat in enemy hits ([MobileSyrup](https://mobilesyrup.com/2025/11/27/clair-obscur-expedition-33-devs-combat-hard-juicy/)); and drew complaints for an uneven Expert step (Sportskeeda), hence the even steps.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-293c. Re-run `WOR_BALANCE=nightly Scripts/ue/test.sh WoR.Balance.` before tuning further.

### Q-293d — Balance targets that clash with the Decided numbers
**Status:** ANSWERED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (B-293c, cloud) · **Blocks:** B-293d
**Question:** Three targets can't be met without changing a Decided number (BaselineNumbers.md). Which gives way?
**Context:** `docs/analysis/Expedition33Balance.md` ("Not changed"); `Public/Combat/Tuning/CombatBaselineConstants.h` (rank HP); `Private/Balance/BalanceSimReport.cpp` (bands).
**Options:**
- **Boss / mini-boss length at Medium** (8 / 4–6 rounds, targets 11–15.5 / 7–11): **A** raise the rank HP (e.g. Mini-boss x3 → x4.5, Boss x6 → x9); **B** keep x3 / x6 and move the round targets down; **C** give bosses more defence or phases instead of HP (E33's bosses threaten through attack patterns: [Automaton](https://automaton-media.com/en/news/clair-obscur-expedition-33s-battle-system-was-designed-around-the-premise-of-no-frustrating-deaths-and-a-game-you-can-clear-with/)).
- **Pillar 6** (S gear under-levelled wins 92%, band 35–65%): **A** keep the floor 0.5 and move the band (e.g. 60–95%: gear leads, never certain); **B** harsher under-requirement penalty.
- **Stacked reduction** (Defense 75% × Damage Taken Down 90% × Guard 50% lets 1.25% through): **A** an overall cap on damage taken (e.g. at most 90% off before Perfect Guard), as E33 capped stacking after Stendhal ([Destructoid](https://www.destructoid.com/expedition-33-stendhal-nerf-update-patch-notes/)); **B** leave the per-source caps.
**Recommendation:** none taken by default: each changes a number Crown decided. C for bosses (E33's model), A for pillar 6 (BaselineNumbers §4 already expects S gear ~2.3x ahead), A for stacking.
**Answer (Crown, 2026-11-03):** (1) rank HP: mini-boss x3 -> x4, boss x6 -> x8; **(boss changed by Q-S62, 2026-12-02: back to x6 after the boss reruns)** (2) the requirement floor 0.5 -> 0.25 (under-levelled gear works at a quarter strength); (3) a damage floor: after Defense, Damage Taken Down and Guard a hit always deals at least 10% of itself (Elden Ring style), a named constant.
**Notes for Claude:** applied in B-293d (`chore/B-293d-decided-balance`). The floor measures from the hit before the defender's Damage Taken Down, Defense and Guard (each impact's guarded share travels to the damage maths); a Perfect Guard or a dodge still takes the whole hit, since no damage reaches the maths. The pillar-6 band stays 35–65% (not moved by the answer); re-run the nightly. Details decided by default in the build (reviewer, 2026-11-03): the floor also undoes grid-position defense (the measurement comes before it); a net Damage Taken Up is not divided out, so it raises the floor with the hit; the floor rounds up (`CeilToInt`, less a 0.001 float slack) while normal hits round to nearest. **For Crown:** the 0.25 requirement floor doesn't bite yet: the ladder's lowest rung (gap +5) is 0.32, so under-levelled gear bottoms out at about a third, not a quarter. Add a rung (gap +6 → 0.25) if you want the quarter reached.

### Q-293e — Mid/Late fights after B-293c: enemy HP stacking, or the sim?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-293d, cloud, from the second nightly) · **Blocks:** —
**Question:** The second nightly lost Mid/Late normal fights at Medium (win rate 0.12 / 0.00) and ran their mini-boss and boss fights 18–21 rounds. Is that enemy HP stacking (tier power x2.2–x4.8 × rank x4/x8 × zone, about x38 for a late boss), and should it be capped?
**Context:** `Private/Trial/TrialGate.cpp` (`ApplyEnemyRankHealth`), `Private/Balance/BalanceArchetypes.cpp`, `docs/analysis/BaselineNumbers.md` §2.9 and §3.
**Finding:** mostly not. (1) The x38 is by design: §2.9's reference enemies (606 HP at C, 2,106 at S, boss about 12,600) already include tier power, sized against the §3 examples' 196 / 572 hits, and the sim's zone is tier 0 (x1). (2) Normal fights are rank x1, so rank stacking can't explain losing them. (3) The sim's `P-GenericC` / `P-GenericS`, two of the three Mid/Late members, were the early F build with only the weapon swapped: 7 HP points (~149 HP), 4 Defense, 6 Raw Damage, skill base 20. They dealt well under §3's numbers and an S enemy's basic hit (~265) one-shot them.
**Options:** **A** fix the sim: those members take the same-tier enemy's HP / Defense / Body points and §3's Raw Damage and skill base; **B** cap rank × tier HP (changes a Decided number, Crown's); **C** flatten the enemy tier curve (also Decided, and B-325 would inherit it).
**Recommendation:** A. Measure first, as B-293c did: E33's balance patches fixed outliers after measuring, not the base curve ([Destructoid](https://www.destructoid.com/expedition-33-stendhal-nerf-update-patch-notes/)).
**Answer:** A (approved by the reference-backed default). B-325 is unaffected: an enemy's Combat Tier still feeds the same tier-power HP.
**Notes for Claude:** applied in B-293d (`chore/B-293d-decided-balance`). **For Crown, still open after the re-run:** enemy damage rides tier power (an S weapon is Power 192) but a party member's HP doesn't (gear MaxHP per point is the same at every tier, and D-118 keeps a player's tier statless), so even tier-matched S members fall in about 2 enemy hits against about 3.5 at F. If the next nightly still loses Mid/Late normal fights, that is the lever (enemy damage tier power, or player HP growth), and it is Crown's call.

### D-119 — One flat penalty for an unmet requirement (changes Q-293d (2))
**Status:** DECIDED (Crown, 2026-11-03) · **Raised:** 2026-11-03 (brain session) · **Blocks:** —
**Answer (Crown):** the requirement penalty is a single penalty, Elden Ring style, not the gradual requirement-gap ladder. Any shortfall below a weapon's requirement, 1 level or 5, gives the weapon part x`REQUIREMENT_UNMET_DAMAGE_FACTOR` = **0.6** and **no pillar scaling** from that weapon; meeting it gives full power, as today. The 0.25 floor and the requirement-gap rungs retire. **Added the same day:** abilities and spells with an unmet requirement **still work** but take the same single penalty (x0.6, no pillar scaling); nothing becomes uncastable.
**What it changes:** Q-293d (2) (the 0.25 floor), CL-39 / CL-40 / ED-14 / ED-43, BaselineNumbers' requirement lines.
**Defaults taken (reference-backed, Crown may change):** Q-326.
**Notes for Claude:** job B-326 (on `chore/B-293d-decided-balance`). The pillar-6 band (35–65%) is not moved.

### Q-326 — D-119's details: what "met" keeps, and what "no pillar scaling" removes from a skill
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-326, cloud) · **Blocks:** —
**Question:** (1) A met skill used to get the requirement-gap boost for being over (up to x1.40 at −5); does that stay? (2) For a skill, which scaling does "no pillar scaling" remove? (3) Do two unmet pillars stack?
**Context:** `Private/Combat/Actions/ActionExecutor.cpp` (`GetSkillRequirementFactor`, `ComputeActionStatModifiers` step 4, `ApplyHit`); `Public/Skills/Definitions/WorldStatRequirements.h`.
**Options / as built:** (1) **kept**: "met gives full power, as today", so a met skill still reads the ladder's met side (1.00 .. 1.40); weapons still get no bonus for being over (Q-146c). (2) **both** of a skill's scalings: its requirement-gap pillar percents and its authored `StatScaling` terms; the skill part is then x0.6. (3) **no**: one unmet pillar is enough, more don't stack.
**Recommendation:** as built. Elden Ring: under any requirement the weapon or spell still works, its attack drops by a flat 40% and its attribute scaling is lost; one stat short is enough and more stats short don't add to it; over the requirement, scaling is what grows ([Fextralife](https://eldenring.wiki.fextralife.com/Attributes)).
**Answer:** as built (approved by the reference-backed default).
**Notes for Claude:** applied in B-326 (`chore/B-326-flat-requirement-penalty`). The ladder's under rungs (+1..+5) stay in code, unread, until Crown's PIE pass. `WEAPON_REQ_FACTOR_MIN` / `WeaponReqFactorMin` likewise.

### Q-223 — Level drops: the numbers, when you place them, and the save
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-223) · **Blocks:** —
**Question:** D-102 sets the shape (a chance from normal enemies, guaranteed levels from a mini-boss, you choose the pillar) but not the odds, how many a mini-boss gives, when you place a drop, or whether a run's levels are saved.
**Context:** `Public/Combat/Tuning/CombatBaselineConstants.h` (`LEVEL_DROP_CHANCE_BY_TIER`, `LEVEL_DROP_ELITE_CHANCE_FACTOR`, `MINIBOSS_LEVELS_BY_TIER`); `Private/Trial/TrialGate.cpp` (`RollLevelDrops`); `Private/Combat/CombatOrchestrator.cpp` (`FinishCombat`); `Private/Trial/LevelDropPlacement.cpp`.
**Options / as built:** **odds** a normal enemy 10 % at F rising to 30 % at S, an elite double; **mini-boss and boss** guaranteed levels by tier: F/E/D 1, C/B 2, A/S 3 (a boss gives the same as a mini-boss of its tier); **rolled at the win** (the fight's own random draws don't shift); **placing** the drops wait in the run until you place them (`wor.UI.LevelDrop`), one press per level, any party member, refused at 7; **save** a run's levels and waiting drops are not saved yet (a reload mid-run loses them).
**Recommendation:** as built. Hades' boons and Slay the Spire's card rewards come after the fight, chosen by the player, not mid-fight; low odds from normal enemies with guaranteed rewards from bosses is the Hades / Dead Cells pattern (elites as a better-odds middle step, as Slay the Spire's elites). Over a 3-floor run that's about 6-10 levels, under the 21 cap, with the vendor as backup. Every number is a tuning row (`LevelDropChance`, `MiniBossLevels`) for B-293c.
**Answer (Crown, 2026-11-03): changed.** Level-ups are per character, not a shared pile: after a win each party member rolls its own drop at these odds, a mini-boss or boss gives each member its guaranteed levels, and each character places its levels on its own pillars (cap 7). Applied in B-223b.
**Notes for Claude:** applied in B-223. The run's levels go into the save with the run-save work (the save version bump belongs there, not here); the placeholder prompt opens by console only (the real post-fight screen is D-024).

### Q-223b — Per-character level drops: keep the odds?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-223b, cloud) · **Blocks:** —
**Question:** With Crown's change to Q-223 every party member rolls its own drop, so a party gets about three times the levels it did. Do B-223's odds (10–30% per normal enemy, elites doubled; mini-boss / boss 1–3 by tier) need lowering to keep about 6–10 levels per character per run?
**Context:** `Public/Combat/Tuning/CombatBaselineConstants.h` (`LEVEL_DROP_CHANCE_BY_TIER`, `MINIBOSS_LEVELS_BY_TIER`); `Private/Combat/CombatOrchestrator.cpp` (`FinishCombat`); Q-223's estimate of about 6–10 levels over a 3-floor run.
**Options / as built:** **A** keep the odds: Q-223's 6–10 was the party's whole take; one roll per member at the same odds gives each character that same 6–10, the target. **B** lower them (each character would then get fewer than 6–10). **Also as built: a member who fell in the fight still rolls** (it was in the fight; the party won). The alternative is living members only.
**Recommendation:** A, and fallen members roll: Expedition 33 and Octopath Traveler give the whole party its rewards after a win, fallen included, and players like that a bad fight doesn't also cost growth; Persona's living-only rule mostly punishes the healer's slip. The odds were set for one stream of levels; each character now has its own stream at that rate, which is exactly about 6–10 per character, under the 21 cap, with the vendor as backup. Diablo III's and Borderlands' instanced loot keep the per-player drop rates of single player for the same reason.
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-223b; the odds are tuning rows (`LevelDropChance`, `MiniBossLevels`) if the nightly sim shows otherwise. A fallen member still gets its roll after a win (it was in the fight).

### Q-042i-b — B-042i: what is left once the mirror builds a trigger's GE in the same call?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-03 (B-042i, desktop) · **Blocks:** —
**Question:** B-042i says a trigger's payload "fires through the spec builder onto the ASC, not into `FActiveSkillEffect`". Since B-042h the mirror binds `OnEffectApplied`, so every `ApplyEffect` (a defender trigger's payload, a starting effect, a cast) already builds its GE through `FWoREffectSpecBuilder` in the same call; the stored copy is read-only under GAS. What does B-042i still do?
**Context:** `Private/Skills/Effects/SkillEffectManager.cpp` (`OnDefenseResolvedHandler`, `ApplyEquipmentEffects`, `ApplyEffect`); `Private/GAS/WoREffectMirrorComponent.cpp` (`BindSources`, `SyncMirror`); `Private/Tests/GASTriggerParitySpec.cpp`.
**Options / as built:** **A** B-042i proves the path with parity specs (`WoR.GAS.TriggerParity`: a defender trigger's payload and a starting effect land as one GE of their identity on both paths, a re-fire replaces, a removal ends the GE) and changes no code; the "no stored copy" half is B-042g's, when the enum store goes. **B** write a second apply path that skips the store now (a GAS-only effect the panel, AI and payouts can't see until B-042g).
**Recommendation:** A. Fowler's ParallelChange: readers moved (B-042ye), payouts moved (B-042yd); the writer's copy is removed last, in one step (B-042g), not kept half-alive. Tag conditions already read GAS tags (B-042x).
**Answer (Crown):** _write here_
**Notes for Claude:** applied in B-042i. B-042g deletes the stored copies and the mirror's "Missing" rebuild with them; the `TODO` at `FWoREffectSpecBuilder::Apply` is retagged to B-042g. No authorable "if the target is Burning" condition exists in `ESkillTrigger`: B-042x's tag reads are the hit-time checks (`WoR.GAS.TagReads`), so this spec has no tag-condition case.

### Q-339 — The one inventory screen: what the verbs do where D-131 is silent
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-04 (B-339 review, desktop) · **Blocks:** —
**Question:** D-131 asks for one placeholder screen with Give, Store, Take, Dismantle and Convert. The build made five choices D-131 doesn't state: how a stack moves, what a chest row offers, when Convert shows, where Dismantle and Convert need the member, and whether evolutions are listed.
**Context:** `Private/Inventory/InventoryVerbs.cpp` (`GetRefusal`, `GetVerbs`), `Private/UI/Hub/InventoryWidget.cpp` (`wor.UI.Inventory`); D-016 (an equipped piece asks first), D-097 (one item type per slot), D-115 (duplicates), Q-321 (a recruit owns nothing), Q-314b (home gear on a run stays).
**Options / as built:** (1) **A** a stack verb moves one item per press, and a whole-stack toggle moves the rest; **B** a count prompt. (2) **A** a chest row offers Take only (gear and stacks come out to the member shown); **B** every verb on chest rows too. (3) **A** Convert shows only on a duplicate's weaker copy (D-115); **B** on any piece. (4) **A** Dismantle and Convert need the member spawned in the level (the economy's owner actor); **B** they work from the store alone. (5) **A** evolutions aren't listed (Q-323: they can't be given yet); **B** list them read-only.
**Recommendation:** A throughout. (1) is Diablo-style one-click moves with a split toggle (Diablo III / IV's stack handling; quick, no modal), (2) and (3) keep the screen a plain list of what each row can do, as Monster Hunter's item box does (a box row only comes out), (4) is the economy's existing contract, (5) waits on Q-323.
**Answer:** **A, A, A, A, A**, by the reference-backed default (2026-11-04). Crown may change any of them.
**Notes for Claude:** as built in B-339; the real CommonUI screen (D-024) inherits them unless Crown changes one. Convert's confirm carries D-016's equipped warning too (review fix).

### D-163 — Six spell schools; the school is an identity, not a limit on effects (changes D-146)
**Status:** DECIDED (Crown, 2026-11-05, with the senior engineer session; recorded by the brain) · **Raised:** 2026-11-05 · **Blocks:** —
**Answer (Crown):** six schools, each a spell's main identity:
- **Destruction**: damage (brought back; no longer retired onto Conjuration).
- **Conjuration**: creation, e.g. a flame spear. It can deal damage, but its identity is the conjured thing (a trait such as high crit is not decided).
- **Enhancement**: buffs.
- **Restoration**: heals and cleanses.
- **Impairment**: debuff control, weakening the target (stat debuffs and the like).
- **Manipulation**: crowd and conceptual control: taunt, forcing a target onto someone else. It leans on status but doesn't own it.
**Rules that stay:** the **6-per-school cap stays** and no total cap is added; the 24-point innate budget (cost = tier) is the real limit, and the cap only stops stacking one school. **Status can come from any school.** A support spell may carry a deliberate status **drawback** (e.g. a Fire heal leaving Overheat on the healed ally) as an authored `StatusIncrease` effect, which Q-174's support rule already allows; it only zeroes accidental generic buildup. The command menu lists only the schools a character has spells in (already built, `CombatCommandMenuSubsystem::BuildSchoolButtons`); six schools plus Back fit a gamepad radial.
**Reference check:** *deckbuilder*: schools are labels and cost filters only (`02-enums.md` ESpellSchool). *Games*: Divinity: Original Sin 2's shared Memory pool and Baldur's Gate 3's shared spell slots keep schools as categories, not limits.
**To verify when built:** a `StatusIncrease` payload can target the healed ally; "Overheat" may be Crown's word for the Fire buildup bar, not a new status (check). The Broken Darkness pool (6 Darkness spells) is separate.
**Notes for Claude:** job B-374. Supersedes D-146's three-school list and Q-356's mapping of Destruction onto Conjuration. Re-tagging spell assets is an editor step; the effect classifier (Q-356c) proposes each spell's school.

### D-166 — Every damage and defence boost has a scope, like Amp (follows Q-164b)
**Status:** DECIDED (Crown, 2026-11-08; recorded by the cloud writer from the brain's message) · **Raised:** 2026-11-08 · **Blocks:** —
**Answer (Crown):** each damage-boost effect (DamageBuff / Debuff, ModifyDamageDealt, Raw / SpellDamageBuff / Debuff) and defence-boost effect (DefenseBuff / Debuff, ReduceDamageTaken / IncreaseDamageTaken) gets a **scope**: All, Physical, Spell or one element. **Default All**, so authored data plays exactly as before. The read is per hit, against the action's element and kind. The gear's Physical / Spell damage lines and stones stay as they are; they already are the Physical / Spell scopes.
**Not part of it:** folding the four "all damage %" channels into one: Crown answered it separately, D-167 (B-384).
**As built (B-383):** `EDamageScope` {All, Physical = not a spell (attacks and abilities, infused or not), Spell, Element = the effect's own element}; `FSkillEffectPayload::DamageScope` / `FActiveSkillEffect::DamageScope`; `USkillEffectManager::GetTotalStatModifierForHit` (GAS twin `SumMagnitudeForHit`); every read in `UDamageCalculator` goes through it, Defense through `GetDefenderDefenseForHit`. Amp's lines take the same meanings (Physical = not a spell; a Spell line added). B-382's implicit keying (any element on a DamageBuff narrowed it) is replaced by the explicit Element scope.
**Reference check:** *deckbuilder*: every Amp / Def line and grant bonus is scoped by damage type, `All` matching everything (`06-bonuses.md`). *Games*: Path of Exile's modifiers name what they scale ("increased Fire Damage", "increased Spell Damage", "increased Physical Damage"); Elden Ring's damage negation is per damage type.
**Notes for Claude:** at UseGAS 1 the composed Defense attribute counted every DefenseBuff whatever its scope; B-385 closed that (an additive scope correction). Displays that read `GetTransientRaw/SpellDamageFactor` or `GetDefenderFlatDefense` show the unscoped total.
**Replaces B-382's keying (merge review, 2026-11-08):** B-382 keyed a DamageBuff / Debuff by its payload's own element; B-383 replaces that with the explicit scope, so a payload with an element but scope All now counts for every hit. Author one element's buff with scope Element. No asset used B-382's keying (both landed in dev the same day). An unkeyed DamageBuff / Debuff stores no element.

### D-167 — One "all damage %" channel: the four add, they don't multiply (answers B-384)
**Status:** DECIDED (Crown, 2026-11-08: "fold them"; recorded by the cloud writer from the brain's message) · **Raised:** 2026-11-08 (D-166 note) · **Blocks:** —
**Answer (Crown):** DamageBuff / Debuff (the difficulty's enemy-strength buff is one), ModifyDamageDealt and the hit's Raw or Spell DamageBuff / Debuff add into **one All-damage percent**, each with its D-166 scope, applied once: ×(1 + total / 100). Before, each multiplied the others. The effect types stay, so authored data loads as before; only stacking changes.
**Balance shift:** one source alone is unchanged; stacked sources hit a little lower. Example: three +20% sources on an ability went from ×1.728 to ×1.6, about −7%. Retuning may be needed after PIE.
**Reference check:** *deckbuilder*: every bonus adds into one total, "add the magnitude" (`06-bonuses.md`, `StatTotal`). *Games*: Path of Exile's "increased" modifiers all add into one pool before the separate "more" multipliers; Diablo IV's Season 4 cut overlapping damage buckets, and players welcomed it.
**Notes for Claude (as built in B-384):** `UDamageCalculator::GetAllDamagePercent`; `GetStatusEffectDamageModifier` applies it once. The old multiplied path stays behind `wor.Damage.FoldAllDamage 0`, marked OBSOLETE, for the before / after check; delete it after Crown's PIE pass. **The stat cap (reference-backed default, B-384 review; Crown can change it):** Raw / Spell buffs now count only in the one sum, which no stat cap limits, the same as DamageBuff always was. So a character already at the damage stat cap still gains from a Raw / Spell buff (before, the cap swallowed it). Mixing the two rules made a Raw buff next to another boost *lower* a capped hit. Path of Exile's "increased" pool isn't capped by the stat either. The other option, keeping the Raw / Spell share capped, needs a capped-share term in the sum.

### D-164 — Apparel: a gear piece outside the budget, with its own crystal socket
**Status:** DECIDED (Crown, 2026-11-08, brain session) · **Raised:** 2026-11-08 · **Blocks:** —
**Answer (Crown):** add an **apparel** gear piece, working like the deckbuilder's (`wor-deckbuilder docs/reference/01-card-model.md`: Apparel, a vessel with HP and Defence lines and a crystal socket):
- **Outside the loadout budget:** apparel never takes budget or an item limit from weapons, adapters or evolutions (D-110 budgets unchanged).
- **Its own crystal socket:** a crystal on apparel is separate from the weapon / adapter crystals; it keys the apparel (its element) and powers no skill (the deckbuilder's rule).
- **Stats:** HP and Defence lines (the deckbuilder's `HP · Amp · Def` without Amp: this game has no Amp stat yet).
- **Separate from cosmetics:** the outfit pieces (D-111) stay the look; apparel is stats only (Monster Hunter's armour vs. layered armour).
- **Two apparel slots** (Crown, 2026-11-08; the deckbuilder's `MaxApparelSeated` 2).
- **An apparel crystal gives extra resistance** to its element (Crown, 2026-11-08), on top of the apparel's own lines (the deckbuilder's resistance apparel: an elemental Defence line).
- **Apparel carries effects** like the deckbuilder's vessels (Crown, 2026-11-08): passive effect rows with a trigger and conditions, and bonuses (`wor-deckbuilder docs/reference/04-effects.md`, `06-bonuses.md`), through this game's skill-effect rows (`FSkillEffect`, the nested condition shape of Q-337e).
- **An evolution can go on apparel** (Crown, 2026-11-08). As on other gear it gives its passive abilities (D-147, B-357c), keys the apparel to its element and adds that element's resistance like a crystal; it powers no skill (the deckbuilder's rule).
**Look into later (Crown):** an **Amp** stat (the deckbuilder's `+2 Amp` / `+1 Fire Amp`: a flat boost to skills, all or one element); not decided.
**Notes for Claude:** new item type in the owned-items store (D-111); stats compose through the stat sources (GAS `UWoRGE_StatSources`); quests can hang off it (D-165).

### D-165 — Gear and evolutions can carry conditional quests
**Status:** DECIDED (Crown, 2026-11-08, brain session) · **Raised:** 2026-11-08 · **Blocks:** —
**Answer (Crown):** a weapon, adapter, apparel piece or evolution can carry **conditional quests**: a hidden quest (`Design/MemoryCatalogue.md` §3.6) that starts when its conditions are met while the player has or wears that item (found, worn, upgraded, used in a certain way). The same no-hints, never-missed and who-receives rules apply (D-100, Q-235d). Probably built later, after the hidden-quest job.
**Notes for Claude:** `Design/MemoryCatalogue.md` §3.11.

### Q-374 — Proposing a school from a spell's main effect: which effect wins
**Status:** ANSWERED (Crown, 2026-11-08) · **Raised:** 2026-11-07 (B-374, cloud) · **Blocks:** —
**Question:** D-163 asks for a validator that proposes each spell's school from its main effect. Spells often carry several effects (a damage spell that stuns, a heal with a drawback). Which effect is "main", where do stun / silence go, and how is Conjuration judged?
**Options / as built (A):** read in this order, first match wins: (1) damage at an enemy → **Destruction** (a drain too, Q-356c); (2) a heal that is not a drain, or a cleanse → **Restoration**; (3) control at an enemy (Stun, Apply Stun, Skip Turn, Silenced, Random Skill) → **Manipulation**; (4) a debuff or authored status buildup at an enemy, no damage → **Impairment**; (5) a buff → **Enhancement**; nothing → no proposal. **Conjuration is never flagged**: its identity is the conjured thing, which effects can't show (D-163 says it may deal damage). **B** stun / silence under Impairment; Manipulation only for a future taunt / forced-target effect. **C** flag Conjuration damage spells as Destruction.
**Recommendation:** A. D&D 5e puts Hold Person, Command and Confusion (taking away what a target does) in **Enchantment**, apart from weakening spells (Ray of Enfeeblement, Bane), and Skyrim's Illusion (Fury, Calm, Fear) is its control school; both are long-loved school splits. Skyrim's Conjuration holds summons and bound weapons, which deal damage, so damage alone doesn't make a conjured spell a Destruction spell. Damage first matches how the AI already reads a spell (Q-356c).
**Answer (Crown, 2026-11-08):** **A, with stun / silence / skip under Impairment.** Pure Stun, Apply Stun, Skip Turn and Silenced, plus debuffs and status buildup → **Impairment**. **Manipulation** is for changing what an enemy does: Random Skill (confusion) now; taunt, forced target, row swap and charm when they exist. **Destruction** = damage. **Conjuration is never flagged:** "we set the school ourselves; a spell that creates something, e.g. shadow tentacles that slow, is Conjuration even if it damages." The checker only warns; the school is authored. (Before: the reference-backed default put the stuns and silences under Manipulation.)
**Notes for Claude:** built in B-374 (`USpellDataDebug::ProposeSchool`, `IsSchoolMismatch`). The validator is informational; re-tagging is an editor step (`docs/PIE/B-374.md`).

### Q-351d — B-351c in two parts
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-351c, cloud) · **Blocks:** —
**Question:** B-351c's readers turned out mostly done: `GetAvailableAbilities` reads the inventory's `FCombatLoadout`, on the one list since B-351, and the stone bonuses read the stone socket. What is left is the crystals' spell slot list (two `AssignedSpells` lists in a position merge, ~69 reads), the old-list deletion after PIE, the editor move of authored stones and the gear screen. One job or parts?
**Options / as built (A):** two parts by the 3-files rule and the editor / UI split, as Q-351 and Q-351c sliced the earlier parts: **part 1** (this branch) the debug readers (`LogActiveLoadout` on the one list and both sockets, `wor.Loadout.Print`) and a spec that an Ability Stone's slot reaches `FCombatLoadout::GetAllAbilities`; **B-351d** the spell lists, the deletion, the editor move and the gear screen. `GetEquippedCrystals` stays on the element socket: its readers are crystal break / repair / element source, where stones take no part. **B** one job.
**Recommendation:** A, the same slicing Q-351 / Q-351c approved; the spell list is a refactor best done with a compiler.
**Answer:** **A**, by the reference-backed default (2026-11-08). Crown may change it.
**Notes for Claude:** part 1 built in B-351c; B-351d added to the backlog under it.

### Q-073 — Run rewards: which materials, how "how far you got" counts, and first numbers
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-073, cloud) · **Blocks:** —
**Question:** D-006 / D-094 pay hub currency and upgrade materials at run end, scaled by progress and difficulty; D-094 lists Gear, Skill and "Unknown" essence, but D-125 retired the typed essences. Which materials does a run pay, what counts as "further", and what are the first numbers?
**Options / as built (A):** **A** the tally is hub Gold (code `ECurrencyType::Prisms`, D-159) + **Gear and Skill Essence**, added per win by rank (mini-boss and boss more) and per chest; "further" = the tally grows with every fight won, plus a **+25 % bonus when the run's boss is beaten**; difficulty scales it (Easy ×0.75, Medium ×1, Hard ×1.5); a win also pays run Prisms (code `ECurrencyType::Gold`) at once (Normal 20, Elite 35, Mini-boss 60, Boss 120 × difficulty). All numbers `TODO: tune`. **B** also Elemental / Pillar Essence in the tally. **C** a per-zone progress table instead of the boss bonus.
**Recommendation:** A. Elden Ring Nightreign and Hades pay a run's meta currency for every encounter cleared plus a clear bonus, which players read as fair ("you always get something, more for finishing"); Gear and Skill Essence are the two upgrade materials D-094 names that still exist (Elemental and Pillar come from dismantling and stones). The numbers follow the D-110 price ladder's scale and are first guesses.
**Notes for Claude:** built in B-073 (`Trial/RunRewards.h`, `UTrialRunSubsystem::RecordFightReward` / `ExitTrial`). Every player is paid in full in co-op (D-103), which covers B-235d's payout part.

### Q-187 — Rest spot: how much does leaving early pay, and what does resting do?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-187, cloud) · **Blocks:** —
**Question:** RunStructure §6 says leaving at a rest spot pays a "reduced (*tune*)" payout. How much, and does a rest happen on every use?
**Options / as built (A):** **A** leaving pays **half** the tally (`RunRewards::LEAVE_EARLY_SHARE` 0.5, no boss bonus), after a confirm; every use of a rest spot rests (full HP / EP, the fallen revived, the last rest spot noted), with no limit. **B** a share by progress. **C** one rest per spot per run.
**Recommendation:** A. Darkest Dungeon's retreat keeps what you carry but forfeits the completion reward, and Hades' rest rooms restore without a limit; players read both as fair. Half is a round first guess, `TODO: tune`.
**Answer:** **A**, by the reference-backed default (2026-11-08). Crown may change it.
**Notes for Claude:** built in B-187 part 1 (`Trial/TrialRestSpot`, `UTrialRunSubsystem::LeaveRunEarly`, `URestSpotWidget`).

### Q-187b — Reviving a mini-boss at its rest spot: how often, how much stronger, and where the party stands
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-187b, cloud) · **Blocks:** —
**Question:** RunStructure §4: a beaten mini-boss leaves a rest spot whose menu can revive it "one tier stronger with one tier better loot, repeatable up to a cap", free. (1) The cap? (2) What "one tier" raises? (3) Where does the party stand after the revive? (4) A client's rest press (co-op)?
**Options / as built:** (1) **A** 3 revivals per mini-boss per run (`MiniBossRevival::MAX_REVIVALS`, TODO tune). (2) **A** each revival adds one tier step to the revived team's Combat Tier for its HP (tier power) and its level drops (`TIER_STEPS_PER_REVIVAL`), capped at S; damage stays its own. (3) **A** part 1 reloads the trial level, so the party starts at the level's start; putting it back at the rest spot is B-187c. (4) **A** B-187c (with saving the marks and revivals).
**Recommendation:** A for each. Hades' Heat / Pact and Elden Ring's NG+ raise the same fight's numbers step by step for better rewards, and players liked choosing their own risk; three steps keep it a short loop (Darkest Dungeon caps its re-run rewards the same way). A tier step is the game's own strength unit (D-118, D-120), so it raises HP and drops the same way a tougher placed enemy would.
**Answer:** **A, A, A, A**, by the reference-backed default (2026-11-08). Crown may change any; the cap and the step are named constants.
**Notes for Claude:** B-187b part 1; new row B-187c. As built (review): only the revived team's members get its steps (other teams caught in the same fight fight as placed), and only a team whose own rank is a mini-boss's leaves a rest spot.

### Q-187d — Co-op rest: what a client's rest restores, how a shared chest tallies, where players return
**Status:** ANSWERED (Crown, 2026-11-08: (1) changed to B; (2) and (3) A confirmed) · **Raised:** 2026-11-08 (B-187d, cloud) · **Blocks:** —
**Question:** (1) When a client presses a rest spot, what is restored? (2) With chests per player (B-235c), does each player's open add to the run's tally (B-073 pays every player the full tally)? (3) Where does each player stand after a revive?
**Options / as built:** (1) **A** the whole shared party on the host (every seat, the friends' included) / B only the presser's characters. (2) **A** a chest counts once, on its first open by anyone / B every player's open counts. (3) **A** side by side at the stand, 150 cm apart, alternating right and left, the stand itself when a side is blocked / B everyone at player starts.
**Recommendation:** all A. (1) Baldur's Gate 3's long rest and Divinity: Original Sin 2's bedroll restore the whole party at once, which co-op players expect. (2) Each player already gets their own chest's item (Diablo IV-style personal loot); counting a chest once keeps the shared payout what one chest is worth to each player rather than doubling it with the party size. (3) Monster Hunter and Deep Rock Galactic regroup the team at one spot, side by side.
**Answer (Crown, 2026-11-08):** **(1) B: only the character(s) that use the rest spot rest**, i.e. the presser's own (the ones that player commands); friends' characters don't heal or revive from someone else's press. In solo that is still the whole party (the player commands everyone). **(2) A** and **(3) A** confirmed. (The reference-backed default had been A, A, A.)
**Notes for Claude:** (1) as Crown changed it: `WoRRestSpot::RestsMember`, the presser's claimed members (`AWoRPlayerState::ClaimsMember` / `ClaimsCharacter`), plus, for the host, every member no player claims (unclaimed and AI seats); `UPartySessionSubsystem::RestMembersWhere`. Earlier note: B-187d (`WoRRestSpot::Rest` on the host, `ATrialChest::Interact` / `IsOpenedByAnyone`, `TrialReturn::GetReturnStand`). (1) restores the host's party, which holds every seat (B-360b); a friend's character outside it is not restored (TODO with B-187e).

### Q-187e — Co-op rest menu: what a client's Revive and Leave do
**Status:** ANSWERED (Crown, 2026-11-08: (1) changed to a vote; (2) A confirmed by Crown: Leave stays personal) · **Raised:** 2026-11-08 (B-187e, cloud) · **Blocks:** —
**Question:** The run lives on the host. From a client's rest menu: (1) what does Revive the mini-boss do? (2) what does Leave do?
**Options / as built:** (1) **A** asks the host, which revives it for everyone (the party fights it again) / B host only, hidden on clients. (2) **A** the client leaves the session only, back to their own hub; the run and its rewards stay with the others / B asks the host to end the run for everyone / C hidden on clients.
**Recommendation:** all A. Monster Hunter lets any hunter abandon a quest alone (they leave, the others carry on, and the leaver gets no reward); Deep Rock Galactic likewise lets a player leave a mission without ending it. A shared revive is the party's choice like resting is (Q-187d).
**Answer (Crown, 2026-11-08):** **(1) Revive the mini-boss is a vote.** Any player can start it from a rest menu. Every player **outside battle** at that moment votes; players in a fight don't vote and aren't counted. It passes only if **all** of them agree (unanimous), and then the host revives it as before. A vote can't start for a starter in a fight, and a player who enters a fight during the vote leaves the voter list. Solo there is no vote: it just revives. **(2) Leave stays as built** (personal: that player leaves the session); Crown can change it.
**Notes for Claude (as built):** `Trial/ReviveVote.h` (rules: the starter's start is its yes; one no fails; `TIMEOUT_SECONDS` 30, TODO tune); `AWoRGameState::StartReviveVote` / `CastReviveVote` (a replicated `FReviveVote`, a 1 s timer that drops voters who entered a fight and checks the timeout); `AWoRPlayerState::ServerReviveMiniBoss` starts it and `ServerCastReviveVote` answers. Placeholder UI: Vote yes / no in the rest menu, the message to each voter, and `wor.Trial.Vote yes | no`.

### Q-187e2 — A passed revive vote while someone is in a fight
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-187e review, cloud) · **Blocks:** —
**Question:** Q-187e lets players outside battle vote while another player fights. But a revive reloads the whole level, which would end that player's fight. What happens when the vote passes during a fight?
**Options / as built:** **A** it waits: everyone is told "the mini-boss returns when the fight ends", and the host revives it once no fight is running; no new vote starts meanwhile / B it fails ("a fight is on") / C the fight is ended.
**Recommendation:** A. Baldur's Gate 3 never lets a party long rest while anyone is in combat; the request has to wait until the fight is over. That way the agreed revive isn't lost and nobody's fight is cut short. B would throw away a vote everyone agreed to, and C would wipe a fight.
**Answer:** **A**, by the reference-backed default (2026-11-08). Crown may change it.
**Notes for Claude (as built):** `AWoRGameState::CloseReviveVote` sets `bReviveWaitsForFight`; the 1 s vote timer revives once `IsAnyFightActive` is false. `ReviveAfterVote` checks `CanReviveHere` again, and the message says what really happened. The client's `ServerReviveMiniBoss` refuses only a player who is in a fight themselves, like the host's path.

### Q-235d — Co-op: who gets a memory the run unlocks?
**Status:** ANSWERED (Crown, 2026-11-08: changed from A) · **Raised:** 2026-11-08 (B-235d, cloud) · **Blocks:** —
**Question:** D-103 says hidden memories go "to whoever qualifies", notified privately. When the host's run unlocks a memory in co-op, which friends get it in their own journal?
**Options:** **A** (first default) a friend gets it when the memory means something to one of their characters (`UMemoryData::CharacterDepth` above None), or everyone when it lists no character. **B** every player in the session always. **C** only the host (friends never collect in co-op). **D** (Crown) the player whose character found it.
**Recommendation (first):** A, after Baldur's Gate 3 / Divinity: Original Sin 2 origin beats.
**Answer:** **Crown, 2026-11-08**, modelled on Shangri-La Frontier's unique scenarios (they belong to the player who triggered them): (1) the memory goes to the **player whose character found it** (met its conditions / triggered it); (2) another player gets it **only if they play the same character and met its conditions themselves** (read against that player's own characters); (3) a memory for **every character** (it lists no character) goes to everyone. Not "anyone whose character the memory names". An earlier "confirmed A" message was corrected by the brain the same morning.
**Notes for Claude:** built in B-235d (`MemoryUnlock::UnlockFor` / `ShouldFriendReceive` / `ShouldHostReceive`; `MemoryConditions::PickReceivers` / `FilterParty` read a conditions event on each player's own part; `AWoRPlayerState::GetOwnCharacters`, `SentMemoryIds`, `Client_UnlockMemory`). "Same character" is read as a character the memory is for, so a friend gets it when it is for one of their characters and their own part of the event met it; the host keeps a memory no friend found (solo unchanged). Left for part 3: sources with no player yet (a client's map-spot / fragment press, a client's gear or reaction at fight start) still count as the host's find; PriorMemory conditions read the host's journal for a friend; a memory the host had from an earlier run is not shared.

### Q-377 — Hidden quests: what "the step in progress" is, whose depth starts one, the notices
**Status:** ANSWERED (confirmed by Crown, 2026-11-08: all A, as built) · **Raised:** 2026-11-08 (B-377, cloud) · **Blocks:** —
**Question:** Crown decided steps done are kept across runs and only the step in progress resets at run end (MemoryCatalogue §3.6). (1) What can a step in progress have that resets? (2) Whose depth decides a start "set per depth"? (3) What do the private notices say?
**Options / as built:** (1) **A** a step can need its conditions met several times in one run (`TimesInOneRun`, default 1); that count is what resets / B steps are single events and nothing resets. (2) **A** the deepest depth the memory has for the player's own characters (the local player's claimed characters, else the local party) / B any party member's. (3) **A** "Something has begun." and "Something has moved forward.", nothing about what or what next / B the quest's name.
**Recommendation:** all A. (1) Monster Hunter's research and Hades' prophecies count repeats toward a goal and keep finished goals; a per-run count gives "the step in progress" a meaning without losing finished steps. (2) Matches Q-235d: a memory is the player's own character's. (3) D-100's no-hints rule (Shangri-La Frontier tells you a scenario began, never how to go on).
**Answer:** **A, A, A**, by the reference-backed default (2026-11-08). Crown may change any; the notice text is a placeholder (Crown's words). (4, review) the event that starts a quest does not also do its first step (SLF: a scenario's start is its own beat), and its end memory goes to its player alone (they did the quest, Q-235d).
**Superseded in part by D-171 (B-397, 2026-11-09):** the discovery notice ("Hidden quest discovered: <title>") and the next-goal notice replace both placeholder notices.
**Crown (2026-11-08):** kept as built, all A. The two notices ("Something has begun." / "Something has moved forward.") are placeholders: Crown writes lore-flavoured lines later. They sit in one place, `HiddenQuestNotice` at the top of `HiddenQuestSubsystem.cpp`, marked `// TODO: Crown's text`.
**Notes for Claude:** B-377 (`UHiddenQuestData`, `UHiddenQuestSubsystem`). The journal itself is not saved yet (transient), so after a reload a quest's start memory is gone from the journal while the quest's progress stays: flag for the save work. Co-op friends' quests: B-377b.

### Q-388 — Main and side quests: one quest type, what the journal shows, the notices, who gives one
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-08 (B-388, cloud) · **Blocks:** —
**Question:** MemoryCatalogue §3.12 / §3.13: main and side quests are visible and tracked in the journal with their goal shown. (1) Are they their own data, or the hidden-quest data with a flag? (2) What does the journal show? (3) What do their notices say? (4) How is one given before V, NPCs and conversations can give quests?
**Options / as built:** (1) **A** the hidden-quest data with a Kind (Hidden / Main / Side), a Title and a Goal per step; the same steps, saving and start memories / B a separate quest type. (2) **A** each started main or side quest, main first: its title and the current step's goal, or "done" / B every step listed. (3) **A** "New quest: {title}", "{title}: {next goal}", "Quest complete: {title}" (placeholders; hidden quests keep their unhinted notices, D-100) / B no notices. (4) **A** a memory starts one through its start memories as now; `StartQuestById` is what the story, V, a conversation or an NPC will call, with `wor.Quest.Give <id>` standing in / B wait for those systems.
**Recommendation:** all A. Skyrim keeps main, side and miscellaneous quests in one quest record with a type field, which is why its journal and its hidden radiant quests share one system; The Witcher 3 and Skyrim both show the current objective rather than the whole step list, and announce "quest started / objective / completed" in a short banner. Sharing the data means everything hidden quests already do (saving, conditions, curses, co-op reading) works for visible ones at once.
**Answer:** **A, A, A, A**, by the reference-backed default (2026-11-08). Crown may change any; every quest's title, goals and notice wording are Crown's (placeholders, `HiddenQuestNotice` in `HiddenQuestSubsystem.cpp`, marked `// TODO: Crown's text`).
**Notes for Claude (as built):** B-388: `EQuestKind`, `UHiddenQuestData::Kind` / `Title` / `GetDisplayTitle` / `GetGoalAfter`, `FHiddenQuestStep::Goal`; `UHiddenQuestSubsystem::GetVisibleQuests` (it gathers the assets once for a quest restored from the save) / `StartQuestById` / `KnownQuests`; `UMemoryJournalWidget::ShowQuestsPage`. No save change (the kind, title and goals live on the asset). Part 2: shared goals for everyone present (co-op, §3.13), the givers.

### Q-397 — Found hidden quests in the journal: the finish notice, placeholder text, list order
**Status:** ANSWERED (approved by the reference-backed default, 2026-11-12; Crown vetoes) · **Raised:** 2026-11-12 (B-397 desktop review) · **Blocks:** —
**Question:** D-171 shows a found hidden quest privately, with its current goal only. Three build details aren't in D-171: (1) does a hidden quest's finish show a notice, (2) what text shows when a quest has no title or goal authored, (3) where found hidden quests sit in the journal.
**Recommendation:** (1) "Quest complete: <title>", as main and side quests already do (Q-388), since a found quest is now a visible one. (2) "Unnamed hidden quest" and "The way on is not yet clear." as placeholders, with editor warnings (`IsDataValid`) so an author fills them. (3) Main, then side, then hidden (`JOURNAL_RANK_*`). Skyrim's journal lists main quests first and miscellaneous ones last, and its unfinished ones above finished ones.
**Answer:** the recommendation, by the reference-backed default (2026-11-12). All text is Crown's to change (placeholders in `HiddenQuestData.cpp` and `HiddenQuestNotice`). Known: the finish notice is replaced at once by the "New memory" notice, since they share one on-screen slot (`ATrialMapFeature::ShowMessage`). **Crown, 2026-11-12:** confirmed as built: a private notice with the current step, and the journal lists the newest quest first. Desktop note: within each group (main, side, hidden; unfinished before finished) the list is ordered by quest id, not by when it was found; newest-first needs a found-order on `FHiddenQuestProgress` (a follow-up). **Built 2026-11-12** (`fix/Q-397-newest-first`): `FHiddenQuestProgress::FoundOrder`, saved (save v35); within each group the newest found quest is first, then by id.

### Q-378 — Curses: how one is named, given, lifted and held
**Status:** ANSWERED (Crown, 2026-11-08: changed; the rest kept) · **Raised:** 2026-11-08 (B-378, cloud) · **Blocks:** —
**Question:** MemoryCatalogue §3.8: a curse is a reward that is a penalty and a key, lasting across runs until its own quest or memory removes it. (1) How is a curse named and given? (2) How is it lifted? (3) Can several be held? (4) In co-op, whose is it?
**Options / as built:** (1) **A** a memory's Curse reward names it by id (`RewardId`) and gives it when that memory goes into the player's journal / B a curse asset with its own unlock. (2) **A** a RemoveCurse reward on another memory (its own quest's end memory, or a memory) / B a merchant or rest-spot cure. (3) **A** yes, any number, each its own key / B one at a time. (4) **A** the player who got the memory (their own journal and save) / B the whole party.
**Recommendation:** all A. Shangri-La Frontier's curses (Lycagon's Mark) come from what the player did and stay until a specific scenario lifts them, and they are the key to other scenarios; Dark Souls' curse-style statuses and Elden Ring's Frenzied Flame are likewise lifted by one specific act. Per player follows Q-235d.
**Answer:** **A, A, A, A**, by the reference-backed default (2026-11-08). Crown may change any; which curses exist and what they say is Crown's (lore). What a curse weakens in a fight is B-378b: by the same default, its penalty lines weaken the holder's own party characters only (not enemies, not a friend's), in and out of fights, flat (not tier-scaled), summed when several are held.
**Answer (Crown, 2026-11-08; MemoryCatalogue §3.8 on dev):** (1) a curse is given by a **memory or a hidden quest** (the quest's end, or a step's reward). (2) A curse can be a **hidden-quest condition** ("parry while this curse is on you": the CurseHeld condition on a step). (3) Curses are **clearable**: by a RemoveCurse memory or quest, or by the **player choosing to clear one** (by default a hub service with a placeholder C++ button; Crown can move it). While it's cleared, a quest step that needs it can't move on. (4) Curses are **regainable**: meeting its giving memory's or quest's conditions again gives it back. This is an exception to the one-time unlock for curse-giving: the curse comes back, not the memory text. The rest of Q-378 stays as built.
**Notes for Claude (as built, Q-378 change):** `UCurseSubsystem::ClearCurse` / `RegainFrom` / `CheckRegain` (called from `MemoryConditions::CheckEvent`); `AddCurse` no longer refuses a curse lifted before. `FHiddenQuestStep::Rewards`; `UHiddenQuestSubsystem::RegainCurses` (a done step met again; for a finished quest's last step, its end memory's curses too). One meeting is enough to regain. The hub's Clear curse button is B-378b; `wor.Curse.Clear <id>` for now. TODO(co-op): a friend's own curses regain on their machine. A curse lifted by its RemoveCurse cure is regainable too, as Crown's words say (review: a cure and the giver met by the same event don't undo each other; `UCurseSubsystem::BeginEvent`). **Confirmed by Crown (2026-11-08, MemoryCatalogue §3.8):** a lifted or cleared curse is regainable, as built.

### Q-379 — Hidden counters: what is counted, whose, and when a milestone opens
**Status:** ANSWERED (confirmed by Crown, 2026-11-08: kept as built, all A) · **Raised:** 2026-11-08 (B-379, cloud) · **Blocks:** —
**Question:** MemoryCatalogue §3.9: a hidden running total on the save ("parried 50 times as Sapphire") that keeps counting across runs. (1) What is counted first? (2) Per character or per player? (3) In co-op, whose save counts a friend's character? (4) When does a milestone memory open?
**Options / as built:** (1) **A** Parries (a Perfect Guard, D-084) and Kills (finishing blows) / B a long list now. (2) **A** both: each counter per character and for all characters together; a memory names the character or not / B per player only. (3) **A** the player who plays it (their machine counts it) / B the host's. (4) **A** at the next memory event after it is reached (a fight won, a spot, a fragment) / B at once, mid-fight.
**Recommendation:** all A. Shangri-La Frontier's hidden stats and Monster Hunter's per-weapon hunt counts track what a character did across sessions; two counters cover the catalogue's example and more are one line each. Per player follows Q-235d. Checking at memory events keeps fights free of story interrupts (pillar: story between fights).
**Answer:** **A, A, A, A**, by the reference-backed default (2026-11-08). Crown may change any; which milestones exist is Crown's.
**Crown (2026-11-08):** kept as built.

### Q-381 — Gear quests: where they are authored, and what "has or wears" means first
**Status:** ANSWERED (confirmed by Crown, 2026-11-08: kept as built; activations added, B-381) · **Raised:** 2026-11-08 (B-381, cloud) · **Blocks:** —
**Question:** D-165: a weapon, adapter, apparel piece or evolution carries a hidden quest that starts when its conditions are met while the player has or wears it. (1) Where is it authored? (2) Is "has" (owned, not worn) included now? (3) In co-op, whose quest is it?
**Options / as built:** (1) **A** on the item (`BoundQuests`, beside its `BoundMemories`), each with the conditions that start it / B on the quest. (2) **A** worn first (the event's worn gear and primary evolution); owned-only starts later / B both now. (3) **A** the player whose character wears it (Q-235d) / B the host.
**Recommendation:** all A. NieR: Automata's weapon stories open as you level the weapon you use, and the item is where a designer looks for what it carries (as bound memories already are). Worn gear is what memory events record today; owned-only needs the owned store in the event (a later slice).
**Answer:** **A, A, A**, by the reference-backed default (2026-11-08). Crown may change any; which quests exist is Crown's.
**Crown (2026-11-08):** kept as built, and added **activations** (MemoryCatalogue §3.11): a gear quest's start can need the item in a certain state: a crystal of a given element in its socket (e.g. an apparel piece with a Fire crystal), an evolution attached, an augment stone, an upgrade level or tier. Built on B-381 (WornItemState condition).

### Q-380 — Apparel: slots, what its crystal gives, evolutions on it
**Status:** ANSWERED (Crown, 2026-11-08; (4) tier scaling confirmed by Crown) · **Raised:** 2026-11-08 (B-380, cloud) · **Blocks:** —
**Question:** D-164 left open: (1) how many apparel slots; (2) what an apparel crystal gives beyond its element; (3) whether an evolution can sit in an apparel socket, and what it gives; also (4) whether apparel's lines scale with its tier.
**Answer (Crown, 2026-11-08):** (1) **two** (the deckbuilder's `MaxApparelSeated` 2). (2) **resistance to its element**, on top of the piece's own lines; apparel also **carries effects** like the deckbuilder's vessels. (3) **yes**: as on other gear it gives its passive effects (D-147 / B-357c), keys the piece to its element and adds that element's resistance like a crystal, and powers no skill; its cost does not matter (outside the budget). No augment stone. (4) **yes**, as every gear line (HP raw), by the reference-backed default; Crown may change it.
**Notes for Claude:** B-380: `ApparelRules::MAX_APPAREL_SLOTS`, `CRYSTAL_ELEMENT_RESISTANCE` (5, TODO tune), `CanSocket`, `FApparelEntry::GetEvolution`; the effects through the loadout's effect gatherers. At merge with B-357b, gate the apparel evolution's passives as gear evolutions are (charge level 2).
**Crown (2026-11-08):** (4) kept: apparel lines scale with the piece's tier, as built.

### Q-387 — Crystals grant Amp of their element by tier (Q-164b's "later question")
**Status:** Answered (approved by the reference-backed default: the deckbuilder rule) · **Raised:** 2026-11-08 (brain) · **Blocks:** —
**Question:** In the deckbuilder a Crystal's and an Evolution's Amp come from their tier, to their own element. Should socketed crystals here grant Amp the same way?
**Answer (default):** yes. A refined crystal in a worn socket (the weapon's or adapter's element socket, an apparel piece's) grants Amp to its element by its tier: **F 0, E 0, D 1, C 1, B 2, A 2, S 3** (`wor.core/.../TierLadders.cs:20-30`). The evolution in the character's own seat grants the same by its tier. An evolution in a **gear** socket gives none: here it gives passives only (D-147, this game's ruling; the deckbuilder has no such rule). Quartz and other element-less crystals give none; a **broken** crystal or seated evolution gives none (it already loses its element key and spells, D-083); a fusion gives none (only a crystal-kind socket counts). Built in B-387.
**Notes for Claude:** the crystal-on-apparel +5 element resistance (D-164) stays as it is; the deckbuilder's matching crystal Def grant is not ported (resistance already covers it).

### Q-386 — Apparel Amp lines (follows D-164 and Q-164b)
**Status:** Answered (approved by the reference-backed default: the deckbuilder rule) · **Raised:** 2026-11-08 (brain) · **Blocks:** —
**Question:** D-164 gave apparel only HP and Defence lines because this game had no Amp stat. Now it has one (B-382). Should apparel carry Amp?
**Answer (default):** yes, as the deckbuilder's Apparel does (default tiles `HP · Amp · Def`, `01-card-model.md`). Apparel's Amp lines join the wearer's one Amp total like any gear's. Built in B-386.

### Q-380d — Apparel socket: what happens to the crystal taken out?
**Status:** Answered (approved by the reference-backed default) · **Raised:** 2026-11-08 (cloud writer, B-380d) · **Blocks:** —
**Question:** When a new crystal goes into an apparel piece's socket, what happens to the old one?
**Answer (default):** it goes back to storage as one crystal of its type and tier. Its wear isn't kept, because stored crystals carry none. An evolution taken out stays owned. Reference: Monster Hunter World / Rise decorations come out of gear intact and freely, which is widely liked because it makes trying builds cheap. D-097 here says items are never thrown away.
**Notes for Claude:** built in `UPoolSubsystem::AttachToApparel`. If swapping out a worn crystal becomes a free repair, keep its wear or charge the repair cost: Crown's call.

### Q-380c — Apparel worn on an authored (lore) loadout: owned or stripped?
**Status:** Answered (approved by the reference-backed default); built in B-380e · **Raised:** 2026-11-08 (B-380c review) · **Blocks:** —
**Question:** Apparel authored on a character's lore loadout isn't in the store. Strip it like other unowned gear, or keep it?
**Answer (default):** keep it, as the character's own kit. The first draw banks it into the store, as `BankStartingGear` does for authored weapons, so it is owned and `StripUnownedGear` treats it like any piece. Apparel the player puts on a lore loadout is saved per character (lore loadouts themselves are rebuilt from the asset). Reference: this game's own starting-gear rule (B-321); the deckbuilder's starting deck is owned.
**Notes for Claude:** B-380e. The lore loadouts are rebuilt from the asset each draw, so banking must match by asset and slot, not by a new id, or each session mints a copy. Needs a build to test.

### Q-164b — An Amp stat? (D-164 "look into later"; reshaped by Crown 2026-11-08: compare first)
**Status:** Answered (Crown, 2026-11-08): **A, as an addition** (existing damage sources unchanged; folding ModifyDamageDealt into DamageBuff is not part of it). Defaults taken: small numbers, flat into the base per action, no status buildup, crystal Amp by tier later. Built in **B-382** · **Raised:** 2026-11-08 (cloud writer, from D-164) · **Blocks:** —
**Question:** The deckbuilder's cards carry **Amp** (`+2 Amp` for every skill, `+1 Fire Amp` for one element's) and **Def** (`+1 Def`, `+2 Fire Def`). They are flat lines on any card, all added into one total. Does this game need Amp, or does an existing source already cover it? Judge it by "granular and composable".
**The comparison:** `docs/analysis/DamageAndDefenceSources_2026-11-08.md` (every damage and defence source, with code lines, scope and stacking).
- **Defence: already covered.** Element resistance is the deckbuilder's element Def: keyed to one element and summed from every source (gear, apparel, evolution, class profile, effects). Defence is its plain Def.
- **Damage: one gap.** Nothing raises one element's damage.
  - Gear has only Raw / Spell lines (`FEquipmentStatBonus`).
  - The all-damage effects ignore their element (`GetTotalStatModifier`).
  - Meanwhile four "all damage %" channels already multiply each other (DamageBuff, ModifyDamageDealt, Raw / SpellDamageBuff, difficulty).
**Options:**
- **A — Amp as keyed lines in one sum (the deckbuilder's model).**
  - **The line:** an `Amp` line has a scope: All, Physical, Spell or one element. It can sit on gear, apparel, evolutions, curses and effects.
  - **The sum:** every line whose scope matches the action is added into one Amp total, as resistance is summed today.
  - **Where it enters:** flat, added to the skill's base before the multipliers, once per action, not per hit.
  - **Effects:** an element-keyed DamageBuff reads through the existing exact-element read (`GetTotalStatModifierForElement`, already used for status buildup). The generic and the keyed reads are two calls, so they never double-count.
- **B — Amp as a percent**, all or one element (`+10% Fire damage`): one more multiplier beside the four, the usual stacking inflation.
- **C — a flat add after the multipliers** (beside the stone): it fades at high tiers (tier power reaches ×4.8) unless its numbers scale with the item's tier.
- **D — no Amp.** Element damage stays inexpressible; build variety per element comes only from the target's resistances.
**Recommendation:** **A**.
- **The deckbuilder comes first.** It is this game's simplest level, and its Amp is exactly "keyed lines, one sum". This game already composes defence that way, so Amp mirrors resistance and adds no new idea.
- **Reference-backed:**
  - **Path of Exile.** "Adds X to Y Fire Damage" is added to the base and then scaled by the multipliers; flat added damage of one element is a well-liked build axis. It is also known to make fast multi-hit skills run away, which per-action Amp avoids.
  - **Monster Hunter.** A weapon's separate element value makes element builds (Fire against Fire-weak monsters) a favourite way to play.
  - **Diablo IV, Season 4 ("Loot Reborn", 2024).** It cut many overlapping damage affixes down to fewer, clearer ones, and players welcomed it. That argues against B's fifth percent channel.
- **Defaults if Crown picks A:**
  - small numbers, like the deckbuilder's +1 / +2 against base damage;
  - Amp does not raise status buildup (StatusMultiplier has its own line);
  - crystals granting Amp of their element by tier (the deckbuilder's F0 E0 D1 C1 B2 A2 S3 ladder) is a later, separate question.
- **A separate tidy-up (not part of this question):** fold ModifyDamageDealt into DamageBuff, since both are "all damage %".
**Notes for Claude (as built in B-382):**
- `FEquipmentStatBonus` gets `BonusAmp` plus a per-element Amp (a nine-entry map or nine lines). It is summed in `GetActiveStatBonus` and read in `PreviewActionDamage` for the action's resolved element, before the infusion and tier multipliers.
- An element-keyed DamageBuff effect reads through `GetTotalStatModifierForElement`.
- The `wor.Damage` breakdown shows the Amp line.
- Add a DamageCalculatorSpec case.

### D-168 — Defence is resistance by damage type: the general Defence becomes "All" resistance
**Status:** DECIDED (Crown, 2026-11-08, brain session) · **Raised:** 2026-11-08 · **Blocks:** —
**Answer (Crown):** treat defence as the deckbuilder does (`wor-deckbuilder docs/reference/01-card-model.md`: `+1 Def`, `+2 Fire Def`, all lines summed into one total), as **resistance by damage type**: one family of scoped lines (**All**, Physical, Spell, each element), summed per type from every source (gear, apparel, crystals, evolutions, effects, the class table).
- Today's general **Defence becomes the "All" line** of that family (Crown: "isn't that how it works in most games"; it keeps today's behaviour: a cut against every hit).
- **The % maths stays** (this game's numbers are tier-scaled up to ×4.8, so the deckbuilder's flat +1 / +2 would fade): the All line keeps Defence's step and its 75% cap (ED-20); the per-type lines keep resistance's step and its ±50% cap (ED-27). No balance change intended.
- Mirrors Amp (Q-164b) and the scopes of D-166.
**Notes for Claude:** a naming and data-shape change first (one `Resistance` line type with a scope; `Defense` read as its All line; old fields read across), then the readers. Rules ED-20 / ED-27, the Resistance and DamageCalculator docs.

### Q-389 — Resistance by damage type: which Physical line counts for damage
**Status:** ANSWERED (Crown, 2026-11-09: B, changed from the default) · **Raised:** 2026-11-08 (B-389, cloud) · **Blocks:** —
**Question:** D-168 adds a Physical resistance line for damage. The resistance columns already have a Physical column (B-358), but it feeds status buildup only, and the class table puts **+15 on Generic and −15 on Resonator** in it. Should damage read that column, or a new line?
**Options / as built:** **A** a new damage-only line (`FResistanceBonus::PhysicalDamage`, with `SpellDamage` beside it); the buildup column stays buildup-only, so old data plays exactly as before / B read the buildup Physical column for damage: Generic characters take 15% less physical damage, Resonators 15% more, which is a balance change.
**Recommendation:** A. D-168 says "no balance change intended", and the deckbuilder's Def lines are separate damage lines from the buildup it tracks elsewhere. Path of Exile also keeps physical damage reduction apart from ailment avoidance.
**Answer (Crown, 2026-11-09):** **B.** "Generic should take less physical damage and Resonators more, by the nature of their classes." Damage reads the class table's Physical column as the class's Physical line (Generic +15%, Resonator −15%, Refractor 0), summed into the Physical scope line under the ±50% cap. This is an intended balance change, Crown's exception to D-168's "no change". (First default, 2026-11-08: A.)
**Notes for Claude (as built):** B-389.
- Q-389 B: `GetScopeLineResistance` adds `ClassInnateResistanceTable::GetClassInnateResistance(Target, None, Physical)` for a hit that is not a spell.
- `PhysicalDamage` and `SpellDamage` are appended to `FResistanceBonus`. They are saved per instance as tagged fields, so old saves read 0, and they are not in `ResistanceColumns::Types`.
- Defence is unchanged and is read as the All line.
- Step 3 applies `ElementResistance + ResistanceScopeLine` under ±50%.
- Not yet scoped: ResistanceBuff effects, DoT ticks (element only), and the gear roll. They will get scope lines when authored data needs them.

### Q-042f — GAS stage 3 step 5: one GE per stone, or the stat's one sources GE?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-042f, cloud) · **Blocks:** —
**Question:** Stones reach GAS today as the Stone factor on each stat's one sources GE (SetByCaller), built by the attribute sync. Should each stone become its own GE (one per socket and stat), or should the aggregated sources GE stay, built through the spec builder?
**Options / as built:** **A** keep one sources GE per stat, built by `FWoREffectSpecBuilder::BuildStatSources` / `BuildPoolSources` (the same SetByCaller values, so every number is unchanged), and add stones to `wor.Effects.Compare` (and so B-134's compare) / **B** per-stone GEs (`MultiplyAdditive` within a stone group, a diff by socket identity, the Stone SetByCaller retired): new GAS-side composition that must reproduce Pattern P exactly.
**Recommendation:** A. GASMigration's own risk list says Pattern-P maths "must stay exact" and is kept as one pure C++ function; GAS's documented pattern (tranek's GASDocumentation, Epic's Lyra) is SetByCaller for values computed outside GAS. Item effects already enter through the builder as their own GEs (B-042c / i).
**Answer:** **A**, by the reference-backed default (2026-11-09). Crown may change it.
**Notes for Claude (as built):** B-042f. The read-time refresh (Q-042p / Q-042yb) stays: the sources GEs are still refreshed from the game-side layers. B-042g deletes the enum path.

### Q-042g — The enum path's deletion: what FActiveSkillEffect becomes, and how the job is cut
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-042g, cloud) · **Blocks:** —
**Question:** B-042g says "retire `FActiveSkillEffect` storage". But the struct is also `ApplyEffect`'s input, the event payload, and what 62 specs and the Blueprint library build. Should it go with the store? And how is a job this large (about 40 clusters) cut?
**Options / as built:** (1) **A** keep `FActiveSkillEffect` as the description of an effect to apply (input and event payload); only the per-actor store, the switch and the ID schemes go / B delete it and author GE specs directly. (2) **A** six parts, each compilable and behaviour-preserving at UseGAS 1 (B-042g … B-042g6) / B one large job.
**Recommendation:** A, A. GAS itself splits a description (the GE class and spec) from the live instance (the active GE). Lyra and tranek's GASDocumentation keep game-side "effect definitions" as data that builds specs. Deleting the input struct would touch every caller for no behaviour change. The incremental rule (CLAUDE.md: build new alongside old, remove after PIE) argues for parts.
**Answer:** **A, A**, by the reference-backed default (2026-11-09). Crown may change either.
**Notes for Claude (as built, part 1):**
- UseGAS stays 0 by default in part 1. Flipping it would leave 20 spec AfterEach resets out of step with the default, and part 2 deletes the switch anyway.
- `ESkillEffectTiming` is authored data (`FSkillEffectPayload`, `BreakTable`), so part 6 keeps the enum and removes only its runtime uses.

### D-169 — Curses have tiers; clearing one costs essence by tier
**Status:** DECIDED (Crown, 2026-11-09, desktop operator session) · **Raised:** 2026-11-09 (B-378b hand-off: the hub's Clear curse service is free) · **Blocks:** —
**Answer (Crown):** curses are **tiered like items, F to S** (`EItemTier`; corrected by Crown 2026-11-09: not Light / Medium / Heavy), and the price to clear one is set **by its tier**. The price is paid in **essence**: **Elemental or Pillar Essence, chosen per curse** (authored on the curse).
- Reference: Darkest Dungeon's Sanitarium charges more to remove worse quirks; a light curse is cheap to drop, a heavy one is a real choice.
- Starting prices (*starting values, tune in PIE*): follow the game's existing essence-by-tier price ladder (the same tier steps items use, D-125 balances); F cheapest, S dearest.
- The penalty itself stays as authored per curse (Q-378's "flat, not tier-scaled" penalty is unchanged); the tier sets the clear price only.
**Notes for Claude:** `UCurseData` gains `Tier` (`EItemTier`, F-S) and `ClearEssence` (Elemental / Pillar); the hub Clear curse button charges it through the existing economy service (D-125 balances), refused with a message when short. Which curses exist, their names, text and tiers stay Crown's (lore). Job: B-390.

### Q-390 — Curse clear price: a curse with no asset, and a co-op client's clear
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-390, desktop review) · **Blocks:** —
**Question:** D-169 prices a curse's clear by the tier and essence authored on its `UCurseData`. (1) A held curse with no asset (a reward id nobody authored yet): what does it cost? (2) Essence is spent on the server (`UCurrencyComponent::Spend`), so a co-op client's clear can't pay from its own machine: what happens?
**Options / as built:** (1) **A** the asset defaults (F tier, Pillar Essence: the cheapest step) / **B** not clearable until authored. (2) **A** refused for now ("The payment didn't go through."), clearing joins the co-op plumbing as a server request / **B** keep a free clear on clients.
**Recommendation:** (1) A and (2) A. Most games treat an unconfigured shop item as its base price rather than unbuyable (a missing price is a content gap, not a lock), and every paid service in this game is server-authoritative (D-046 wallets, the shop); a free client path would be a hole in D-169.
**Answer:** **(1) A, (2) A**, by the reference-backed default (2026-11-09). Crown may change it.
**Notes for Claude (as built):** B-390. `UCurseSubsystem::PayToClearCurse`: no asset prices as `GetDefault<UCurseData>()`; while the asset registry is still loading it refuses ("still loading"), so an S-tier curse is never priced at F. Client clear: CurseSystem.md Known Limitations.

### Q-043a — GAS stage 4 part 1: how big is the cost GE, and where does its number come from?
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-043a, cloud) · **Blocks:** —
**Question:** B-043 asks for "cost GEs with MMC magnitudes". Part 1 has no `UGameplayAbility` yet (that is B-043b), so an MMC would have no ability to read the skill from. Should the cost GE compute the cost itself now (a second copy of `CalculateActionEnergyCost` inside an MMC), or carry the number the one cost function already gives?
**Options / as built:** **A** the GEs are sized by SetByCaller (`SetByCaller.Cost.Energy` / `.Health`, minus the cost) from `CalculateActionEnergyCost` and the backlash stored at commit; the MMC arrives with B-043b, when the ability is the source object / **B** an MMC now that rebuilds the cost from the action (a second formula that must match the first everywhere: preview, AI estimate, spend).
**Recommendation:** A. tranek's GASDocumentation (the community's standard GAS reference) lists SetByCaller as the way to size a GE from a value computed outside GAS, and Epic's Lyra doesn't put costs in an MMC at all (its `ULyraAbilityCost` objects compute in C++). One formula keeps preview, AI estimate and spend equal, which today's code guarantees (`UActionExecutor::CalculateActionEnergyCost`, `ActionExecutorCosts.cpp:75`).
**Answer:** **A**, by the reference-backed default (2026-11-09). Crown may change it.
**Notes for Claude (as built):** B-043a. Behind `wor.Costs.UseGAS` (default 0), live only with `wor.Effects.UseGAS` 1 (the Vitals set hands a GAS Health / Energy change to the game's path only then). The Silence seal check stays before the spend. Crystal wear stays custom. B-043h deletes the switch after Crown's PIE.

### Q-043b — GAS stage 4 part 2: how the skill ability is instanced, gets its action, and pays its cost
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-043b, cloud) · **Blocks:** —
**Question:** B-043b grants each loadout skill as a `UWoRGameplayAbility` spec and lets the orchestrator start an action through it. Five non-lore choices: (1) instancing; (2) net execution; (3) how the ability gets the `FAction` (targets, infusion level, source); (4) one class or one per delivery shape now; (5) costs, and whether the cost MMC Q-043a deferred to "here" is added.
**Options / as built:**
- (1) **A** InstancedPerActor (one instance per granted spec, reused each turn) / **B** InstancedPerExecution.
- (2) **A** ServerOnly / **B** ServerInitiated (also runs `ActivateAbility` on the owning client, which would start a second executor run there).
- (3) **A** a stack scope (`FWoRSkillActivationScope`) around one `TryActivateAbility`: the ability and its `CheckCost` read the action from it / **B** activate by GameplayEvent with the action in the payload.
- (4) **A** one class now, the shape as `Ability.Shape.*` tags on the spec (dynamic source tags), per-shape subclasses with B-043c–e / **B** per-shape classes now.
- (5) **A** `CheckCost` = the executor's spendable EP against `CalculateActionEnergyCost` for the action (the skill's plain cast when there is none); `ApplyCost` pays nothing because `ExecuteActionAsync` already pays at commit (`SpendEnergy`, B-043a's cost GE when on) and the backlash after the action; **no MMC** / **B** an MMC on the cost GE reading the ability's source object.
**Recommendation:** all A.
- (1) Epic's Lyra sets InstancedPerActor in `ULyraGameplayAbility`'s constructor, and tranek's GASDocumentation ("Instancing Policy") calls it the usual choice, per-execution being the costly one; a turn-based combatant runs one action at a time.
- (2) The orchestrator and executor are server-authoritative (co-op plumbing, D-103); ServerInitiated would need a client-side guard for nothing. GASDocumentation lists ServerOnly for abilities with no client prediction.
- (3) GASDocumentation ("Passing Data to Abilities") lists the event payload and storing the data where the ability can read it; the row asks for `TryActivateAbility`, which takes no payload, and `CanActivateAbility` / `CheckCost` never see event data, so the cost check could not read the action's infusion level. The scope lives only for the one synchronous call.
- (4) GASMigration §5 already plans one class per delivery shape; it arrives with the shapes' tasks (B-043c–e). Until then every skill runs the same executor call, so one class is enough.
- (5) Exactly one payment: the executor pays now, so an ability cost would pay twice. An MMC only sees the GE spec (the skill, not the action's infusion level, source or spell source), so it would price the plain cast and differ from the real cost: a second formula, which Q-043a ruled out. Lyra keeps costs in C++ (`ULyraAbilityCost`), not in an MMC. The cost moves onto the ability (`ApplyCost` applying B-043a's SetByCaller cost GE with the action's cost) when the executor shrinks (B-043f).
**Answer:** **all A**, by the reference-backed default (2026-11-09). Crown may change any.
**Notes for Claude (as built):** B-043b. `GAS/Abilities/WoRGameplayAbility.h`, `GAS/Abilities/WoRSkillAbilities.h`; `wor.Abilities.UseGAS` (default 0). Granted at fight start (`GrantLoadoutSkills`: weapon attacks, abilities, spells) whatever the switch (no play change), cleared at fight end; a skill gained mid-fight (weapon switch, Broken Darkness pool) is granted on first use. Still on the old call: Defend, Item, Flee, Switch Weapon, and a ritual's fire (B-043g); an activation GAS refuses falls back to the old call.

### Q-043c — GAS stage 4 part 3: where melee impacts meet the ability, and whether the montage moves
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-043c, cloud) · **Blocks:** —
**Question:** B-043c makes a melee hit arrive at its skill's ability as `Event.Combat.Impact` (`WaitGameplayEvent`). Three non-lore choices: (1) where the impact is turned into the event; (2) whether the skill montage moves into `UAbilityTask_PlayMontageAndWait` now; (3) which actions listen.
**Options / as built:**
- (1) **A** in the executor's one Impact subscriber: `OnCombatNotifyReceived`'s Impact branch (and the montage-less impact loop) call `RouteImpactFrame`, which sends the event to the executing actor when its skill ability is running the action and listening, else resolves as before / **B** in `UCombatNotify::Notify`, skipping the `OnCombatNotify` broadcast.
- (2) **A** keep the montage chain (ritual, skill, return legs, warp, interrupts, timeouts) in the executor this part; only the impact moves / **B** play the skill leg with `PlayMontageAndWait` in the ability now.
- (3) **A** every non-spell action whose skill lands impacts (`HitCount > 0`), melee or not; spells keep their cast path (B-043d/e) / **B** `Ability.Shape.Melee` only.
**Recommendation:** all A.
- (1) Lyra's melee and tranek's GASDocumentation ("Gameplay Events", "Ability Tasks") use the montage notify → `SendGameplayEventToActor` → `WaitGameplayEvent` pattern. Sending from the executor keeps the stale-notify guard (no action in progress → ignored) and the notify's broadcast to any other listener; the event is synchronous, so the impact lands on the same frame in the same order. A listener that does not take the event leaves the impact to the old path, so no hit can be lost.
- (2) Moving the montage changes timing paths that can only be checked in PIE (blend-out vs end, the interrupted path that reconciles count-based windows, the return leg's warp, the 8 s failsafe). The row's own rule is "identical play"; Lyra moves montages into tasks only with the ability owning the whole action, which is B-043f (the executor shrinks). So PlayMontageAndWait waits for B-043f.
- (3) Any ability's Impact notify resolves through the same `ResolveImpactFrame`, so the shape doesn't matter to the route, and one rule is simpler than a shape list. A spell's hits come with its casts.
**Answer:** **all A**, by the reference-backed default (2026-11-09). Crown may change any.
**Notes for Claude (as built):** B-043c. `UWoRGameplayAbility::StartImpactListener` / `HandleImpactEvent` / `ShouldListenForImpacts` / `IsListeningForImpacts`; `WoRSkillAbilities::FindImpactListener` / `SendImpactEvent` (through `WoRCombatEvents::Send`, `EventMagnitude` = impact index); `UActionExecutor::RouteImpactFrame` (`ActionExecutorMontage.cpp`), called by the Impact notify and `ResolveMontagelessAction`; `ResolveImpactDefense` / `ApplyOneImpact` / `ResolveImpactFrame` unchanged. Only at `wor.Abilities.UseGAS` 1. Left: `PlayMontageAndWait` (B-043f).

### Q-043d — GAS stage 4 part 4: how projectile spells meet the ability
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-043d, desktop) · **Blocks:** —
**Question:** B-043d makes a projectile spell's work reach its skill's ability. Three non-lore choices: (1) what moves onto the ability; (2) how an arrival travels; (3) who runs a burst's spacing.
**Options / as built:**
- (1) **A** the arrival, the dodge and the burst spacing; spawning the projectile stays in the executor / **B** the ability spawns the projectile too.
- (2) **A** the executor's projectile callbacks send `Event.Combat.Projectile.Arrived` / `.Dodged` to the caster (Target = the target, `EventMagnitude` = cast entry index) and the ability's `WaitGameplayEvent` tasks resolve them through the same `ResolveSpellArrival` / dodge code; a lumped arrival (no per-impact window) keeps the old path / **B** bind the projectile's own delegates to the ability.
- (3) **A** the ability's `UAbilityTask_WaitDelay` chain, so a cancelled ability stops spawning / **B** keep the executor's looping timer.
**Recommendation:** all A.
- (1) B-043f leaves the executor "targets and presentation"; the projectile actor, its VFX and the client copy (B-231b) are presentation. Lyra's ranged weapons spawn from the ability, but its projectiles carry their own damage; ours resolve through the defense window, which the executor owns until B-043f.
- (2) The same notify / callback → gameplay event → `WaitGameplayEvent` pattern as B-043c (Lyra, tranek's GASDocumentation). The event is synchronous, so the arrival lands on the same frame; a listener that does not take it leaves it to the old path, so none is lost.
- (3) GASDocumentation: timed steps inside an ability are ability tasks (`WaitDelay`), which end with the ability. The executor still empties its queue on cancel or interrupt, so either side stops the chain.
**Answer:** **all A**, by the reference-backed default (2026-11-09). Crown may change any.
**Notes for Claude (as built):** B-043d. `UWoRGameplayAbility::ShouldListenForProjectiles` / `StartProjectileListeners` / `HandleProjectileArrivedEvent` / `HandleProjectileDodgedEvent` / `StartBurstChain` / `EndActionTasks`; `WoRSkillAbilities::FindProjectileListener` / `SendProjectileEvent` / `StartBurstThroughAbility`; `UActionExecutor::RouteProjectileArrival` / `CanResolveSpellArrival` / `ResolveProjectileArrival` / `ResolveProjectileDodge` / `HasBurstQueued`. Only at `wor.Abilities.UseGAS` 1.

### Q-043e — GAS stage 4 part 5: how AOE, instant and support resolutions reach the spell's ability
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-043e, cloud; ported onto dev's B-043d by the desktop) · **Blocks:** —
**Question:** B-043e makes the spell shapes with no flight reach their skill's ability. Four non-lore choices: (1) the event tags; (2) what the payload carries, and how many events one cast sends; (3) whether the effects (VFX, the per-impact resolve) move into the ability; (4) which actions listen, and whether SelfCast / TargetCast abilities need a route of their own.
**Options / as built:**
- (1) **A** a new parent `Event.Combat.SpellResolve` with `.AOE`, `.Instant`, `.Support`, one `WaitGameplayEvent` on the parent (not exact) / **B** reuse `Event.Combat.Projectile.Arrived` (an AOE / Instant hit is "an arrival with no flight") / **C** one tag with the kind in the payload.
- (2) **A** as Q-043d: Instigator = caster, Target = the defender (Support: the first target), EventMagnitude = cast entry index; one event per AOE / Instant defender (that is the executor's resolution point: one `ResolveSpellArrival` per defender) and one per support cast (one `SpawnSupportSpellEffect` call for all targets); the executor holds the rest (`FWoRSpellResolve`) while the event is out and the ability takes it (`TakeRoutedSpellResolve`, which clears it) / **B** one event per cast for every kind, targets in TargetData.
- (3) **A** keep the VFX and the resolve in the executor; the old bodies become `ResolveAOEEffect` / `ResolveInstantSpellEffect` / `ResolveSupportSpellEffect`, unchanged, and the three old names route / **B** spawn the effects from ability tasks now.
- (4) **A** any action whose skill has cast entries and is a support skill (`TargetType` not Enemy, the executor's own test) or has an AOE / Instant entry, or a cast-less spell that is support or whose loose delivery is AOE / Instant; SelfCast / TargetCast need nothing more / **B** a separate route keyed on `EAbilityExecutionType`.
**Recommendation:** all A.
- (1) Lyra and tranek's GASDocumentation give each kind of event its own tag under a shared parent and branch on `Payload.EventTag` (Lyra's `GameplayEvent.*`, GASDocumentation's `Event.Montage.*` waited on as a container); the parent keeps one task per ability, as Q-043d. Reusing `.Projectile.Arrived` would hand an AOE hit to the projectile task, whose take expects a projectile and would leave it to the fallback; one tag with a payload kind hides the kind from tag queries and the debug log.
- (2) GASDocumentation's "Gameplay Event Data": the hit actor in `Target`, a number in `EventMagnitude`. One event per resolution point keeps the old per-defender order and the hybrid B2 interrupt tally (which counts per defender) exactly as they were; holding the rest in the executor keeps the old code byte-for-byte and exactly-once structural (taken and cleared by the one chosen listener, or resolved by the executor), as Q-043d.
- (3) As Q-043c (2) / Q-043d (3): the row's rule is identical play; Lyra spawns effects from the ability once it owns the whole action (B-043f).
- (4) `DispatchSpellCast` and `SpawnSpellDelivery` choose AOE / Instant / Support by the cast entry's delivery and the skill's `TargetType`, never by `EAbilityExecutionType`; nothing in the executor reads SelfCast or TargetCast (they set the `Ability.Shape.*` tag only, B-043b). So a SelfCast / TargetCast ability's hits already route as B-043c impacts and its casts as these events; a separate route would have no resolution point to hang on.
**Answer:** **all A**, by the reference-backed default (2026-11-09). Crown may change any.
**Notes for Claude (as built):** B-043e. `UActionExecutor::RouteSpellResolve` / `TakeRoutedSpellResolve` / `ResolveRoutedSpell` and the three `Resolve*` bodies (`ActionExecutor.cpp`), called by `SpawnAOEEffect` / `ResolveInstantSpell` / `SpawnSupportSpellEffect`; `FWoRSpellResolve` / `EWoRSpellResolveKind` (`ActionExecutor.h`, raw pointers: it lives only for the synchronous route); `WoRSkillAbilities::GetSpellResolveEventTag` / `GetSpellResolveKind` / `FindSpellResolveListener` / `SendSpellResolveEvent`; `UWoRGameplayAbility::ShouldListenForSpellResolves` / `StartSpellResolveListener` / `HandleSpellResolveEvent` / `IsListeningForSpellResolves`. Only at `wor.Abilities.UseGAS` 1. Left: spawning the effects from the ability (B-043f).

### Q-043f — GAS stage 4 part 6: where the ability commits its cost, and whether the montage moves
**Status:** ANSWERED (approved by the reference-backed default); montage answer confirmed by Crown 2026-11-12 · **Raised:** 2026-11-09 (B-043f, desktop) · **Blocks:** —
**Question:** B-043f's row asks for three things: the orchestrator activates abilities (done since B-043b: both `StartActionAsync` paths call `TryExecuteThroughAbility`), the executor shrinks to targets and presentation (Q-043b: the cost moves onto the ability), and the skill montage moves into `PlayMontageAndWait` (Q-043c). Four non-lore choices: (1) when the ability commits the cost; (2) whether the montage moves; (3) how "combat runs end to end through abilities" is proven; (4) what else leaves the executor now.
**Options / as built:**
- (1) **A** at the executor's own pay point, after its gates (`PayActionEnergy` asks the running ability to `CommitAbility`; its `ApplyCost` pays through `SpendEnergy`, B-043a's cost GE when `wor.Costs.UseGAS` is on) / **B** at activation (`CommitAbility` in `ActivateAbility`, before the executor's gates).
- (2) **A** the montage chain (ritual, skill, return legs, warp, telegraphs, interrupts) stays in the executor as presentation / **B** the skill leg plays through `UAbilityTask_PlayMontageAndWait`.
- (3) **A** a spec case: an all-AI 1v1 run to its end at `wor.Abilities.UseGAS` 0 and 1 on one battle seed, the same end both ways, every cost and impact through an ability / **B** PIE only.
- (4) **A** nothing more this part: the old paths stay as the fallback until B-043h deletes them after Crown's PIE / **B** move target selection and effect code onto the ability now.
**Recommendation:** all A.
- (1) Lyra commits late: its ranged weapon ability calls `CommitAbility` in `OnTargetDataReadyCallback`, once the shot is certain, not at activation; tranek's GASDocumentation ("Committing Abilities") says to commit when the ability is sure to go ahead. The executor's gates (infusion immunity, the element gate) run inside the action, so committing at activation would take EP for a cast they then refuse, which today pays nothing. Same moment, same amount, exactly one payment.
- (2) `PlayMontageAndWait` plays through the ASC (`UAbilitySystemComponent::PlayMontage`): it replicates the montage through the ASC and skips `UCombatAnimInstance::PlayActionMontage`. Here montages reach clients through `UCombatPresentationComponent` (B-231) and the anim instance's action slot (`OnActionMontageEnded`) drives the chain's legs, the warp back and the return-skip guard; swapping would send every montage to clients twice and cut the chain's end signal, for no change in play. GASDocumentation's advice when the stock task doesn't fit is a task of your own; here that would only re-wrap the executor's chain. The row itself leaves presentation in the executor, and the montage is presentation.
- (3) The row's done line is "combat runs end to end through abilities; suite green": a whole headless fight proves it every build (as `WoR.Balance.Sim.OneFight` does for the sim), PIE can't.
- (4) Moving more now would keep two copies of the same code until B-043h; Q-043a ruled out second formulas.
**Answer:** **all A**, by the reference-backed default (2026-11-09). Crown may change any; (2) drops `PlayMontageAndWait` from the plan (GASMigration, BestPractice2), so say if you want it anyway.
**Confirmed (Crown, 2026-11-12):** (2) A: animations stay in the executor, not GAS's `PlayMontageAndWait`. Revisit only if real-time elements (e.g. live online parries) are added.
**Notes for Claude (as built):** B-043f. `UWoRGameplayAbility::CommitActionCost` / `ApplyCost` (pays only inside `CommitActionCost`; `PendingCommitCost`) / `GetCostsCommitted`; `ActivateAbility` no longer commits (TryActivateAbility's `CheckCost` already checked). `WoRSkillAbilities::FindActionRunner` / `CommitCostThroughAbility`. `UActionExecutor::PayActionEnergy` at the three pay points (`TryArmDeferredActivation`, `ExecuteSpellAsync`, `ExecuteAbilityAsync`); the infusion HP backlash stays in the executor. `wor.Abilities.Print` shows `costs paid via GAS`. Spec `WoR.GAS.Abilities` "costs and whole fights (B-043f)".

### Q-043g — GAS stage 4 part 7: what a ritual's "arm ability" is
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-043g, desktop) · **Blocks:** —
**Question:** B-043g's row: rituals as an arm ability fired from `FireScheduledExecution`, cost paid at arm as today. Since B-043b/f the arm already runs through the skill's ability and pays there; only the fire (`bIsDeferredFire`) still took the old call. Two non-lore choices: (1) how the fire reaches the ability; (2) what the fire commits.
**Options / as built:**
- (1) **A** the fire is a second activation of the same skill ability (`FireScheduledExecution` → `StartActionAsync` → `TryExecuteThroughAbility`, as any action), with the frozen `FAction` the orchestrator already keeps / **B** the arm's activation stays alive across the delay and waits on a `WaitGameplayEvent(Event.Combat.Ritual.Fire)` the Execution turn sends.
- (2) **A** nothing: the arm's commit paid the full cost (`CommitActionCost` declines a deferred fire, so the executor's zero-cost pay is a no-op) / **B** a zero-cost `CommitAbility` at the fire.
**Recommendation:** both A.
- (1) Lyra and tranek's GASDocumentation end an ability when its work ends; a long-lived active ability is for ongoing effects (channels, passives), not a payload parked between turns. Here B would hold the caster's per-actor instance active for the whole delay, so the same skill could not be used (or a second ritual of it armed) until the fire: a rule change. The Execution turn's scheduling stays in `UTurnManager` (GASMigration: "Stays"), and the frozen action already lives with the orchestrator (`DeferredPayloads`), so A changes nothing in play.
- (2) GAS's commit is "pay now": the ritual paid at its arm (D8 8c), and a zero commit would only count a payment that never happened.
**Answer:** **both A**, by the reference-backed default (2026-11-09). Crown may change either.
**Notes for Claude (as built):** B-043g. `WoRSkillAbilities::TryExecuteThroughAbility` no longer refuses `bIsDeferredFire`; `UWoRGameplayAbility::CommitActionCost` returns false for a deferred fire; `GetRitualFiresRun` (debug, spec); `wor.Abilities.Print` shows `ritual fires via GAS`. Spec `WoR.GAS.Abilities` "rituals (B-043g)": two activations (arm, fire), one commit, same damage and EP as at 0.

### Q-064c — Ice, the rest: how a defence is keyed Ice, and what Water boosts reach
**Status:** ANSWERED (approved by the reference-backed default) · **Raised:** 2026-11-09 (B-064c, cloud) · **Blocks:** —
**Question:** B-064c gives Ice a resistance column and Ice-keyed defences. How is a buff or Ward keyed Ice (effects key an `ESpellElement`, which has no Ice), which defences take the key, is Ice rolled on gear, and which Water boosts stop reaching an Ice hit?
**Options / as built (A):** **A** (1) a `bKeyedIce` flag beside a **Water** key (payload, runtime effect, GAS identity, Ward charge), mirroring `USpellData::bDealsIce`; ignored with a warning elsewhere. (2) It widens **resistance buffs / debuffs and one-element Wards**: keyed Ice covers Ice **and** Water, keyed plain Water covers Water only (a Water Ward no longer catches an Ice hit). Elemental and All Wards catch Ice. (3) Ice is a resistance column on gear and the profile asset, **never rolled** (authored lines only; the roll is retired anyway, B-335). (4) An Ice hit matches **no element-scoped boost**: a Water-scoped damage buff, damage-dealt, Raw / Spell buff, Defense buff or damage-taken effect doesn't count for it, and the element-keyed Water StatusMultiplier doesn't boost its buildup (the generic layers still do). / **B** a new `EWoRDamageType` key field on effects. / **C** Water defences keep catching Ice.
**Recommendation:** A. The deckbuilder has the rule (it comes first): `02-enums.md` "Ice — a damage type, not an element": Defense, Ward, Reflect, InvertDamage keyed Ice reach Ice and Water hits, keyed Water reach Water only; Amp and Damage are exact (Water Amp never adds to Ice); Elemental reaches Ice. A flag beside the Water key is the smallest shape and matches how this game already marks an Ice spell (`bDealsIce`, rule 75: an Ice card is keyed Water). C would undo Q-145b's "Water never reaches Ice". Not lore.
**Answer:** **A**, by the reference-backed default (2026-11-09). Crown may change it.
**Notes for Claude (as built):** B-064c: `FSkillEffectPayload` / `FActiveSkillEffect` / `FWoREffectIdentity` / `FWoRAbsorbCharge::bKeyedIce`; `ResistanceQuery.cpp` `EffectMatches` counts an Ice-keyed effect toward the Ice type only (a Water hit reaches it through Water's also-resisted-by Ice, so once); `FWoRAbsorbCharge::Catches(…, HitDealt)`; `UDamageCalculator` `GetDamageScopeElementForHit`; `UStatusBuildupManager::GatherBuildupMathInputs`; `ResistanceColumns::ROLLED_COLUMN_COUNT`. Not yet keyed Ice: Element-scoped damage / defence boosts, Reflect, InvertDamage (Backlog B-064c "Left").
