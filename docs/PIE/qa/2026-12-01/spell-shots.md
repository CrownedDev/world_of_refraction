# Spell shots with the Gate kit (job 4 redo), 2026-12-01

Crown's checkout, `slice/trial` f04ce80ef (rebuilt), PIE floating 1280x720, input through `WoRAgentPlayToolset`.
Party: You (Generic), Water Lord (`wor.Debug.QAKit caster water`), Broken Darkness Lord (`wor.Debug.QAKit caster darkness`).

**Result: no spell could be cast, so there are no spell shots and no first-cast hitch numbers.**

| Who | Gate kit | In fight 1 | Why |
|---|---|---|---|
| You (Generic) | Sword_Starter (E) + Quick Strike + Force Strike | Skills > Abilities: both usable (S-6b check 5 passes) | `gatekit/worn/f/shot_step01_01200ms.png` |
| Water Lord (Refractor) | Set: Bolt, Mend, Storm (`spells/kit/shot_step03_01900ms.png`) | Refractions: "No spells in these slots" (`spells/t3/shot_step01_00900ms.png`) | At fight spawn: `Cleared invalid loadout 0 slot: InnateSpell[0..2] - Innate spell 'Bolt'/'Mend'/'Storm' not learned`. It was "never banked" at trial start; at spawn it banks 17 of its own spells, not the starter-list ones. S-6b check 6 fails. |
| Broken Darkness Lord (Refractor) | Not set (class kit) | Its own spells listed (Darkness Missile, Storm, Wave, Bolt, Lance…), all "Not enough EP (19-39 needed)" (`spells3/bdl/shot_step03_01900ms.png`) | Known F-2: 0 EP in a fight, card shows Barrier 0/72 and no EP bar. No debug command gives EP (`wor.Debug.MaxResources` is currencies only). |

Not tried: Ice Shard, Healing Spring, Ember Shot, Warmth. They are not in the Starter List (only the 15 Generic spells are), so the Gate page can't offer them. The Water Lord's own innate spells are replaced by its saved Gate kit, and no command clears a kit.

Other things seen:
- A saved Gate kit persists across PIE sessions (S-6c), so the Water Lord's broken kit came back on every run.
- The hero with its kit **not set** starts on the F `DA_Weapon_Sword`, 0 abilities, with Skills greyed: the class kit, not the starter list.
- Stalls: fight 1 start 2.2-3.1 s; Gate Enter 180-305 ms.
- Gate screen: the trial name "[Placeholder] Fire Lord" overlaps its description text.

What's missing for the spell shots: (1) a Gate kit's spells must be learned by the member (code, Writer); (2) a Refractor needs EP in a fight (F-2, untraced). Either one lets a caster cast.
