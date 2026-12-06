# PIE — S-33i-b: apparel rows, stats and a non-kit test piece

**Branch:** `fix/S-33i-b-apparel-rows` (first-playable slice). **Asked:** the brain, 2026-12-06, from S-33i's PIE (checks 2 and 8 partial).

**Built:**
- The Upgrade page's apparel rows (hub Blacksmith and the run-start rest) show the apparel's icon, tier badge and kind line ("Apparel", with its element when it has a crystal), as the inventory's apparel tile. The icon is the icon table's new **Apparel** picture (`DA_` icon table > Sockets > Apparel); while that is unset it is the empty socket's frame. Before, only Gear-tab tiles were matched, so apparel rows had none.
- An apparel piece now lists its own **Max HP** and **Defence** (its asset's lines and its roll) before its rolled **Bonus** line, on the Equipment screen and the inventory tile. The rolled line itself is by rule: every apparel piece, a kit piece too, rolls one bonus line when it is first owned (CL-50d, D-208), so "+2 Reflex" stays.
- `wor.Debug.GiveTestKit apparel` gives one apparel piece outside every class kit (an asset no kit wears when one exists, else a copy of the kit's) and names it in its report.

**Before testing:** use the QA save only, never Crown's own.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | At the starting rest area (or the hub Blacksmith), open **Upgrade** | The apparel row has an icon (a frame until the icon table has an apparel picture), the tier badge, and "Apparel" under its name | [ ] |
| 2 | Pause > Equipment > Apparel, look at Plain Garb | Max HP +3, Defence +2, then its Bonus line (+2 Reflex or what it rolled) | [ ] |
| 3 | Pause > Inventory, Plain Garb's tile | The same three lines | [ ] |
| 4 | `wor.Debug.GiveTestKit apparel` | Its report starts "non-kit apparel: 1 ... given" (or "already owned") | [ ] |
| 5 | Upgrade that non-kit piece one tier at the Blacksmith, run a trial and come back | It keeps its new tier; the kit piece is F again (S-33i check 8) | [ ] |
