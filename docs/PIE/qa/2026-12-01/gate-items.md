# S-6b rows 11-13 (S-6d Gate kit items), 2026-12-01

Crown's checkout, `slice/trial` 15bf6543e (slice S-6d merged): build OK, 2811 tests passed, 0 failed, validation 12 errors (0 new). PIE floating 1280x720.
Editor step: `DA_Loadout_ClassDefaults` > Starter List > Items = Health Potion, Energy Potion, Garnet, Sapphire, all F tier.
The hero's kit had been cleared (`wor.UI.GateKit.Clear`), so the card started "Not set". Shots are under `items/`.

| # | Result | Evidence |
|---|---|---|
| 11 | **Pass, with a note** | Down to + Add item, Right: "Item 1: Health Potion x2", a new + Add item row, "Saved" (`items/row11/shot_step05_01500ms.png`). **The second Right changed Item 1 to Energy Potion** (`items/row11/shot_step07_02100ms.png`): focus stays on the new item row, so it doesn't add a second one. Down, then Right, added "Item 2: Sapphire (F) x2" (it skips kinds already picked) (`items/row11b/shot_step04_01300ms.png`). The doc's "press Right twice" should read "Right, Down, Right". |
| 12 | **Pass, with a note** | Log: "Transient takes 2 Energy Potion / 2 Sapphire (F) as run supply". Items lists Sapphire (F) x2 (`items/row12/shot_step03_10200ms.png`). Energy Potion shows **x7**, because this save already held 5 of its own and the supply was added on top (`items/row12b/shot_step01_00500ms.png`). |
| 13 | **Pass** | Used one Sapphire (F); it then showed x1 (`items/click/shot_step03_01600ms.png`). `wor.Trial.EndRun extract`: "3 unused run supply item(s) taken back (Q-S6d)". Hub `wor.Loadout.Print`: 9 stacks, 47 uses (the 7 S stacks plus Health 5 and Energy 5); no Sapphire (F) left. |

## 9a re-run after S-6e (slice/trial f4bff42f2)
Build OK, 2812 tests passed, 0 failed. `wor.UI.GateKit.Clear` (2 kits cleared), then into the trial: **Pass.** All three members log "has no Gate kit: it starts on the starter list's first picks". The hero "starts the run with 1 spell(s), 2 ability(ies)" and gets 2 Health Potion + 2 Energy Potion as run supply. In fight 1, Skills > Abilities lists Quick Strike and Force Strike, both usable (`s6e/fight/shot_step02_09800ms.png`).

## Bug seen (for the Writer)
Using an item from the Items list logs `[CombatCommandMenu] Item action has invalid DataIndex=-1 (usable items=10) — ItemData left empty`. It fires twice at the pick and once at the target confirm (`CombatCommandMenuSubsystem.cpp:2689`, reached from `HandleSelection` `:283` and `ConfirmActionWithTarget` `:2559`). `BuildItemButtons` sets the index (`:1449-1454`), so the row that reaches `HandleSelection` has lost it on the way. The item was still used (Sapphire (F) 2 → 1, the turn passed), so something else fills it in. There was no hit or heal number on screen.

## Other things seen
- After the run, the hub's active loadout is the Gate kit: Arming Sword (`DA_Weapon_Sword_Starter`, E) with Quick Strike and Force Strike.
- Opening fight 1: a 2.25 s stall (the effect warm-up, as before).
