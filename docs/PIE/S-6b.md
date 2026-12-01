# PIE — S-6b: the starting kit is set at the Gate (D-288)

**Branch:** `feature/S-6b-gate-start-kit` (first-playable slice).
**Asked:** Crown, through the brain, 2026-11-30 (D-288): "the gate before you go in you can set your starting loadout which it stays the same until changed". The picked skills go straight into the battle loadout.
**How it works:**
- On the Gate, **R / Y** opens the **Starting kit** page (it opened the home loadout before). `wor.UI.GateKit` opens it too and logs every member's kit.
- One card per member (Q / E to switch): a Generic has Weapon, Skill 1, Skill 2; a Resonator Ring 1, Ring 2; a Refractor Spell 1-3. Up / Down picks a row; Left / Right (or a click) changes it and **saves at once**.
- At the trial start the saved kit is worn instead of the class kit: the weapon with its 2 skills **slotted**, the 2 rings, a Refractor's 3 spells in its **innate places** (its own come back in the hub).
- A Generic's skill choices are the starter list's abilities for the picked weapon's type; changing the weapon keeps only skills it can slot.
- The kit is saved with the game (S-6c, `feature/S-6c-gate-kit-save`): it is still there after a quit to the title and Continue; a new game starts with none.
- Items (S-6d, `feature/S-6d-gate-kit-items`, Q-S6b / Q-S6d): a Generic or Resonator lists its picked items and a **+ Add item** row (up to 10). Right on it adds the next starter item; stepping a picked row past the last choice removes it. Each picked kind gives **2** at the trial start as a fight item; what is left goes back when the run ends.
- **Editor step for items:** fill **Starter List > Items** in `DA_Loadout_ClassDefaults` with a few plain F-tier fight crystals.

**Editor step first (the editor worker):** fill **Starter List** in `DA_Loadout_ClassDefaults` (Details > Starter) from the novice kit (`Design/CharacterDesigns/README.md`, "Starter (novice) kit"), all F tier:
- **Weapons:** e.g. `DA_Weapon_Sword` and one simple weapon per type you want offered.
- **Abilities:** 3-4 simplest per weapon type (e.g. Quick Strike, Force Strike, Rally for the sword).
- **Adapters:** `DA_Ring_Generic` and plain element rings.
- **Spells:** the Generic spells (Bolt, Missile, Storm, Warding, Mend, Rally…).
- **Items:** leave for the items step (Q-S6b).
Click **Print Starter List** (Details > Debug) to check, then save.

**Already proven by tests:** `WoR.UI.GateKit` (rows, stepping, weapon change, save, read-back); `WoR.Pool.ClassDefaultKit` (`MakeStartKit` per class); `WoR.Trial.ClassDefaults` (a run starts on the Gate kit with its skills slotted, a changed kit swaps, a Refractor's spells fill its innate places; the kits survive a save and load, a load drops kits the save doesn't hold, a resumed run still gives the innate spells back).

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | In the hub, walk to a trial door and open the Gate; press R (Y on a pad) | The Starting kit card: "< You (Generic) >", "Not set: trials start on the class kit…", rows Weapon, Skill 1, Skill 2 | [ ] |
| 2 | Press Right on the Weapon row | The weapon changes; the skill rows show skills for that weapon; the line says "Saved: every trial starts with this…" | [ ] |
| 3 | Down to Skill 1, press Right a few times | It steps through that weapon's skills, never the one in Skill 2 | [ ] |
| 4 | Press E | The next member's card with its class's rows (Ring 1 / 2 or Spell 1-3) | [ ] |
| 5 | Backspace, then enter the trial; start the first fight | The Generic attacks with the picked weapon; Skills lists the 2 picked skills, usable (not greyed for no slots) | [ ] |
| 6 | A Refractor member's turn | Its spell list holds the 3 picked spells | [ ] |
| 7 | Leave the trial, open the Gate and R again | The same picks, "Saved" | [ ] |
| 8 | Type `wor.UI.GateKit` in the hub | The log lists each member: set / not set and its rows | [ ] |
| 9 | (S-6c) Quit to the title, Continue, open the Gate and R | The same picks, "Saved"; the log has "[Save] Restored N Gate starting kit(s)" | [ ] |
| 9a | (fix) Type `wor.UI.GateKit.Clear`, enter a trial, start the first fight | Log "[GateKit] … starting kit(s) cleared", then "has no Gate kit: it starts on the starter list's first picks"; the Generic holds the starter weapon with 2 skills, usable | [ ] |
| 9b | (fix) A Refractor on a Gate kit (e.g. a QA-kit recruit), first fight | Its Refractions list the 3 picked spells (no "Innate spell … not learned" warning) | [ ] |
| 10 | (S-6c) A Refractor on a Gate kit: save inside a trial, quit, Continue, then leave the trial | Back in the hub its own innate spells are back, not the 3 picks | [ ] |
| 11 | (S-6d) On a Generic's card, Down to **+ Add item**, press Right, Down, Right (a second Right on the same row changes that item) | Item 1 and Item 2 rows (e.g. "Item 1: Garnet F x2"), a new + Add item row below; the line says "Saved" | [ ] |
| 12 | (S-6d) Enter the trial, start the first fight, open Items | The 2 picked kinds, 2 of each | [ ] |
| 13 | (S-6d) Use one, finish or leave the trial, check the hub inventory | The unused supply is gone; your own items and anything found are still there (log: "unused run supply item(s) taken back") | [ ] |

**Notes / what went wrong:**
-
