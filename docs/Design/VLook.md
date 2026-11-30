# V's look: the void body, the suit, the moving galaxy (plan)

**Job:** B-143, as amended by Crown on 2026-11-30. This is the plan only; nothing is built yet.
**Asked by:** the brain, for the first-playable slice.
**Sources:**
- `Design/Enemies.md` §1. V is 7 ft, wears a black suit, and has a faceless head and hands. **No gold tie or star** (Crown, 2026-11-30).
- `analysis/MobClothing.md` (B-144). It recommended "A now, then B", and B is the pack Crown has now bought.
- The editor worker's read-only export of the pack: notes folder, `businesssuit-export.md`, 2026-11-30.

## 1. What Crown asked (2026-11-30)

- **Galaxy pattern on:** the head, the hands, the shirt and the shoes.
- **Base:** a violet body.
- **The galaxy always moves.** It pans and swirls and is never still.
- **The suit is black.** It comes from the bought pack "3D Business Suit Full Body Metahuman, UE5 skeletons, rigged" (`/Game/BusinessSuit`).
- **No gold tie and no star.**
- **Smoke wisps:** the dark smoke rising off the body (B-143) stays.

## 2. What the pack contains (export facts)

- **The suit:** 475 assets in all, but only about 10 are the suit itself. The rest is a bundled MetaHuman kit (3 example humans, faces, grooms, rigs, a demo map), which V doesn't use.
- **The meshes:**
  - `Clothes/SKM_BusinessSuit` (16,168 verts, has a physics asset) and `SKM_ConvertedBusinessSuit` (15,934 verts) are **clothes only**: jacket, trousers, shirt and shoes in one section and **one slot**.
  - There is no head or body.
  - The hands are probably not included (the material has no skin parameters). The editor worker will confirm this with a capture.
- **The skeleton is the MetaHuman one (`metahuman_base_skel`, 342 bones on the suit), not the UE5 `SK_Mannequin`.**
  - The core bone names are the same (`root, pelvis, spine_01..05, neck_01/02, head, clavicle_l, upperarm_l…`).
  - The suit also has MetaHuman helper bones.
  - V today is `BP_Enemy_Generic` (parent `BP_EnemyBase`, C++ `ACombatCharacter`). It uses `SKM_Manny_Base` on a copy of `SK_Mannequin` (from the Big_Pack_Magic_VFX import).
- **The suit's material:**
  - `MI_BusinessSuit` → `MM_Clothes`. Its textures are `T_BusinessSuit_BC / _N / _ORM` and **`T_Shirt_Shoes_Suit_Mask`**, which separates the suit, shirt and shoes regions.
  - Its parameters are set per region: `Tint_Suit / _Shirt / _Shoes`, brightness, contrast, and so on.
  - `MM_Clothes` depends on `/Game/Fab/MaterialFunctions/QMF_*`, which is **outside the pack**.
- **Other ways to use the suit:** `CA_BusinessSuit` (Chaos Cloth), `OA_BusinessSuit` (Chaos Outfit) and a MetaHuman wardrobe item. The pack's demo doesn't use any of them.
- **How the demo attaches the suit:** **Leader Pose**. `BP_ExampleHuman_01`'s construction script calls `SetLeaderPoseComponent(Body)` on each child mesh. It uses no cloth and no mesh merge.

## 3. How the suit goes on V: Leader Pose, through the outfit system we already have

**The code already does this.**
- `UOutfitComponent::ApplyOutfit` (`Character/Outfit/OutfitComponent.cpp:84`; skeleton warning :119, Leader Pose :126, colour keys :134, material :136) sets a piece's mesh on its own skeletal mesh component, calls `SetLeaderPoseComponent(Body)`, and sets the piece's material.
- It also sets the piece's `ColourKeys` as vector parameters.
- It warns when the piece's skeleton isn't the body's.

**What V's suit becomes:** one `UOutfitPieceData` (`DA_Outfit_V_Suit`) in the **Jacket** slot. One mesh covers jacket, trousers, shirt and shoes, so the other slots stay empty.

**Why Leader Pose, and not cloth or a merged mesh:**
- Every mob is V (D-069), so up to six can be on screen at once.
- Leader Pose costs one extra skinned mesh with no simulation. Epic's modular-character guide gives it as the cheapest setup, and it is what the pack's own demo does.
- A Chaos Cloth or Outfit component on every mob would simulate per mob, which is the wrong cost for a crowd.
- Mesh merge only pays off for a single static combination, and would cost us the per-element colour.

**The skeleton mismatch: refit the suit onto Manny once, with a skin-weight transfer (S-5, from the editor worker's finding).**

**What the export shows** (notes folder, `businesssuit-export.md` §1 and §4):
- Every suit mesh is bound to `/MetaHumanCharacter/Female/Medium/NormalWeight/Body/metahuman_base_skel`. That is a **female, medium-height** MetaHuman skeleton.
- The suit was fitted to the pack's example female body.
- V is `SKM_Manny_Base` on a copy of `SK_Mannequin` (`BP_Enemy_Generic`'s `CharacterMesh0`).
- "They do not share a skeleton."

**Why not Leader Pose as it is:**
- Leader Pose copies Manny's bone poses onto the suit by bone name.
- The suit's vertices are skinned against the MetaHuman bind pose: different bone lengths, shoulder width and leg length from Manny's.
- So the jacket would shift and stretch off the body in every pose, not only in extreme ones.
- `UOutfitComponent` already warns about the mismatch (`OutfitComponent.cpp:119`).
- A quick look is still worth one capture, but it is not the plan.

**Why not a retarget:**
- An IK Retargeter moves **animations** between skeletons, not a mesh's skinning.
- Retargeting at runtime (a MetaHuman body driven from Manny per mob) is the most expensive option per mob.
- It also breaks D-114 (V stays on Manny / Quinn).

**Placeholder now: the un-refit suit, refit later by hand (brain, 2026-11-30).**
- `DA_Outfit_V_Suit` (`/Game/Data/Characters/Outfits`) uses the pack's `SKM_ConvertedBusinessSuit` and its `MI_BusinessSuit` as they are; `DA_Enemy_Generic` wears it in the Jacket slot. The pack is not committed, so the suit shows only on Crown's PC until V's own mesh and material replace it.
- PIE in a trial fight: Leader Pose follows Manny in idle, attack and hit poses with no visible stretching. Manny's knee and wrists poke through, and `[Outfit]` logs the expected `uses another skeleton` warning.
- unreal-mcp has no mesh fit or skin-weight tool, so the refit below waits for hands-on editor work.

**The chosen path (offline, once, refit later by hand):**
1. Duplicate `SKM_ConvertedBusinessSuit` (no physics asset, the same 15,934 vertices).
2. Fit its shape over `SKM_Manny_Base` in Manny's bind pose: scale to Manny's height, then the shoulders, sleeves and hems. Use the Skeletal Mesh Editor's sculpt/deform tools, or Blender round-trip if the fit needs more.
3. **Transfer Skin Weights** from `SKM_Manny_Base` onto the fitted suit (Skeletal Mesh Editor → Skin Weights → Transfer, or the Dataflow *Transfer Skin Weights* node), bound to V's `SK_Mannequin`.
4. Save it as `SKM_V_Suit` in V's folder.

**What the refit gives:**
- The suit is now a same-skeleton outfit piece, so the warning goes away and Leader Pose is exact.
- The 342-bone MetaHuman rig drops out.
- The MetaHuman plugins are needed only to open the source mesh, not at runtime.
- Quinn (the female body, D-114) gets her own transfer onto Quinn the same way, if a female V is wanted later.

**The body under the suit:** Manny is one mesh, so its torso and legs would poke through the jacket in motion.
- The body material therefore uses an **opacity mask** that keeps only the head, neck and hands (`T_V_BodyMask`, painted on Manny's UVs), as B-143 already asked.
- The pack's own `T_BodyMask` is for the MetaHuman body's UVs, not Manny's, so it can't be reused.

## 4. The material: one master, two instances, tint per element

**One master, `M_V_Void`.** Its galaxy lives in a material function `MF_V_Galaxy`, so the body and the suit use the same moving sky.

**The galaxy (`MF_V_Galaxy`)** is a window into space, not a print on the skin.
- **Screen-space UVs, offset by the object's position,** so the stars sit "behind" V wherever the mesh's UV seams are. This is the look of Fortnite's *Galaxy* outfit, among the best-known and best-received skins of its kind. It also hides Manny's UV seams on the hands and face.
- **Always moving:**
  - two star and nebula layers **panning** in different directions and at different speeds (parallax);
  - a slow **swirl** that rotates around V's centre;
  - a time-driven noise **distortion** so the nebula flows;
  - stars that **twinkle** (a sine of time, offset per star).
  - Nothing is ever still.
- **Colour:** a violet base (`BaseViolet`) and the nebula tint (`NebulaTint`, which is the element's colour, see below), both emissive. A **fresnel rim** (`RimColour`, `RimPower`) outlines the silhouette.
- **Textures:** procedural first (engine noise plus a Voronoi star field), so there is no new texture dependency. A bought galaxy or nebula texture can replace the noise later; check `/Game/FantasyVFXPack`, `/Game/FantasyRPGVFXPack` and `/Game/GemShader` before buying.
- **Named parameters:** `BaseViolet`, `NebulaTint`, `RimColour`, `RimPower`, `GalaxyScale`, `PanSpeedA`, `PanSpeedB`, `SwirlSpeed`, `FlowStrength`, `TwinkleRate`, `StarDensity`, `EmissiveStrength`.

**Instances:**

| Instance | On | What shows |
|---|---|---|
| `MI_V_Body` | V's body (Manny) | The galaxy on the head, neck and hands; `T_V_BodyMask` hides the rest |
| `MI_V_Suit` | The suit piece | A static switch `UseSuitMask` reads `T_Shirt_Shoes_Suit_Mask`. **Shirt and shoes:** the galaxy. **Suit (jacket, trousers):** black cloth from `T_BusinessSuit_BC / _N / _ORM`, darkened |
| `MI_V_Body_Light` | The players' default form (B-279b, "a lighter variant of V's void material") | `MI_V_Body` with a lighter `BaseViolet` |

**Element tint without 18 instances:** one runtime parameter, not one instance per element.
- The suit already gets it through the piece's `ColourKeys` → `NebulaTint` (`OutfitComponent.cpp:134` sets vector parameters).
- The body gets the same value through one dynamic material instance on spawn.
- This is the Monster Hunter subspecies / Expedition 33 Chromatic Nevron idea from `MobClothing.md`: one model, and the colour says the element.

**What we don't reuse:** `MM_Clothes` itself. It pulls `/Game/Fab/MaterialFunctions/QMF_*` from outside the pack. `M_V_Void` reads the suit's four textures directly, so there is no Fab dependency.

## 5. Smoke wisps

- **What:** a Niagara system `NS_V_Smoke`: dark smoke rising slowly from the shoulders and back, attached to `spine_03`, with the element tint as a user parameter.
- **Source:** check the VFX packs for a smoke emitter first.
- **Cost:** one system per V, a low spawn rate, and culling by distance. Six V on screen must stay inside D-068 (60 fps at 1080p).

## 6. Shipping note

The pack is git-ignored, like the other 2026-11-30 packs: it exists only on Crown's PC.
- **What ships:** only what V uses. Migrate the suit mesh (or `SKM_V_Suit`), its four textures and the mask into `/Game/Characters/V/` (or the folder named in `Conventions/ContentNaming.md`) and commit those originals.
- **What stays out:** the MetaHuman example humans, grooms and demo map. They are never referenced.
- **Licence:** Fab Standard, as checked in `MobClothing.md`.

## 7. Steps, and who does each

| # | Step | Who | Done when |
|---|---|---|---|
| 1 | Capture the suit on its own. Confirm whether the hands are included, and which channel of `T_Shirt_Shoes_Suit_Mask` is suit, shirt or shoes | Editor worker | Screenshots and the channel map are in the notes folder |
| 2 | Refit: `SKM_V_Suit` on `SK_Mannequin` (fit to Manny, then Transfer Skin Weights from `SKM_Manny_Base`; §3) | Editor worker | The suit follows Manny in idle, attack, hit and walk with no stretching; `[Outfit]` logs no skeleton warning |
| 3 | Crown looks at the refit suit on V | Crown | The fit is approved, or notes go back to step 2 |
| 4 | `MF_V_Galaxy`, `M_V_Void`, `MI_V_Body`, `MI_V_Suit`, `T_V_BodyMask` | Editor worker | V turns in the editor viewport with the galaxy moving; Crown approves the look (FeelGuide, one piece at a time) |
| 5 | `DA_Outfit_V_Suit` (Jacket slot, `SKM_V_Suit`, `MI_V_Suit`); set V's character data **Cosmetics > Outfit > Jacket** to it | Editor worker | Print Piece shows it; a V mob spawns in the suit (`docs/PIE/S-5.md`) |
| 6 | **Code, outfit: built (S-5).** `UCharacterData::Outfit` is worn at spawn (`CharacterDataComponent.cpp` BeginPlay → `UOutfitComponent::WearOutfit`). **Still to build:** the `NebulaTint` from the enemy's element on the body's and suit's dynamic material instances, once `M_V_Void` exists (step 4) | Code Writer | Spec `WoR.Character.Outfit` (done); PIE: V mobs in the suit, tinted per element |
| 7 | `NS_V_Smoke` attached on V | Editor worker | Smoke visible; frame budget kept |
| 8 | Frame check: six V on screen | Editor worker | Under the D-068 budget |

**Decided by the reference-backed default (non-lore, so approved unless Crown changes it):**
- the galaxy in screen space (Fortnite *Galaxy*);
- the element as a runtime tint and not 18 instances (Monster Hunter subspecies);
- Leader Pose and no cloth on mobs (Epic's modular-character guidance; the pack's own demo);
- the suit refit to Manny by a skin-weight transfer, not a retarget (S-5: the suit is on the female MetaHuman skeleton).

**Crown decides:**
- the look itself at step 4;
- the refit suit's fit at step 3.
