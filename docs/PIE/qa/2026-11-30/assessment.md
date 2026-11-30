# Game assessment — 2026-11-30

Two parts, combined here and ranked by how much each problem hurts a player:
- **Usability review** of the designs and built screens, checked against published guidance (Xbox Accessibility Guidelines, Game Accessibility Guidelines, Nielsen heuristics): [assessment-usability.md](assessment-usability.md).
- **Play-through** in PIE (QA editor), front end to defeat, with the B-576 smoothness tool: [assessment-playthrough.md](assessment-playthrough.md). Screenshots in `assessment/`.

Every top finding below was checked in the code (code is law). Where the code can't show it (editor-authored data), it says so.

## What works

- The whole loop plays: front end → hub → vendors → Loadout → practice fight → Gate → trial → real fight → defeat → hub. No crash, no game errors.
- Menus answer fast (21-63 ms); fights run at 66-82 fps.
- Strong feedback in the details: pickers show before → after numbers, refused choices say why, locked tiles show a lock and a reason, the battle menu warns "this would kill you", the title's delete opens on No.
- Weakness hits use size and glow, not only colour. An element-letters setting, a text-size setting, a still-camera setting and a press-instead-of-hold option already exist.

## Top findings (ranked)

| # | Problem | Evidence | Suggested fix |
|---|---|---|---|
| 1 | **A gamepad can't pick a skill or item row, or confirm a target, in a fight.** Breaks pillar 9 (gamepad first). | `InputMap.md` rows 36, 41-43: pad column "none" (Q-391) | Bind D-pad up/down to the row move and A to press/confirm in the battle menu. |
| 2 | **The Spiritualist's Release tab doesn't show.** The new B-656 service is unreachable. | `VendorScreenWidget.cpp:54` `MaxServiceTabs = 6`; Spiritualist has 7 tabs, `VendorScreenModel.cpp:268-269` | Raise the cap to 7 (or size it from the list). One line. |
| 3 | **The test party can't win the real fight:** BDL has 0 EP, the Water Lord's Skills list is empty. | Seen in PIE; it's test data (editor assets), not code | Give the test set EP and a skill each (editor worker). |
| 4 | **F is both the target flip and (in PIE) Guard.** | Flip: `CombatPlayerController.cpp:85`. Guard is bound in the editor's combat mapping (`InputMap.md:53`, "CC to fill from the editor"), so the code can't confirm the key; the play-through saw it | Check the mapping asset; move one of them. Fill the Guard / Dodge keys into `InputMap.md`. |
| 5 | **Destructive actions are a second press of the same button** (destroy a gem on swap, Strip sockets, Break down, Bond, Sell, Dismantle), with the question on a one-line strip. No buyback. | Usability §3.2, §3.4 | Yes/No box that opens on No, or hold-to-confirm (Quit already holds). Add a buyback list for this visit. |
| 6 | **Bonding an evolution pushes the weapon out without saying so first.** | `LoadoutV2ScreenWidget.cpp:6764-6813` | Name the piece that will go back to inventory in the Bond question. |
| 7 | **Text is too small:** battle numbers and labels are 13-17 px at 1080p; text size tops out at 130%. | Usability §3.1; Xbox guideline 26 px on TV, 200% scaling | Raise the base sizes; let the text setting go to 200%. |
| 8 | **"Missed" shows while full damage lands; the DEFEND prompt names no key.** It's also a built FString (D-061). | `DefensePromptWidget.cpp:18-19, 163` | Say "No guard" instead of "Missed", add the key hint, move to LOCTEXT. |
| 9 | **Hitches:** 5.5 s freeze on the first hub load; 353 ms after a Raw skill; 278 ms trial load; 245 ms entering the fight; 195 ms at Rally (Niagara compile). | Play-through §3 (B-576 tool) | Loading screen over the first hub load; pre-warm the Raw and Rally Niagara systems. |
| 10 | **Jargon with no in-place help:** Cells, Adapter, Evolution, Augment socket, tier letters, the "B S D" chips. | Usability §1 | One-line hint in the details panel when a term is highlighted. |

## Smaller findings

- Colour- or letter-only meaning: unlabelled HP/EP/status bars, party vs enemy in turn order, "F"/"E" meaning two things.
- No key remapping (allowed for now by D-063); Xbox button names only.
- Naming a loadout needs a keyboard.
- The section arrow shows the same box glyph open or closed (`LoadoutV2ScreenWidget.cpp:1569`).
- Footer hints don't match the keys in places; several mockups show stale keys.
- The hero has no name ("You" / "Generic" / "Transient").
- The Raw look shows on the body, not the blade.
- Release price shows in Gold; the sheet says Prisms (Q-656 default is "place currency").
- The enemy's hit lands about 3.4 s after the hero's action ends.

## Not reached

B-648 socket rows, B-655 set tile / Break down, B-436d Anyone flip (no Anyone skill in the kit), B-650b two-weapon push-out, a perfect guard, a win, a loading-screen card.
