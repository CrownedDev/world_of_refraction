# Broken Darkness System

## Overview

Broken Darkness (BD) is a Caster variant: a character who has "broken" under the strain of
casting beyond their stat requirements. A BD no longer regenerates normal energy — they
fuel spells by absorbing elemental energy from attacks they parry or block, build
absorption stacks that scale status effects, can overload when energy exceeds capacity,
and cast with a darkness-tinted visual treatment. The system is implemented around one
runtime component, `UBrokenDarknessManager`, plus a state flag on `UCharacterDataComponent`.

> This document reflects the BD system after **Session 5** (`feature/bd-ai-awareness`).
> Sessions 1–2 wired BD energy and the Caster element gate into action validation;
> Session 3 added the BD spell-pool loadout; Session 4 made AI BD-aware; Session 5
> unified BD absorption energy onto `UCharacterDataComponent::CurrentEP` — see
> *Energy Model*.

## Two Paths to Broken Darkness

A character is behaviourally BD via one of two routes. **Both now produce the same asset
shape — `InnateElement == Darkness` — and differ only in whether the born-BD marker
`bBrokenDarknessInnate` is set** (the representation collapse, `feature/bd-representation-refactor`).

- **Character-created ("born") BD** — the `UCharacterData` asset has `InnateElement ==
  ESpellElement::Darkness` **and** the `bBrokenDarknessInnate` toggle set (`CharacterData.h:136`).
  The toggle is the born-BD *seed*: `UCharacterDataComponent` reads it on init and auto-flips
  `bIsBrokenDarkness` + zeroes `CurrentEP` to put the character in BD runtime state without a
  transform event. `UBrokenDarknessManager::InitializeBornBrokenDarkness()` then mirrors the
  runtime flag onto `bIsFlipped` so the manager's methods don't short-circuit. That mirror is
  **called from the `CharacterDataComponent::BeginPlay` cascade**, immediately after the flag
  is seeded — not from the manager's own `BeginPlay`, which would depend on component
  `BeginPlay` order (natives run before SCS components; both are now native). It guards on
  `!bIsFlipped`, so it is idempotent and mutually exclusive with `TriggerTransformation`.
  See `docs/Architecture/CombatCharacter.md`.
- **Runtime-transformed** — a non-BD Darkness caster accrues 100% strain mid-combat (the
  deterministic trigger that replaced the break roll — see *Strain System*); `AddStrain` →
  `TriggerTransformation` sets `bIsFlipped` and calls
  `ServerSetBrokenDarkness(true)` (`BrokenDarknessManager.cpp:216-230`). The `UCharacterData`
  asset is **not** mutated — `InnateElement` stays `Darkness`. After the collapse this path is
  **identical in asset shape** to a re-saved born-BD; the only difference is `bBrokenDarknessInnate`
  (false for a transformed Darkness caster, true for a born BD).

⚠️ **Migration.** Legacy assets authored as `InnateElement == BrokenDarkness` are
PostLoad-migrated to `InnateElement = Darkness` + `bBrokenDarknessInnate = true`
(`CharacterData.cpp:47-63`). PostLoad does **not** dirty the package, so the migration is
transient until each asset is re-saved in-editor — the BD assets were re-saved during this arc,
which bakes it (and unblocks the Phase-2 enum deletion; see *Known Gaps*).

`UCharacterDataComponent::IsBrokenDarkness()` now returns `bIsBrokenDarkness` **only** — the
former `InnateElement == BrokenDarkness` fallback was dropped (`CharacterDataComponent.cpp:342-349`).
⚠️ The fallback had to go so a reverted born-BD (arc 2) reads `false`: the runtime flag is the
sole authority for "is currently BD", and born-nature is queried separately via
`UCharacterData::bBrokenDarknessInnate`. All BD-aware code calls `IsBrokenDarkness()` rather
than reading either field directly.

## State Model

| State | Type / location | Represents | Written by | Read by |
|---|---|---|---|---|
| `bIsBrokenDarkness` | `bool`, `UCharacterDataComponent` (`.h:117-133`), `SaveGame` + `Replicated` | Runtime "is currently BD" flag — the **sole authority** | `CharacterDataComponent.cpp:71` (born seed), `ServerSetBrokenDarkness` (`.cpp:366-378`) | `IsBrokenDarkness()` only — never read directly (EP gates excepted) |
| `bIsFlipped` | `bool`, `UBrokenDarknessManager` (`.h:352`) | Manager's mirror of "is currently BD"; gates every absorption/overload method. **Renamed from `bIsTransformed`**; the accessor `IsTransformed()` is kept for BP/API stability (`.h:55`) | `BeginPlay` (`.cpp:120`), `TriggerTransformation` (`.cpp:230`) | `IsTransformed()`, internal guards |
| `bBrokenDarknessInnate` | `bool`, `UCharacterData` asset (`.h:136`) | **Born-BD marker** — design-time "this character is BD from creation". The init seed for `bIsBrokenDarkness` | Asset author (or PostLoad migration) | `CharacterDataComponent` init auto-flip, `ClassInnateResistanceTable::ResolveRow` design-time resistance, debug |
| `InnateElement` | `ESpellElement`, `UCharacterData` asset | Immutable innate element — now always `Darkness` for a BD. `BrokenDarkness` is **no longer a valid innate value** (enum value Hidden, Phase-2-deletion-pending); the born-BD marker is `bBrokenDarknessInnate`, not this field | Asset author | break-roll Darkness gate, `GetDisplayElement()`, visuals |
| `AbsorbedElements` | `TArray<ESpellElement>`, `UBrokenDarknessManager` | Recency-ordered absorbed history; `Last()` is the **active pool**. Seeded to `{Darkness}` on transform | `RecordAbsorbedElement`, `SeedBaseElement` (transform seed) | **`GetActivePool()`** (= `Last()`, `Darkness` when empty) — the single source of truth | `HasAbsorbedElement` |
| ~~`LastAbsorbedElement` / `GetHybridElement()`~~ | — | **RETIRED this arc** — all readers route through `GetActivePool()` instead. A fresh BD reports `Darkness` (seeded), not the old Generic-as-empty | — | — |

`bIsBrokenDarkness` is `SaveGame`-tagged for future persistence but session-only today —
no save system exists (`CharacterDataComponent.h:72-73`).

## Strain System (deterministic — supersedes the break roll)

Transformation into BD is now **deterministic strain accrual**, not a random roll. Each
overreaching cast adds flat **strain points** to a hidden `AccruedStrain` (raw float on
`UBrokenDarknessManager`); when it reaches the character's **`GetBreakThreshold()`**
(= `MaxEP × STRAIN_THRESHOLD_PER_EP`, a bigger pool = a longer fuse) the character breaks via
`TriggerTransformation` (the same outcome the old roll produced). Modelled on durability
wear — accrue-until-break, applied to the caster instead of a crystal.

`UActionExecutor::CheckBrokenDarknessBreak` is still the single entry point (called from
`ExecuteAction` + `ExecuteActionAsync`). It now computes the cast's requirement **deficit**
and calls `UBrokenDarknessManager::AddStrain(int32 Deficit, const FString& Reason)` instead
of `RollForBreak`.

**Eligibility gates** (unchanged): actor has a `UBrokenDarknessManager`; `!IsTransformed()`
(already-BD never re-accrues — also what excludes a born-BD, whose cascade-time auto-flip
leaves it flipped); `CharData` valid with `InnateElement == Darkness`.

**Formula** — `AddStrain` → the shared `ComputeStrainForDeficit` (the single live/projection
source, so the `wor.BrokenDarkness.ShowStrain` readout can't drift from accrual). Strain is **flat
points**; **MaxEP scales the break threshold, not the per-cast amount**:

```
StrainPerCast  = TotalDeficit × STRAIN_PER_DEFICIT_POINT(3.2)          // FLAT points — no ÷MaxEP
               × clamp(1 + SpellDamageFrac, _,            STRAIN_POWER_FACTOR_MAX 3.0)   // power raises
               × clamp(1 − DefenceFrac,     STRAIN_CONTROL_FACTOR_MIN 0.333, _)          // control lowers
BreakThreshold = MaxEP × STRAIN_THRESHOLD_PER_EP(2.0)                  // bigger pool = longer fuse
AccruedStrain += StrainPerCast        // break when AccruedStrain ≥ BreakThreshold
```

- **Min-floor** — a real deficit always accrues at least the **unmodulated** single-deficit-point
  strain (`STRAIN_PER_DEFICIT_POINT` = 3.2), so control-stacking can't grind it below the raw
  1-point value.
- **Qualified, uninfused cast** (deficit 0) accrues **nothing** — `AddStrain` early-returns.
- **Invalid pool** (`MaxEP ≤ 0` → threshold 0) is guarded so strain can't "break" instantly.

**Per-source deficit** (`CheckBrokenDarknessBreak`):

- **Spell** — `Action.SpellData->Requirements.GetTotalDeficit(CharData)` (the spell's own
  requirement shortfall), **plus an additive infusion bonus**: **L1 +2, L2 +4**
  deficit-equivalent (`STRAIN_INFUSION_DEFICIT_L1/L2`). So infusing strains **even a fully
  qualified caster** (deficit 0 → 2/4). Eligibility unchanged (over-requirement OR infused).
- **Ability** — deficit from the **ACTIVE WEAPON's** requirements
  (`GetActiveWeapon(Actor)->Requirements.GetTotalDeficit(CharData)`) — the *channel* the
  ability flows through, **not** the ability asset's own requirements. **No infusion bonus.
  Unarmed = no-op.** Eligibility unchanged (infused + the source resolves to innate Darkness).
  ⚠️ **Gate behaviour change vs the old roll:** an ability you *qualify for*, swung on a
  **too-heavy weapon** (weapon deficit > 0), now strains; an ability you're *under-req* for,
  on a weapon you qualify for, no longer does. The weapon (channel), not the ability asset,
  decides.
- All other action types accrue nothing.

**Modulation fiction** — offensive output strains the soul; defensive durability steadies it:

- **Spell Damage** (Mind) **raises** strain — read **fully composed** (`GetEffectiveSpellDamage`,
  incl. equipment / stone / **transient**): pushing magic harder strains more.
- **Defence** (Body) **lowers** strain — read **durable-only** (`GetEvolutionModifiedFlatDefense`,
  **no** transient buffs): a transient shield protects the *body*, not the *soul* (the
  deliberate asymmetry — see Known Gaps).
- **MaxEP** (Spirit) is the **pool / fuse length** — it sets the **break threshold**
  (`MaxEP × STRAIN_THRESHOLD_PER_EP`), so a bigger vessel takes more accrued strain to break.
  MaxEP scales the threshold, **not** the per-cast amount; spending EP never touches strain.
- **Luck** can **skip** a whole cast's strain (no accrual), via the shared `LUCK_BREAK_SKIP_MAX`
  (same roll as the durability wear-skip); negative ("cursed") luck never skips.

**Reset** — `AccruedStrain → 0` on **break** (`TriggerTransformation`, strain spent), on
**revert** (`RevertTransformation`, clean slate — closes the instant-re-break risk), and on
**combat start** (`BeginPlay`, the per-combat interim — see Known Gaps re persistence).
**Born-BD never accrues** (the `bIsFlipped` guard in `AddStrain`; a born-BD is flipped during
the `CharacterDataComponent` cascade, so strain is the Darkness→BD path only).

**Worked numbers** (PIE-verified). Floor build = MaxEP 50 (threshold 100), SpellDmg 1.0,
Defence 0 (power/control = 1.0):

| Cast | Deficit | Strain/cast | Threshold | ≈ Casts to break |
|---|---|---|---|---|
| 000-stat caster casting a 777-requirement spell (floor) | 21 | 67.2 | 100 | **~1.5** |
| 1-point overreach (floor) | 1 | 3.2 | 100 | **~32** |
| Fully qualified, **L2-infused** spell (floor; additive bonus) | 0 + 4 | 12.8 | 100 | **~8** |
| Deficit-21 on an **EP/Defence tank** (MaxEP 800, Defence 0.5 → control 0.5) | 21 | 33.6 | 1600 | **~48** |

Per-cast strain scales **linearly with deficit**; the break threshold scales with **MaxEP**. A
glass-cannon (high SpellDmg, low MaxEP) breaks fast; an EP/Defence tank endures a long run of
overreach. (The earlier ÷MaxEP form mis-scaled this — deficit-21 at floor came out ~80 casts,
not the intended ~1.5; the flat-points + MaxEP-threshold model fixes it.)

> **Superseded roll path (retained, rollback-only).** `RollForBreak`, `GetBaseBreakChance`,
> the `BREAK_CHANCE_*` tier table (S=1.5% … E/F=0%) and the `GetInfusionMultiplier`
> ramp (×1.5/×2.0) are **no longer called in production** — kept wrapped for rollback. The
> infusion ramp is reused by nothing on the strain path (strain uses the additive deficit
> bonus, not a multiplier). `ForceTransformation` remains a guaranteed, gate-free debug
> transform (zero production callers).

**Debug** — `wor.BrokenDarkness.ShowStrain` prints the active combat's first BD's current
`AccruedStrain / GetBreakThreshold()` (with MaxEP) + projected casts-to-break per
representative deficit (uses `ComputeStrainForDeficit`, the same live math). The strain bar is
hidden by design, so this is the only inspection surface.

## Absorption System

When transformed, a BD gains absorption energy from successful defends. The live path is
`OnDefenseResolved` (`BrokenDarknessManager.cpp`), called from
`ActionExecutor::OnDefenseWindowClosed` when a defense window closes:

- Only `Block` and `Parry` absorb — `Dodge` and failed defenses do not.
- The attack element must be absorbable — `CanAbsorbElement` is an **allowlist**: it rejects
  `Generic`, `None`, `Reality`, and the `BrokenDarkness` enum value, and accepts the 7
  elemental types **plus `Darkness`**. Darkness is absorbable because it is the BD's
  **rotation target back to the base pool** (single-active-pool model, see *BD Spell Pools*) —
  not a no-op.
- Energy gained (`CalculateAbsorptionEnergy`):

      EnergyAbsorbed = AttackBaseEnergyCost × BaseRate × (1 + EfficiencyFactor × K) × (1 + ABSORPTION_PER_MIND_LEVEL × live Mind level) × PerfectMultiplier

  - **BaseRate** — `PARRY_BASE_RATE` (0.25, used for a Perfect Guard) / `BLOCK_BASE_RATE` (0.25, a Guard); D-299 (D-294 had 0.50 / 0.50, before that 0.10 / 0.05).
  - **EfficiencyFactor** = `GetScalingFraction(ESubStat::Efficiency, owner's GetEffectiveEfficiencyMultiplier())`
    — 0 at no investment → 0.5 at max stat → ~0.9 with gear. Reuses the scaling-arc helper, which reads
    Efficiency *investment* (resolving the stat's lower-is-better inversion: more Efficiency → more absorption).
  - **K** = `ABSORPTION_EFFICIENCY_K` (8.0) → max-stat reaches 5× the base rate (Guard 125% / Perfect Guard 250%
    of the attack's base energy cost, before the overload cap).
  - **PerfectMultiplier** = `PERFECT_ABSORPTION_MULT` (2.0) on a perfect parry/block, else 1.0. Perfect is
    timing-based and type-agnostic (`FDefenseInputMatch::bPerfect`), threaded via
    `FPendingDefenseContext::bResolvedPerfect` → `OnDefenseResolved` → `CalculateAbsorptionEnergy` — so a
    perfect **block** absorbs double too, not just a perfect parry.

Endpoints (% of the attack's base energy cost; **coefficients are TUNABLE** — Crown may adjust the
zero-Efficiency floor / K / perfect multiplier):

D-299 (S-51; D-294 / S-42 before it): Guard and Parry are one defense (D-084): a Guard reads the block rate, a Perfect Guard the parry rate x2.

| Efficiency | Guard   | Perfect Guard |
|------------|---------|---------------|
| 0 invest   | 25%     | 50%           |
| max stat   | 125%    | 250%          |
| max + gear | ~205%   | ~410%         |

Gains past Max EP stop at the overload room (30% + 5% per live Spirit level, D-299). The BDL's authored spread (Mind 1, Efficiency 3, dump of 2026-11-15)
gives an Efficiency factor of about 0.012, so about x1.09 on the rates at a run start.

⚠️ **History:** the pre-rework flat model was 30%/15%; the rework set 10%/5% (Perfect x2); D-294 raised it to
50%/50% (Perfect x2); D-299 set 25%/25% (Perfect x2). (The dead
`OnSuccessfulParry` / `OnSuccessfulBlock` pair and their `ParryAbsorptionRate` / `BlockAbsorptionRate` fields
were removed in this rework — zero callers.)

**Debug** — `wor.BrokenDarkness.Print` (console command, `BrokenDarknessManager.cpp`) resolves the active
combat's first BD and logs the per-type normal/perfect absorption across its current Efficiency level, so the
curve is inspectable without landing an exact parry.

**Energy** — since Session 5, BD absorption energy is stored on
`UCharacterDataComponent::CurrentEP` — the same field a non-BD caster spends. BD's gain
rule survives: its turn-start refill is suppressed (`TurnStartEnergy::Apply`, S-100; items and effects reach it through `ServerGainEnergy`), and the
event-driven gain path is `CharacterDataComponent::ServerGainBrokenDarknessEnergy`, which
is the only one that permits `CurrentEP` to exceed `MaxEP` into overload.
`AddAbsorptionEnergy` routes defense and crystal absorption through it; the ceiling is
`MaxEP + GetOverloadCapacity()`, where `GetOverloadCapacity()` is derived as **30% of
`MaxEP` + 5% per live Spirit level** (`OVERLOAD_CAPACITY_FRACTION`, `OVERLOAD_ROOM_PER_SPIRIT_LEVEL`, D-299) — no stored field, so the overload buffer scales
with the BD's energy pool. Crossing `MaxEP` enters **overload** — `UpdateOverloadState`
is driven by a binding to `CharacterDataComponent::OnEPChanged` (`BeginPlay`), the single
overload trigger, so absorption gain, cast spend, and overload drain all re-evaluate it.
`ProcessOverloadTick` (`BrokenDarknessManager.cpp:532`, called by `CombatOrchestrator.cpp`)
applies aura damage to nearby enemies, self-damage, and a **coupled energy leak** each turn
while overloaded: a single `Released = BaseEnergyRelease × StatusMultiplier↑ × Efficiency↓`
value drives both the energy drain (`ServerSpendEnergy`) **and** a self status-buildup in the
alignment element (`UStatusBuildupManager::AddStatusBuildup(..., bSkipBaseStatAmp=true)` — the
release is pre-amplified, so the drain and the self-status read one value; gap 4.3 is built).

**Overload UI surfacing (sweep-5).** Since the bar percent is clamped at 1.0,
`CharacterPanelWidget::RefreshEnergyBar` signals overload through the EP text colour:
white below cap, yellow at ≥ 100%, orange at ≥ 110%, red at ≥ 120% (`CombatConstants::
OVERLOAD_YELLOW_THRESHOLD` / `OVERLOAD_ORANGE_THRESHOLD` / `OVERLOAD_RED_THRESHOLD`).
These thresholds sit **inside the smallest overload window, `[1.00, 1.30]`** (Spirit 0) — `CurrentEP`
can never exceed `MaxEP × (1 + OVERLOAD_CAPACITY_FRACTION + 0.05 × Spirit)`, so any
future tweak must keep the bands under 1.30 or they become dead at low Spirit.

**Stacks & alignment** — `ProcessElementAbsorption` (`.cpp:588`) tracks `CurrentAlignmentElement`.
Absorbing the same element consecutively raises `CurrentAbsorptionStacks` (max 3); absorbing
a different element resets stacks and re-aligns (broadcasts `OnAlignmentChanged` +
`OnStacksChanged` together). Single-alignment model — never multiple elements simultaneously.

`GetStackStatusMultiplier` (`.cpp:572-586`) returns **1.0 / 1.0 / 2.0 / 4.0** for stacks
0-3 (constants `STACK_0_MULT..STACK_3_MULT` in `BrokenDarknessConstants`). This is a
**status-buildup multiplier**, not a damage buff and not a status-effect-output buff —
it amplifies the buildup the BD deposits on a target's status bar, and only when the
spell's element matches the BD's current alignment. The element gate now lives on the
manager itself: `UBrokenDarknessManager::GetElementStackStatusMultiplier(Element)`
(`BrokenDarknessManager.cpp:674`) returns `GetStackStatusMultiplier()` when
`Element == CurrentAlignmentElement`, else `1.0`. It is consumed directly by
`UStatusBuildupManager::AddStatusBuildup` as **step 5c** (`StatusBuildupManager.cpp:383`).
The former `UDamageCalculator::GetBDStackStatusMultiplier` wrapper was **deleted**
(`feature/fix-bd-stack-multiplier`) — it lost its only caller when `CalculateStatusBuildup`
was removed (documented at `DamageCalculator.h:230-235`). Stack 0 and stack 1 both return
`1.0` — the buff only kicks in at stack 2.

**Stacks display (sweep-5).** `CharacterPanelWidget` binds `OnStacksChanged`,
`OnAlignmentChanged`, and `OnTransformed`; their handlers route through
`RefreshEffectsList`, which appends a synthetic `FActiveSkillEffect` to the array passed
to the BP-side `RebuildEffectsList` whenever the bound character is a transformed BD
with `GetCurrentStackCount() > 0`. The synthetic entry uses `EffectType =
StatusMultiplierBuff` (truthful — the stacks are a status-multiplier buff), `Element =
CurrentAlignment`, `bCanStack = true`, `CurrentStacks = GetCurrentStackCount()`,
`MaxStacks = GetMaxStacks()` (3), `bPermanent = true`, `EffectName` = element display
name. The existing `SkillEffectBlueprintLibrary` helpers (`GetEffectDisplayName`,
`GetEffectStackString`, `IsEffectBuff`) render it without BP changes. Auto-clears: when
stacks drop to 0 or alignment switches, the next refresh simply doesn't append the
entry. See `UISystem.md` for the panel data-flow side.

### Non-defense absorption (crystals) + the Reality cleanse (`fix/bd-item-absorption-element`)

A crystal used on a BD reaches absorption through the **element-aware** public entry point
`GrantAbsorptionEnergy(float Amount, ESpellElement Element)`
(`BrokenDarknessManager.cpp`). It runs `AddAbsorptionEnergy(Amount)` then
`RecordAbsorbedElement(Element)` — and because `RecordAbsorbedElement` **self-guards**
`CanAbsorbElement`, an **absorbable** crystal both grants energy **and rotates** the active
pool (firing `OnAlignmentChanged`), while a non-absorbable element no-ops the rotation.

**`DrainAndRevertToBase(float Amount)`** is the **Reality cleanse** primitive — the opposite of
absorption:

1. `GetCharComp()->ServerSpendEnergy(RoundToInt(Amount))` — drains EP, **clamped at 0**, fires
   `OnEPChanged`.
2. `SeedBaseElement()` — resets `AbsorbedElements` to `{Darkness}` + `CurrentAlignmentElement = Darkness`. The character **stays BD** (no `bIsFlipped` change — *not* `RevertTransformation`).
3. An **explicit `OnAlignmentChanged.Broadcast(GetOwner(), OldActive, Darkness)`**, guarded
   `OldActive != Darkness`.

⚠️ **Gotcha — `SeedBaseElement` is SILENT.** It sets `CurrentAlignmentElement` directly (it is
the transform-seed path), so it does **not** fire `OnAlignmentChanged`. The explicit broadcast in
step 3 is therefore **required** — without it the EP/Absorb bar would not re-tint to near-black
after a cleanse. (The defense path gets its broadcast from `RecordAbsorbedElement → ProcessElementAbsorption`; the cleanse path must broadcast manually.)

**Two call sites of the cleanse:**

- **Item path — `UItemExecutor::ApplyBrokenDarknessBonus`** is now a **three-way** branch on
  `ItemIdentity::GetElement(Id)`:
  - `Reality` (Iolite) → `DrainAndRevertToBase(BonusEnergy)` — drain + revert.
  - `None` (Quartz) → **no-op** (no `GrantAbsorptionEnergy` call). ⚠️ **Behaviour change:** Quartz
    previously fell into `GrantAbsorptionEnergy` and **granted energy** (rotation no-op'd) — that
    energy grant is **removed**; Quartz now does nothing to absorption.
  - real element → `GrantAbsorptionEnergy(BonusEnergy, Elem)` — grant + rotate.
  - `OutResult.BrokenDarknessEnergyGained` is the honest `CurrentEP` delta (negative on a Reality
    drain, 0 on a Quartz no-op, positive on a grant).
- **Defense path — `OnDefenseResolved`** gains a Reality branch placed **BEFORE** the generic
  `!CanAbsorbElement` return: `if (AttackElement == Reality)` → drains
  `CalculateAbsorptionEnergy(...)` (the would-be-gain — same function/args as the absorb path, so
  perfect parry/block doubles the drain) via `DrainAndRevertToBase` and returns. ⚠️ **Order
  matters** — `CanAbsorbElement(Reality)` is false, so without the early Reality branch the
  generic check would swallow it with no drain. A **Generic spell resolved to Reality** arrives as
  `AttackElement == Reality`, so it is covered identically.

## Energy Model

A single energy pool backs spellcasting for every character. Whether anything is charged
at all depends on `FAction::SpellSource`.

**Pool** — BD and non-BD casters alike spend `UCharacterDataComponent::CurrentEP`
(unified in Session 5). `UActionExecutor::ValidateAction` and `SpendEnergy` compare and
debit `CurrentEP` directly — no BD energy branch. The only difference between a BD and a
non-BD caster is the *gain* rule: a non-BD refills `CurrentEP` at its turn start; a BD does
not (S-100, Q-S99: no passive gain, `TurnStartEnergy::Apply`) and gains it from absorption, items and effects.
Its EP carries through the run, a rest spot and a revive included; a run starts it at 0, or at the
Void Market's share (`GetBrokenDarknessStartEPShare`, 50%).
The overload threshold is therefore the BD's stat-derived `MaxEP`, not a flat cap.

**Cost by spell source** — `CalculateActionEnergyCost` reads `SpellSource`
(`ActionExecutor.cpp:269-273`):

| `ESpellSource` | Non-BD cost | BD cost |
|---|---|---|
| `Innate` | Full EP | Full EP |
| `Evolution` (primary-slot) | Full EP + HP backlash + self-status | **0 EP** — durability wear is the cost. *Except* `SpellInfusionLevel ≥ 1` with `SelectedSource == Innate` (Darkness conversion): pays normal EP **plus** wear. |
| `RingCrystal` | **0** EP | **0** EP |
| `WeaponCrystal` | **0** EP | **0** EP |

A ring- or weapon-attached evolution routes through `RingCrystal` / `WeaponCrystal`, so it
is free; only a *primary-slot* evolution routes through `Evolution`. A free spell
(cost 0) trivially passes the energy gate — a BD with empty `CurrentEP` can still cast
ring/weapon spells.

**Wear-as-cost (BD evolution).** For a BD, the standalone primary-slot evolution is
free at the EP layer; the cost is paid in durability wear via
`UCrystalManager::ProcessPostCastEvolutionWear`, hooked from
`UActionExecutor::ExecuteSpellAsync` after `SpendEnergy` succeeds. The substat wear
formula self-handles zero-wear cases (matched-tier uninfused = no wear), and the
per-asset `bCanBreak` gate is bypassed via the new
`FEvolutionAttachment::ApplyWear(_, bForceWear=true)` flag — BD's mechanic is
intrinsic, so per-asset opt-in would silently fail and contradict BD's identity. The
Innate-source carve-out (above) captures *absorbed energy converting the spell's
element* — the only case where BD's evolution cast still pays EP, **on top of**
wear. Full formula + constants: `CrystalWear.md`.

## Element Access

Casting an element is gated for the Caster class only (Generic and Resonator have no
element gate). The check is the shared static predicate
`UBrokenDarknessManager::IsElementCastable(Actor, CharComp, BDManager, Element)`
(`BrokenDarknessManager.cpp:590`), called by both `ActionExecutor::ValidateAction`
(`ActionExecutor.cpp:204`) and `LoadoutComponent::GetValidationErrors`
(`LoadoutComponent.cpp:527`) so combat and loadout validation never disagree.

`Generic` short-circuits to **always castable** at the top of `IsElementCastable` — a Generic
(polymorphic) spell resolves to a real element at cast (see *Generic Spell Resolution* in
[`InfusionSystem.md`](InfusionSystem.md)), so the element itself never gates. Otherwise an
element is castable when **any** of these hold:

- **Non-BD** — the element matches `InnateElement`; or `InnateElement` is itself an
  any-element source (`Reality` / `BrokenDarkness`, via `ElementHelpers::IsAnySpellSource`);
  or an equipped crystal channels the element.
- **BD (single active pool)** — the element is the **active pool**, `GetActivePool()`
  (`AbsorbedElements.Last()`, `Darkness` when seeded); or an equipped crystal channels the
  element. The former always-on `Element == Darkness` clause was **dropped**: Darkness is
  castable only while it IS the active pool (it is seeded as the base pool on transform and
  rotates like any other element).

The equipment channel is `ULoadoutComponent::HasEquippedSourceForElement(Actor, Element)`
(`LoadoutComponent.cpp:1202`): it walks every slot from `GetEquippedCrystals()` — weapon
and ring crystals plus the primary evolution slot — and returns true if any crystal's
`GetAssociatedElement()` matches. A Fire Caster with a Water ring crystal can therefore
cast Water spells.

`IsElementCastable` returns true (castable) whenever the character cannot be resolved, so
missing data never blocks a cast. Separately, `ValidateAction` still unlocks *all* elements
when the selected infusion **source** is itself an any-element source — the source-side
`bAnyElement` check (`ActionExecutor.cpp:196-198`), distinct from the equipment channel above.

## BD Spell Pools

A Broken Darkness character's spell loadout is split into a Darkness pool plus seven
per-element pools.

- **Darkness pool** — `FCombatLoadout::InnateSpells` (the existing Caster field). Up to
  `SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL` (6) spells, every entry `Darkness` element
  (a `Generic` spell is also accepted — it resolves to Darkness here). It is the **base
  pool**: seeded as the active pool on transform, and the rotation target when Darkness is
  re-absorbed. Always castable since D-301 point 3 (S-56); before, only while it was the
  active pool or the active element's pool held no spell (S-55, Q-S55:
  `FCombatLoadout::GetBDCastPool`).
- **Generic copies (D-301, S-56)** — `GetBDCastPool` adds each `Generic` spell of the Darkness
  pool to the active element's list, and `ResolveSpellCastElement` resolves a spell in that list
  to its element first, so a copy casts as the absorbed element. D-301.2b (S-57): copies only
  fill the list's free places up to `MAX_EQUIPPED_SLOT_POOL` (6), after the pool's own spells, in
  pick order, so the latest-picked copy is pushed out first. The copies exist only in that
  returned list: never in `BDSpellPools`, the inventory or the save, so they cost no budget and
  can't be sold, given or dismantled; removing the original removes them. Only the Darkness
  pool's Generic spells are copied (the starting picks live there).
- **Two castable pools (D-301 point 3)** — the Darkness pool stays castable beside the active
  element's list (`GetBDCastableSpells`); the fight menu shows them as two tabs, and the tab a
  Generic spell is picked from sets its element (`FAction::BDCastPool`).
- **Element pools** — `FCombatLoadout::BDSpellPools`, a `TArray<FBDElementSpellPool>`
  (`FCombatLoadout.h`). Up to `MAX_BD_ELEMENT_POOLS` (7) pools — `Fire`, `Water`, `Earth`,
  `Wind`, `Light`, `Lightning`, `Void` — each holding up to `MAX_EQUIPPED_SLOT_POOL` (6)
  spells that must match the pool's element. `Reality` is excluded: it cannot be absorbed
  (`CanAbsorbElement`), so it is never a pool.

Two independent limits apply per the weighted-budget model
([`InnateSpellPoolBudget.md`](../Design/Completed/InnateSpellPoolBudget.md)): the per-pool **count**
cap above, and a single shared **weight budget** — Σ spell cost (tier, mastery-discounted)
≤ `BD_SPELL_BUDGET` (48) across the Darkness pool + every element pool (double the non-BD
innate 24).

`ULoadoutComponent::InitializeBDPools` builds the seven empty pools — one per absorbable
non-Darkness element — and is idempotent (authored pools survive, missing ones are added).
`ApplyBDPoolsIfBroken` runs it when the owning character is `IsBrokenDarkness()`, at
loadout creation (via `InitializeFromCharacterData`, including the empty-loadout
soft-fail path). Non-BD characters get no pools.

**Validation** — `FCombatLoadout::ValidateBDSpellLoadout(InnateSpells, BDSpellPools,
int32 Discount = 0, bool bCheckWeight = false)` (static, shared between runtime
`FCombatLoadout` and the inline-asset `FSavedLoadout`) enforces:
- **Structural (always):** Darkness pool ≤ `MAX_EQUIPPED_SLOT_POOL` and all-Darkness;
  ≤ `MAX_BD_ELEMENT_POOLS` element pools; each pool ≤ `MAX_EQUIPPED_SLOT_POOL` and
  element-matched.
- **Weight budget (only when `bCheckWeight`):** Σ `SpellSlotEffectiveCost(tier, Discount)`
  across the Darkness pool + every element pool ≤ `BD_SPELL_BUDGET` (48) — one shared total.

`LoadoutComponent::GetValidationErrors` + `CollectInvalidSlotFindings` call it for BD
characters at runtime, computing the discount from the character's raw world-pillar levels
and passing `bCheckWeight = true`. `FSavedLoadout::GetValidationErrors` calls it on authored
saved loadouts (each `UInventoryData::SavedLoadouts[i]` with authored `BDSpellPools`) with
the defaults — **count + element only, no weight** (the asset path has no character for the
discount).

**Single active pool (the rotation model)** — a BD casts from exactly **one** pool at a time:
the *active pool*, `UBrokenDarknessManager::GetActivePool()` = `AbsorbedElements.Last()`, or
`Darkness` when nothing is seeded. Darkness is **seeded** as the active pool on transform
(`SeedBaseElement()`, called from `TriggerTransformation` and `InitializeBornBrokenDarkness()`)
so a fresh BD starts able to cast its base pool without first parrying — element axis only,
**no absorption energy granted**. Absorbing an element **rotates** the active pool to it; the
prior pool goes dormant. Absorbing `Darkness` rotates back to the base (innate Darkness) pool.
`HasAbsorbedElement(Element)` returns true only for the active pool (`Last()`);
`RecordAbsorbedElement` moves a re-absorbed element to the end (recency-ordered history;
earlier entries are dormant, retained for possible future "re-tap" abilities).

> **Model change (this arc).** This replaced the earlier model where the Darkness pool was
> *always* castable **and** every absorbed element pool was castable simultaneously. Now it is
> strictly one active pool, Darkness seeded on transform and rotated like any element.

**Castable filter (BD)** — the spells a BD can cast are the spells of the **single active
pool only**: the Darkness/base pool (`InnateSpells`) when `GetActivePool() == Darkness`,
otherwise the matching `BDSpellPools` entry's spells. Both `ULoadoutComponent::GetAvailableSpells`
and `FCombatCapabilities::BuildFrom` (Caster branch) route through `GetActivePool()` and return
only that pool — gated on `IsBrokenDarkness()`, so the non-BD Caster path (full `GetAllSpells`)
is unchanged. The equipped-crystal channel in `IsElementCastable` is a separate per-element
unlock and is **not** added to this spell list.

## Forbidden Elements

`Light` and `Void` are *forbidden* elements for BD. `UBrokenDarknessManager::IsForbiddenElement`
(`.cpp:235-238`) is the predicate. When a BD casts a forbidden-element spell,
`UActionExecutor::ProcessForbiddenElementCast` (`ActionExecutor.cpp:3272`, called at `:705`)
routes to `ProcessForbiddenCast` (`BrokenDarknessManager.cpp:258`), which applies self-damage
equal to `SpellBaseDamage × ForbiddenCastSelfDamagePercent` (0.25, `.h:359`). Casting a
forbidden element is **not** a break-roll trigger and does not block the cast — it only
costs HP. `UHybridSpellColors::IsForbiddenElement` (`HybridSpellColors.cpp:64`) is a
separate, identical predicate used by the colour system for VFX intensity.

## Visual Treatment

> **Colour model (collapsed this arc).** *BD IS Darkness* — there is **one** BD/Darkness
> near-black (`ElementColors::Darkness` ≈ `0.02`), and `ElementColors::BrokenDarkness` is an
> **alias** of it. The separate purple "pure BD" colours (`PURE_BD_PRIMARY` / `PURE_BD_SECONDARY`)
> were **deleted** — no purple. The rule is uniform: **Darkness is the black; an absorbed
> element = black-over-element = the darkened element** (`GetHybridSpellColors(Darkness)` →
> pure near-black; `GetHybridSpellColors(Fire)` → dark red; etc.).

BD spells render the normal element colour darkened — the element is "infused through
darkness". `UHybridSpellColors` (`HybridSpellColors.h/.cpp`) is a `UBlueprintFunctionLibrary`
that produces `FHybridSpellColorData` (primary / secondary / blended colours, darkness
blend amount, forbidden flag).

The unified entry point is `GetInfusionColors(Element, bIsBrokenDarkness)`
(`HybridSpellColors.cpp:189`): a non-BD caster gets the pure element colour with zero
darkness blend; a BD gets the hybrid darkness-overlaid colour. Weapon and ability variants
(`GetWeaponInfusionColors`, `GetAbilityInfusionColors`) use lighter blends for visibility.

`UActionExecutor` threads a per-cast `bPendingSpellIsBrokenDarkness` flag, set from
`BDManager->IsTransformed()` at cast time (`ActionExecutor.cpp:690-691`), through the spell
spawn paths (`SpawnSpellEffects`, `SpawnSupportSpellEffect`, `SpawnAOEEffect`,
`ResolveInstantSpell` — `:2389-2625`) into `GetInfusionColors`, and resets it afterward
(`:3791`).

`UElementColorDebugComponent` (`ElementColorDebugComponent.cpp`) is a debug component that
tints a character's mesh: for a BD (`IsBrokenDarkness()` true) it uses the blended colour
of the **active pool** (`GetActivePool()`) — the base Darkness pool resolves to the single
BD near-black. Marked a temporary testing tool (`.h:3`).

## Post-Collapse Status Dispatch (Silence vs Drain)

After the representation collapse a BD emits **Darkness** like any other Darkness caster, so the
bar-cap trigger for a Darkness hit needs to know whether the *source* is a BD to preserve BD's
identity: a Darkness hit normally maps to **Silenced**, but a BD's drain must stay **DrainEnergy**.

`BarCapTriggerResolver::ResolveTrigger` gained a `bSourceIsBrokenDarkness` parameter
(`BarCapTriggerResolver.h:30-31`): a Darkness hit from a **BD source** → `DrainEnergy`; from a
**non-BD source** → `Silenced` (`.h:50-51`). BD-ness is the caster's property, not the element's.

The flag is computed at the **dispatch's source**, in `UStatusBuildupManager`, **before the
immunity gate** — so the corrected trigger feeds both the immunity check and the cap-fire reuse:

- Live path — `AddStatusBuildup` looks up the source's `IsBrokenDarkness()` at entry
  (`StatusBuildupManager.cpp:315-328`), ahead of the per-trigger immunity gate.
- Preview path — `GetPendingTrigger` resolves the same way from the recorded `LastSource`
  (`StatusBuildupManager.cpp:137-146`) so the UI preview matches the live result.

Without this, a post-collapse BD's Darkness emission would Silence like a normal Darkness caster;
the source-side branch is what keeps it draining energy.

## Integration Points

Files outside `UBrokenDarknessManager` that branch on BD state:

| File | BD branch |
|---|---|
| `CharacterDataComponent.cpp` | Owns `bIsBrokenDarkness`; auto-flips it for a born BD from `UCharacterData::bBrokenDarknessInnate` (zeroes `CurrentEP` so they start at 0); `IsBrokenDarkness()` helper (now returns the runtime flag **directly** — no `InnateElement` fallback); `ServerGainEnergy` BD early-out suppresses *passive regen only*; `ServerGainBrokenDarknessEnergy` is the BD absorption-gain path — overload-aware, bypasses the early-out; `ServerSetBrokenDarkness` no longer zeroes EP — energy carries over on runtime transform. |
| `ActionExecutor.cpp` | `ValidateAction` and `SpendEnergy` compare/debit `CurrentEP` for all characters — no BD energy branch (unified Session 5); `ValidateAction` runs the Caster element gate through the shared `IsElementCastable` predicate; `CalculateActionEnergyCost` returns 0 for `SpellSource == RingCrystal`/`WeaponCrystal` — free equipment-channel casts; **for BD also returns 0 on `SpellSource == Evolution`, *unless* `SpellInfusionLevel ≥ 1 && SelectedSource == Innate` (Darkness conversion, pays normal EP)**; `ExecuteSpellAsync` calls `CrystalManager->ProcessPostCastEvolutionWear` after `SpendEnergy` for every BD evolution-source cast (the wear-as-cost counterpart); `CheckBrokenDarknessBreak` break-roll logic; `OnDefenseResolved` absorption call; `ProcessForbiddenElementCast` gates on `IsBrokenDarkness()`; `bPendingSpellIsBrokenDarkness` visual threading. |
| `LoadoutComponent.cpp` | `HasEquippedSourceForElement` iterates equipped crystals + the primary evolution slot, returning true if any crystal channels the given element — the equipment unlock channel for `IsElementCastable` (`:1202`); `GetValidationErrors` runs the shared element gate for normal Casters and `FCombatLoadout::ValidateBDSpellLoadout` for BD; `InitializeBDPools` / `ApplyBDPoolsIfBroken` build the seven BD element pools for BD characters at loadout creation; `GetAvailableSpells` BD branch appends `BDSpellPools[i].Spells` where `HasAbsorbedElement(pool.Element)` — the BD-aware castable set shared by 12 callers including the 8 AI spell-list sites. |
| `FCombatCapabilities.cpp` | `BuildFrom` Caster branch: for a BD character, appends each `BDSpellPools` entry's spells to `RefractionSpells` when `HasAbsorbedElement(Pool.Element)` — the always-on Darkness pool (`InnateSpells`) plus the single absorbed element's pool. |
| `AIDecisionManager.cpp` | `GetCurrentEP` returns `CharComp->CurrentEP` for all characters — no BD branch (unified Session 5) — feeding `CanAffordSpell` / `CanAffordAbility` and the heal/cleanse checks. `DecideSpell`/`AbilityInfusionLevel` read `CurrentEP`/`MaxEP` directly for the infusion `EnergyPercent`, which is now correct for BD too. Spell lists come from the BD-aware `GetAvailableSpells`. |
| `CombatOrchestrator.cpp` | `ProcessBrokenDarknessOverflow` calls `ProcessOverloadTick` each turn for overloaded BDs (`:993, 1033`); `ApplyBetweenCombatCrystalDestruction` also clears a broken standalone primary evolution via `ULoadoutComponent::ClearBrokenPrimaryEvolution` (the `GetEquippedCrystals` loop misses self-holder evolutions). |
| `CrystalManager.cpp` | `ProcessPostCastEvolutionWear` is the BD-evolution sibling of `ProcessPostCastWear` — reads crystal-modified substat fractions, calls `UBreakCalculator::CalculateDurabilityWearWithSubstats`, writes via `ULoadoutComponent::ApplyWearToActivePrimaryEvolution(_, bForceWear=true)`. No Luck-skip, no per-cast broadcast (between-combat sweep cleans up). See `CrystalWear.md`. |
| `LoadoutComponent.cpp` | (above, plus) two BD-aware wear writers: `ApplyWearToActivePrimaryEvolution(Amount, bForceWear)` and `ClearBrokenPrimaryEvolution`. Both BlueprintCallable; both write the live `SavedLoadouts[ActiveLoadoutIndex]` storage (not a `GetActiveLoadout` copy). |
| `FEvolutionAttachment.cpp` | `ApplyWear(Amount, bForceWear=false)` — `bForceWear=true` bypasses the per-asset `bCanBreak` gate. BD's wear path is the only caller passing `true`; the struct itself stays BD-agnostic. |
| `StatusBuildupManager.cpp` | `AddStatusBuildup` **step 5c** multiplies the deposited buildup by the *source* BD's `GetElementStackStatusMultiplier(Element)` — matching-alignment only — the live consumer of the absorption-stack status-buildup multiplier (`:383`). The former `DamageCalculator::GetBDStackStatusMultiplier` wrapper was deleted (`feature/fix-bd-stack-multiplier`). **Also computes `bSourceIsBrokenDarkness` at entry (`:315-328`) and passes it to `BarCapTriggerResolver::ResolveTrigger`** so a Darkness hit from a BD source resolves to `DrainEnergy` not `Silenced` (post-collapse identity); `GetPendingTrigger` mirrors it for the UI preview (`:137-146`). See *Post-Collapse Status Dispatch*. |
| `ItemExecutor.cpp` | When a crystal is used on a BD target (`IsBrokenDarknessCharacter`), `ApplyBrokenDarknessBonus` grants absorption energy scaled as **% of target MaxEP** (sweep-1: F=10% .. S=70% via `CrystalEffectTable::GetBrokenDarknessEnergyPercent` × `TargetComp->MaxEP`) via `BDManager->GrantAbsorptionEnergy` — overload-aware. Replaces the prior flat tier values. Session 5 fixed a latent bug here — it previously called `ServerGainEnergy`, which the BD early-out silently no-op'd, granting nothing. See `ItemSystem.md`. |
| `CharacterPanelWidget.cpp` | Binds `UBrokenDarknessManager` absorption/overload delegates **plus (sweep-5) `OnStacksChanged`/`OnAlignmentChanged`/`OnTransformed`**. For a BD the energy bar shows `CurrentEP`/`MaxEP` (labelled "Absorb"), tinted by absorbed-element colour; overload past `MaxEP` colours the EP text white→yellow→orange→red within the `[1.00, 1.30]` cap. Absorption stacks render in the effects panel as a synthetic `StatusMultiplierBuff` row (element-aligned, `xN` count). See `UISystem.md`. |
| `CharacterDataComponent.cpp` *(sweep-5)* | Adds `GetDisplayElement()` UI-facing element accessor: returns `BrokenDarkness` whenever `IsBrokenDarkness()` is true, else delegates to `CharacterData->GetElement()` (Caster → `InnateElement`; others → `Generic`). Single source of truth for panels/labels — gameplay-internal element reads continue to use existing paths. |
| `ElementColorDebugComponent.cpp` | Mesh tint uses BD blended colour for `IsBrokenDarkness()` characters (`:61`). |
| `HybridSpellColors.cpp` | `bIsBrokenDarkness` parameter selects darkened vs pure element colours (`:189`). |

## Known Gaps / Not-Yet-Implemented

- **Strain persistence: B-348c (UNBUILT).** A party member's strain is banked at each fight's
  end (`FPartyMember::RunStrain`) and applied after the per-combat reset
  (`ApplyCarriedStrain`), so *"strain accumulates across the whole run until it gives"*; the
  run's end clears it (`ClearAllMemberVitals`), and it is saved with a saved run.
- **Defence-composition asymmetry (intended).** Strain reads **Spell Damage fully composed**
  (`GetEffectiveSpellDamage`, incl. transient buffs) but **Defence durable-only**
  (`GetEvolutionModifiedFlatDefense`, no transient). This is deliberate per the soul-strain
  fiction — a transient shield steadies the *body*, not the *soul* — documented as design,
  not a bug. (Contrast durability wear, which reads both sides composed.)
- **`ForceTransformation` dead** — `BrokenDarknessManager.cpp`, zero production
  callers; intentionally retained as a documented debug/test hook.
- **Forbidden-cast self-buildup unbuilt (gap 4.2).** When a BD casts a forbidden
  element (Light/Void), `ProcessForbiddenCast` applies self-**damage** only; the
  designed self-**status-buildup** half (scaled by `StatusMultiplier`, element =
  forbidden cast element) is not yet wired. The dead `ApplySelfStatusBuildup`
  helper on `ActionExecutor` is retained as the intended apply hook. See
  `docs/Gaps/IntegrationGaps.md` §4.2.
- **`bIsBrokenDarkness` save persistence (gap 4.4): B-348c (UNBUILT, Q-348b, Crown 2026-11-08).**
  Persistent in and out of the run: `FPartyMember::bBrokenDarkness` is banked at each fight's end,
  seeds the pawn as a born-BD does, and is saved (`FSavedPartyMember`, v21). **Un-transform path
  (gap 4.5)** still designed, not built: `RevertTransformation` has no gameplay caller; its revert is
  banked when it runs. See `docs/Gaps/IntegrationGaps.md`.
- **Phase 2 — delete `ESpellElement::BrokenDarkness` (SHIPPED, PIE-verified).** The enum value
  is **deleted** (`feature/bd-value-deletion`). BD is now represented **only** by
  `bBrokenDarknessInnate` + `InnateElement == Darkness` — there is no BD element value. Both
  gates that blocked the deletion are resolved: **(a)** the single BD asset was re-saved
  (`InnateElement=Darkness` + toggle), so nothing serialises the value, and **(b)** the
  `InitializeBDPools` loop bound moved to the explicit `None` sentinel (`i < (uint8)None`, now
  iterating the real elements 0..9). The dead PostLoad migration was removed; all dead BD-value
  branches (immunity / resistance alias / `IsAnySpellSource` / `CanAbsorbElement` / display
  colour) were stripped first (behaviour preserved by live paths). `None` is now value 10.
- **Arc 2 — BD → Darkness revert (shipped, PIE-verified).** The direct runtime model
  (`IsBrokenDarkness()` reading the flag only) plus the two queryable fields (born =
  `bBrokenDarknessInnate`, current = `bIsBrokenDarkness`) made the BD→Darkness direction of the
  switch buildable. `UBrokenDarknessManager::RevertTransformation()` (`BlueprintCallable`) is the
  **forced** revert — no random trigger; it guards `!bIsFlipped` as a no-op, clears all BD runtime
  state (`ExitOverload()` + `ResetStacks()` + alignment / `AbsorbedElements` / `LastAbsorbedElement`),
  calls `ServerSetBrokenDarkness(false)`, and fires the new `OnReverted` delegate (reuses
  `FOnBrokenDarknessTransformed`; separate edge from `OnTransformed`). `ServerSetBrokenDarkness(false)`
  now has a real body — resets `CurrentEP = MaxEP` and broadcasts `OnEPChanged` (relabels the bar
  Absorb→EP); asymmetric vs the BD-activate branch, which carries EP over. The Darkness→BD direction
  (break-roll via `TriggerTransformation`) is unchanged. Debug: `wor.BrokenDarkness.Revert` (permanent) fires
  the revert on the first transformed BD in the active combat. **The full BD↔Darkness switch is now
  mechanically complete (both directions exist); only the *trigger* that calls `RevertTransformation`
  (healer / item / interaction) is pending — future work.**

## File Index

| File | Purpose |
|---|---|
| `Public/BrokenDarknessManager.h` / `Private/BrokenDarknessManager.cpp` | Core BD component — transformation, **strain accrual** (`AddStrain` / `ComputeStrainForDeficit` / `GetBreakThreshold`; `RollForBreak` retained unused), absorption, stacks, overload, forbidden-cast self-damage. |
| `Public/CharacterDataComponent.h` / `Private/CharacterDataComponent.cpp` | Owns `bIsBrokenDarkness` and `IsBrokenDarkness()`; suppresses regular EP for BD. |
| `Private/ActionExecutor.cpp` | Strain entry point (`CheckBrokenDarknessBreak` — computes per-source deficit, calls `AddStrain`), absorption trigger, forbidden-cast routing, BD visual flag threading. |
| `Public/HybridSpellColors.h` / `Private/HybridSpellColors.cpp` | Darkness-tinted colour data for BD spell/weapon/ability VFX. |
| `Public/ElementColorDebugComponent.h` / `Private/ElementColorDebugComponent.cpp` | Debug mesh-tint component; BD-aware colouring. |
| `Private/CombatOrchestrator.cpp` | Drives `ProcessOverloadTick` each turn for overloaded BDs. |
| `Private/StatusBuildupManager.cpp` | `AddStatusBuildup` step 5c — applies the source BD's `GetElementStackStatusMultiplier` (matching-alignment **status-buildup** multiplier) to deposited buildup. Live consumer since `DamageCalculator::GetBDStackStatusMultiplier` was removed. |
| `Private/ItemExecutor.cpp` | Grants absorption energy when a crystal is used on a BD target. |
| `Private/UI/Combat/CharacterPanelWidget.cpp` | Displays BD absorption energy and absorbed-element bar colour. |

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-05-18 | Session 0 — break-roll rewrite: Darkness innate-element gate added; spell triggers = over-requirement OR L1/L2 infused; ability triggers = infused + innate-Darkness source + over-requirement; ability infusion-overcharge and non-Darkness triggers removed; L1/L2 break multipliers changed 2.0/3.0 → 1.5/2.0 | feature/bd-break-roll-rules |
| 2026-05-18 | Document created — reference state of the BD system after Session 0 | feature/bd-break-roll-rules |
| 2026-05-18 | Sessions 1–2 — element gate now BD-aware and equipment-aware (rings, weapons, primary + attached evolutions); ring/weapon spells now cost 0 energy; BD spends from `AbsorptionEnergy` via `ValidateAction`/`SpendEnergy`; shared `IsElementCastable` predicate between `ValidateAction` and `GetValidationErrors`; new *Energy Model* and *Element Access* sections | feature/bd-element-gate |
| 2026-05-18 | Session 3 — BD spell-pool loadout: `FBDElementSpellPool` struct + `BDSpellPools` field (7 element pools) on `FCombatLoadout` and `ULoadoutData`; `InitializeBDPools` 7-pool init; `ValidateBDSpellLoadout` structural validation; `FCombatCapabilities` surfaces the Darkness pool + the absorbed element's pool; single-slot absorption (`HasAbsorbedElement` matches `AbsorbedElements.Last()`); removed dead `CanCastHybridSpell` and `GetCombatSpells`; new *BD Spell Pools* section | feature/bd-spell-pools |
| 2026-05-18 | Session 4 — AI BD-awareness: `ULoadoutComponent::GetAvailableSpells` now appends absorbed BD pools; `AIDecisionManager::GetCurrentEP` routes BD to `AbsorptionEnergy`. All 8 AI spell-evaluation sites benefit through the shared method. | feature/bd-ai-awareness |
| 2026-05-18 | Session 5 — energy unification: BD absorption energy merged onto `UCharacterDataComponent::CurrentEP`. Deleted `AbsorptionEnergy` / `MaxAbsorptionEnergy` fields and `GetAbsorptionEnergy` / `SpendAbsorptionEnergy` / `CanAffordEnergy` / `GetMaxAbsorptionEnergy`. New `ServerGainBrokenDarknessEnergy` (overload-aware gain, bypasses the passive-regen early-out) + public `GrantAbsorptionEnergy`. Overload now re-evaluated via a `CharacterDataComponent::OnEPChanged` binding. BD branches in `ValidateAction` / `SpendEnergy` / `GetCurrentEP` collapsed. Runtime-transform energy carries over (`ServerSetBrokenDarkness` no longer zeroes EP); overload threshold is the stat-derived `MaxEP`. Fixed `ItemExecutor::ApplyBrokenDarknessBonus` granting nothing on BD. | feature/bd-ai-awareness |
| 2026-05-18 | Session 5 follow-up — `OverloadCapacity` is no longer a flat 30.0f field; `GetOverloadCapacity()` derives it as 30% of `MaxEP` (`OVERLOAD_CAPACITY_FRACTION`) so the overload buffer scales with the BD's energy pool. | feature/bd-energy-unification |
| 2026-05-19 | Session 5 follow-up, Batch A — `ForceTransformation` documented as a debug/test hook; `ResetToMax` now zeroes `CurrentEP` for BD (no passive regen, so a full reset would violate the design); stale L1/L2 break-multiplier doc comment corrected (×2 / ×3 → ×1.5 / ×2.0). | feature/bd-energy-unification |
| 2026-05-19 | Session 5 follow-up, Batch B — combat command menu refreshes the BD spell list live: `CombatCommandMenuSubsystem` binds `BrokenDarknessManager::OnAlignmentChanged` while a BD's menu is open and rebuilds capabilities + the current view on absorption. `FCombatCapabilities::BuildFrom` (Session 3) already filtered `RefractionSpells` to the Darkness pool + absorbed-element pools — this batch adds the live-refresh trigger. | feature/bd-energy-unification |
| 2026-05-19 | AI infusion heuristic confirmed working post-Session-5 unification; sites tidied to use `GetCurrentEP`/`GetMaxEP` helpers for divide-by-zero safety. | feature/ai-infusion-tidy |
| 2026-05-21 | Inventory redesign merged — `ULoadoutData` deleted. BD validation references updated: `ValidateBDSpellLoadout` is now shared between `FCombatLoadout` and `FSavedLoadout` (inline on `UInventoryData::SavedLoadouts`); authored-asset BD pool validation goes through `FSavedLoadout::GetValidationErrors`. `InitializeFromAsset` reference in `ApplyBDPoolsIfBroken` removed (method was deleted). | feature/inventory-refactor |
| 2026-05-27 | BD evolution **wear-as-cost** model — primary-slot evolution casts swap full EP for stat-scaled durability wear via `UCrystalManager::ProcessPostCastEvolutionWear`, hooked from `UActionExecutor::ExecuteSpellAsync`. **Innate-source carve-out** retains normal EP cost on L1/L2 Innate-infused evolution casts (the Darkness conversion). `FEvolutionAttachment::ApplyWear` gains `bForceWear` so BD bypasses the per-asset `bCanBreak` gate intrinsically. Between-combat sweep extended via `ULoadoutComponent::ClearBrokenPrimaryEvolution`. Energy Model table refreshed; new Integration Points rows for `CrystalManager`, `LoadoutComponent`, `FEvolutionAttachment`. Formula and constants split out to `CrystalWear.md`. | feature/crystal-wear-substat-modifier |
| 2026-05-28 | Sweep-1 — crystal absorption energy refactored to **% of target MaxEP** (`BD_ENERGY_PERCENT_*` F=10% .. S=70%; `CrystalEffectTable::GetBrokenDarknessEnergyPercent`); was previously flat tier values. Sweep-5 — added `UCharacterDataComponent::GetDisplayElement()` UI helper; stack-line refs corrected (`.cpp:588`/`.cpp:572-586`/`DamageCalculator.cpp:356-371`); stacks now render in the panel's effects list as a synthetic `StatusMultiplierBuff` row (replaces the standalone-text approach); overload EP-text colour bands rescaled into the real `[1.00, 1.30]` window. Known Gaps section captures unbuilt 4.2/4.3/4.4/4.5 with cross-links to `IntegrationGaps.md`. Stack-multiplier prose tightened — it's a **status-buildup** multiplier (matching-element only), not a damage buff. | feature/integration-gaps-sweep-1, feature/integration-gaps-sweep-5 |
| 2026-06-15 | Planned: per-impact energy absorption (energy cost split across impacts proportional to the damage split, on parried/blocked impacts) — arising from reactive per-impact defense; build after Stage 3. See docs/Design/BrokenDarkness_ReactiveDefense.md. | feature/realtime-defense |
| 2026-06-16 | Doc-sync: `UDamageCalculator::GetBDStackStatusMultiplier` was **deleted** (`feature/fix-bd-stack-multiplier`) — the element-gated accessor now lives on the manager as `UBrokenDarknessManager::GetElementStackStatusMultiplier(Element)` and is consumed by `UStatusBuildupManager::AddStatusBuildup` as **step 5c** (`StatusBuildupManager.cpp:383`). Updated §Stacks, the Integration table, and the File Index (DamageCalculator → StatusBuildupManager). **Gap 4.3 closed** — `ProcessOverloadTick` now wires the coupled energy leak: one pre-amplified `Released` value drives both `ServerSpendEnergy` and a self `AddStatusBuildup(..., bSkipBaseStatAmp=true)`; removed it from Known Gaps. | feature/realtime-defense |
| 2026-06-20 | BD spell pools gain the weighted-budget model — per-pool count cap re-pointed to `SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL` (6); `ValidateBDSpellLoadout` gained `(int32 Discount, bool bCheckWeight)` and now also enforces ONE shared `BD_SPELL_BUDGET` (48) across the Darkness pool + all element pools (Σ `SpellSlotEffectiveCost`, mastery-discounted), at the runtime gates only (asset path = count + element). Element-match + `MAX_BD_ELEMENT_POOLS` (≤7) unchanged; `MAX_BD_POOL_SPELLS` retired. See `InnateSpellPoolBudget.md`. | feature/innate-bd-spell-budget |
| 2026-06-18 | **BD representation collapse (arc 1)** — character-created BD is now `InnateElement = Darkness` + `bBrokenDarknessInnate` toggle (was `InnateElement == BrokenDarkness`); both BD paths now share one asset shape (Darkness), differing only in the born marker. `IsBrokenDarkness()` returns the runtime flag **directly** — dropped the `InnateElement == BrokenDarkness` fallback (a reverted born-BD must read false). `bIsTransformed` renamed `bIsFlipped` (accessor `IsTransformed()` kept for BP/API stability). **Silence/Drain fix:** `BarCapTriggerResolver::ResolveTrigger` gains `bSourceIsBrokenDarkness`, computed at the dispatch source in `StatusBuildupManager` before the immunity gate, so a Darkness hit from a BD source → `DrainEnergy`, from a non-BD source → `Silenced`. Legacy `InnateElement == BrokenDarkness` assets PostLoad-migrated → Darkness + toggle (transient until re-saved; BD assets re-saved this arc). `ESpellElement::BrokenDarkness` is **Hidden, not deleted** — Phase 2 deletion deferred (gated on re-save [done] + `InitializeBDPools` loop Max-sentinel [pending]). Arc 2 (BD↔Darkness revert) recorded as next. Updated *Two Paths*, *State Model*, break-roll gates, new *Post-Collapse Status Dispatch* section, Integration table, Known Gaps. | feature/bd-representation-refactor |
| 2026-06-18 | **Absorption rework** — replaced the flat parry/block rates (0.30/0.15) with an Efficiency-scaled, perfect-doubling model: `EnergyAbsorbed = AttackBaseEnergyCost × BaseRate(0.10/0.05) × (1 + GetScalingFraction(Efficiency) × K(8.0)) × PerfectMultiplier(2.0)`. Perfect (parry **or** block) doubles, threaded via `FPendingDefenseContext::bResolvedPerfect` → `OnDefenseResolved` → `CalculateAbsorptionEnergy`. Zero-Efficiency floor is now lower (10%/5%, was 30%/15%), rising past the old rate with investment; max-stat 50%/25%, max-gear ~82%/41%. Removed the dead `OnSuccessfulParry`/`OnSuccessfulBlock` pair + `ParryAbsorptionRate`/`BlockAbsorptionRate` fields. Debug: `wor.BrokenDarkness.Print`. Coefficients TUNABLE. Per-impact absorption (`BrokenDarkness_ReactiveDefense.md` §8c) remains deferred. | feature/bd-absorption-rework |
| 2026-06-22 | **Deterministic strain trigger (BrokenDarknessStrainTrigger, `feature/bd-strain-trigger`, PIE-verified)** — the random `RollForBreak` is superseded by deterministic **strain accrual**: each overreaching cast adds FLAT points `Deficit × STRAIN_PER_DEFICIT_POINT(3.2) × clamp(1+SpellDmg,_,3.0) × clamp(1−Def,0.333,_)` to `AccruedStrain`; break when `AccruedStrain ≥ MaxEP × STRAIN_THRESHOLD_PER_EP(2.0)` → `TriggerTransformation` (same outcome). **MaxEP scales the break threshold, not the per-cast amount** (a tuning fix replaced an initial ÷MaxEP-per-cast form that mis-scaled casts-to-break). **Spells** strain off the spell's requirement deficit + an **additive** infusion bonus (L1 +2 / L2 +4 deficit, so infusing strains even a qualified caster); **abilities** strain off the **active WEAPON's** requirement deficit (the channel — not the ability asset; unarmed no-ops; ability-gate behaviour change documented in *Strain System*). Offensive stats (composed SpellDmg incl. transient) raise strain, durable Defence lowers it, MaxEP is the pool, Luck can skip a cast (shared `LUCK_BREAK_SKIP_MAX`); min-floor = 1-deficit-point baseline. Strain resets on break / revert / combat-start; born-BD never accrues. Debug: `wor.BrokenDarkness.ShowStrain` + shared `ComputeStrainForDeficit` / `GetBreakThreshold`. `RollForBreak`/`GetBaseBreakChance`/`BREAK_CHANCE_*` retained wrapped (rollback). **Clusters:** 1 constants → 2 `AddStrain` + repoint → 3 reset hooks → 4 debug readout. **Mid-arc design change:** the locked design's **tier-strain** curve (S=33.3…) was replaced by the **deficit** model, **multiplicative** infusion by **additive**, and ability **self-requirement** by **weapon-requirement** — see `docs/Design/Completed/BrokenDarknessStrainTrigger.md`. **Persistence deferred** (per-combat reset interim). | feature/bd-strain-trigger |
| 2026-06-21 | **Generic Spell Inheritance arc — BD Model-B single active pool** (`feature/generic-spell-inherit`, PIE-verified). BD absorption is now a single-active-pool **rotation**: `GetActivePool()` = `AbsorbedElements.Last()`, with `Darkness` **seeded** on transform via `SeedBaseElement()` (from `TriggerTransformation` + born-BD `BeginPlay`; element axis only, no energy). Absorbing rotates the active pool, prior pool dormant; absorbing Darkness returns to the base pool. `IsElementCastable`, `ULoadoutComponent::GetAvailableSpells`, and `FCombatCapabilities::BuildFrom` all route through `GetActivePool()` — **dropped** the always-on `Element == Darkness` clause and the Model-A "all absorbed pools at once" append (both now show only the active pool, gated on `IsBrokenDarkness()`). `CanAbsorbElement` is now an **allowlist** (rejects `Generic`/`None`/`Reality`/`BrokenDarkness`-value; accepts the 7 elements + `Darkness`-as-rotation-target). `IsElementCastable` gains a `Generic`-always-castable short-circuit (Generic resolves at cast). Updated *Absorption System*, *Element Access*, *BD Spell Pools*. Full arc (enum `None` append, ~40-site `Generic→None` sentinel migration, the `ResolveSpellCastElement` resolver, cast-boundary wiring, `SpellElementMatchesHost` gates, naming) in `docs/Design/Completed/GenericSpellInherit.md`. | feature/generic-spell-inherit |
| 2026-06-18 | **Forced BD→Darkness revert (arc 2)** — built the BD→Darkness direction of the runtime switch. New `UBrokenDarknessManager::RevertTransformation()` (`BlueprintCallable`): guard `!bIsFlipped` → no-op; else `bIsFlipped=false` → `ExitOverload()` + `ResetStacks()` + clear alignment / `AbsorbedElements` / `LastAbsorbedElement` → `ServerSetBrokenDarkness(false)` → `OnReverted.Broadcast()`. Mirrors `TriggerTransformation`'s structure. New `OnReverted` delegate (reuses `FOnBrokenDarknessTransformed`; separate edge so listeners bind specifically). `ServerSetBrokenDarkness(false)` gained a real body — `CurrentEP=MaxEP` + `OnEPChanged` broadcast (relabels bar Absorb→EP); asymmetric vs the activate branch (which carries EP over), direct field set bypasses the BD EP guard (flag already cleared). `wor.BrokenDarkness.Revert` console command added as permanent debug tooling (reverts the first transformed BD in combat, logs result). UI auto-corrects via existing `IsBrokenDarkness()` + `OnEPChanged` bindings. The Darkness→BD direction (break-roll) is unchanged. The **trigger** that calls `RevertTransformation` (healer / item / interaction) is **not** built — mechanism only; the BD↔Darkness switch is now mechanically complete pending a trigger. Updated the arc-2 Known-Limitations bullet → shipped. | feature/bd-switch |
| 2026-06-21 | **Phase-2 `ESpellElement::BrokenDarkness` value DELETED** (`feature/bd-value-deletion`, PIE-verified). The enum value is gone; BD is represented **only** by `bBrokenDarknessInnate` + `InnateElement=Darkness`. `InitializeBDPools` loop bound moved to the `None` sentinel (`i < (uint8)None`, iterating real elements 0..9); dead PostLoad migration removed; single BD asset re-saved; `None` is now value 10. All dead BD-value branches stripped first (immunity maps, the `GetElementColumn` BD→Darkness alias, `IsAnySpellSource`, `CanAbsorbElement`'s self-reject) — behaviour preserved by live paths. **Reconciliation:** `LastAbsorbedElement` / `GetHybridElement()` **retired** — readers route through `GetActivePool()` (Model-B single source of truth; a fresh BD reports seeded `Darkness`). **Colour collapse:** one BD/Darkness near-black (`0.02`); purple `PURE_BD_PRIMARY`/`PURE_BD_SECONDARY` deleted; `ElementColors::BrokenDarkness` aliased to `Darkness` — *BD IS Darkness; absorb = black-over-element*. **EP/Absorb bar** now tints to the active-pool hybrid colour (`GetHybridSpellColors(GetActivePool()).BlendedColor`) and re-tints on rotation (`HandleBDAlignmentChanged` → `ApplyEnergyBarTint`). Updated *State Model*, *Element Access*, *BD Spell Pools*, *Visual Treatment*, Known Gaps. | feature/bd-value-deletion |
| 2026-06-21 | **Crystal-on-BD rotation + the Reality cleanse** (`fix/bd-item-absorption-element`, PIE-verified). `GrantAbsorptionEnergy` is now element-aware — `(float Amount, ESpellElement Element)` — running `AddAbsorptionEnergy` + `RecordAbsorbedElement` (self-guards `CanAbsorbElement`), so an absorbable crystal **grants energy AND rotates** the active pool. New **`DrainAndRevertToBase(float Amount)`** — the Reality cleanse: `ServerSpendEnergy` (clamped 0) + `SeedBaseElement` (clear `AbsorbedElements`→`{Darkness}`, stays BD) + an **explicit `OnAlignmentChanged` broadcast** (⚠️ `SeedBaseElement` is silent — the manual broadcast is required for the bar to re-tint). Two call sites: `UItemExecutor::ApplyBrokenDarknessBonus` is now a **three-way** (Reality→`DrainAndRevertToBase` / `None`/Quartz→**no-op**, previously granted energy — removed / real→grant+rotate), and `OnDefenseResolved` gains a Reality branch **before** the generic `!CanAbsorbElement` return that drains the would-be-gain (`CalculateAbsorptionEnergy`, perfect-doubles). Generic-resolved-to-Reality arrives as `AttackElement == Reality` → covered. Updated *Absorption System*. Player-facing docs: `docs/archive/Mechanics/Archetypes/{Reality,BrokenDarkness}.md`, `docs/archive/Mechanics/Items.md`. | fix/bd-item-absorption-element |
| 2026-07-20 | Born-BD auto-flip relocated: extracted from `UBrokenDarknessManager::BeginPlay` into a new public idempotent `InitializeBornBrokenDarkness()`, called from the `UCharacterDataComponent::BeginPlay` cascade right after the born-BD flag is seeded. Motivation: the Combat Component C++ Promotion arc made both components native, and the flip read a flag the cascade seeds — so any `BeginPlay` reorder broke it silently, with no error and only on born-BD characters. The `OnEPChanged` binding stays in `BeginPlay` (order-independent, and an owner with null `CharacterData` still gets overload wiring). `TriggerTransformation()` untouched; both guard `bIsFlipped` and stay mutually exclusive. Prose + `SeedBaseElement` call-site references updated throughout. | feature/combat-components-cpp |
| 2026-10-26 | Q-159c: a primary-slot evolution worn down by Broken Darkness is kept broken (Q-159) and regains `REPAIR_PER_BATTLE` after each finished fight (win or loss) (`CrystalBreak::RepairOn` via `ULoadoutComponent::RepairActivePrimaryEvolution`), so its Breakthrough spells come back. Option C (BD wear still destroys it) was not taken. | fix/Q-159c-repair-evolutions |
| 2026-10-26 | B-115 (Q-115): a born Broken Darkness member's absorption pool (absorbed elements, alignment, stacks, consecutive absorptions, EP above max) carries to the next fight of a run: `SnapshotCarriedAbsorption` / `ApplyCarriedAbsorption` (after the base-Darkness seed). Strain, the overload aura and a non-born caster's transformation still reset each fight. | feature/B-115-carry-gear-state |
| 2026-11-02 | B-255 (A15): one `IsInBDForm` check; the character panel and the manager read it (two definitions before); transform / revert keep the character's flag in step. | refactor/B-255-bd-form-check |
| 2026-11-02 | B-287: spec `WoR.Combat.BrokenDarkness` pins ED-39 (resistance row), ED-40 (Guard 5% / Perfect Guard 10% x2 absorption, 30% overload, no absorb from None / Generic / Reality), ED-41 (forbidden cast 25% HP, waived at matching world levels) and SB-06 (stack multipliers, 25% forbidden-cast buildup). No code change. | chore/B-287-broken-darkness-spec |
| 2026-11-03 | B-256b (A17): the three BD console commands (`wor.BrokenDarkness.Print`, `wor.BrokenDarkness.Revert`, `wor.BrokenDarkness.ShowStrain`) share `FindCombatBDManager`; the CrystalManager debug commands share `CrystalManagerDebug::FindDebugCrystal`. Same warnings. `UCrystalManager::GetLoadoutComponent` is now unused (remove after PIE). | refactor/B-256b-interact-hint |
| 2026-11-04 | B-353b: a crystal used on a Broken Darkness character grants absorption energy only if it is a gem; a stone of any kind (Luck, Reflex and Healing included, which the old kind list missed) grants none (CrystalEffectTable::GetBrokenDarknessEnergyPercent, one IsAugmentStoneType predicate). | fix/B-353b-bd-stone-energy |
| 2026-11-08 | B-348c (Q-348b changed by Crown): Broken Darkness persists in and out of the run (`FPartyMember::bBrokenDarkness`, banked at fight end, seeded like a born-BD, saved v21); strain carries through the run (`RunStrain`, `ApplyCarriedStrain`). | feature/B-348c-broken-darkness-persists-cloud (UNBUILT) |
| 2026-11-08 | B-348c review: `BeginPlay` resets no state (it undid the seeding: the character component runs its BeginPlay first); a break or revert writes the member's record at once; any Broken Darkness character carries its absorption pool. A born Broken Darkness character starts each fight in it (its nature). | feature/B-348c-broken-darkness-persists-cloud (UNBUILT) |
| 2026-11-30 | B-658 (assessment finding #3): out of a fight a Broken Darkness member's EP reads what its next fight starts with: `FPartyMember::IsBrokenDarkness` (born, or `bBrokenDarkness` since a break: the pawn's seed) and `FPartyMember::GetShownEP` (the carry, else 0 for Broken Darkness, else MaxEP), used by the hub card, the game menu and the party screen. | `fix/B-658-hub-card-bd-ep` |
| 2026-12-01 | S-16b (D-289 point 5): the existing crystal path (`ItemExecutor::ApplyBrokenDarknessBonus`, tier % of MaxEP) is kept as the rule and now has its Rules row, ED-40b; a Broken Darkness member also starts each run with 2 run-only element crystals from the starter list (`WoRGateKit::PickBrokenDarknessCrystals`, `StartKitRules::BROKEN_DARKNESS_CRYSTALS`). | feature/S-16b-bd-crystal-energy |
| 2026-12-01 | S-19: the 2 run-only crystals go to every Broken Darkness member, not only one with a kit row (`StartRunGearAndGold` no longer checks `Kits.Contains`); spec `WoR.Trial.ClassDefaults`. | `fix/S-19-run-shop-fixes` |
| 2026-12-01 | S-42 (D-294): guard absorption raised: `BrokenDarknessConstants::BLOCK_BASE_RATE` 0.05 to 0.50, `PARRY_BASE_RATE` 0.10 to 0.50 (a Perfect Guard keeps its x2, so 100% of the attack's EP cost). Cost base, Efficiency multiplier (`ABSORPTION_EFFICIENCY_K` 8), overload and the no-absorb elements unchanged. Spec `WoR.Combat.BrokenDarkness` ED-40 case on a 40-EP hit (fits the pool, so overload doesn't clip it). | fix/S-42-bd-absorb-rates |
| 2026-12-01 | S-43 (D-295): `CalculateAbsorptionEnergy` multiplies the guard rate by `GetMindAbsorptionFactor(GetWorldMind())` = 1 + `ABSORPTION_PER_MIND_LEVEL` (0.10, TODO tune) x the live run Mind level (`LiveWorldMind`, `SeedWorldStats`). Stacks with D-294's rates and the Efficiency multiplier; crystals (ED-40b) unchanged; `DebugLogAbsorption` prints Mind and its factor. Spec: Mind 1 / 7 give x1.1 / x1.7. | fix/S-43-bd-mind-absorb |
| 2026-12-01 | S-51 (D-299): `BLOCK_BASE_RATE` and `PARRY_BASE_RATE` 0.50 to 0.25 (a Perfect Guard, x2, is 50% of the cost); Mind (D-295) and Efficiency unchanged. `GetOverloadCapacity` = MaxEP x (`OVERLOAD_CAPACITY_FRACTION` 0.30 + `OVERLOAD_ROOM_PER_SPIRIT_LEVEL` 0.05, TODO tune, x `GetWorldSpirit()`); its users are the two `AbsoluteMax` caps (`ApplyCarriedAbsorption`, `AddAbsorptionEnergy`); the HUD overload text shows EP as a share of MaxEP (`BattleHUDView::FormatAbsorbLine`) and needs no change. Spec `WoR.Combat.BrokenDarkness`: 25% / 50% rates, Spirit 1 / 7 give 35% / 65% room. | `feature/S-51-bd-energy-pillars` |
| 2026-12-01 | S-50: `wor.BrokenDarkness.Print [index | name]` lists the combatants with a manager (every `ACombatCharacter` has one, `CombatCharacter.cpp:34`) and with no argument picks the first Broken Darkness member, not the first manager (it printed You); `FindCombatBDManager` takes the pick, so Revert / ShowStrain also prefer a Broken Darkness member. Spec `WoR.UI.CommandMenu.Keys`: a Broken Darkness caster reaches a Refraction target pick by keys and pad; at 0 EP (its fight start, `ResetToMax`) its spells are greyed. | `fix/S-50-bd-cast-keys` |
| 2026-12-02 | S-55: `FCombatLoadout::GetBDCastPool` gives the pool a BD casts from: the active element's pool when it holds a spell, else the Darkness pool. `FCombatCapabilities::BuildFrom`, `ULoadoutComponent::GetAvailableSpells` and `UBrokenDarknessManager::IsElementCastable` read it. Before, absorbing an element with no authored pool (the QA party's ringless BD Refractor guarding the Water Lord) emptied the Refractions list and greyed Skills at 44 EP. Spec in `CommandMenuKeysSpec`. | `fix/S-55-bd-cast-pool` |
| 2026-12-02 | S-56 (D-301 points 1-2): `GetBDCastPool` returns its list by value and adds a copy of each Generic Darkness-pool spell to the active element's list; `ResolveSpellCastElement` checks that list first, so a copy casts as the absorbed element (before, a Generic spell resolved by first match, Darkness pool first). Copies are never stored, so the 48 budget, inventory, give and dismantle see only the original. The S-55 It now expects the Water copies to cast as Water. Point 3 (menu groups) held for Crown. Spec `WoR.BrokenDarkness.GenericCopies`. | `feature/S-56-bd-generic-copies` |
| 2026-12-02 | S-56 (D-301 point 3): the Darkness pool stays castable beside the absorbed element's list (`IsElementCastable`; `FCombatLoadout::GetBDCastableSpells` feeds `GetAvailableSpells`, the AI and `CanUseSpell`). `FAction::BDCastPool` (carried by `FCombatPickRequest`) is the pool tab a spell was picked from; `ResolveSpellCastElement` casts a Generic spell from the Darkness tab as Darkness, else the absorbed list first. | `feature/S-56-bd-generic-copies` |
| 2026-12-02 | S-57 (D-301.2b): `GetBDCastPool` stops adding copies once the list holds `MAX_EQUIPPED_SLOT_POOL` (6); own spells first, copies in pick order, so a full pool shows none and the latest-picked copy goes first. Spec in `BDGenericCopiesSpec`. | `fix/S-57-pie-fixes` |
| 2026-12-02 | S-61: `wor.BrokenDarkness.Print` also runs `UGenericSpellResolveDebug::PrintBDPools` (the pools and the Casts from line). A Generic copy's name in an element tab stays Dark <Element> <Name> (`USpellData::GetDisplayName`); the S-56 checklist was corrected. | `fix/S-61-field-appraise-party-pages` |
| 2026-12-07 | S-100 (Q-S99, Crown): no passive EP for a BD (`TurnStartEnergy::Apply` refuses it); `ServerGainEnergy` lost its BD early-out, so items, Energy Restore, Restore EP %, Absorb and drains feed it (a gain never lowers an overload); a rest or revive keeps its EP (`SetMemberVitalsFull(..., bKeepBrokenDarknessEP)`); the born seed starts a run at 0 or the Void Market's `BrokenDarknessStartEP` share. | `feature/S-100-bd-ep-run` |
| 2026-12-07 | S-100b (Q-S99, Crown: run-start EP is Darkness EP): no change needed: the born seed already sets the active pool to Darkness (`SeedBaseElement`) and Darkness stays castable; the TODO is a comment now and `WoR.Combat.BrokenDarknessPersists` checks it. | `chore/S-100b-bd-start-darkness` |
