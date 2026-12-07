# Void Market upgrades (design list)

What the Void Market sells, as passives with ranks and one-buy unlocks (Crown, 2026-12-01, handled like Hades' Mirror
of Night). The screen is `screen_mockups/hub/void_market/v1/`. How the code works today: `docs/Architecture/VoidMarket.md`.
The rule: `docs/Rules/05-economy-and-runs.md` ER-54b (D-288).

Bought with **Gold** (the hub money; `ECurrencyType::Prisms` in code, D-159), kept for good, all or nothing (ER-02),
hub only. Each rank costs more than the last. **Names are stand-ins (Crown's).** Costs: `TODO: tune` (a Medium run
that beats the boss brings home about 250–300 Gold; a first rank should cost about one run, as Hades' early talents).

**Status:** *Built* = a kind in `EVoidUpgradeKind` (`Public/Hub/VoidMarketData.h:10`); *New* = needs a new kind and its
hook.

## Change to today's code
- **Ranks replace chains.** Today a rank 2 is its own row that "needs" rank 1 (`Spoils1` → `Spoils2`, the `Requires`
  field). Make one row with `MaxRank`; save the rank bought per Id (`FSavedVoidMarket` keeps names today: store
  `Id → rank`). An old save with `Spoils2` bought reads as Spoils rank 2.

## Passives (ranked)

| Passive (stand-in) | Per rank | Ranks | What it does | Status | Reference |
|---|---|---|---|---|---|
| Cells | +1 starting cell | 3 | The Gate kit's cell budget (`LOADOUT_TOTAL_BUDGET` 5, `LoadoutConstants.h:19`) grows | Built (`StartingCells`, S-33f, Q-S33 point 12: +1 a rank; the `DA_VoidMarket` rows are an editor step) | Rogue Legacy's equip-weight upgrades |
| Deep pouch | +1 starting item slot | 3 | More item kinds brought into a run (start 2) | New (kit rule 2) | Dead Cells' extra flask charge |
| Full pouch | +1 stack cap per item | 3 | Each brought item stacks higher (F tier starts at 3) | New (kit rule 2); today `StarterItemSupply` is close | Expedition 33's Tint Shards |
| Honed start | +1 tier on starter weapons | 2 | Starter pieces start higher (E → D → C) | Built (`StarterTier`) | Rogue Legacy blacksmith |
| Spoils | +10% Gold from fights | 2 | Each won fight adds more to the run's tally | Built (`FightGoldPercent`) | Rogue Legacy gold gain |
| Void's cut | +10% run-end payout | 2 | Shares ER-09's ×2.0 cap | Built (`RunPayoutPercent`) | Hades Mirror |
| Loot chance | +5% drop chance | 3 | Enemies drop items and pillar levels more often (ER-61); adds to Spirit's **Luck**, so it stacks with the pillar, one idea not two | New | Diablo's magic find |
| Better finds | higher tier odds | 3 | Drops roll at higher tiers (more D / C, fewer F / E) | New | Dead Cells' Forge (better item quality; among its most valued upgrades) |
| Second wind | each hero back once per run | 1 | A hero who falls gets up once at low HP (separate from rest-spot revives, `MAX_REVIVALS` 3, `TrialRunSubsystem.h:38`) | New | Hades' Death Defiance |
| Starting Prisms | +N run Prisms at the start | 3 | A run starts with Prisms, so the entrance Portal shop is usable (`run/portal_shop/v1/BUILD.md` rule 2) | Built (`StartingRunPrisms`, S-32, Q-S32: +50 a rank) | Rogue Legacy / Dead Cells starting gold |
| Reroll | +1 reroll per run | 2 | Reroll a level-drop or reward choice | New | Hades' Fated Persuasion |
| Inventory slots | +2 inventory item slots | 5 | Your own inventory holds more items (10 → 20, stacking unchanged; `InventoryConstants.h:33/37`). You only; moved here from the Jeweler, which sold slots per member (`ItemSlotUpgrade.h:16-19`) | New (Crown 2026-12-01) | Resident Evil's bag upgrades |
| Safe leaving | +10% kept on an early leave | 2 | Extract keeps more than half (`LEAVE_EARLY_SHARE` 0.5, `RunRewards.h:47`) | New | Dead Cells' kept gold on death |
| Dark reserve | Broken Darkness starts a run at 50% Max EP | 1 | A Broken Darkness member starts the run (its first fight) at half its EP instead of 0; no refill after that, it manages its EP through the run (Crown, Q-S99). 300 Gold | Built (`BrokenDarknessStartEP`, S-100; the `DA_VoidMarket` row is an editor step) | Hades' Mirror (a run-start head start bought once) |

## Unlocks (one buy, for everyone)

An unlock is not tied to a class (Crown, 2026-12-01): once bought, **every character** can pick it at the Gate, as long
as their slots and cells allow it. The code already adds unlocks to the one shared starter list
(`UVoidMarketSubsystem::AddUnlocks`, `VoidMarketSubsystem.cpp:129`; `UClassDefaultLoadoutData::StarterList`); the
Gate shows each character what fits their slots.

**Unlocks have ranks too (Crown, 2026-12-01):** rank 1 unlocks the piece at **F**; ranks 2–5 raise the tier it
starts at, **F → E → D → C → B** (B is the top a Void Market buy reaches). For a weapon or ring its skills / spells rise
with it; a spell unlock raises the spells' tier. Saved like the passives (`Id → rank`); `GetStarterTierBonus`
(`VoidMarketSubsystem.cpp:157`) reads the unlock's rank for its own piece.

| Unlock (stand-in) | Adds | Ranks | Status |
|---|---|---|---|
| Hand Axe | The Hand Axe (and its skills) to the Gate's starter list | 5 (unlock at F, then E, D, C, B) | Unlock built (`UnlockHandAxe`); tier ranks new |
| Storm Band | A ring (and its spells) to the starter list | 5 | Unlock built (`UnlockStarterRing`); tier ranks new |
| Starter spells | More spells to pick from | 5 | Unlock built (`UnlockStarterSpells`); tier ranks new |

## Open (TODO)
- Costs per rank; the Prisms per Starting-Prisms rank; the tier odds table for Better finds.
- Whether Second wind counts as one of the 3 revives or apart (written: apart).
- `UnlockHandAxe` targets an E-tier copy today (`docs/Architecture/VoidMarket.md`): rank 1 must mint it at F.
- Honed start (every starter weapon +1 tier) now overlaps the unlocks' own tier ranks: keep it for the base
  starter pieces only, or drop it. Written: base pieces only.
- Names and V's lines (lore: Crown's).
