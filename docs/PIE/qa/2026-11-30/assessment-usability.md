# Usability assessment: designs and built screens, checked against published guidance

**Date:** 2026-11-30. **Branch read:** `dev` (a91fd7e0b). **Scope:** the newest mockups under `docs/Design/screen_mockups/` (combat/hud `refine_final` and `refine_v4`, menus/loadout `v5` and `icons`, menus/inventory `v4`, hub/hud `v2`, hub/vendors `v2`, menus/journal `v2`, front/title, coop/session, combat/transition), `UIScreens.md`, `DesignPillars.md`, `FeelGuide.md`, `UI_Theme.md`, `InputMap.md`, the built Loadout v2, battle menu, vendor screen and key hints, and the PIE sheets B-647 to B-656. Nothing else was changed.
**Rules followed:** every finding names the screen and element (mockup file or `file:line`) and a source. "Breaks a guideline" and "taste" are marked separately. Lore, story and names are Crown's and are not judged (where a word is flagged as jargon, the fix is an explanation, never a new name).

## 1. Summary

The designs are in good shape on **feedback and error prevention in the details**: every picker shows "before → after" numbers, refused choices say why, locked tiles carry a lock *and* a reason, the battle menu warns "this would kill you", and the title's delete opens on No. Weakness hits are shown by size and glow as well as colour, and there is already an "Element letters" setting, a text-size setting, a still-camera setting and a press-instead-of-hold option. Those are the things Xbox's and the Game Accessibility Guidelines ask for, and they are better than many shipped RPGs.

The problems cluster in five places:

1. **Gamepad parity in a fight.** On the new battle HUD a controller can open Skills and Items but cannot move through or pick a row, or confirm a skill's target (the code's own note: Q-391). Pillar 9 says gamepad first.
2. **Text size.** The battle HUD's numbers and small labels are about 13 to 17 px tall at 1080p. Xbox's minimum is 26 px on a TV (18 px on PC), and the text-size setting only goes to 130% (Xbox asks for 200%).
3. **Destructive actions are confirmed by pressing the same button twice**, with the question on a one-line message strip: destroying a gem on a swap, Strip sockets, Break down, Bond (which only a paid Spiritualist undoes), Sell and Dismantle (no buyback). The title screen already does this better (opens on No) and Quit uses a hold.
4. **Jargon without an in-place explanation:** Cells, Adapter, Evolution, Augment socket, Built-in, Innate element, Dormant Essence, the tier letters, the "B S D" chips on the battle card.
5. **Colour-only and letter-only identity** in a few spots: the unlabelled HP/EP/status bars, crystal badges, party vs enemy in the turn order, and single letters that mean two things ("F" = fight item and tier F; "E" = tier E, Essence and the E key).

There is also **drift between the approved mockups and the built keys** (several mockup footers name keys the code doesn't use). That doesn't hurt players today, but builders read the mockups, so it will.

## 2. Sources

| Tag | Source |
|---|---|
| NN-H | Nielsen Norman Group, *10 Usability Heuristics for User Interface Design*: https://www.nngroup.com/articles/ten-usability-heuristics/ (numbered H1 to H10 below) |
| NN-G | NN/g, *Usability Heuristics Applied to Video Games*: https://www.nngroup.com/articles/usability-heuristics-applied-video-games/ |
| NN-C | NN/g, *Confirmation Dialogs Can Prevent User Errors (If Not Overused)*: https://www.nngroup.com/articles/confirmation-dialog/ (use them for irreversible actions only, name the item and the consequence, label buttons with the action, prefer undo) |
| XAG101 | Xbox Accessibility Guideline 101, Text display: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101 (console 26 px at 1080p, PC 18 px; text inside glyphs meets the same size; players can scale text to 200%) |
| XAG102 | XAG 102, Contrast: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/102 (4.5:1 standard text, 3:1 large or inactive text; measure against the lowest-contrast part of a busy background) |
| XAG103 | XAG 103, Additional channels for visual and audio cues: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/103 ("Color alone should never be used to represent information") |
| XAG107 | XAG 107, Input: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/107 (all UI operable with single digital presses; remap all controls; labels follow the remap; avoid holds; a way to cancel or undo) |
| GAG | Game Accessibility Guidelines, Basic list: https://gameaccessibilityguidelines.com/basic/ (remappable controls, readable default font size, simple clear language, avoid flickering images and repetitive patterns) |
| GAG-C | GAG, *Ensure no essential information is conveyed by a fixed colour alone*: https://gameaccessibilityguidelines.com/ensure-no-essential-information-is-conveyed-by-a-fixed-colour-alone/ |
| HOD | Celia Hodent, *The Gamer's Brain* (CRC Press / Routledge), Part II, ch. "Usability": https://www.routledge.com/The-Gamers-Brain-How-Neuroscience-and-UX-Can-Impact-Video-Game-Design/Hodent/p/book/9780367638184 (usability pillars built on Nielsen: signs and feedback, clarity, form follows function, consistency, minimum workload, error prevention and recovery, flexibility). The pillar names come from the book. The web pages I could reach confirm only "signs and feedback" and the Nielsen basis, so treat the other names as from the book. |
| E33-A | DearGamers, *Clair Obscur: Expedition 33's Biggest Area to Improve: Accessibility* (small menu and HUD text, only subtitles scale, small combat icons): https://lizard-elephant-f8fx.squarespace.com/reviews/clair-obscur-expedition-33s-biggest-area-to-improve-accessibility |
| E33-U | TweakTown, *Clair Obscur: Expedition 33's stripped-back UI puts immersion first*: https://www.tweaktown.com/news/104172/clair-obscur-expedition-33s-stripped-back-ui-puts-immersion-first/index.html |
| E33-S | Steam discussion, E33's dark selection highlight hard to see (already cited in `UI_Theme.md` §5): https://steamcommunity.com/app/1903340/discussions/0/592896433808511656 |
| P5 | Kotaku, Hashino on Persona and Metaphor menus ("impossible to read at first", iterated for legibility): https://kotaku.com/metaphor-refantazio-persona-5-menu-ui-hashino-1851667088 |
| D4-J | Icy Veins, Diablo IV Jeweler guide (unsocketing keeps the gem, costs gold): https://www.icy-veins.com/d4/guides/jeweler-guide |
| D4-B | Gamepressure, Diablo IV buyback (sold items can be bought back at the same price): https://www.gamepressure.com/diablo-iv/how-to-buyback-an-item/zc109a1 |
| BG3-C | PlayStation Blog, *How Baldur's Gate 3 adapts its expansive RPG gameplay for your DualSense controller*: https://blog.playstation.com/2023/09/05/how-baldurs-gate-3-adapts-its-expansive-rpg-gameplay-for-your-dualsense-controller/ |
| BG3-R | Stuff.tv review (the UI switches with the device, including PlayStation or Xbox prompts): https://www.stuff.tv/review/baldurs-gate-3-review |
| FFX | Gamer Guides, FFX HD battle system (the CTB window previews how a highlighted command moves your next turn): https://www.gamerguides.com/final-fantasy-x-hd/guide/introduction/gameplay/battle-system |
| MH | Icy Veins, *The Best (and Most Controversial) Monster Hunter Quality-of-Life Changes* (item loadouts and camp restocking "remove unnecessary frustration"): https://wp-prod.icy-veins.com/the-best-and-most-controversial-monster-hunter-quality-of-life-changes/ |

**How text size was estimated:** Unreal's font size is in points at 96 DPI, so with the default DPI curve 1 pt is about 1.33 px at 1080p. XAG measures text from the top of the ascenders to the bottom of the descenders, which is close to the em size. The pixel figures below are estimates. Confirm them with a 1080p screenshot and XAG101's Paint method before closing any finding.

---

## 3. Per screen

### 3.1 Battle HUD and command menu (`combat/hud/refine_final`, `refine_v4`; `BattleCommandMenuWidget.cpp`, `BattleHUDCard.h`, `CombatPlayerController.cpp`)

**What works**
- **Face-button categories, two presses to act** (A Attack, X Skills, Y Items: `CombatPlayerController.cpp:1050-1075`, `refine_final/1_main_menu.png`), as FeelGuide row 13 asks. It is quick for experts and still labelled for novices (NN-H H7, flexibility and efficiency; E33-U).
- **Consequences shown before you commit:** "Level II backlash: −24 HP · this would kill you" (`refine_final/9_target_all_enemies_confirm.png`), and the HP bar hatches the cost (`refine_v4/sheet.png` frames 4 and 5). This is NN-H H5 (error prevention) and HOD's signs and feedback.
- **Greyed rows say why**, in words, not just grey: "Whirling Axe · Needs 3 actions" (`refine_final/12_menu_frame_submenus.png`; built: `BattleCommandMenuWidget.cpp:666-667`, "{0} ({1})" with the reason). That meets XAG103's rule that greying needs a second signal.
- **Weakness is not colour-only:** a weak hit is bigger and glows, and the optional "Element letters" setting adds a letter (`DamageNumberView.cpp:92-100`, `AddElementLetter` :122-133; `WoRSaveTypes.h:1149`). That meets XAG103 and GAG-C while keeping FeelGuide row 5's "find it by hitting".
- **Intel** uses signs and arrows, not only green and red: "+50%", "−30%", "12% → 18%" (`refine_final/13_intel.png`). "?" for not-learned-yet is clear (NN-H H1).
- Comfort settings already exist: still fight camera, screen shake, turn-order column, turns shown (`WoRSaveTypes.h:1119-1160`).

**Findings**

**C1. A gamepad cannot pick a skill or item, move through a list, or confirm a skill's target on the new HUD.** *Breaks a guideline.* **Major.**
- *Problem:* Past the main menu, the submenu rows get no pad key (`BattleHUDView::AssignMenuKeys`, only category keys are assigned). Row up and down (`IA_Combat_MenuRowUp/Down`), Forward and Confirm are keyboard only: InputMap rows 36, 41, 42 and 43 say "none" on the pad, and row 55 and the screens table row 177 say "the gamepad inside a submenu is the gap (Q-391)". The approved mockup expects D-pad up/down "More skills" and Y / X / A "Use skill" (`refine_final/3_refractions.png`).
- *Guideline:* XAG107 (UIs must be navigable with single digital inputs; every component operable with digital input). Pillar 9 (gamepad first-class) and FeelGuide 13 (gamepad first). BG3's console port is praised for making every menu reachable on the pad (BG3-C).
- *Fix:* When a list is open (not the main menu), D-pad Up / Down move the lit row. Position and Flee are main-menu-only, so there is no clash (InputMap 48, 50). A presses the lit row and confirms a skill or item target; in the Attack picker A stays quick attack. Add the pad column to InputMap rows 36 and 41 to 43.

**C2. Battle HUD text is far below the TV minimum, and the size setting stops at 130%.** *Breaks a guideline.* **Major.**
- *Problem:* `BattleHUDCard.h:84` `BarFontSize = 11` (the "18/84" numbers, about 15 px), `:95` `BuildupLabelFontSize = 10` (about 13 px), `:63` `LineFontSize = 13` (about 17 px). `BattleCommandMenuWidget.cpp:68-71`: header 13, key caps 12, small 11. The mockups show the same: party-card numbers and "Next turns" are tiny at 1080p (`refine_final/1_main_menu.png`). The setting's top step is `LARGER = 1.3f` (`TextSizeSetting.cpp:17-19`), so 11 pt becomes about 19 px.
- *Guideline:* XAG101: 26 px at 1080p on console, 18 px on PC; text inside glyphs meets the same minimum; scalable to 200%. GAG (readable default font size). E33 is criticised for exactly this: small HUD and menu text, and only subtitles scale (E33-A). Persona 5's menus had to be reworked for legibility (P5).
- *Fix:* Raise the HUD floor to about 18 pt (24 px) for numbers and labels (bars can grow a few px). Add 150% and 200% steps to the text-size setting, and check the cards still fit at 200% (XAG101: no loss of content).

**C3. The approved mockups name keys the game doesn't use.** *Breaks a guideline (consistency).* **Minor.**
- *Problem:* `refine_final/6_target_attack_weapon.png` shows "D-pad up/down Weapon, L2 / R2 Infusion element, L1 Infusion level, R1 Defend" in a target step. The built keys are X for the weapon, LB for the source, RB for the level, and Defend on the main menu only (InputMap 29 to 32; `CombatPlayerController.cpp:1052-1054`). `refine_v4/sheet.png` also shows "R1 Defend" in target steps.
- *Guideline:* NN-H H4 (consistency and standards). HOD (consistency).
- *Fix:* Regenerate the footers in `refine_final/make.py` and `refine_v4` from InputMap, or mark the old frames "superseded by InputMap". Builders read these mockups.

**C4. One key, two meanings, by menu depth.** *Taste, with a guideline risk.* **Minor.**
- *Problem:* R and RB are Defend on the main menu but the infusion source or level in a target picker (InputMap 29 to 31). Q is Back in the battle menu but "previous" in Intel and in every other menu (InputMap 40, 57, 79). E is Interact in the field, Forward in a fight and Next tab in menus.
- *Guideline:* NN-H H4; NN-G (players shouldn't wonder whether the same action means different things).
- *Fix:* Keep it, since the hints change with the state, but give a mis-press a sound and visible feedback. When remapping arrives (N1), let these be bound separately.

**C5. The three bars on every card are told apart only by colour, and EP's colour differs between screens.** *Breaks a guideline.* **Minor.**
- *Problem:* The cards carry rose, blue and red bars with numbers but no "HP / EP / Status" label (`refine_final/1_main_menu.png`, `13_intel.png`). The third bar ("40/100") is a red close to the rose HP. EP is blue in combat but cyan on the hub HUD (`hub/hud/v2/2_trial.png`); `UI_Theme.md` §2 sets EP `#6FD6E4` (cyan).
- *Guideline:* XAG103 and GAG-C (no information by colour alone); NN-H H4.
- *Fix:* A small icon or 2-letter label at each bar's left end (HP, EP, the status-bar name), and one EP colour everywhere.

**C6. "B S D" chips on the active card have no explanation on screen.** *Breaks a guideline.* **Minor.**
- *Problem:* `refine_final/1_main_menu.png`, `6_…png`: "Darkness Refractor: B S D" and "Generic: B S D" in coloured squares. Nothing on screen says what the letters mean.
- *Guideline:* NN-H H6 (recognition rather than recall) and H2 (match the real world); GAG (simple clear language).
- *Fix:* A full word on Intel and on hover or focus, or icons with a one-word label.

**C7. Party and enemy in the turn order differ only by border colour.** *Breaks a guideline.* **Minor.**
- *Problem:* `BattleHUDView.cpp:104-105`: `Hex.Border = … PARTY_TURN_HEX_COLOUR : ENEMY_TURN_HEX_COLOUR`. The mockup uses initials, so two enemies read as "E" and "E" (`refine_final/1_main_menu.png`).
- *Guideline:* XAG103; GAG-C.
- *Fix:* A second signal: a shape (party hexes point one way, enemies the other), a side (party below, enemies above), or a small marker. Two enemies of the same kind get "A / B" suffixes as on their cards.

**C8. Getting to a Refraction takes three levels of tabs.** *Taste.* **Polish.**
- *Problem:* Kind (Refractions / Breakthrough), then school (Destruction / Enhancement / Impairment), then the list (`refine_final/3_refractions.png`: L2 / R2 kind, D-pad left/right school, D-pad up/down pages).
- *Source:* HOD (minimum workload); FeelGuide 13 / E33 "two presses to act".
- *Fix:* Open on the last-used kind and school per character. Skip the school row when the character has skills in only one school.

**C9. Show how a highlighted skill moves your next turn.** *Taste.* **Polish.**
- *Source:* FFX's CTB window previews a highlighted command's effect on the turn order (FFX); it suits pillar 8's tactics player.
- *Fix:* While a skill row is lit, ghost the acting character's next hex at its new place (the data is in `PreviewTurnOrder`).

### 3.2 Loadout v2 (`menus/loadout/v5`, `icons`; `LoadoutV2ScreenWidget.cpp`, `LoadoutV2Model.cpp`)

**What works**
- **"If you equip / put in" with before → after**, worse values in a warning colour *and* an arrow (`v5/1_pick_weapon.png` "Speed Fast → Normal"; built `LoadoutV2ScreenWidget.cpp:2857-2895`: "Replaces", "Power a → b (±c)", "Built-in gained / lost"). NN-H H1 and H5; HOD signs and feedback.
- **Locked tiles have a lock and a reason**: "can't go in this slot (why: in the details)" (`:3570`), "Pairs only with a {0}", "Over the cells: {0} of {1}" (`LoadoutV2Model.cpp:471-515`, `:739-751`). XAG103's "greying plus another method"; NN-H H9.
- **Side effects shown before the pick**: "· the off hand comes off" on the tile line (`:5877`); "Only one S crystal per loadout. This would be it." (`v5/2_pick_crystal.png`).
- **Key hints follow the device** (`WoRKeyHintText.cpp:41-57`; InputMap 151), and every footer hint is clickable (InputMap 97).
- Click to select, double-click to equip: the Diablo IV / BG3 / PoE convention (InputMap 102). Our own hold-to-repeat and "feedback in the same frame" rules (`UI_Theme.md` §5a) follow NN/g's response-time limits.
- Saved loadouts (up to 5) match Monster Hunter's equipment and item loadouts, praised for removing friction (MH).

**Findings**

**L1. Destroying gems, stripping, breaking down and bonding are confirmed by pressing A twice, on a message line.** *Breaks a guideline.* **Major.**
- *Problem:* The first A arms, the second does it, and the question is a line of text labelled "Yes" or "Swap":
  - socket swap: "Swap in Sapphire (F)? Garnet (F) will be destroyed. A Swap B Cancel" (`:6170-6180`; PIE B-648 rows 2 to 4);
  - taking a socket off: "{Confirm} again: {What} comes out and is destroyed" (`:380`);
  - Strip sockets and Break down: "{What} {Confirm} Yes {Back} Cancel" (`:3100-3105`, `:6100-6105`);
  - Bond: "Bond {0} to {1}? Only a Spiritualist can undo this." (`:6660`, `:6177`), which costs 200 to undo (PIE B-656 row 8).

  A fast double press, or a press while the eye is on the grid, does it. Compare the title screen: delete opens on **No** (InputMap 77), and Quit needs a 2-second **hold** with a press option (InputMap 72; `bPressToConfirm`, `WoRSaveTypes.h:1135-1137`).
- *Guideline:* NN-C (keep confirms for irreversible actions, make them specific, label buttons with the action, prefer undo); NN-H H3 (user control and freedom) and H5; XAG107 (a cancel or undo mechanism). Diablo IV's Jeweler unsockets **without** destroying the gem, for gold (D4-J).
- *Fix:* Send the destroying ones (gem destroyed, Strip, Break down, Bond) through the existing hold-to-confirm, which respects the press setting. Or use a real Yes / No box that opens on the safe choice, with buttons naming the action ("Destroy Garnet" / "Keep it"). Whether a swapped gem should be destroyed at all is ruling D-231: that is a Crown decision, not a UI fix (Diablo IV is the reference if he wants to revisit).

**L2. Game words with no explanation where they appear.** *Breaks a guideline.* **Major.**
- *Problem:* "Cells" with diamonds and no legend (`v5/1_pick_weapon.png`; `:5798` "Cells after: {0} of {1}"; `LoadoutV2Model.cpp:589`). "Built-in gained / lost" (`:2755`, `:2874-2878`). "Adapter", "Evolution", "Augment socket 1", "Innate element", "Generic spells cast as", "Dormant Essence", and tier letters F to S. The Help option exists (`:1365`, `:5280`), but it is a separate page.
- *Guideline:* GAG (simple clear language); NN-H H2 (match the real world) and H10 (help in context); HOD (clarity).
- *Fix:* The words stay Crown's. Add a one-line "what this is" to the details box when the focused line is one of these terms (e.g. "Cells: how much gear this character can carry; 5 at most"). Also show it as a first-time tip, as Persona and E33 use in-menu explanations.

**L3. Naming a saved loadout needs a physical keyboard.** *Breaks a guideline.* **Major (for console).**
- *Problem:* InputMap 113: "the name box is typed on the keyboard (no on-screen keyboard in the placeholder)". The hint is fixed text: "Enter Keep the name Esc Cancel" (`:1920`). The New Game name box already opens the platform keyboard on A (InputMap 130).
- *Guideline:* XAG107 (everything operable from the input in use); pillar 9.
- *Fix:* Use the same on-screen keyboard call as New Game, and build the hint from `{Confirm}` / `{Back}`.

**L4. An evolution can push a weapon out of the loadout, and the player is told only afterwards.** *Breaks a guideline.* **Minor.**
- *Problem:* B-650b: "{0} moved to your inventory." appears after the pick (`:6803-6809`; PIE B-650 rows 5, 8, 9). The off-hand case already warns on the tile line before the pick (`:5877`).
- *Guideline:* NN-H H1 and H5; HOD signs and feedback.
- *Fix:* The evolution tile's line and the details' "Replaces" row say "· <weapon> goes to your inventory", as the off hand does.

**L5. One letter, several meanings, at a size too small to read.** *Breaks a guideline.* **Minor.**
- *Problem:* The fight-item badge is a cyan "F" (`:182`); tier F is also an "F" badge on the same tiles (`inventory/v4/1_gear.png`). "E" is tier E, "E" Essence in the vendor cart ("50 G 13 E", `hub/vendors/v2/1_buy.png`) and the E key next to the tabs. The tier badges' letters are about 8 px in the mockups.
- *Guideline:* NN-H H4; XAG101 (text inside icons meets the minimum size).
- *Fix:* Fight item becomes an icon (with the legend line under the grid, as "worn" has). Essence is shown with its diamond icon, not "E". Tier letters at least 18 px on PC and 26 px on TV.

**L6. Crystal and element identity rely on badge colour, and "Element letters" stops at the battle HUD.** *Breaks a guideline.* **Minor.**
- *Problem:* `menus/loadout/icons/README.md`: "a crystal is its element badge instead of the '(Garnet)' text". The badges share one diamond shape and differ by colour. The Element letters setting is read only in `BattleHUDWidget.cpp:1400`, `:1645` and `DamageNumberView`. The menus also use `UI_Theme.md` §3's element colours, where Water `#3A7BEA` and Reality `#5B47C8`, or Void `#A64BF0` and the violet focus, are close.
- *Guideline:* XAG103; GAG-C.
- *Fix:* Have the menus' element badges read the same setting (a letter in the badge), or give each element its own glyph. Keep the crystal's name in the details box (it is there today).

**L7. The piece Options picker shows the lit choice only with square brackets.** *Breaks a guideline.* **Minor.**
- *Problem:* "[Swap]   Break down" on the message line (`:6112`; PIE B-655 row 4), while everything else uses the bright violet focus (`UI_Theme.md` §5).
- *Guideline:* NN-H H1 and H4; `UI_Theme.md` §5's own rule (focus must be bright), from E33-S.
- *Fix:* Draw the options as real buttons in the details column, as the Inventory page's Equip / Give / Sell buttons already are.

**L8. Footers carry up to seven hints.** *Taste.* **Polish.**
- *Problem:* E.g. "{Confirm} Edit {Toggle} Full {SetActive} Set active {Skills} Skills {Second} Options {Back} Back" plus page and character keys (`:2024`, `:1907-1911`).
- *Source:* HOD (minimum workload); E33-U (stripped-back UI).
- *Fix:* Keep Confirm, Back and the one screen action in the footer. Put tab and character keys beside their tab rows (they already are, `v5` "Q … E", "Z … C") and drop them from the footer.

### 3.3 Inventory page (`menus/inventory/v4`; same widget)

**What works**
- Sell is greyed **with a reason** ("Worn pieces can't be given or sold; take them off first.", `inventory/v4/1_gear.png`; `:1176` "Sold at the Blacksmith"). "Worn in / Also in Loadout 2" answers "where is this used?" before you act (NN-H H1).
- Break down and Strip ask first and name the loss ("Its crystals and stones will be destroyed", PIE B-655 row 7). See L1 for how.

**Findings**

**I1. The mockup puts a Y glyph on "Sell", but Y is Sort on that page, and the footer mixes keyboard and pad glyphs.** *Breaks a guideline.* **Minor.**
- *Problem:* `inventory/v4/1_gear.png`: the Sell button shows Y and the footer shows "R Sort: Kind" among pad glyphs. Built: R / Y sorts, Sell has no key (InputMap 106, 108).
- *Guideline:* NN-H H4.
- *Fix:* Correct the mockup. One glyph set per device, as `WoRKeyHints` already does.

**I2. Break down and Strip sockets on the Inventory page are click buttons; check the pad reaches them.** *Breaks a guideline if not reachable.* **Minor.**
- *Problem:* InputMap 108 describes them as clicked ("beside Sell … click; A confirms the ask"); no pad route to focus them is listed. The same actions are reachable on the pad through Y Options in the Add-equipment grid (InputMap 93).
- *Guideline:* XAG107; pillar 9.
- *Fix:* Let D-pad down move focus through the Details buttons (Equip on…, Give to…, Sell, Break down), as a list, and list it in InputMap.

### 3.4 Vendors (`hub/vendors/v2`; `VendorScreenWidget.cpp`, `VendorScreenModel.cpp`)

**What works**
- **A cart with Total and After purchase** before you spend (`1_buy.png`; `VendorScreenWidget.cpp:1001-1007`). Nothing is spent until Purchase (`:1109`). NN-H H3 and H5.
- **Specific confirm questions** naming the item and the price: "Upgrade {0} from {1} to {2} for {3}?", "Release {0} for {1}? It comes off with some wear." (`VendorScreenModel.cpp:1043-1052`). This is what NN-C asks for.
- **Upgrade shows every effect, including what it dismantles for later** (`3_upgrade.png`; `VendorScreenModel.cpp:896-897`). Each tab states its rule ("Dismantling is done in the hub… What is dismantled is gone", `:403`).

**Findings**

**V1. Selling and dismantling are final, with no buyback.** *Breaks a guideline.* **Major.**
- *Problem:* Sell and Dismantle run on the second A (`VendorScreenWidget.cpp:1134-1170`), and "Whole stack: on" multiplies the effect (`:960`). There is no way back.
- *Guideline:* NN-C and NN-H H3 (prefer undo); pillar 3 ("prefer second chances"). Diablo IV keeps a Buy Back list at the same price (D4-B).
- *Fix:* A Buy back list on the Sell tab for this hub visit (same price). Dismantle keeps its two-step confirm, with the count in the question ("Dismantle 4 × Garnet for 24 Essence?").

**V2. Mockup keys disagree with the built screen.** *Breaks a guideline.* **Minor.**
- *Problem:* `1_buy.png` footer "R Buying for / Y Sort"; built: Y takes one back and LT / RT is For (InputMap 139 to 141; `VendorScreenWidget.cpp:579`). `3_upgrade.png` "Y Sort"; built: Y steps the tier (InputMap 142).
- *Guideline:* NN-H H4.
- *Fix:* Regenerate from InputMap.

**V3. The Merge hint is fixed keyboard text.** *Breaks a guideline.* **Minor.**
- *Problem:* `VendorScreenWidget.cpp:594`: "… Left / Right  Tier …" is plain text, not a `{Arrows}` cap, so it doesn't follow the device, unlike every other hint.
- *Guideline:* XAG107 (labels match the input in use); NN-H H4.
- *Fix:* Use `{Arrows}`.

### 3.5 Hub and trial HUD (`hub/hud/v2`)

**What works**
- The interact prompt names the key, the verb and the target ("X Rest Shrine", `2_trial.png`; B-443). The equipped field attack shows with its key ("Fire Sword RB"). The quick strip follows Breath of the Wild's quick-select (InputMap 18).

**Findings**

**H1. Small dim text straight on the world.** *Breaks a guideline.* **Minor.**
- *Problem:* "Ashen Hollow · floor 2" and the bottom-right hints ("RB Attack", "RB hold Gear") are small, grey and without a backing plate (`2_trial.png`). On a bright painterly scene their contrast will vary.
- *Guideline:* XAG102 (measure against the lowest-contrast part of the background; add backgrounds or outlines) and XAG101.
- *Fix:* A dark plate or outline behind field text (XAG101's Fenyx example), and the 18 / 26 px minimum.

**H2. Holds without an alternative** (quick strip: hold RB 0.5 s; join request: hold View / Tab 0.5 s; Intel: hold to close). *Breaks a guideline.* **Minor.** Quit already has a press option.
- *Guideline:* XAG107 (avoid holds, or offer a less demanding alternative); GAG (remappable controls).
- *Fix:* Extend the existing "press instead of hold" setting (`bPressToConfirm`) to every hold. For the quick strip, that means a double tap of RB opens it.

### 3.6 Journal (`menus/journal/v2`)

**What works**
- Quest steps use symbols, not only colour (✓ done, ► current, … later; `1_quests.png`). "Tracked: Yes, on the HUD" is plain words. Hidden quests show only once found (pillar 10).

**Findings**

**J1. The mockup gives three different keys for showing secrets.** *Breaks a guideline.* **Minor.**
- *Problem:* `1_quests.png`: the row says "Y to show", the footer says "Y Show / hide secrets" and the button says "Y Hide all secret quests". Built: X shows or hides the focused one, Y hides all (InputMap 145, 146).
- *Guideline:* NN-H H4.
- *Fix:* Mockup to match the build.

**J2. Secret quests are violet, the same hue as focus.** *Taste.* **Polish.**
- *Problem:* `UI_Theme.md` §2 already notes violet is focus, Void and Secret. In `1_quests.png` the lit row and the "Secret" tags are the same violet.
- *Source:* NN-H H4.
- *Fix:* A second signal on secret rows (an eye icon), or a different tag colour.

### 3.7 Title and save notices (`front/title`)

**What works**
- Continue states what you'll load ("Void Realm · Sera, Garrick, Bram · 14 h", `1_title.png`). Delete and new-over-save ask first and open on No (InputMap 74, 77). Quit is a hold, with a press option for players who can't hold (InputMap 72; XAG107's alternative).

**Findings**

**T1. The title's spinning spiral is a large repeating motion pattern with no reduce-motion option outside fights.** *Taste, with a guideline risk.* **Polish.**
- *Problem:* `1_title_spin.gif`. The still-camera setting covers fights only (`bFightCameraStill`, `WoRSaveTypes.h:1124-1127`).
- *Guideline:* GAG (avoid flickering images and repetitive patterns).
- *Fix:* Slow it, or freeze it under a general "reduce motion" setting.

### 3.8 Co-op session (`coop/session`)

**What works**
- The join card names the friend, their character and the consequence: "Vael replaces the seat's character for this run" (`2_join_request.png`). NN-H H1.

**Findings**

**K1. Answering needs a 0.5 s hold mid-play, and the instruction is small violet text.** *Breaks a guideline.* **Minor.**
- *Problem:* "Hold View to answer · then A Give this seat X Refuse" (`2_join_request.png`; InputMap 123).
- *Guideline:* XAG107 (holds); XAG101 / XAG102 (size and contrast).
- *Fix:* Also list the waiting request in the game menu (UIScreens "Proposed InputMap rows" already suggests this). Give the instruction line normal text size and colour.

### 3.9 Battle transition (`combat/transition`, option D)

**What works**
- It hides the load inside a designed beat in the world, with no separate loading screen, within FeelGuide row 1's 1 to 2 s, as E33 and Persona 5 do (`combat/transition/README.md`).

**Findings**

**X1. A white flash plus shards flying at the camera with motion blur, and no setting covers it.** *Taste, with a guideline risk.* **Minor.**
- *Problem:* README option D frames 1 and 5 ("the hit flashes white… shards blow past the camera with motion blur… bloom"). The README itself notes the flash "can be harsh".
- *Guideline:* GAG (avoid flickering images); XAG103's spirit of player choice. A single flash is not flicker, so this is a risk, not a breach.
- *Fix:* Cap the flash's brightness and size. Under the "reduce motion" or still-camera setting, play a short crossfade instead.

### 3.10 Controls overall (`InputMap.md`, `WoRKeyHintText.cpp`)

**What works**
- One unique action name per input (D-063), so remapping can come without renaming. Hints follow the device live (B-481). The mouse works on every screen (D-233). Every footer hint is a clickable cap (B-483). Shared tab / sub-tab / confirm / back keys across menus (UIScreens "Shared menu controls", as E33, Persona 5 and Elden Ring do).

**Findings**

**N1. No remapping.** *Breaks a guideline.* **Major before release.**
- *Problem:* InputMap header: "fixed keys for now" (D-063); `CombatPlayerController.cpp:1045` "fixed keys for now".
- *Guideline:* XAG107 (remap all controls in the game, Esc included; hints follow the remap); GAG basic list (remappable controls).
- *Fix:* Planned already. Schedule it before the first public build, and make the hint text read the live binding (`WoRKeyHints` already centralises it).

**N2. Gamepad hints use Xbox names only.** *Breaks a guideline.* **Minor (major for a PlayStation release).**
- *Problem:* `WoRKeyHintText.cpp:41-57` and `BattleCommandMenuWidget.cpp:98-107` hard-code "A", "B", "LB", "RT"… InputMap lists PlayStation names in brackets, but the game never shows them.
- *Guideline:* XAG107 (labels match the controls in use). BG3 switches between PlayStation and Xbox prompts by device (BG3-R).
- *Fix:* Pick the glyph set from CommonUI's controller type (Xbox / PlayStation / Switch) in `WoRKeyHints`.

**N3. The design docs disagree with the build on the shared keys and the focus colour.** *Doc drift.* **Polish.**
- *Problem:* `UIScreens.md` "Shared menu controls" says Back = Esc / right click, screen action = F, Details = R3 / V. The build uses Backspace / Esc, X, and X or V (InputMap 150, 93 to 96). `UIScreens.md` line 6 says "cyan = focus"; `UI_Theme.md` §2 says violet since 2026-11-14.
- *Source:* NN-H H4 (for the builders who follow these docs).
- *Fix:* Update the `UIScreens.md` table to point at InputMap as the source of truth.

---

## 4. Top 10 fixes by player impact

| # | Fix | Finding | Severity |
|---|---|---|---|
| 1 | Let a gamepad move through, pick and confirm in the battle menu's lists (D-pad Up / Down, A) | C1 | Major |
| 2 | Raise HUD and menu text to the XAG minimum (about 24 px+ at 1080p) and add 150% / 200% text size | C2, L5, H1 | Major |
| 3 | Put gem-destroying swaps, Strip, Break down and Bond behind a hold (or a Yes / No that opens on the safe choice, with action-named buttons) | L1 | Major |
| 4 | Add a Buy back list to the vendor's Sell tab; name the count in Dismantle's question | V1 | Major |
| 5 | One-line in-place explanations for Cells, Adapter, Evolution, Augment socket, Built-in, Essence, tier letters, "B S D" | L2, C6 | Major |
| 6 | Control remapping before the first public build, with hints following the binding | N1 | Major |
| 7 | On-screen keyboard for naming saved loadouts | L3 | Major (console) |
| 8 | Stop colour-only identity: label the HP / EP / status bars, one EP colour, a shape for party vs enemy turns, Element letters in the menus too | C5, C7, L6 | Minor |
| 9 | Warn on the evolution tile which weapon it will push out, before the pick | L4 | Minor |
| 10 | PlayStation (and Switch) button prompts by device | N2 | Minor now, major for a PS release |

Also worth a quick pass: regenerate the approved mockups' footers from InputMap (C3, I1, V2, J1), since builders copy them.
