# Party System

## Overview

The party is the player-side roster as a **first-class runtime entity**: a
session-scoped object that survives every level transition and is the authority on
who fights on the player's side. It replaces the old model where the battle stage
sourced its player team from a placed actor or a hardcoded single pawn.

Shape as of Arc 1 (Foundation):

- **Session-scoped** — the party lives on the `GameInstance`, so it survives the
  hub → trial → battle → trial `OpenLevel` chain that destroys every actor.
- **Assembled at the hub** — the party is assembled at the hub and persists through
  combat. Characters found during a trial can join for that run only (D-003 / D-026);
  today recruitables are only placed in the hub, and nothing stops a mid-run recruit.
- **Player-controlled by default** — a solo player enters as a party of one; members
  are Player-controlled unless set to AI (D-004).
- **Max 3 active, no reserves** — `PartyConstants::MAX_PARTY_MEMBERS`. A dead
  member is out until revived.

This document covers Arc 1's plumbing. Encounter composition, ghost battles, and
typed enemy pools are later arcs — see `docs/Design/EncounterCompositionSystem.md`.

## `UParty` (UObject)

A `UObject`, not a `USTRUCT`. Two reasons:

- `UBattleConfigComponent` holds a `TWeakObjectPtr<UParty>` back-reference, and
  `TWeakObjectPtr` only accepts `UObject` subclasses.
- It gives the party real identity and somewhere to grow replication.

Fields: `DisplayName` (FText, "<Leader>'s Party" by default), `Leader`
(`TWeakObjectPtr<APlayerController>` — weak because `OpenLevel` recreates the PC),
and `TArray<FPartyMember> Members`.

⚠️ **Outer must be the `GameInstance`, never the world.** A world-outered `UObject`
is destroyed by `OpenLevel` — the same trap `UTrialRunSubsystem` documents for
runtime-created `CharacterData` — and the party would silently empty on the first
transition. `UPartySessionSubsystem` creates parties with `GetGameInstance()` as
outer for exactly this reason.

## `FPartyMember` (slot struct)

One member slot, **not two parallel arrays**:

```cpp
USTRUCT(BlueprintType)
struct FPartyMember
{
    TSoftClassPtr<ACombatCharacter> PawnClass;      // authored identity
    TObjectPtr<UCharacterData>      CharacterData;  // resolved at invite time
};
```

The pawn class is the authored identity; the `CharacterData` is resolved from that
class's CDO when the member is invited and cached (hard ref) so the battle stash —
which takes `TArray<UCharacterData*>` — does not re-load the class mid-transition.
Keeping the two in one struct means they cannot drift out of sync, which a
parallel-array shape could not enforce.

## `UPartySessionSubsystem` (UGameInstanceSubsystem)

`UGameInstanceSubsystem`, GameInstance-scoped for the same reason
`UTrialRunSubsystem` is: the party must outlive the level swaps. Holds
`TArray<TObjectPtr<UParty>>` (hard refs — the subsystem owns party lifetime; an
array, not a single pointer, because multiplayer adds remote parties, though Arc 1
only ever fills index 0).

Key methods:

- `GetLocalParty() const` — pure query, returns null when none exists yet.
- `EnsureLocalParty(PC, PawnClass)` — get-or-create (non-const).
- `IsTrialPartyMember(Actor)` — data-based membership test (compares the actor's
  `UCharacterDataComponent->CharacterData` against `Party->Members[].CharacterData`).
  See the Identity Model note below.
- `GetMemberSlotByData(CharacterData)` — slot index of the first member with that
  asset, or `INDEX_NONE`. The lookup `IsTrialPartyMember` is built on.
- `InviteMember` / `DismissMember` / `SetDisplayName` / `RebindLeader`.
- `OnPartyChanged` (`FOnPartyChanged`, `BlueprintAssignable`) — multicast, fires on
  every composition change: `CreateSoloParty`, `InviteMember` success,
  `DismissMember` success. Carries the `UParty*`; consumers re-read state on fire
  rather than trusting the payload to be a diff.

⚠️ `DismissMember(0)` is **refused** — slot 0 is the party leader. Use
`RebindLeader` to change leadership.

### Config-driven default pawn

A `UGameInstanceSubsystem` has **no asset or Blueprint** for a designer to edit, so
`EditDefaultsOnly` on it would compile and be permanently unreachable. The idiom is
`UCLASS(Config = Game)` + `UPROPERTY(Config)`, authored in `DefaultGame.ini` — the
same pattern `UTrialRunSubsystem::HubLevel` uses:

```ini
[/Script/world_of_refraction.PartySessionSubsystem]
DefaultSoloPawnClass=/Game/Blueprints/Characters/Base/BP_TestCharacterBase.BP_TestCharacterBase_C
```

### Lazy-create flow

`EnsureLocalParty` creates the solo party on demand, resolving the member pawn class
through a chain:

```
passed-in PawnClass  →  PC->GetPawn()->GetClass()  →  DefaultSoloPawnClass  →  fail (log error, return null)
```

⚠️ **It must be called where the player possesses their REAL character** — the hub
or trial — **not at battle bootstrap.** By
bootstrap time `AGameModeBase` has already given PC0 a pawn from the *battle level's*
`DefaultPawnClass`, so the `PC->GetPawn()->GetClass()` link would capture the stage
default instead of the player's character. This is invisible today only because the
hub, trial, and battle GameModes happen to share a `DefaultPawnClass`.

Leadership resolves from `GetPlayerController(this, 0)`, **not** the triggering
pawn's controller — since every `ACombatCharacter` auto-possesses an
`ACombatAIController`, an AI companion tripping the encounter has no
`APlayerController` to offer. Leadership is a session property, not a
whoever-walked-in property.

### Party creation ordering

Creation moved from lazy encounter-sphere creation to **hub possession**
(`AWoRHubController::OnPossess` calls `EnsureLocalParty` since B-158; before that the
`BP_HubPlayerController` graph called it in BeginPlay — that node is deleted in the B-158 editor step).
Recruiting happens in the hub, before any encounter fires, so the party must exist
first; a recruitable's `InviteMember` with no party would warn and drop the invite.

`UEncounterComponent::HandleOverlap` still calls `EnsureLocalParty`, but on the
get-or-create's *get* path it is now effectively a **leader rebind**: `OpenLevel`
destroyed the `PlayerController` the hub bound, and the encounter re-points
`Leader` at the current PC0. The lazy-create branch survives as a fallback for a
trial entered without hub party creation.

Two entry points, both valid:

- `EnsureLocalParty(PC, PawnClass)` — the BP-facing default. A null/unconnected
  `PawnClass` routes through the `PC pawn → DefaultSoloPawnClass` config fallback,
  so the config stays the single source of truth.
- `CreateSoloParty(Leader, LeaderPawnClass)` — remains valid but requires an
  explicit class; callers duplicate the config value to use it from BP.
  Consolidation is banked (see TODOs).

## `UPartyInteractionComponent` (UActorComponent)

Walk-up-E invite/dismiss on hub NPCs (Party Assembly POC). Drop on a
`BP_CombatCharacter_*` Blueprint; every placed instance becomes recruitable.

- **Sphere trigger created in `BeginPlay` via `NewObject`** — not the constructor
  — attached to the owner's root and registered, because the component may be
  added to an already-constructed actor where no constructor-time attach point
  exists. Collision profile mirrors the merchant/door triggers. `EndPlay` unbinds
  the overlap handlers and destroys the sphere.
- **`FindNearestInRange(APawn*)` is an overlap query**, not a `TActorIterator`
  sweep: the trigger sphere IS the range, single source of truth, no duplicated
  distance check. Signature matches `AMerchantInteractable::FindNearestInRange` /
  `ATrialDoor::FindNearestInRange` so the hub controller wires all three the same
  way.
- **`IsWithinViewCone` facing filter** (private static): compares camera forward
  (`GetPlayerViewPoint` when a controller exists, pawn transform fallback) against
  the direction to the target. `ViewConeThreshold`: `0.0` = anywhere in front
  (default), `1.0` = must look directly at, `-1.0` degenerates to always-true.
- **`Interact()` resolves membership via `GetMemberSlotByData`** on the owner's
  `CharacterData`: `INDEX_NONE` → `InviteMember(owner class)`, else
  `DismissMember(slot)`. Slot-0 leader protection is the subsystem's — no
  special-casing in the component.
- **Debug hint (Green, `GetUniqueID()`-keyed) runs parallel to
  `OnAvailabilityChanged`.** The hint is PIE feedback until the party UI ships;
  the delegate is the UI's binding point. Interact() refreshes the hint in place
  so the invite/dismiss verb flips without leaving the trigger.

### Hub interaction arbitration

`BP_HubPlayerController`'s `IA_Interact` (Started pin) is **sequential priority —
merchant → trial door → party — not nearest-wins**: each branch is
`FindNearestInRange` → `IsValid`, with the next class hung off `Is Not Valid`.
Merchant and door have no facing filter yet, so inside their trigger bounds they
win regardless of where the player looks. **Recruitable placement must clear
merchant/door trigger bounds** — this is why `Recruitable_Fire` sits at X −300
instead of the surveyed −500 (the trial door's scaled trigger box would have
swallowed E in the overlap band).

## Two-layer model: Trial Party vs Battle Party

The party splits into two layers:

- **Trial Party** — `GetLocalParty()`, session-scoped. The full roster the player
  brought into the trial. Survives every transition.
- **Battle Party** — the **subset of the Trial Party present when the encounter join
  window closes**. Derived per-encounter by `UEncounterComponent`, handed to
  `ABattleGameMode` via the stash, and not persisted. `BattleGameMode` fails loudly
  on an empty Battle Party rather than falling back to another roster source, and
  cross-checks Battle against Trial (`"Battle Party N of Trial Party N"`), warning if
  Battle exceeds Trial.

Anyone else inside the arena sphere is a **spectator** — the "not a Trial Party
member" filter (`IsTrialPartyMember`) rejects them from the Battle Party by
comparing their `CharacterData` against the roster. The join window is therefore not
dead code: it is the mechanism that derives Battle Party from Trial Party.

⚠️ **POC limits (Arc 1):**

- The Trial Party is created *from* the triggering pawn's class, whose CDO supplies
  the same `CharacterData` the pawn instance carries, so the membership gate cannot
  reject the *triggering* pawn — it is real code exercising an always-passing path
  for that one actor until Arc 2 ships hub party assembly. The join-window gate
  (`HandleJoin`) can already reject, since a joiner need not be on the roster.
- Identity is the **`CharacterData` asset**, so two members sharing one asset are
  indistinguishable. Per-instance identity arrives with the Arc 2 grid work (each
  member picks an exclusive row slot, which needs per-instance identity on
  `UBattleConfigComponent`).

## Identity Model

**A party member's identity is its `CharacterData` asset**, not its pawn class.

- **Solo (today)** — `FPartyMember.CharacterData` *is* the identity. `PawnClass` is a
  spawn detail: it says how to put a body in the world, not who that body is.
  `GetMemberSlotByData` and `IsTrialPartyMember` both key off the asset.
- **PvP / duplicates (future)** — two members backed by the same asset are
  indistinguishable under this model, and a networked match needs per-instance and
  per-user identity. That is a separate arc; do not retrofit it onto `CharacterData`
  comparison.
- **Level-designer override** — a placed instance can override its
  `CharacterDataComponent->CharacterData` in the Details panel, diverging from its
  Blueprint CDO. Data-based lookup treats that instance as the **overridden**
  character, not the CDO character. **This is a feature, not a bug**: the designer
  said who this actor is, and the roster comparison honours it. Class-based lookup
  used to get this wrong in the permissive direction.

Identity is the **asset pointer**, not its contents — two assets with identical
stats are still two characters. Concrete consequences (Cluster 3 survey):

- **Player/Generic collision — RESOLVED.** `BP_TestCharacterBase` and
  `BP_CombatCharacter_Generic` used to share one asset (originally
  `DA_Character_GenericLord`, briefly `DA_Character_Template`), making a placed
  Generic recruitable **identity-equal to the player** — the hint read "dismiss"
  and Interact() hit the slot-0 guard. Now split: the player's base uses
  `DA_Character_Template`; `BP_CombatCharacter_Generic` overrides **explicitly**
  with `DA_Character_GenericLord` (an explicit override, not inheritance — an
  inherited value silently tracks any future base repoint, which is exactly how
  the collision happened). Generic is a recruitable identity in its own right.
- `BP_CombatCharacter_Darkness`'s CDO carries `DA_Enemy_Darkness` — an
  **Enemy-origin** DA on a player-family Blueprint. Excluded; content fix banked.
- **Invite/hint asymmetry (known gap):** `InviteMember` resolves `CharacterData`
  off the class **CDO**, while the component's hint text and membership check read
  the **instance**. A designer's per-instance `CharacterData` override is
  therefore ignored by the invite even though the hint names the overridden
  character. Harmless while no placed recruitable overrides its data; an
  instance-taking invite path fixes it properly.

## Integration Points

- `UEncounterComponent::HandleOverlap` — calls `EnsureLocalParty`, then gates Battle
  Party membership on `IsTrialPartyMember` (data-based; the actor's
  `UCharacterDataComponent` is already guaranteed present by the `IsPlayerCombatant`
  pre-guard). `HandleJoin` applies the same gate to arena joiners.
- `ABattleGameMode` — reads `GetPendingBattleParty()` for the player side (enemy
  roster still comes from the encounter, not the party); empty-party abort +
  cross-check.
- `UBattleConfigComponent` — holds the `TWeakObjectPtr<UParty>` back-reference per
  spawned combatant.
- `ACombatCharacter` — `AutoPossessAI` makes engine possession authoritative, which
  is what lets an AI companion be a `Player`-origin character under a bot controller.
- `BP_HubPlayerController` — creates the party at BeginPlay (`EnsureLocalParty`)
  and owns the three-way `IA_Interact` arbitration (see Hub interaction
  arbitration). `UPartyInteractionComponent::OnAvailabilityChanged` is the party
  UI's future binding point.

## Known Limitations / TODOs

- No party assembly UI — Arc 2. Solo-of-one is the only shape Arc 1 produces.
- AI companion fill deferred to Arc 2.
- `CharacterData`-keyed membership (see Identity Model) — per-instance identity with
  the Arc 2 grid; per-user identity with PvP.
- Multiplayer invite (second `PlayerController` joins the local party) is a stub.
- B-346: an AI seat's difficulty is not saved yet (`FPartyMember::AISeatDifficulty`, TODO B-348); after a load every AI seat is back at Medium. The seat flag itself survives through the mirrored `bPlayerControlled`.
- B-346: `SeatRules` (co-op rotation) is covered headless only (`WoR.Party.Seats`) until B-232 brings co-op seats and their per-fight rotation counter.
- Invite/hint asymmetry on per-instance `CharacterData` overrides (see Identity
  Model).

### Banked

- **Darkness recruitable DA fix** — `BP_CombatCharacter_Darkness` still carries the
  Enemy-origin `DA_Enemy_Darkness`. (The Generic half of this chore is resolved —
  see Identity Model.)
- **Element-specific spell authoring** — 7 of 9 elements have zero spell assets
  (only Fire 18 / Water 17 exist); the 6 new element lords run Generic-pool kits
  that resolve at cast. Its own content arc.
- **Four orphaned inventories** — `DA_Inventory_Fire/Water/Darkness/BD` exist but
  their lords still point at `DA_Test_Inventory`; repoint or delete.
- **Pool spell targeting** — all 15 Generic pool spells are authored
  `targetType=Enemy`, including the heals and buffs (Mend, Restore, Grace…).
- **Merchant + trial door view-cone migration** — adopt the facing filter so hub
  arbitration can become look-based instead of pure priority.
- **`CreateSoloParty` / `EnsureLocalParty` consolidation** — one entry point once
  the hub-BeginPlay path is the proven default.
- **Character switching** — possession-based; switching swaps slot contents so
  slot 0 keeps meaning "you".
- **Per-character saved record** — gear, cosmetics, progression between the
  immutable template asset and the live component; folds into Persistence.
- **Cosmetics-vs-gear reset policy** — gated on the roguelite run model.

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-10-27 | B-076 (D-026, Q-076): run-only members. `FPartyMember::bRunOnly` / `RunWeapon` / `RunRing`; `UPartySessionSubsystem::InviteRunMember` (full HP/EP), `DismissRunMembers` (called by `UTrialRunSubsystem::ExitTrial` and a dropped run save), `SetRunMemberGear`; the recruit toggle invites run-only while a trial run is active; `UInventoryComponent::DrawSharedGear` banks nothing for a run-only member and builds its one loadout from the given pieces; saved only with a run. Console `wor.Party.RecruitForRun`; gear buttons on `wor.UI.PartyControl`. Spec `WoR.Party.TrialRecruit`. | feature/B-076-trial-recruits |
| 2026-10-27 | B-132: `UParty::LeaderPlayer` (the leader's `ULocalPlayer`, which survives OpenLevel), `SetLeader`, `ResolveLeader(World)`: the leader is found again in each level and never defaults to player 0. Read by `CurrencyWallet` (the party wallet), `ABattleGameMode::ResolvePartyLeader` (start spot, rebinds the party; a battle map with no party falls back to the first local player with a warning) and `UEncounterComponent` (the player who walked in, or an AI companion's party leader). TODO(co-op): a remote leader needs its PlayerState id. | fix/B-132-no-player0-lookups |
| 2026-10-26 | B-150 (D-043): a member dead at a fight's end is named fallen (`FPartyMember::IsFallen`, the carried zero HP that `GetLivingMemberCharacterData` already filtered). `UPartySessionSubsystem::ReviveFallenMembers` (rest spot: fallen back at full HP/EP, standing untouched) and `IsMemberFallen`; `SetMemberVitalsFull` shared with `SetAllMembersFull`; console `wor.Party.ReviveFallen`; the placeholder party screen tags fallen members and has a Rest button. `ReviveFallenMembers` broadcasts `OnPartyChanged` so the party HUD shows the revive. Trial entry (`SetAllMembersFull`) and hub return (`ClearAllMemberVitals`) still reset every member, fallen ones too: each trial is a fresh run. Spec `WoR.Party.Fallen`. | feature/B-150-fallen-members |
| 2026-10-26 | B-071 (D-003/D-004/D-016/D-026/D-044/D-045): `FPartyMember::bPlayerControlled` (leader always Player, `PartyConstants::LEADER_SLOT`) and `UParty::bLetAIFinish`, set through `UPartySessionSubsystem::SetMemberPlayerControlled` / `SetLetAIFinish` (console `wor.Party.SetControl`, `wor.Party.LetAIFinish`, `wor.Party.Print`; placeholder screen `wor.UI.PartyControl`). `ABattleGameMode` spawns each member as its own `PawnClass`, sets the per-fight `UCharacterDataComponent::bPlayerDriven` from the setting, and leaves a gearless Generic/Resonator out (`CanEnterCombat`). `CombatControl::IsPlayerDriven` (possession or the flag) answers turn routing, AI defence and the local defender. In battle: Let AI Play menu button and `wor.Combat.SwitchControl` (D-026); take-over when your fighters fall (D-045). Spec `WoR.Party.IntoBattle`. | feature/B-071-party-into-battle |
| 2026-10-26 | B-075: `UPartySessionSubsystem::InviteMemberWithData(PawnClass, Data)`; the recruit toggle (`UPartyInteractionComponent::Interact`) invites with the placed pawn's own CharacterData, so a pawn overriding its class default joins as itself and can be dismissed. `ATrialDoor::EndPlay` clears its interact hint. Spec `WoR.Party.RecruitData`. | fix/B-075-small-fixes |
| 2026-10-26 | B-115: `FPartyMember::CarriedGear` / `CarriedAbsorption`; `SetMemberCarriedState` / `GetMemberCarriedState`; cleared by `SetAllMembersFull` and `ClearAllMemberVitals`. | feature/B-115-carry-gear-state |
| 2026-07-21 | Clusters 2–3 (Arc 1.5a interaction + content): new `UPartyInteractionComponent` (BeginPlay `NewObject` sphere, overlap-query `FindNearestInRange`, `IsWithinViewCone`, invite/dismiss toggle via `GetMemberSlotByData`); `EnsureLocalParty` made `BlueprintCallable`, party creation moved to hub BeginPlay; recruitable trio (Resonator/Fire/Water) placed in TestLevel_Nav with a third `IA_Interact` arbitration branch; Identity Model extended with concrete asset-collision consequences; invite log prints occupancy. Follow-up same day: player/Generic identity collision resolved (`DA_Character_Template` for the base, explicit `DA_Character_GenericLord` override on `BP_CombatCharacter_Generic`); Banked list swept (element spell authoring, orphaned inventories, pool-spell targeting, character switching, per-character record, reset policy). | feature/party-assembly-poc |
| 2026-07-21 | Cluster 1 (Arc 1.5a plumbing): `FOnPartyChanged` multicast delegate broadcast from `CreateSoloParty` / `InviteMember` / `DismissMember`; new `GetMemberSlotByData`; `IsTrialPartyMember` migrated from pawn-class to `CharacterData` comparison; slot 0 protected from `DismissMember`. Added the Identity Model section. | feature/party-assembly-poc |
| 2026-07-20 | Initial documentation. Encounter Composition Arc 1 (Party Foundation, merged `e5908739`): `UParty`, `UPartySessionSubsystem`, `FPartyMember`, the config-driven `DefaultSoloPawnClass`, the `EnsureLocalParty` lazy-create chain, and the two-layer Trial Party / Battle Party model. | feature/encounter-composition-arc1 |
| 2026-10-27 | B-221 (Q-091 changed by Crown): a piece another party member wears isn't selectable for the rest: `UInventoryComponent::IsWornByOtherMember`, `GetSelectableWeapons` / `GetSelectableRings`; `UInventoryDebug` tags it. The clash-on-activate step is flagged obsolete (B-221b keeps a saved slot empty while worn). Spec `WoR.Pool.SharedGear`. UNBUILT (cloud). | feature/B-221-worn-gear-leaves-inventory |
| 2026-11-02 | B-221 (Q-091 changed by Crown): `UInventoryComponent::GetSelectableWeapons` / `GetSelectableRings` leave out gear another member wears (`IsWornByOtherMember`); the inventory debug print tags it. The pickers and equip setters move onto them with B-221b. | feature/B-221-worn-gear-leaves-inventory |
| 2026-11-02 | B-227 (co-op): `UTrialRunSubsystem` moves levels with `World->ServerTravel` (seamless; only the host travels, Q-227) instead of `OpenLevelBySoftObjectPtr`; new `AWoRGameState`; `net.AllowPIESeamlessTravel=1`. The hub Blueprint game mode still needs seamless travel + `AWoRGameState` in the editor (B-240). | feature/B-227-seamless-travel |
| 2026-11-03 | B-321 (D-117, Q-321): per-character gear. `UPoolSubsystem::GearOwners` (GUID -> character key; `GetGearOwner` / `SetGearOwner` / `AssignUnownedGear`) says who owns each piece; `BankStartingGear` sets the owner. `UInventoryComponent::DrawSharedGear` draws only the member's own pieces (a run-only recruit draws the whole armoury, `bDrawsWholeArmoury`); a piece from before D-117 goes to its wearer, else the party leader (logged). New pieces go to the member who got them (a run-only recruit's to the leader). `AdoptPresetOnlyGear` adopts the member's own copy even when another member has one. OBSOLETE, delete after PIE: wearers / `FPoolGearClash` / `NoteClashes`, `ClaimActiveSharedGear`, B-221's `IsWornByOtherMember(Of)` / `GetSelectable*`, `LoadoutComponent::IsWornByAnother`, the party panel's clash lines. `wor pool` dump lists owners. Spec `WoR.Pool.SharedGear` rewritten |
| 2026-11-03 | B-346 (Q-21-audit): seats. `SeatRules` (who commands a turn: AI seat → AI; claimed → its player; unclaimed → the side's players in rotation, headless until B-232). `FPartyMember::bAISeat` / `AISeatDifficulty` (default Medium); `UPartySessionSubsystem::SetMemberAISeat` / `SetMemberAISeatDifficulty` refuse the leader and any change while a fight runs. `bPlayerControlled`, `bLetAIFinish`, `SetMemberPlayerControlled`, `SetLetAIFinish` OBSOLETE (the setter forwards; the flag stays mirrored for the save). Battle: no takeover, no Let AI Play button; an AI seat plays at its own difficulty. Debug: `wor.Party.SetAIDifficulty`. Specs `WoR.Party.Seats`, `WoR.Party.IntoBattle`. Unbuilt (cloud). | feature/B-346-party-seats |
| 2026-11-04 | B-346 built and tested on the desktop; merged into dev. | feature/B-346-party-seats |
| 2026-11-04 | B-158 (D-076 = A): `AWoRHubController::OnPossess` calls `EnsureLocalParty` (`LocalPartyPawnClass`, `bEnsureLocalPartyOnPossess`); `AExplorationPlayerController` retired (OBSOLETE). The Blueprint's own `EnsureLocalParty` call is the editor step (`docs/PIE/B-158.md`); until then the get-or-create runs twice, harmlessly. | feature/B-158-one-hub-controller |
| 2026-11-04 | B-232 (D-129, Q-21-audit, Q-232): `URunStateComponent` on `AWoRGameState` replicates the run and the side's roster (copied from the subsystems at level start; `Get*` reads fall back to them offline); `AWoRPlayerState::ClaimCharacter` (its pawn's character; replicated, kept over seamless travel); `ControlsActor` follows the seat rule for roster members; `ProcessEndOfTurnEffects` moves the rotation. Spec `WoR.Net.RunState`. Written unbuilt in a cloud session. | feature/B-232-run-state-party |
| 2026-11-04 | B-232 built and tested on the desktop (dev merged in: B-346's `SeatRules.h`; `ControlsActor` keeps B-229's `bFromClient` for non-pawn combatants off the roster). Reviewer (Sonnet) on the desktop: four must-fixes applied (the roster was a one-time snapshot, now it follows the party through OnPartyChanged; the AI seat read the old bPlayerControlled field, now B-346's bAISeat; two players could claim one character, now refused; claims were never released, now a pawn swap releases the old one) and should-fixes (the rotation restarts each fight, seats ordered by player id, a pawn set before BeginPlay is claimed, the GameState debug string prints the run state; Q-232b records the three defaults); 202 green + validation 0 new after them. Also fixed on the desktop: the spec's test controllers spawned a plain PlayerState each that took a seat. Merged into dev. | feature/B-232-run-state-party |
| 2026-11-04 | B-360 (D-150, Q-360, Q-360b), slice 1: `URunStateComponent::GetCommander` without the rotation (an AI seat is AI, a claimed member its player's, an unclaimed one the host's; `RotationIndex` / `NoteTurnTaken` / `ResetRotation` OBSOLETE); join requests on the run state (`RequestJoin` from `AWoRPlayerState::RequestJoin` / `ServerRequestJoin`, `AcceptJoin` / `RefuseJoin`, `GetFreeAISeats`; `wor.Party.RequestJoin` / `PrintJoinRequests` / `AcceptJoin` / `RefuseJoin`); `UPartySessionSubsystem::ReplaceAISeatWithPlayer` (the leaving AI member's owned gear and pouch go to the leader); placeholder `UJoinSeatWidget` (`wor.UI.JoinSeat`). Separate copies of one character: B-360b. Reviewer (Sonnet) on the desktop: three must-fixes applied (a joiner who left after asking took the seat anyway, so its gear moved to a character nobody claimed; nothing refused a requester that already had a seat; gear the give API refuses, an evolution, stayed with the departed seat) and should-fixes (the request leaves the list before the party broadcast, the joiner keeps the seat's formation cell and run-only flag, a request during a fight is refused, SeatRules' rotation marked OBSOLETE, specs for the sword changing owner, a seated requester and the host's refusal); 133 green + validation 0 new after them. Merged into dev. | feature/B-360-coop-party |
| 2026-11-04 | B-360b (D-150 point 2, Q-360b, Q-360c): member identity. `FPartyMember::MemberId` (minted on invite, AI-seat replacement and restore) and `bKeyedByMember` (a later copy of a character already in the party; the first copy keeps the asset-path key): `UPoolSubsystem::GetCharacterKey(const FPartyMember&)` gives `<path>#<id>` for a keyed copy, `GetCharacterKey(const UCharacterDataComponent*)` the pawn's member key. `UCharacterDataComponent::PartyMemberId` (replicated) is stamped by `ABattleGameMode::SpawnCombatant` (the n-th equal living battle entry is the n-th copy, `GetNthMemberSlotByData`); the vitals carry, the end-of-fight snapshot, the formation and the run levels resolve by `GetMemberSlotOf` (a stamped pawn whose member left: no slot). `AWoRPlayerState::ClaimMember` / `ClaimsMember` by id (the roster entry carries `MemberId`; `GetCommander` reads it; `RefreshRoster` releases claims on members that left); the duplicate guards in `InviteMemberInternal`, `ReplaceAISeatWithPlayer` and `RequestJoin` are gone. Save v14. Level drops stay under the first copy's key until B-360c. Reviewer (Sonnet) on the desktop: no must-fix; should-fixes applied (a stamped pawn whose member left resolves to no slot, never another copy's; the battle maps the n-th living copy; claims on members that left are released on the roster refresh; a hub pawn claims the first copy only for a player with no seat yet; member ids and key form in the party and run-state prints; a copy's victory levels stay under the first copy's key until B-360c; the first-copy-leaves edge recorded under Q-360c); 204 green + validation 0 new after them. Merged into dev. | feature/B-360b-member-identity |
| 2026-11-04 | B-361 (D-152, D-153, Q-361, Q-361c): a run-only recruit carries the host's pouch (`UPartySessionSubsystem::GetHostKey` = the first permanent member, `GetPouchKey` resolves a recruit to it; `UInventoryComponent::DrawSharedGear` binds its crystal inventory there and banks no preset items for it) and banks its skills like any member; `DismissRunMembers` hands them to the host (`UPoolSubsystem::HandOverSkills`: one copy, a duplicate is dropped). `WoRGive::TryGiveSkill` / `TryRequestSkill` refuse between two players' members (the claiming player, else the host); the recruit refusals for skills in `TryGiveSkill` and `UEconomyService::PurchaseFor` are gone; items bought for a recruit land in the host's pouch. Gear give between players unchanged. Spec cases in `WoR.Party.TrialRecruit`. | feature/B-361-recruits-host-inventory |
| 2026-11-04 | B-360c (D-150 point 2, Q-360c): level drops and the shop's buy-for list by party member. `WoRLevelDrops` (`GetLiveLevel`, `TryPlaceLevel`, `FindSpawnedMember`) take `const FPartyMember&` and key by `UPoolSubsystem::GetCharacterKey(Member)`; `UCombatOrchestrator` banks a member's victory levels under its pawn's member key; `ULevelDropWidget` and `UShopWindowWidget`'s buy-for cycle list members (a later copy is its own row). Spec case in `WoR.Trial.LevelDrops`. | feature/B-360c-copies-by-member |
| 2026-11-04 | B-361c: specs only. `WoR.Party.TrialRecruit` covers a recruit and its skills through a mid-run save, `TryGiveCarried` refused inside the one pouch, `PurchaseFor` for a recruit (host pays, gems land once in its pouch) and `HandOverSkills` with no host ledger or a full host list. | test/B-361c-recruit-inventory-specs |
| 2026-11-08 | B-232e (D-150 #3): a run recruit is an AI seat in a networked session (`PartySeats::RecruitIsAISeat`); a client's recruit interaction goes to the host (`AWoRPlayerState::ServerRecruit` → `UPartyInteractionComponent::InviteForClient`: invites only, in a run, the pawn in the trigger). | `feature/B-232e-recruit-ai-seat-cloud` (UNBUILT) |
| 2026-11-14 | B-471, first part (D-179): the recruit card's rules. `Party/RecruitCard` (`WoRRecruitCard::Build`: name, class, the rule line, played by NPC / Player, with a full party the NPC slots that can step out, a party of players refused); `UPartySessionSubsystem::IsPlayerSlot` (the leader, or a member a session player claims, B-360b) and `InviteRunMemberInPlaceOf` (only an NPC steps out); `UPartyInteractionComponent::BuildRecruitCard` / `InviteInPlaceOf`; a full party in a run shows the card in the hint until the widget (B-471b). Debug `wor.Party.PrintRecruitCard`, placeholder `wor.Party.RecruitInPlaceOf <slot>`; spec `WoR.Party.RecruitCard`. | `feature/B-471-npc-talk-recruit-cloud` (UNBUILT) |
| 2026-11-14 | B-471b (D-179): the recruit card's screen. `URecruitCardWidget` (`UI/Party/RecruitCardWidget.h`, code-built CommonUI) shows `WoRRecruitCard::Build`'s card; A invites (`UPartyInteractionComponent::InviteForRun`, new, or `InviteInPlaceOf` with a full party), B closes; the local player's Interact on a character met in a run opens it (a guest's request on the host keeps the old path); `wor.UI.RecruitCard`; spec `WoR.UI.RecruitCard` | `feature/B-471b-talk-recruit-screens-cloud` |
| 2026-11-16 | CS-4 (audit clash 4): a socket change between fights updates the carried copy. New `UPartySessionSubsystem::RefreshCarriedSocket(GearID, Attached, StoneSocket)` sets every carried attachment with that GearID; `UInventoryComponent::HandleGearSocketChanged` calls it with the owned weapon's or adapter's sockets. Fight start / end (`WriteLoadoutToOwned`) don't go through it, so a fight's wear and a destroyed gem still carry. Spec `WoR.Party.CarriedSocket` | fix/CS-4-carried-socket |
| 2026-11-16 | CS-6 (audit clash 6): one "full HP". `SetMemberVitalsFull` writes `PartyConstants::NO_CARRIED_VITALS` for HP and EP, so `UCharacterDataComponent::BeginPlay` seeds the pawn to its own `MaxHP` / `MaxEP` (and a Broken Darkness member's EP to 0) instead of `UCharacterData::CalculateMaxHealth` / `CalculateMaxEnergy`. Spec `WoR.Party.FullAfterRest` | fix/CS-6-full-hp |
| 2026-11-16 | B-529: the hub pawn stands as the party leader. `AWoRGameModeBase` (new, `Player/`) holds the leader rule (`SpawnDefaultPawnAtTransform`, `StandAsPartyLeader`: the leader's CharacterData and member id before BeginPlay) and the player state, game state and seamless travel; `ATrialGameMode` derives from it (keeps the return stand). Editor step: `BP_Hub_GameMode`'s parent becomes `WoRGameModeBase`. Spec `WoR.Party.HubLeader` | fix/B-529-hub-party-leader |
| 2026-11-16 | B-552 (D-239, Q-552): `InviteRunMember` puts a recruit picked up inside a run on its class kit (`UTrialRunSubsystem::StartRecruitOnKit`: innate list from its template when it has no record, kit reset, worn, taken on the run; wheel picks pulled). `UInventoryComponent::IsWornByOtherMemberOf` and the active-gear claim count any other wearer, not only party members, so a benched or swapped-out character keeps what it wears. A run recruit that steps out still frees its pieces (`ReleaseRunMember`), as at the run's end | `feature/B-552-keep-gear-on-swap` |
| 2026-11-17 | B-557 (D-238, stage 4b): `UPartyInteractionComponent::GetOwnerCharacterData` resolves a recruit with a class table row to the shared character built from it (`WoRPlayerBuild::Build`, which returns a recruit already built); `UPartySessionSubsystem::InviteMemberInternal` copies a built recruit row picks onto the member (`FPartyMember::Picks`), so a load builds it again. An older save Lord already in the party stays itself. Spec `WoR.Party.RecruitRows`. | `feature/B-557-recruit-spirits` |
| 2026-11-17 | B-561 (stage 5, Q-561): `URunStateComponent::RequestJoinWithPicks` builds a guest from its picks (`FPlayerPicks::bGuest`, a guest build name) and files the join; `FRunJoinRequest::Picks` go on the seated member at `AcceptJoin`; `AWoRPlayerState::RequestJoinWithPicks` / `ServerRequestJoinWithPicks`. Spec `WoR.Coop.GuestPicks`. | `feature/B-561-guest-joins-with-picks` |
| 2026-12-01 | S-23 (D-291): `UParty::Bench` keeps companions let go in the hub; `UPartySessionSubsystem::EmptyToLeader` moves every member but the leader, another player's seat and run-only recruits there (called by `UTrialRunSubsystem::FinishRun`, `USaveSubsystem::DropRunVitals`, the unrestorable-run path and a hub-save load). `DismissMember` benches; `InviteMemberInternal` brings a benched character back as it was (member id and key, kept levels, settings). Saved through `FSavedPartyMember::bBenched`; the title slot lists the party only. Portal buys are spent only by characters that ran. Spec `WoR.Party.EmptiesInHub`. | `feature/S-23-party-empties-in-hub` |
| 2026-12-02 | S-61 (PA-09b): `AWoRGameModeBase::SyncMemberStandIns` keeps a hidden, collision-free, unpossessed, non-ticking `ACombatCharacter` for each non-leader member of the local party in the hub and trial (not the front end; battles use `ABattleGameMode`), at `BeginPlay` and on `OnPartyChanged`, so `WoRGive::FindMemberInventory` finds companions and their menu pages open. Host only (TODO co-op D-103). Spec `WoR.Party.MemberStandIns`. | `fix/S-61-field-appraise-party-pages` |
| 2026-12-02 | S-63 (PA-09b): `WoRGive::FindMemberInventory` returns the member's own body (a valid `PartyMemberId`) before a look-alike matched only by its `CharacterData` (a hub recruit NPC); `bMemberBodyOnly` skips look-alikes, and `SyncMemberStandIns` uses it, so a recruit no longer stops a companion's stand-in. `UInventoryComponent::PushCustomLoadoutsToPool` skips an owner with a `UPartyInteractionComponent` and no member id, so the recruit's stale copy never writes over the member's loadouts. Specs `WoR.Party.MemberStandIns`, `WoR.Loadout.CustomLoadouts`. | `fix/S-63-trial-loadout-pie-fixes` |
| 2026-12-02 | S-64 (PA-09b): `WoRLevelDrops::FindSpawnedMember` also returns the member's own body (a valid `PartyMemberId`) before a look-alike, so `wor.WorldStat.Print`, the hub strip and the spell budget read the same live levels. In the hub those are the member's built character's levels (the class row, the Water Lord 3/3/3) plus head start and kept levels (Q-S59); D-289's 1/1/1 applies in a run. | `fix/S-64-vendor-budget-pie-fixes` |
| 2026-12-02 | S-65: `WoRLevelDrops::GetLevelDropString`'s live line names the body it read (`from <actor>`, or `a look-alike` without a member id, or `not spawned`) and prints the asset and head-start levels the hub starts from (Q-S59), so the played Generic's 0/0/0 in the hub can be checked against its class row. | `fix/S-65-built-kit-budget` |
| 2026-12-06 | S-83 (Q-S83): `UTrialRunSubsystem::StartRecruitOnKit` banks a recruit (its asset's skills, or none) and calls `BeginKitRunSkills`, so its kit's slotted skills are known for the run; `GetKitRunSkills` (shared with the run start) and `GetRecruitKitSkills`. `UPoolSubsystem::HandOverSkills` takes run-only skills to leave behind; `ReleaseRunMember` passes the recruit's kit skills. `wor.Debug.GiveTestKit member` fills to `MAX_PARTY_MEMBERS` | `fix/S-83-party-bugs` |
| 2026-12-07 | S-83b (Q-S83): `UTrialRunSubsystem::MakeRecruitKit` builds a recruit's kit as a hub member with no Gate kit starts (class kit with the starter list's first picks over it), used by `StartRecruitOnKit` and `GetRecruitKitSkills`; a weaponless Generic recruit no longer refills the stock sword. At the run's end `FinishRun` calls `UPoolSubsystem::HandOverRunLearnedSkills` for each run-only member before `CloseRun`: its run-learned skills (not in its hub list, not its kit's) join the host's hub list, so the put-back (Q-523) keeps them; `ReleaseRunMember` then hands nothing more. Before, the put-back ran first and the host gained the recruit's asset skills. | `fix/S-83b-recruit-skills` |
| 2026-12-07 | S-85b (ER-65h, Q-525): `HandOverRunLearnedSkills` moves to `PoolRunLayer.cpp`, takes the run's ending and reuses `SettleRunSkillList` (slotted set from the shared `GetSlottedSkills`): a recruit's run-learned skills reach the host only if slotted, none on a quit, 3 tiers lower out of wipes; skills the host knows are filtered first so its own copy is never lowered. | `fix/S-85b-wipe-encounters` |
| 2026-12-07 | S-83c (PA-15, ET-21): a run-only member with a pool worn record (a recruit's kit) wears and writes it (`UInventoryComponent::bWearsRunRecord`), so its kit skills are slotted in a fight, a slot change lasts, and the run-end hand-over sees it; a fled fight's map encounters hold their walk-in until the player steps out of reach (`UTrialRunSubsystem::FledEncounters`, `UEncounterComponent::HandleEndOverlap`). Specs `WoR.Trial.ClassDefaults` (S-83c, through a fight pawn and a reload), `WoR.Trial.FledHold`. | fix/S-83c-recruit-gear |
| 2026-12-07 | S-90: one bench entry per member (`BenchMember` replaces an entry with the same MemberId, with a warning); `wor.Party.Print` shows each bench entry's short id and marks a B-360b copy. Spec `WoR.Party.EmptiesInHub` (S-90). | `fix/S-90-boss-rerun-bugs` |
| 2026-12-07 | S-92 (Q-S83, PA-15): at the run's end `FinishRun` puts a run-only recruit's hub skill list back (`UPoolSubsystem::PutBackRunStartSkillsFor`) right after its hand-over, so `SettleRunSkills` no longer adds its slotted kit skills and the skill it handed to the host to its own list (the editor's run: 5 kept aside, 7 after). | fix/S-92-miniboss-entrance-and-fixes |
| 2026-12-07 | S-92 (D-291, PA-02): `InviteMemberInternal` finds a benched companion by its data, else by a plain bench entry of the same non-empty name (a recruit's built data vs its asset), so picking it up brings that member back instead of making a second one (the Broken Darkness Lord was benched twice with two ids); spec `WoR.Party.EmptiesInHub` | `fix/S-92-miniboss-entrance-and-fixes` |
| 2026-12-07 | S-93: a save's doubled bench entries load as one (SaveSystem, `RestoreParty`), the clean-up for the doubles S-92's name match now prevents | `fix/S-93-dedup-guard-outfit` |
| 2026-12-07 | S-93b: the S-92 invite fallback by name needs the same data object or built data (`WoRPlayerBuild::IsBuilt`) on one side: two assets sharing a name (`DA_Character_BrokenDarknessLord`, `DA_Character_BrokenDarkness`) are two characters. | `feature/S-97-notify-time-tool` |
