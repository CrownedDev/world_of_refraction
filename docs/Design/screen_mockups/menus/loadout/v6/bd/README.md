# Loadout v6 skills view: Refractor and Broken Darkness (draft, 2026-12-02)

Same pattern as `../3_skills.png`. Stand-in names and looks; lore and final looks are Crown's.

- `1_skills_refractor.png`: the Innate entry ("Innate: Fire", Refractions) is first under Gear. Six school names
  don't fit as v6's numbered tabs, so LB / RB shows the lit school with its count ("Destruction 3/6") and one pip
  per school. The grid holds that school's spells; the ones in use are numbered. Budget 18 / 24
  (`INNATE_SPELL_BUDGET`, `SpellPoolConstants.h:13`). Today's v2 layout is a stacked list of schools
  (`../../v2/7_skills_refractor.png`).
- `2_skills_broken_darkness.png`: no schools. The left list has Innate, then "Darkness pool", then one entry per
  element pool, each with "Skills n/6" (`MAX_EQUIPPED_SLOT_POOL`, `SpellPoolConstants.h:9`). Budget 18 / 48
  (`BD_SPELL_BUDGET`). The middle holds the pool's slot tabs 1–6 and a grid of spells of any type. Under that,
  **Starting picks**: the D-301 copies with a gold "copy" badge. They can't be dismantled or traded, and the
  details on the right say so. Skills have no element word; the status line uses the element ("Builds Fire 15").

**Open (for the brain / Crown):** this draft assumes the D-301 copies **don't use any of the pool's 6 slots**
(so "Fire pool · Skills 0/6", as in the brief). If they do take slots, they move into the numbered grid and the
count includes them.
