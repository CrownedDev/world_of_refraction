# Assessment play-through — 2026-11-30

Agent play-through on `dev` @ `a91fd7e0b`, PIE floating window 1280x720, test set (`wor.Debug.TestSet`), input through `WoRAgentPlayToolset` only. No code, asset, level or config was changed; no level was saved; PIE ended with StopPIE. Screenshots are under `docs/PIE/qa/2026-11-30/assessment/<folder>/`. "Presses" counts key taps/clicks in that step.

## 1. Summary

- **Playable end to end:** front end → hub → vendors → Loadout → practice fight → Gate → trial → real fight → defeat → hub. No crash, no game errors in the log (the only `Error:` lines are the editor's MCP server and engine self-tests).
- **Biggest problems:**
  - The Spiritualist's **Release tab is missing** from the tab row (B-656).
  - With the test set, **two of three party members can't do anything** in a fight, so the real fight could not be won.
  - **F is both the target flip and Guard.**
  - **"Missed"** shows while full damage lands.
  - **Bonding an evolution silently pushes the weapon out.**
- **Feel:**
  - Menus answer fast (21-63 ms).
  - The fight runs at 66-82 fps inside the measured runs.
  - Real hitches:
    - a 5.5 s freeze on the first front-end → hub load (untextured hub);
    - 353 ms after a Raw skill;
    - 245 ms when entering the real fight;
    - 195 ms at Rally (a Niagara compile);
    - 278 ms on the trial load.
  - The enemy's hit lands about 3.4 s after the hero's action ends.
- **Not reached:**
  - B-648 socket rows;
  - B-655 set tile / Break down;
  - B-436d Anyone flip (no Anyone skill in the kit);
  - B-650b two-weapon push-out;
  - a perfect guard;
  - a win;
  - a loading-screen card (no lore read yet).

## 2. Per-area results

### Front end and loading

| Step | Screenshot | Presses | Result | Friction |
|---|---|---|---|---|
| Front end | `01_start` | 0 | Two save slots shown | Both slots read the same "Spirit of Generic / Body of Male Nobody". The "Mind - · Body - · Spirit -" line is crammed on the tile's bottom edge. The hint bar is right-aligned. |
| Front end → hub (cold) | `02_load` | 1 (Enter) | Hub reached | 5,479 ms with no new frame, then the first hub frames have untextured/streaming materials. No loading screen (B-468 covers hub↔trial only). A warm restart took 137 ms. |
| Gate → trial | `80_gate`, `81_gate_enter`, `82_trial_load` | 3 | Trial reached | The Gate's trial list is empty under "Test Trial". The party reads "Generic / Generic". The first Enter only moves focus onto the Enter button. The loading screen is plain dark violet for ~1.5 s with no card, and there is a 278 ms stall. |

### Hub

| Step | Screenshot | Presses | Result | Friction |
|---|---|---|---|---|
| `wor.Debug.TestSet` | — | console | Gear off, skill slots empty, party unarmed, saved | This set leaves BDL and the Water Lord unable to act in fights (see F-2). |
| Walk | `03_hubwalk`, `25_hubwalk_perf` | WASD | Smooth (see §3) | An empty plane with no landmarks. Vendors are plain grey cubes with no name over them. I got lost and had to look up vendor positions. |
| Vendor prompts | `30_hub_vendors`, `32_to_spiritualist`, `33_spiritualist_prompt` | walk + E | "E Talk Blacksmith", etc. | The name shows only when you're in range. E answers in 50 ms. `wor.Hub.Services` lists no Stone Smith and no Loadout Vendor. |
| Blacksmith | `31_blacksmith` | 1 | Stock grid opens; hints match the keys | The lit tile uses the same purple as the "in the cart" legend. The Round Shield tile shows text instead of an icon, and the tier letter overlaps it. Two axe tiles have identical icons and no names. |
| Spiritualist tabs | `34_spiritualist` | 1 | 6 tab chips | **Release has no chip** (F-1). |
| Spiritualist last page | `35_spiritualist_last_tab` | Q x1 (wrap) | The Release page opens | No chip is lit, so the player can't tell where they are. |
| Release page after a bond | `63_release_page` | 2 | Row "Gale Force · Bonded to Generic", 200 Gold, "Enter Release" | Shows the class name, not the character's name. The price is in Gold, but the B-656 PIE sheet says Prisms. I did **not** release. |

### Game menu and Loadout

| Step | Screenshot | Presses | Result | Friction |
|---|---|---|---|---|
| Game menu | `40_game_menu` | 1 (Tab/Esc) | "Paused" menu | "Broken Darkness Lord" overlaps its class text "Refractor". The hero is "You" here but "Generic" in Loadout and the Gate. No arrow-key hint. Hero Mind/Body/Spirit all 0. |
| Open Loadout | `41_loadout_open` | 2 (Down, Enter; 21 / 63 ms) | Sections Gear 1/5, Apparel 0/2, Items 9/10 | The "Innate" label (top right) is unexplained. The Details column is almost empty. |
| Collapse a section (B-647) | `42_apparel_header_click`, `41_loadout_open/header_arrow_zoom.png` | 1 click | Apparel closes | The open/closed arrow draws as the same boxed-diamond glyph either way (F-6). |
| Edit the sword | `43_edit_sword` | 1 (Enter) | Main-hand grid | The footer says "Q E Filter" while the header caps say Q/E change pages. I couldn't find the socket rows, so the B-648 socket swap was not reached. |
| Pick Evolution | `44_evolution_selector` | 1 click | Evolution list | — |
| Bond ask (B-656) | `45_bond_ask` | 1 | "Bond Gale Force to Generic? Only a Spiritualist can undo this. Enter Bond Backspace Cancel" | The footer still says "Enter Equip / Backspace Back". The Details say "Stats no change". It does not warn that the sword will leave. |
| Cancel, then bond | `46_bond_cancel_then_bond` | 3 | Cancel works; on bond: "Arming Sword moved to your inventory." | **The weapon was silently replaced** (F-5). The grid re-sorts under the cursor. Footer "Enter Remove". |
| List after bond | `47_after_bond_list` | 0 | Gale Force is in Gear | No bonded mark on the row. `wor.Loadout.PrintWorn` prints the hero record as "Transient". |
| Add the sword back | `48_add_equipment`, `50_equip_sword`, `57_equipment_two_entries` | ~6 | Gale Force first, sword second, Gear 3/5 | "Cells after: 3 of 5" is clear. |
| Options → Strip sockets (B-655) | `49_options_strip` | 3 | "[Swap] Strip sockets", then "Its crystals and stones will be destroyed. Enter Yes Backspace Cancel" | Cancel works and the footer matches. There is no set tile in the test set, so set / Break down was not reached. |
| Remove the bonded evolution | `58_bonded_remove_try` | 1 | Refused: "Bonded: a Spiritualist can release it." | The footer still offers "Enter Remove". |
| Skills page (B-653) | `51_skills_page` | 2 | Section "Arming Sword 0/5" | The box glyph sits mid-row here, but at the row edge on other pages. |
| Skill picker | `52_skill_picker`, `54_skill_tiles` | 1 + 7 | 7 skills | All tiles have the same sword icon, so you must light each one to read it. The Details line "if you put in Force Strike" runs off the panel edge. |
| Slot Force Strike, Rally | `53_skill_put`, `55_slot_rally` | 2 each | Slotted | — |
| Apparel / Cosmetics (B-652) | `56_apparel_cosmetics` | 2 | "+ Add apparel 2/2 left"; Cosmetics Weapon/Wind, Adapter (empty), Evolution/Wind, "Owned looks 0" | No Q/E hint on the Apparel page. Same box glyph. |
| Back out | `59_back_out` | 2 | Hub | — |

### Journal and settings

| Step | Screenshot | Presses | Result | Friction |
|---|---|---|---|---|
| Journal | `60_journal`, `61_journal_lore` | 3 | "No quests yet." / "Nothing read yet." | The "‹› Kind" hint has no key caps. |
| Settings | `62_settings` | 3 | 9 rows | The first lit row (Battle menu controls) is unbuilt and greyed on purple, which is hard to read. 4 of 9 rows are unbuilt. The footer only has Q/E and Backspace. |

### Practice fight (training dummy, `wor.Hub.TrainingDummy`)

| Step | Screenshot | Presses | Result | Friction |
|---|---|---|---|---|
| Fight start, hero | `10_fight_start` | 0 | "Act 1/1" plate fits (B-651) | Skills greyed (test set). The "WD 60" / "AD 40" chips are unexplained. The turn-order hexes have no names. |
| Attack → target | `11_attack` | 1 | Target pick | The hint only shows "3 Infusion / Backspace Back". **No confirm key is shown.** |
| Infusion chips | `12_infusion` | 1 | None / Raw / Wind, levels — I II | The label repeats: "None: None", "Raw: Raw". |
| Raw | `13_raw_pick` (+`raw_closeup.png`), `14_raw_attack` (+`raw_swing_closeup.png`) | 2 | 54 damage. White compressed-air smoke on the body and white streaks on the floor | **The blade itself shows no air.** The smoke stays on the hero into later turns. |
| BDL turn | `15_bdl_skills`, `16_refractions`, `17_conjuration` | 3 | Attack greyed ("No weapon to attack with"), Items ("No items to use"); every Conjuration spell "Not enough EP (23 needed)" | No hint for E (press the lit row). BDL has 0 EP in the fight while the field card showed 72/72. |
| Water Lord turn | `19_water_spells`, `20_water_back`, `21_water_skills` | 3 | Skills opens straight into an empty "Skills > Resonate (A)" list | A dead end with no message. The card shows no EP bar. |
| Defend | `18_defend`, `22_enemy_turn_watch` | 1 | The dummy passes instantly | A defence can't be practised on the dummy. |
| Intel (V) | `23_intel` | 3 | Hero → enemy → closed; hints match | The title repeats "You / You". Two actions lines ("Actions • 1 · Max 1" and "Actions 1/1"). "Luck x0.00". |
| End practice | `24_end_practice` | 1 (5) | Back in the hub in under 0.6 s | One 166 ms stall. |
| Fight 2: skills | `70_fight2_skills`, `71_force_strike_target` | 2 | Force Strike / Rally listed | No EP cost shown in the list. F on the pick does nothing visible (B-436d row 7 OK), but the log says "Guard pressed". |
| Force Strike + Raw II | `72_force_strike_raw` (+`raw_weapon_closeup.png`) | 4 | 80 damage. Raw II paid 9 HP (log "paid 9 HP for infusion"); EP 71→42 | A 353 ms stall ~0.9 s after confirm, plus 67 ms. |
| Rally (self) | `74_rally_target`, `75_rally_confirm` | 3 | The row reads "Generic". **Enter does nothing; E confirms** | Enter is by design per InputMap row 36, but no hint says E. F logs Guard. A 195 ms stall (Niagara compile of NS_Rally_Charge_Distortion). |

### Real encounter (Gate → Test Trial)

| Step | Screenshot | Presses | Result | Friction |
|---|---|---|---|---|
| Walk to enemy | `83_trial_walk`, `84_to_enemy` | WASD | Shattered-glass transition into the fight; menu shows "5 Flee" | A 245 ms stall on entry. |
| Quick attack | `85_real_attack` | 2 | Enemy 119→94 | — |
| Enemy turns | `86_enemy_attack_watch`, `87_enemy_attack_watch2`, `88_enemy_attack_timing` | — | Hero 119→43, then dead | The enemy's hit lands ~3.4 s after the hand-over (log 14:17:17.245 → 14:17:20.646). **"Missed" shows while 76 damage lands, even with Defend chosen** (F-4). |
| Guard try 1 | `89_guard_try` | 1 (F) | "Guard!" shown, BDL 121→31 | The prompt "DEFEND! Guard / Dodge" shows no key. The damage number appears before the guard window feels open. The log has Impact0 14:19:38.479 and Guard 14:19:39.152 (673 ms late) "Accepted". Not a perfect guard. |
| Guard try 2 | `90_guard_try2` | 3 (G, G, F) | "Missed"; BDL fell | F at 14:20:09.868 came 1.8 s after Impact0 (14:20:08.082). Verdict `NoActor` (the defender was already down). The fallen BDL still stands in the scene. |
| Water Lord alone | `91_defeat` | 1 (G) | Water 124→34, "Missed" again | Water's menu: Attack "No weapon", Skills empty, Items "No items" — only End Turn/Defend are useful. |
| Defeat | `92_defeat_screen` | 1 (G) | "DEFEAT · 15 turns | survivors 0 vs 1 · Press any key to continue". Auto-continued to the hub after ~6 s (log 14:22:35 → 14:22:41) | Fallen characters stand upright behind the banner. "survivors 0 vs 1" is cryptic. The auto-continue is by design (`CombatResultsWidget.h:41` `AutoContinueSeconds = 6.0f`), but the prompt only mentions a key. A 145 ms stall on the return. In the hub a "Sword" tag appears above the "You" card, unexplained. |

## 3. Smoothness (B-576 tool)

| Run | Avg fps | Worst frame | Frames > 16.7 ms | Stalls > 50 ms (not the tool's own) |
|---|---|---|---|---|
| Hub walk (`25_hubwalk_perf`) | 112 | 15 ms | 0 | 0 |
| Loadout answers (bMeasureResponse) | — | — | — | Answers: Down 21 ms, Enter 63 ms; hub E 50 ms |
| Practice fight sequences (10-24) | 66-75 | ≤ 23 ms | — | 0 |
| End practice → hub | — | 166 ms | — | 1 (166 ms) |
| Force Strike + Raw II (`72`) | — | 353 ms | — | 353 ms, 67 ms |
| Rally start (`75`) | — | 195 ms | — | 195 ms (Niagara compile) |
| Trial load (`82`) | — | 278 ms | — | 278 ms |
| Real fight entry (`84`) | — | 245 ms | — | 245 ms |
| Guard try 2 (`90`) | 67.2 | 18.5 ms | 35 | 0 |
| Defeat turns (`91`) | 68.6 | 45.6 ms | 49 | 0 |
| Defeat → hub (`92`) | 82.7 | 144.8 ms | 43 | 1 (145 ms) |
| Front end → hub, cold | — | 5,479 ms | — | 1 |

`wor.Perf.Start`/`Stop` across the whole real trial: 24,216 frames, 58.9 fps average, 551 frames > 16.7 ms, 92 > 50 ms. That run is **not usable**: it does not leave out my screenshots, and it counts the multi-second gaps between my tool calls (stalls of 3-17 s while the PIE window waited for the agent). Use the per-sequence numbers above.

Log noise: hundreds of `LogNiagara` "NiagaraStaticMeshDataInterface used by CPU emitter and does not allow CPU access" warnings at every fight start (SwordVFX `NS_*` with `SM_Katana`; `FXS_Infusion_Fire_Weapon`).

## 4. Findings

1. **Major — The Spiritualist's Release tab has no chip.** The model gives the Spiritualist 7 tabs (`VendorScreenModel.cpp:268-269`, Release added by B-656), but the widget builds at most 6 chips (`VendorScreenWidget.cpp:54` `MaxServiceTabs = 6`, loop at `:141`). Release is reachable only by wrapping Q, with no chip lit. Evidence: `34_spiritualist`, `35_spiritualist_last_tab`.
2. **Major — With the test set, two of three party members can't act.** BDL has 0 EP in the fight (72/72 on the field card), no weapon and no items. The Water Lord has no spells, and Skills opens an empty "Resonate (A)" list with no message. A real fight is unwinnable, and the empty list is a dead end. Evidence: `15_bdl_skills`, `17_conjuration`, `19_water_spells`, `21_water_skills`, `91_defeat`. The cause of the EP gap was not traced.
3. **Major — F is both the Anyone target flip (B-436d) and Guard.** Every F press during a target pick logs "[CombatPC] Guard pressed" and sends a Block request (`CombatPlayerController.cpp:277-281`). It was harmless outside an attack here, but the two meanings share one key. Evidence: log 14:13:13.435, 14:14:18.489; `71_force_strike_target`, `74_rally_target`. InputMap row 45 says F/RT were "free in a fight", but row 53 has Guard on F.
4. **Major — "Missed" reads as the enemy missing, while full damage lands.** "Missed" means *you* missed the defence window (`DefensePromptWidget.cpp:19`, `:163`). It shows over a hit for 76-90 damage, even after choosing Defend. The prompt "DEFEND! Guard / Dodge" names no key (`:18`). These are also built `FString`s, not `LOCTEXT` (D-061). Evidence: `86`-`88`, `90_guard_try2`, `91_defeat`.
5. **Major — Bonding an evolution while editing the weapon entry silently pushes the weapon out.** Edit → Evolution replaces the edited entry (`LoadoutV2ScreenWidget.cpp:6764-6813`). The only notice comes afterwards: "Arming Sword moved to your inventory." (`:6809`). The bond ask (`LoadoutScreenModel.cpp:1057-1058`) warns that the bond is permanent, but not that the weapon leaves. Evidence: `45_bond_ask`, `46_bond_cancel_then_bond`.
6. **Major (feel) — Hitches and a cold-load freeze.** The first front-end → hub load freezes for 5.5 s, then shows untextured materials, with no loading screen. In-fight stalls: 353 ms (Raw skill), 245 ms (fight entry), 195 ms (Rally Niagara compile), 278 ms (trial load), 166/145 ms (returns). Hundreds of Niagara CPU-access warnings appear per fight start. Evidence: `02_load`, `72`, `75`, `82`, `84`, `92`; §3.
7. **Minor — The section open/closed arrow looks the same open and closed.** `LoadoutV2ScreenWidget.cpp:1569` returns "▾"/"▸", which the font draws as the same boxed glyph. The specs only check the text (`InventoryScreenSpec.cpp:1002-1019`, `LoadoutCosmeticsSpec.cpp:183`). Its position also differs between pages. Evidence: `41_loadout_open/header_arrow_zoom.png`, `42`, `51`, `56`.
8. **Minor — Footer hints disagree with the screen.**
   - "Enter Equip / Backspace Back" during the bond ask (`45`).
   - "Enter Remove" on a bonded evolution that refuses removal (`58`).
   - No confirm key in target picks (`11`).
   - Enter does nothing on a self pick while E confirms, with no hint (`75`).
   - "Q E Filter" vs the header's Q/E pages (`43`).
   - The defeat screen says "Press any key" but leaves by itself after 6 s (`CombatResultsWidget.h:41`).
9. **Minor — The hero has no name.** The hero is "You" in fights and the menu, but "Generic" in Loadout, the Gate and the bond ask ("Bond Gale Force to Generic"), "Bonded to Generic" on the Release page, and "Transient" in `PrintWorn`. Also in the Paused menu, "Broken Darkness Lord" overlaps its class text. Evidence: `40_game_menu`, `45`, `63_release_page`, `80_gate`.
10. **Minor — Hard to read at a glance.**
    - The hub has no landmarks, and the vendors are unnamed cubes until you're in range (`30`).
    - All 7 skill tiles share one sword icon (`52`, `54`).
    - The Blacksmith's lit tile uses the cart purple, and two axe tiles are identical (`31`).
    - The Gate's trial list is empty (`80`).
    - The front end shows two identical slots (`01`).
11. **Minor — The Raw look is on the body, not the blade.** The compressed-air smoke wraps the body and streaks the floor, but the weapon shows no air, and the smoke lingers into later turns. Evidence: `13_raw_pick/raw_closeup.png`, `14_raw_attack/raw_swing_closeup.png`, `72_force_strike_raw/raw_weapon_closeup.png`.
12. **Minor — The enemy turn is slow.** About 3.4 s from hand-over to the enemy's hit, and the defence window comes after the damage number appears, so the guard felt late twice. Evidence: `86`-`89`; log 14:17:17.245 → 14:17:20.646.
13. **Minor — The Release price is Gold, but the PIE sheet says Prisms.** Evidence: `63_release_page`; `docs/PIE/B-656.md`. One of the two is wrong.
14. **Polish — Text bugs.**
    - Infusion labels repeat ("None: None", "Raw: Raw") (`12`).
    - Intel repeats "You / You" and two actions lines (`23`).
    - Skill Details text runs off the panel (`52`).
    - The fallen stay standing on the defeat screen (`92`).
    - "survivors 0 vs 1".
    - An unexplained "Sword" tag over the hero card after the return (`92/shot_step04`).
    - Settings has an unbuilt first row, greyed on purple (`62`).
15. **Polish — Practice can't teach defence.** The training dummy passes its turn instantly (`HubTrainingDummy.cpp:26` "passes its turns"), so Defend/Guard can't be tried before a real fight. Evidence: `18_defend`, `22_enemy_turn_watch`.

## 5. Could not reach

| Item | Why |
|---|---|
| B-648 socket swap and confirm | No socket rows found in the main-hand edit grid at this test set. |
| B-650b evolution pushing out a second weapon | Only one weapon was worn when bonding; the single-weapon case was seen (F-5). |
| B-655 set tile, Y Options → Break down | No set in the test set; Strip sockets was tested. |
| B-436d Anyone flip | No Anyone-target skill in the kit (Force Strike = enemy, Rally = self). |
| Perfect guard | Both tries were late (673 ms, 1.8 s after impact); the dummy can't attack. |
| Win flow | The party can't deal damage beyond the hero (F-2); the hero died at 14:18:44. |
| B-468 loading-screen card | No lore read yet, so the plain screen shows (`82`). |
