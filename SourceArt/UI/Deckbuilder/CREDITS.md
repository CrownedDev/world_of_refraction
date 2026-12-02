# Credits: deckbuilder UI icons (B-486)

Copied from the deckbuilder clone (`CrownedDev/wor-deckbuilder`, `wor.game/assets/ui/`), following its `CREDITS.md`.
Only the icons the loadout v2 screen uses (`/Game/UI/Icons/DA_UIIcon_Table`).

**These files are licensed art. The repo must stay private (no redistribution).**

### Classic Fantasy RPG - UI Kit

- **Author:** PONETI
- **Link:** <https://assetstore.unity.com/packages/2d/gui/classic-fantasy-rpg-ui-kit-193841>
- **Licence:** Unity Asset Store EULA, standard licence (Crown, 2026-10-07). The kit ships no licence file for its art.
  The EULA forbids redistributing the source files.
- **Folders here:**
  - `badges/`: the deckbuilder's UI library badges (`element_*`, `element_socket`, `tier_*`), built from the kit.
    B-584 derived two kinds from those: `gem_loose_*` (the gem cut out of its badge) and `element_reality`
    (the Void badge with its gem tinted). The same licence applies.
  - `icons/`: the deckbuilder's UI library effect icons (`effect_*`), built from the kit. S-30 (2026-12-02) added
    89 effect badges baked by `docs/Design/screen_mockups/combat/effect_badges/v1/make.py bake` from the 49
    `UIicons/Flat/White` and `Colored` icons its `BUILD.md` lists (tinted, with a corner mark). Only the baked PNGs
    are here, not the kit's source icons.
  - `weapons/`: kit originals from `ARTWORKS/UIicons/Colored/` (`13_Sword`, `00_Spear`, `14_Axe`, `15_Wand`,
    `16_hammer`, `19_Dagger`, `20_Bow`, `18_Carpal`).
- **Used for:** the loadout v2 screen's element and tier badges, empty socket, weapon-type and effect icons.
