# PIE — Void Market: lasting upgrades, bought once with Gold

**Branch:** `feature/void-market` (first-playable slice).
**Asked:** the brain, 2026-12-01 (D-288).
**What it adds:** a hub page that sells lasting upgrades once, with Gold (the currency a run brings home): starter unlocks, starter tier, more Gold per fight, a bigger run-end payout, more starter items.
**Before testing:** the editor step makes `DA_VoidMarket` (rows named `[Placeholder]`). Without it the page says nothing is for sale.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | In the hub, run `wor.VoidMarket.Print` | Each upgrade with its cost and kind, none bought; the totals at 0 | [ ] |
| 2 | Run `wor.VoidMarket.Open` (or press E at the Void Market NPC once placed) | The page: your Gold at the top, one row per upgrade with "Buy (N Gold)", reasons where it can't be bought | [ ] |
| 3 | Pick an upgrade you can afford, press Confirm | A Yes / No box with No lit: "Buy X for N Gold? It is kept for good." | [ ] |
| 4 | Answer Yes | Gold drops by the cost; the row reads Bought; "Bought X." | [ ] |
| 5 | Pick a rank-2 upgrade before its rank 1 | It reads "Needs X first"; Confirm buys nothing | [ ] |
| 6 | Buy the starter unlock, then open the Gate's starting kit (R / Y at the Gate) | The unlocked piece is offered among the starter choices | [ ] |
| 7 | Buy the tier upgrade, start a trial | The starter weapon shows one tier higher | [ ] |
| 8 | Buy the fight Gold upgrade, win a fight, then finish the run | The run end pays more Gold than before (the log's run tally line shows the raised Gold) | [ ] |
| 9 | Save, quit to the title, load | What you bought is still Bought | [ ] |
| 10 | Start a trial and try `wor.VoidMarket.Open` inside it | Rows read "Only in the hub"; nothing can be bought | [ ] |
| 12 | S-32 (after the editor adds the `StartPrisms1`-`3` rows, Q-S32): `wor.VoidMarket.Grant StartPrisms1`, then start a trial | At the entrance the Prisms chip reads 50 (the log says "The run starts with 50 run Prism(s)"); the entrance Portal shop can sell a 50-Prisms piece | [ ] |
| 13 | S-32: `wor.VoidMarket.Grant StartPrisms2`, finish or leave the run, start another | It starts with 100; the first run's leftover Prisms did not carry over (ER-03) | [ ] |
| 11 | S-15: at 1280x720, `wor.VoidMarket.Open` with all 8 rows; press Down to the last row | The rows stay inside the panel (none over the key hints); the list scrolls so the lit row is always shown | [ ] |
