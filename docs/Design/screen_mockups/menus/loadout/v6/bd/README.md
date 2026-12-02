# Loadout v6 skills view: Refractor and Broken Darkness (draft, 2026-12-02)

Follows `../BUILD.md` §3b (Crown, 2026-12-02): one grid for every class, and the LB / RB tab row changes by class.
Stand-in names and looks; lore and final looks are Crown's.

- `1_skills_refractor.png`: "Innate: Fire" (Refractions) is the first entry under Gear. LB / RB cycles the schools:
  the lit school with its count ("Destruction 3/6"), then one pip per school. The grid holds that school's spells,
  and the ones in use carry their slot number. Budget 18 / 24 (`INNATE_SPELL_BUDGET`, `SpellPoolConstants.h:13`).
- `2_skills_broken_darkness.png`: a copy of the Refractor screen (Crown, 2026-12-02) with these changes:
  "Innate: Broken" on the left entry and the middle title; it opens on the Darkness pool (first tab, lit). LB / RB cycles the pools in place of schools
  ("Darkness 3/6", then one pip per pool: Fire, Water, Earth, Wind, Light, Lightning, Void), up to 6 spells of any
  type each (`MAX_EQUIPPED_SLOT_POOL`, `SpellPoolConstants.h:9`). The grid holds the lit pool's spells. The kind
  line reads "Darkness spell · cost 1", and the footer reads "LB / RB Pool". Generic starting picks (D-301 copies)
  sit in the grid with a small gold "copy" badge; they can't be dismantled or traded.
  Budget 18 / 48 (`BD_SPELL_BUDGET`, double the Refractor's; `SpellPoolConstants.h:11-13`). The ring is a placeholder as on the Refractor screen.
