# Loadout v6 skills view: Refractor and Broken Darkness (draft, 2026-12-02)

Follows `../BUILD.md` §3b (Crown, 2026-12-02): one grid for every class, and the LB / RB tab row changes by class.
Stand-in names and looks; lore and final looks are Crown's.

- `1_skills_refractor.png`: "Innate: Fire" (Refractions) is the first entry under Gear. LB / RB cycles the schools:
  the lit school with its count ("Destruction 3/6"), then one pip per school. The grid holds that school's spells,
  and the ones in use carry their slot number. Budget 18 / 24 (`INNATE_SPELL_BUDGET`, `SpellPoolConstants.h:13`).
- `2_skills_broken_darkness.png`: the left list is as for other classes: "Innate: Darkness" (Refractions), gear
  (locked for a Caster) and items. LB / RB cycles the pools in place of schools ("Fire 1/6", one pip per pool:
  Darkness, Fire, Water, Earth, Wind, Light, Lightning, Void), up to 6 spells of any type each
  (`MAX_EQUIPPED_SLOT_POOL`, `SpellPoolConstants.h:9`). Budget 18 / 48 (`BD_SPELL_BUDGET`). There are no slot tabs:
  the number badges show the slots. Under the grid, **Starting picks** shows the D-301 copies with a gold "copy"
  badge; they can't be dismantled or traded. Skills carry no element word; the status line uses the element
  ("Builds Fire 15").

**Open (for the brain / Crown):** this draft assumes the D-301 copies **don't use any of the pool's 6 slots**. If
they do, they move into the numbered grid and count toward the 6.
