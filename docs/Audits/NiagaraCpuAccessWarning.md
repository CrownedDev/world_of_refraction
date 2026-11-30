# Niagara "does not allow CPU access" warning at fight start (B-663 note)

**Seen:** the 2026-11-30 assessment playthrough (`docs/PIE/qa/2026-11-30/assessment-playthrough.md:131`). Hundreds of
`LogNiagara` lines like "NiagaraStaticMeshDataInterface used by CPU emitter and does not allow CPU access" appear at
every fight start. They come from the SwordVFX `NS_*` effects on `SM_Katana` and from `FXS_Infusion_Fire_Weapon`.

**Cause (code and the B-626b QA notes):**
- The weapon infusion look and glow hand the weapon's static mesh component to the effect's mesh parameter
  (`UNiagaraFunctionLibrary::OverrideSystemUserVariableStaticMeshComponent`, `InfusionVFXComponent.cpp:575`, `:614`,
  `:660`).
- The SwordVFX effects sample that mesh in a **CPU** emitter. CPU sampling needs the mesh's **Allow CPU Access** on.
  Our imported weapon meshes have it off (B-626b found `Straight_Sword` off and the pack's `SM_Sword_Blade` on;
  `docs/PIE/qa/2026-11-25/B-626b/README.md`, the "Root cause" paragraph).
- The warning is not just noise. With no CPU access, each particle starts at the weapon's base instead of along the
  blade. That is the "below / to the side" look Crown saw in B-626b.

**B-663 does not change this.** Preloading loads the effects earlier, but it does not change how they sample the mesh.
No asset was changed.

**Fix options (an editor job; none done here):**

| Option | What | Cost | Recommendation |
|---|---|---|---|
| A | Turn on Allow CPU Access on every weapon mesh that carries an infusion effect (B-626b's QA used `*_CPU` copies, which worked) | A CPU copy of each weapon mesh in memory; weapon meshes are small | **Recommended**: one setting per mesh, proven in B-626b's test level |
| B | Switch the effects' mesh-sampling emitters to GPU simulation (GPU sampling needs no CPU access) | Edit copies of vendor effects; may change their look; GPU sim has its own limits (no CPU events) | Only for an effect that must stay on a mesh we can't change |
| C | Code: skip the mesh override when the mesh's CPU access is off (`UStaticMesh::bAllowCPUAccess`) | Silences the warning, but the effect still starts at the weapon base | No: it hides the problem |

**Next step:** an editor worker lists every weapon mesh that has an infusion effect (B-626b's "Later data steps" asks for
this list) and turns on Allow CPU Access on each. Then the warning count at fight start should be zero.
