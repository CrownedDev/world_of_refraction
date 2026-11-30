# Infusion System

## Overview

**Infusion** is the charge mechanic: holding an action before release powers it up
at one of two **charge levels** — L1 (casual, `LEVEL_1_CHARGE_TIME` 0.5s hold) or
L2 (all-in, `LEVEL_2_CHARGE_TIME` 1.5s) — in exchange for a cost. An infused action
carries an **element** (or stays elementless for Raw), pays a cost along one of three
axes, and applies a charge **effect**.

There are **four axes**:

- **Cost — EP** (energy reservoir): the action's base EP × the charge level (D-126, B-334: x1 at L0 / L1, x2 at L2; the stat surcharge below is retired, Q-334).
- **Cost — HP** (life reservoir): for HP-paying sources, an EP-derived bite out of health, at L2 only (D-126).
- **Cost — durability** (crystal reservoir): crystal-backed sources pay wear instead of EP. See `CrystalWear.md` / `DurabilityWear.md`.
- **Effect**: a per-mode, stat-scaled damage **and** status-buildup bonus.

The core principle is **"whose reservoir powers it"** — the chosen infusion *source*
decides which reservoir pays (the caster's EP/HP, or an equipped crystal's durability)
and which element/mode applies. The engine lives in `UActionExecutor`
(`UGameInstanceSubsystem`); pure cost math is in `UInfusionCostHelper`
(`UBlueprintFunctionLibrary`); tunables are in `InfusionConstants.h`.

## Source binding

The infusion source is `EInfusionSourceOption` — `None`, `Raw`, `Innate`, `ActiveRing`,
`PrimaryRing`, `WeaponCrystal`, `Evolution`.

**Spells are 1:1 origin-bound.** A spell's allowed source is fixed by where the spell
comes from. `UActionExecutor::GetAllowedInfusionSourcesForSpell(Actor, Spell)` is the
single source of truth: it resolves the spell's origin via
`ULoadoutComponent::ResolveSpellSource` (an `ESpellSource`) and maps it 1:1:

| Spell origin (`ESpellSource`) | Allowed infusion source |
|---|---|
| `Innate` | `Innate` |
| `RingCrystal` | `ActiveRing` (Resonator) / `PrimaryRing` (Generic/Caster) |
| `WeaponCrystal` | `WeaponCrystal` |
| `Evolution` | `Evolution` — **plus `Innate` if the caster is BD or Reality** (the exception) |
| `Item` / unresolvable | *(empty — not infusable)* |

**Abilities are NOT origin-bound** — the source is chosen, not fixed. The player cycles
it; the AI picks via heuristic (see *AI infusion*).

**Enforcement (6-5-f).** The binding is enforced in two places that share the one
`GetAllowedInfusionSourcesForSpell` definition, so the UI can never offer what the
validator would reject:
- `UActionExecutor::ValidateAction` (the `Spell` case) rejects an infused spell
  (`GetChargeLevel() > 0`, real `SelectedSource`) whose source is not in the allowed set.
- The command-menu source cache (`UCombatCommandMenuSubsystem`) restricts the
  Breakthrough cycle list to the binding. A plain Caster's evolution spell → `{Evolution}`
  (size 1 → cycle button auto-hides); a BD/Reality caster → `{Evolution, Innate}`.

## Generic Spell Resolution (the Generic-inherit feature)

A **Generic** spell (`USpellData::Element == ESpellElement::Generic`) is a *polymorphic
template* — a basic spell that adopts the element of the source it is slotted into. After
the `ESpellElement` rework, `Generic` means **"inherit the source element at cast"**;
`None` is the dedicated non-elemental sentinel (physical-ness lives on the separate
`EPhysicalDamageType` axis). A fixed-element spell keeps its authored element unchanged.

**`UActionExecutor::ResolveSpellCastElement(Caster, Spell)`** is the resolver:

1. **Non-Generic → passthrough.** `Element != Generic` (incl. `None`) returns the authored
   element verbatim.
2. **Broken Darkness → pool walk.** If the caster `IsBrokenDarkness()`, the element comes
   from the **pool the spell occupies**, NOT the caster's innate (Darkness): `InnateSpells`
   membership → `Darkness`; a `BDSpellPools[i]` membership → `Pool.Element`. (A dedicated
   walk, because `ResolveSpellSource` collapses every BD pool to `Innate` and loses the pool.)
3. **Otherwise → origin chain.** `GetAllowedInfusionSourcesForSpell` (above) → the first
   origin source → `GetElementForSourceOption` → that element. Innate→`InnateElement`,
   ring/weapon→crystal element, evolution→evolution element. A **Reality** source yields
   `Reality` (valid — Reality casts Generic spells; the resolver does not reject it).
4. **Unresolvable → `None` + warning.** No slottable origin, or the origin carries no element.

The source used is the spell's **origin** (where it is slotted, via `ResolveSpellSource`),
**not** a player infusion pick — so a slotted Generic spell resolves with no explicit
infusion selection.

**Wired at the cast boundary** (`UActionExecutor::ExecuteSpellAsync`): resolved **once**,
then fed to `AttackElement` (damage/resistance), the forbidden-cast self-damage, the defense
window, the deferred VFX colours (muzzle + Support/AOE/Instant, via a `PendingResolvedElement`
cache mirroring `bPendingSpellIsBrokenDarkness`), and the projectile tint (incl. burst
continuations, via a threaded param + `ActiveBurstElement`). A still-`Generic` result (the
`Generic`-innate misconfiguration edge) is converted to `None` + logged, so `Generic` never
reaches the damage/colour/resistance pipeline. There are **zero raw `Spell->Element` reads**
left in that pipeline.

**Slot validation — Generic is a wildcard.** `ElementHelpers::SpellElementMatchesHost(Spell,
Host)` is the one-place element-match rule: `true` for `Generic` (wildcard), any-source hosts
(`Reality`/`BrokenDarkness`), or an exact match. It backs the four host-element gates (ring /
weapon findings in `LoadoutComponent`, `FWeaponLoadoutEntry`/`FRingLoadoutEntry::IsValid`) and
the BD-pool authoring gates (`FCombatLoadout::ValidateBDSpellLoadout`). Separately,
`IsElementCastable` short-circuits `Generic` to always-castable (resolution is the real gate).
Concrete-element spells in a wrong host are still rejected.

**Naming.** `USpellData::GetDisplayName(ResolvedElement, bIsBrokenDarkness)` prefixes a Generic
spell with its resolved element: `"[Element] [Name]"` ("Fire Ball"); BD → `"Dark [Element]
[Name]"` except Darkness (`"Darkness [Name]"`, no doubling); Reality → `"Reality [Name]"`;
unresolvable/fixed-element → raw `Name`. Wired into the combat spell-menu button label + tint.

See `docs/Design/Completed/GenericSpellInherit.md` (full arc) and `docs/archive/Mechanics/GenericSpells.md`
(player-facing). Debug: `UGenericSpellResolveDebug`.

## Cost model

### EP (energy)

`UActionExecutor::ComputeInfusionCostMultiplier(Level, bIsSpell, Comp)`:

```
multiplier = ChargeMult(Level) × (1 + StatFraction(stat))
```

> **Superseded by B-334 (D-126, Q-334):** `multiplier = InfusionConstants::ChargeLevelCostMultiplier(Level)` (x1 at L0 / L1, x2 at L2). The x1.5 / x2.0 constants and getters are OBSOLETE (D-124 sweep); the stat surcharge no longer applies to cost (it still scales the charge damage / status bands). The HP backlash applies only at L2 (`LevelPaysHP`); the AI's lethal check drops L2 to L1 and stops there.

- **Charge multiplier** — L1 = ×1.5 (+50%), L2 = ×2.0 (+100%). Identical for spells
  (`SPELL_L1/L2_ENERGY_MULT`) and abilities (`L1/L2_ENERGY_MULT`); kept as separate named
  constants but equal in value. (rework 6-2-1)
- **Stat surcharge** (6-2-2) — `StatFraction(stat) = max(0, stat − 1)`, upside-only: a
  below-neutral stat never discounts the cost. Spell scales with `SpellDamage`, ability with
  `GetEffectiveRawDamage()`. Stacking the damage stat raises both the *effect* and the *cost*
  by the identical fraction — self-balancing. `StatFraction` is one shared helper used by both
  cost and effect, so they never drift.
- Final spent EP = `base EP × multiplier × Efficiency`. **Efficiency mitigates EP only.**

**Crystal-zero-EP (6-2-2).** Crystal-backed sources — `ActiveRing`, `PrimaryRing`,
`WeaponCrystal` — pay **0 EP**; they're powered by the crystal's reservoir and pay
**durability** wear instead (`CrystalWear.md`).

### HP (life)

`UInfusionCostHelper::CalculateHPCost(Actor, PreEffInfusedEP)` (6-2-3):

```
HP = round( (PreEffInfusedEP / MaxEP) × MaxHP × max(0, 1 − Resistance) )
```

- `PreEffInfusedEP` is the **pre-Efficiency** infused EP (`base EP × ComputeInfusionCostMultiplier`,
  *without* the Efficiency multiplier) — so **Efficiency mitigates EP, Resistance mitigates HP**
  (clean, non-overlapping channels).
- **Not floored — infusion can kill the caster.** The cost is deducted at
  `FinalizeAsyncAction`, *after* the infused effect resolves, so a lethal cost lands only once
  the action has fired. `WouldKill` compares the same unrounded basis against `CurrentHP`.

**Which sources pay HP:** `Raw` (always), `Innate` **on a spell**, and `Evolution`.
Innate **on an ability** pays no HP (6-2-4). Crystal sources pay durability, not HP.

### Per-source cost summary

| Source | EP | HP | Durability |
|---|---|---|---|
| `Raw` | yes | **yes** | — |
| `Innate` (ability) | yes | no (6-2-4) | — |
| `Innate` (spell) | yes | **yes** | — |
| `ActiveRing` / `PrimaryRing` / `WeaponCrystal` | **0** | no | **yes** |
| `Evolution` | yes | **yes** | yes (evolution crystal) |

## Effect model

The charge effect is a multiplier on both **damage** and **status buildup**, routed by an
**`EInfusionMode`** declared on the equipment/character that owns the source:
`Physical`, `Status`, or `Balanced` (the default on all weapon/ring/evolution/character data).

Two value bands, each L1/L2 (multiplier form, `InfusionConstants.h`):

| Band | L1 | L2 |
|---|---|---|
| **Focus** (`CHARGE_FOCUS_*`) | 1.15 | 1.30 |
| **Off-focus** (`CHARGE_OFFFOCUS_*`) | 1.10 | 1.20 |
| **Balanced** (`CHARGE_BALANCED_*`) | 1.125 | 1.25 |

The mode routes which band goes to which channel:

| Mode | Damage | Status |
|---|---|---|
| `Physical` | Focus | Off-focus |
| `Status` | Off-focus | Focus |
| `Balanced` | Balanced | Balanced |

Both channels scale at **both** levels — L1 now grants a damage bonus too (progressive),
replacing the old exclusive "L1 = status only / L2 = damage only" model.

Each band is then **stat-scaled** by the same `(1 + StatFraction(stat))` surcharge as the
cost: damage uses `SpellDamage` (spell) / `GetEffectiveRawDamage()` (ability), status uses
`GetEffectiveStatusMultiplier()`.

Functions (`UActionExecutor`, all pure const):
- `GetChargeDamageMultiplier(Level, Mode, bIsSpell, Comp)` — L0 (or null `Comp`) → 1.0.
- `GetChargeStatusMultiplier(Level, Mode, Comp)` — L0 (or null `Comp`) → 1.0.
- `ResolveInfusionMode(Source, Actor)` — which equipment's `InfusionMode` applies:
  `Raw`/`WeaponCrystal` → weapon, `Innate` → character data, `ActiveRing`/`PrimaryRing` → ring,
  `Evolution` → primary-slot evolution. Null-safe → `Balanced`.

(rework 6-3 / 6-4)

## AI infusion

`UAIDecisionManager` (Medium+ difficulty; **Easy never infuses**):

- **Source selection (6-5-b).** Spells consume `GetAllowedInfusionSourcesForSpell` via
  `DecideSpellInfusionSource` (first allowed, Evolution preferred for the BD/Reality two-source
  case; empty → don't infuse). Abilities use `DecideAbilityInfusionSource` — Caster → `Innate`,
  Resonator → `ActiveRing`, else first available crystal source, else `Raw`.
- **HP-affordability guard (6-5-b).** `ClampInfusionLevelForHP` gates HP-paying sources
  (`Raw` / `Innate`-on-spell / `Evolution`) through `WouldKill` on the exact pre-Efficiency
  infused EP, dropping L2 → L1 → L0 until survivable — the AI prefers a weaker infusion over
  self-death. Crystal sources skip the guard.
- **Prediction parity (6-5-d).** The AI's damage/status estimates call the same charge getters
  the executor uses (mode-aware, stat-scaled), so its scoring matches what execution applies.
  The source is a pure function of (attacker, skill), so the deciders resolve it and thread it
  into the estimators — no candidate reordering.

See `AISystem.md`.

## Debug

- `GetInfusionModeString(EInfusionMode)` — inline string for an infusion mode (`EInfusionMode.h`).
- `GetBreakabilityString(EBreakability)` — crystal breakability inspection (`EBreakability.h`).
- Charge multipliers/HP cost are pure const queries (`GetChargeDamageMultiplier`,
  `GetChargeStatusMultiplier`, `ComputeInfusionCostMultiplier`, `UInfusionCostHelper::CalculateHPCost`
  / `WouldKill`) — callable for inspection without launching the action.

## Known Limitations / TODOs

1. **AI scores flat at L0.** The AI ranks skills uninfused, then picks a source + charge level
   for the winner — it does not model (source × level) as distinct candidates. Full per-mode AI
   fidelity (comparing "raw L2" vs "ring L1") is a deferred, deeper change.
2. **SHIPPED — BD representation refactor + enum-value deletion.** Broken Darkness is now a
   `bool` toggle (`bBrokenDarknessInnate`) with `InnateElement = Darkness` — the former
   `ESpellElement::BrokenDarkness` enum value has been **deleted** (`feature/bd-value-deletion`,
   PIE-verified). The `ULoadoutComponent` BD-pool loop now bounds on the `None` sentinel
   (`i < (uint8)None`); the dead `PostLoad` migration was removed and the single BD asset
   re-saved. See `docs/Architecture/BrokenDarkness.md`.
3. **Spells stack (B-435b, in dev).** An infused spell (L1 / L2, Q-435b) stacks on its cast element (a non-elemental spell never) (`ResolveSpellCastElement`), its origin first; a BD / Reality caster may pick Innate on any origin (their own element: the stack keys on it and the hit casts it). Each source prices the spell as cast from it (`CalculateSpellSourceEnergyCost`: ring / weapon crystal free, Innate / Evolution pay EP). A deferred fire still re-resolves at fire time.
4. **A Broken Darkness evolution that joins another source's stack** (pays no EP) takes no durability wear: `ProcessPostCastEvolutionWear` runs only when the spell's own source is the evolution (review 2026-11-14). Same for B-435's ability stacks.

## Cross-links

- `AISystem.md` — AI source selection, the HP-affordability guard, prediction parity.
- `CrystalWear.md` / `DurabilityWear.md` — the durability cost axis (wear formula, breakability).
- `CombatOrchestrator.md` — infusion HP cost is lethal and paid at finalize.
- `SkillEffectSystem.md` — source-driven element resolution and infusion DOT factories.

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-11-29 | B-638 (D-279, Q-638): a look asset names its `Place` (None = every place; `CoversPlace`, `GetPlace` returns an empty place elsewhere); the pool keeps picks per place (`FPoolLookPicks` Weapon / Hand / Body; `PickInfusionLook` and `GetPickedInfusionLook` take the place); `ResolveLookPlace` reads the place's pick; the save writes each pick's place and an old pick fills all three | `feature/B-638-cosmetics-per-place` |
| 2026-11-29 | B-626c (Q-626c): `UInfusionLookData` (one asset per look: weapon, body and hand places, Level 2 size and speed, palette colours, a `TintParameter` per look), `InfusionEffectPalette`, the defaults on `UImpactVisualDefaults::DefaultInfusionLooks`, party-owned looks and per-character picks on `UPoolSubsystem` (saved in `FSavedPool`), `UInfusionVFXComponent` plays the pick or the default (`ResolveLookPlace`, `SpawnPlace`, `ApplyPlace` per level); debug `wor.Debug.InfusionLooks`, `wor.Debug.GiveInfusionLook`, `wor.Debug.GiveAllInfusionLooks` | `feature/B-626c-infusion-looks` |
| 2026-11-15 | B-503r (Q-503r): `ResolveInfusionSource` takes the mode from what sits in the socket: an evolution in the weapon's or adapter's socket gives its own `InfusionMode`, a crystal keeps the holder's; Raw keeps the weapon's. Spec case in `WoR.Infusion.SourceResolver` | `feature/B-503pqr-active-entry-alignment` |
| 2026-06-18 | Initial documentation of the infusion-charge rework (6-1..6-5): source binding (`GetAllowedInfusionSourcesForSpell`, 1:1 spell origin + BD/Reality evolution exception, enforced in ValidateAction + UI); cost model (EP ×1.5/×2.0 + upside-only stat surcharge, crystal-zero-EP, EP-derived lethal HP with Resistance mitigation, innate-ability-free); effect model (`EInfusionMode` per-mode stat-scaled damage+status bands, progressive L1); AI infusion (source selection, HP-affordability guard, prediction parity). | feature/realtime-defense |
| 2026-06-21 | New *Generic Spell Resolution* section — `ResolveSpellCastElement` (Generic → source/pool element: passthrough / BD-pool walk / origin chain / unresolvable→None), cast-boundary wiring (resolve-once + `PendingResolvedElement` cache + projectile thread-through + still-Generic→None safety net), `SpellElementMatchesHost` wildcard gates + `IsElementCastable` Generic short-circuit, and `GetDisplayName` naming. `Generic` now means "inherit at cast"; `None` is the non-elemental sentinel (two-axis with `EPhysicalDamageType`). Reality casts Generic spells ("Reality Ball" — not rejected). | feature/generic-spell-inherit |
| 2026-10-26 | B-147 (D-035 / D-041): infusion cost comments fixed (spell and ability charge L1 x1.5 / L2 x2.0; an infused ability also pays `INFUSION_ENERGY_MULTIPLIER`); `ValidateAction`'s empty requirement checks and commented-out refusal removed (requirements scale, never refuse). No behaviour change. | fix/B-147-rulings-in-code |
| 2026-10-26 | B-113 (Q-113): the status charge band's Status Multiplier surcharge plus `AddStatusBuildup`'s own Status Multiplier is kept as designed (like damage; cost carries the surcharge once); spec `WoR.Status.InfusedBuildup` pins each layer; `GetChargeStatusMultiplier` header notes it. No game change. | fix/B-113-status-mult-once |
| 2026-10-27 | B-136: `WoR.Infusion.Cost` pins today's costs (ability 225 / 300 EP and spell 150 / 200 EP for a 100-EP action; +20% stat gives 270 / 180; HP 200 less 25% Resistance is 150). Two stale `ActionExecutor.h` comments fixed (spell 1.3/1.6, ability L1 1.0/L2 1.5). Found: a chosen ability source at L0 pays x1.5. | chore/B-136-infusion-cost-spec |
| 2026-10-27 | B-139: `UInfusionVFXComponent`'s empty `TickComponent` override removed (it only called Super; the component never ticks). No behaviour change. | refactor/B-139-anim-instance-cleanup |
| 2026-10-27 | B-080 (D-007, Q-080): an infused ability's element is the selected source's (`GetElementForSourceOption` in `PreviewActionDamage`), not the user's innate; unbound (Generic) becomes None with a warning; `ExecuteSkillAsync`'s buildup element is the same value. `UDamageCalculator::CalculateAttackDamage` (Blueprint-only) still uses innate (TODO). | fix/B-080-skill-damage-type |
| 2026-10-27 | B-034: the pending infusion level lives on `UCombatCommandMenuSubsystem` (`PendingInfusionLevel`, `SetPendingInfusionLevel`: 0 when locked, clamped to `InfusionConstants::MAX_INFUSION_LEVEL`) and is mirrored to `UInfusionVFXComponent::SetInfusionLevel`; the VFX is display only. `UInfusionChargeManager` marked OBSOLETE (deletion B-034b, after an editor Blueprint-reference check). TODO: the VFX `% 3` / `2` literals go with B-034b. | refactor/B-034-infusion-level-on-pending-action |
| 2026-11-03 | B-307 (D-110 step 7, SimplifyAudit S4, CL-24): `UActionExecutor::ResolveInfusionSource` returns `FInfusionSourceView` (attachment, element, mode, usable); `GetElementForSourceOption`, `ResolveInfusionAttachment`, `ResolveInfusionMode` and the adapter / weapon availability read it. ActiveRing and PrimaryRing both mean the adapter in use. A missing or broken crystal or evolution pushes no element on every path (so a Caster's broken Reality weapon crystal no longer unlocks any-element casting, a broken weapon crystal's Generic-inherit spell resolves to None, and the infusion tint goes neutral). Also: a non-Resonator's ActiveRing reads its adapter; the evolution attachment needs `IsEvolved()`; a ring entry with no asset gives no attachment. Q-307: a broken evolution is still offered (default). Spec `WoR.Infusion.SourceResolver`. Supersedes B-270. | refactor/B-307-infusion-resolver-v2 |
| 2026-11-03 | B-334 (D-126, Q-334): the source choice stays; infusion EP = the base × the charge level (`ChargeLevelCostMultiplier`: x1 / x1 / x2), the stat surcharge on cost retires; the HP cost (Raw, Innate spell, Evolution) only at L2 (`LevelPaysHP`); the AI's lethal drop stops at L1; the x1.5 / x2.0 constants, `GetSpellInfusionCostMultiplier` and `GetAbilityChargeCostMultiplier` flagged OBSOLETE. Spec `WoR.Infusion.Cost` updated. UNBUILT (cloud). | feature/B-334-infusion-costs |
| 2026-11-14 | B-435 (D-174, ED-51, Q-435): same-element stacking for abilities and attacks. `GetSameElementInfusionSources` (the picked source, then every available source of the same element; Generic counts as the innate element; broken or Raw never stacks; resolved once at commit and kept on `FActionExecutionContext::InfusionStack` so the commit's own wear can't shrink it); `GetSameElementSourceCount` (BlueprintPure, for the HUD's ×N), `CountHPPayingInfusionSources`, `GetSameElementStackString`. Buildup × `InfusionConstants::SameElementBuildupMultiplier` (+25% per extra source, cap +50%, `TODO: tune`). Costs: a stacked Innate / Evolution adds its own EP in `CalculateActionEnergyCost`; `ApplyCommitCosts` runs `ApplySourceCommitCost` per source and sums the L2 HP; the Evolution commit cost now reads the character seat (it read the weapon's attachment, so a seated evolution paid no L2 HP and, on abilities, no wear: both now apply). Known limit: a deferred fire re-resolves the stack at fire time. AI lethal check counts every HP-paying source. Spec `WoR.Infusion.SameElementStack`. Written by the cloud; built and tested on the desktop 2026-11-14, merged into dev. | feature/B-435-same-element-stacking |
| 2026-11-14 | Q-435 changed by Crown to B: spells stack under D-174 too (origin element; Reality / Broken Darkness pick their own or the source element). Not built: B-435b (Known Limitations 3). Docs only. | docs/spell-stacking |
| 2026-11-14 | B-435b built and tested on the desktop (merged up to dev first; build OK, full suite 2030 passed, validation 0 new). Reviewer (Sonnet): one fix. The AI's affordability check (`CanAffordSkill`) priced an infused spell with no source, so the stack's EP was missed and a ring spell with a same-element innate looked free; it now passes the source the AI will pick (spec case in `WoR.Infusion.SameElementStack`). A BD evolution joining a stack takes no wear (Known Limitations 4). | `feature/B-435b-spell-stacking` |
| 2026-11-13 | B-435b (Q-435 B, ED-51): spells stack. `ResolveSameElementInfusionSources` takes infused spells (Q-435b) (origin first, or a BD / Reality Innate pick); spell EP is the sum over the stack (`CalculateSpellSourceEnergyCost`); the spell status multiplier × `SameElementBuildupMultiplier`; `GetAllowedInfusionSourcesForSpell` adds Innate for a BD / Reality caster on any origin (was evolution only); such a pick casts their own element. Spec cases in `WoR.Infusion.SameElementStack`. Unbuilt (cloud). | feature/B-435b-spell-stacking-cloud |
| 2026-11-23 | B-592b (D-268): `UActionExecutor::PreviewActionCost` (`FInfusionCostPreview`: EP, the L2 HP backlash summed over the picked and stacked sources, bWouldKill) prices an action with no side effects. The commit and the preview share `ComputePreEffInfusedEP` (the HP basis, moved out of `ApplyCommitCosts`) and `ComputeSourceHPCost` (Raw always, Innate on a spell, Evolution with a seated item, L2 only); `ApplySourceCommitCost` keeps the wear and lost its `bLevelPaysHP` parameter. Spec: the preview equals the commit at L0 / L1 / L2 and stacked, and changes nothing (`WoR.Infusion.SameElementStack`). | feature/B-592b-hp-cost-preview |
| 2026-11-24 | Weapon glow (Crown): an attack's or weapon skill's infusion (`UInfusionVFXComponent::SetWeaponInfusion`, set by the picker for every non-spell category and by the executor from `EActionType::Ability`) attaches to the weapon in hand's own mesh (`UWeaponMeshComponent::GetWeaponVFXMesh`: main hand static or skeletal, else the off hand), whatever the display's `DisplayLocation` says; `WeaponMesh` (static or skeletal) and `ElementColor` are passed as before. `OnWeaponMeshRebuilt` re-spawns it on a swap, keeping the level's scale. No weapon mesh shown: the display's place. Spells, body and aura unchanged. `GetActiveElement()` added. Default glows: a display without a `VFXSystem` (or no display) plays the element's row of `ElementInfusionGlowVFX` on `UImpactVisualDefaults` (no display: on the weapon); the display's own system still wins. | `feature/weapon-glow-trail` |
| 2026-11-24 | Glow levels and physical glows (Crown): `UImpactVisualDefaults` gains `PhysicalInfusionGlowVFX` (a source dealing None) and `RawInfusionGlowVFX`, and `IceInfusionGlowVFX` (a Water infusion whose hit deals Ice, D-271; `GetInfusionGlowVFX(Element, bRaw, bIce)`; `UInfusionVFXComponent::SetDealsIce`, set per action by the executor from the skill's dealt type, cleared by the picker; tint `ElementColors::Ice`), and `InfusionLevelVisuals` (`FInfusionLevelVisual`: Intensity, Size; level 1 first, past the end uses the last row; `ForInfusionLevel` falls back to the class defaults). `UInfusionVFXComponent::ApplyLevelToVFX` runs on every spawn and level change: int user param `InfusionLevel`, `Scale_All` = Size, `ElementColor` brightened by Intensity (replaces the hard-coded L1/L2 scale multipliers). Spec: `WoR.Presentation.WeaponTrail`. | feature/weapon-glow-trail |
| 2026-11-24 | B-594 (D-271): the HP backlash is x `InfusionConstants::HP_BACKLASH_MULTIPLIER` (0.15 placeholder, TODO Crown tune) and cut by Efficiency, clamped to [0, `EFFICIENCY_MAX`] (50%) even with gear, before Resistance: `UInfusionCostHelper::ScaleHPBacklash`, shared by `CalculateHPCost` and `WouldKill`, so the commit, `PreviewActionCost` (the HP ghost), the kill check and the AI follow. EP keeps its 90% gear ceiling. Spec: `WoR.Infusion.Cost`. | fix/B-594-hp-backlash |
| 2026-11-24 | B-593 (D-271): Ice infusion. `UInfusionVFXComponent::CacheAvailableSources` follows each Water source with a twin entry flagged Ice (`CachedSourceIsIce`, parallel to `CachedSources`; `IsSourceIce`, `HasIceEntry`; `RestrictCachedSources` keeps them in step), so the AI and validation, which read `GetAvailableInfusionSources`, are unchanged. The pick rides `FAction::bIceInfusion` (and `FCombatPickRequest`). `UActionExecutor::IsIceInfusion` (Ice pick, level 1+, the hit resolving to Water) and `GetActionDealtTypeOverride` (also a Deals Ice spell) give the Ice hit kind to the damage preview, the defense windows and the AI estimate; `GetIceInfusionCostMultiplier` (x `ICE_INFUSION_COST_MULTIPLIER` 1.25 placeholder, x1 on a Deals Ice spell) scales spell EP, ability EP and the HP basis, read on `GetActionHitElement` so cost and hit agree. The glow uses `SetDealsIce`. A spell may pick Water or Ice from its own source. Spec: `WoR.Infusion.Ice`. | feature/B-593-ice-infusion |
| 2026-11-24 | B-593b (D-271): `GetIceInfusionCostMultiplier` is x1 on a spell with `BaseDamage` 0 and no authored status buildup (`SupportSkillRules::GetAuthoredStatusBuildup`), and now also feeds crystal wear (see CrystalWear). `UInfusionVFXComponent::DropIceEntries` removes the Ice twins; the command menu calls it for a Deals Ice spell. `UAIDecisionManager::ClampInfusionLevelForHP` multiplies its HP basis by the Ice factor. Spec: `WoR.Infusion.Ice`. | fix/B-593b-ice-gaps |
| 2026-11-25 | B-622 (D-275, Crown "Yes, tint only"): a weapon buff or debuff's look takes the kept infusion's colour. On submit, `UCombatCommandMenuSubsystem::WithStickyInfusionLook` puts the fighter's sticky source on the action at level 0, never in cost previews. `ExecuteActionAsync` strips it (B-620) and records its element in `FActionResult::LookElement`. The runner's element tint (CoreColor, EdgeColor, `User.Color_`, sent to clients) uses `EffectTint::ChooseTintElement`. No EP, and AttackElement is unchanged. Known: a deferred (armed) weapon buff loses the look, and an Ice pick tints as Water. Specs `WoR.Presentation.WeaponBuffTint` and `WoR.UI.CommandMenu.Keys` | `feature/B-622-weapon-buff-infusion-tint` |
| 2026-11-25 | B-624 (D-276, Q-624): a ritual keeps the infusion it was armed with. `UActionExecutor::TryArmDeferredActivation` sets the arm context's (and the arm result's) `AttackElement` from `PreviewActionDamage`, so the arming cast's tinted VFX takes the locked infusion (a spell ritual, its own element). The fire already resubmitted the frozen armed action, cost-free (`bIsDeferredFire`), so the infusion stays even if it was turned off in between; all EP is paid at the arm. Spec `WoR.Combat.RitualInfusion`. | feature/B-624-sword-ritual-infusion |
| 2026-11-25 | B-622b (D-275, Crown "wait rally doesnt get a tint as buffs cannot be infused"): reverses B-622. A weapon buff or debuff is always untinted: `FActionResult::LookElement`, `EffectTint::ChooseTintElement` and `UCombatCommandMenuSubsystem::WithStickyInfusionLook` are removed; a tinted VFX entry takes the action's own `AttackElement`. The ritual arming tint (B-624) is unchanged. | fix/B-622b-untint-weapon-buffs |
| 2026-11-25 | B-636 (Q-636): `ElementColors` to Crown's hues: Earth #FFCC00 yellow and Lightning #D0782E orange (were swapped), Wind jade #00A86B (was teal); `ElementPaletteSpec` pins each hue band | `feature/B-636-element-colours` |
| 2026-11-25 | B-626 (D-277, Q-626): the infusion look depends on its source. `InfusionLook.h`: `EInfusionLookKind` (Weapon, Ring, Aura), `KindForSource` (WeaponCrystal weapon glow; ActiveRing / PrimaryRing ring flame; Innate, Evolution, Raw aura), `RingFingerIndex` (adapters in `FCombatLoadout::Slots` order), `KindsForStack`, `CanWear` (a later picker keeps a look to its kind, B-626b). `UImpactVisualDefaults` gains `RingFlameLooks` / `BodyAuraLooks` (`FInfusionLookSet`: per element plus a default) and `RingFingerSockets` (right hand). `UInfusionVFXComponent::ActivateInfusion` spawns the picked source's kind (the old glow while the kind has no art) and each other stacked kind (`StackLookComponents`); a WeaponCrystal glow always rides the weapon; level, ElementColor and User.Color_ reach every look. Spec `WoR.Presentation.InfusionLook`. | feature/B-626-infusion-looks-by-source |
| 2026-11-30 | B-654: `UImpactVisualDefaults::DefaultRawInfusionLook` (soft); `GetDefaultInfusionLook(Element, bIce, bRaw)` returns it for Raw; `UInfusionVFXComponent::ResolveLookPlace` takes `bRaw`, and the two Raw skips of the look data (the weapon check and `SpawnLook`) are gone, so Raw plays its look, else what it played before (the body aura default, then `RawInfusionGlowVFX`). `GetDefaultsString` and `wor.Debug.InfusionLooks` list it. | `feature/B-654-raw-infusion-look` |
