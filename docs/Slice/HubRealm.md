# Hub realm layout plan (`L_HubRealm`)

**Stage 1 of the slice** (`docs/Slice/FirstPlayable.md`). The editor worker, 2026-11-30. Crown checks the hub before stage 2.
**Map:** `/Game/Level/L_HubRealm`, a copy of `TestLevel_Nav` with every gameplay actor kept. `Config/DefaultGame.ini:39` still points at `TestLevel_Nav`; switching it is the brain's call.
**Sky and weather:** left as they are (`BP_StylizedSky_Classic`, `VolumetricCloud`). The purple area weather comes from S-3.

## What the player should feel (pillars)

- **Authored, not generic** (pillar 1): the Void Realm is V's body (`HubAndStory.md` §2, `VisualDirection.md` §2f). The ground is dark stone. Crystals are the only strong colour. Islands drift in the void around the edge.
- **Readable at a glance:** every service has its own landmark, so a new player finds the Gate, the vendors and the mirror without a map.
- **Short walks** (pillar 5): every service is 6-12 m from the start, so a run's prep takes seconds.
- **Gamepad and 60 fps** (pillars 9, D-068): wide paths, nothing that snags the capsule, and few draw calls.

## Layout (world cm; +X is "north", the way the player faces at the start)

```
            far isles, spire skyline (X +4000..+9000, below and level with the rim)
   ----------------------------- rim: broken cliffs ------------------------------
   | [crystal]  Blacksmith  CombatMaster  Evolutionist  Jeweler  Refractor  Mirror |   vendor arc, X 500..750
   |    ruins wall behind the stalls (X ~1000), one stall crystal each              |
   | Dummy          .        main plaza (dark stone)         .                     |
   | (250,-900)          Start (0,-250) -> faces the stalls                         |
   | Journal (-250,-700)                                                            |
   |            [big crystal]   ====== GATE (-750, 0..1500) ======   [big crystal]   |
   |                      recruit line behind the Gate (X -1470)                    |
   ----------------------------- rim: broken cliffs ------------------------------
            far isles below (X -3000..-8000), Large_Fragment_Spire behind the Gate
```

| Place | Where (cm) | Now | Plan |
|---|---|---|---|
| Player start | (0, -250, 92), facing +X | in `TestLevel_Nav` | Keep. The first view is the vendor arc with the Gate's crystals at the edge of view. |
| Vendors (5 `MerchantInteractable`) | X 560-600, Y -360 / 70 / 480 / 910 / 1340 (Blacksmith, CombatMaster, Evolutionist, Jeweler, Refractor: `DA_Merchant_*`) | straight row | Keep the order. Bend the row into a shallow arc (ends at X ~450, middle at X ~700) so it reads as a market facing the start. Interact radius is 200 cm (`MerchantInteractable.cpp:21`): nothing solid within 250 cm of a vendor. |
| Mirror (`HubMirror`) | (610, 1770) | end of the row | Keep it as the arc's east end, with its own pale crystal. |
| Training dummy (`HubTrainingDummy`) | (250, -900) | west of the start | Keep. A small ring of low ruins (no collision in the ring) marks the practice spot. |
| Journal (`HubJournalStation`) | none | **not placed** in `TestLevel_Nav` | Add one at (-250, -700), near the start, beside a gem on a ruin plinth. |
| Gate (`TrialDoor`) | (-750, 700, 280), 15 m wide | south of the start | Keep. Two tall crystal clusters flank it (the hub's main landmark); the Floating Isles spire far behind it. |
| Recruits (11 `BP_CombatCharacter_*`) | X -1470, Y -850..2450 | behind the Gate | Keep. A 4 m lane round each end of the Gate leads to them. |

## Ground, edge and paths

- **Plaza:** X -2100..1400, Y -1600..3000 (about 35 x 46 m). The `Floor` actor stays as the walkable collision (no nav mesh: nothing in the code moves by nav; walking is capsule on collision). It shrinks from 80 m to the plaza and takes a dark stone material.
- **Edge:** the plaza's rim is ringed with `Broken_Cliff_*` (Floating Isles) set into the edge and dropping below it, so the plaza reads as the top of a floating isle. An invisible blocking wall follows the rim so nobody walks off.
- **Paths (kept clear, at least 4 m wide):** start to the vendor arc (6 m), start to the Gate (8 m), round both Gate ends to the recruits, start to the dummy and the journal (5 m). Dressing with collision stays off these lanes.
- **Below and beyond:** `Large_Floating_Isle_A-D` and `Mid_Platform_*` at 30-90 m out, some below the rim, some level; `Small_Shard_*` and `Crystal_Chip_*` drifting between them. Far pieces have no collision.

## Landmarks

| Landmark | Asset | Where |
|---|---|---|
| Gate crystals (main landmark) | `/Game/StylizedCrystals` hexagon group, tall | either side of the Gate |
| Skyline spire | `Large_Fragment_Spire` | far behind the Gate, seen from the start |
| Stall crystals | one small crystal or gem per vendor | beside each stall, off the lane |
| Ruins wall | `/Game/Stylized_Landscape/meshes/ruins` | behind the vendor arc |

## Look and budget

- Colour: dark stone ground, cool violet-blue shadows (`VisualDirection.md:163`), crystals pale cyan and violet. The sky stays as it is until S-3.
- Budget (D-068): far isles and shards without collision. The Floating Isles meshes are heavy (e.g. `Small_Shard_E` about 600k triangles when built, editor log), so Nanite on for them. Isles textures (4096) get a max size of 2048 if the frame time needs it. One PIE walk at the end checks the frame time, the paths and every interact point.

## Order (one piece at a time, a screenshot each)

1. Plaza floor: shrink, stone material.
2. Rim: broken cliffs and the blocking wall.
3. Far isles and shards.
4. Gate crystals and the skyline spire.
5. Vendor arc, stall crystals, ruins wall.
6. Journal station, dummy ring.
7. PIE walk: paths, interact points, frame time.
