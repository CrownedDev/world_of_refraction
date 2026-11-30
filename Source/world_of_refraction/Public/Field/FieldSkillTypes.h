// FieldSkillTypes.h
// B-214a (D-099, Design/FieldAbilities.md): field movement on the map. One active field skill per character: a source
// (innate / weapon / ring) and a movement type. The source's element styles it and sets its strength; the normal dash
// is everyone's and needs no source. FieldSkillRules holds the pure pick / start / speed rules the component applies. B-214b adds the unlock rules
// (an aura spell of the source's element at rank 3 or 7 unlocks a type; UFieldSkillUnlockSubsystem keeps the account's ranks).

#pragma once

#include "CoreMinimal.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Templates/Function.h"
#include "FieldSkillTypes.generated.h"

class AActor;

/** The 11 movement types (FieldAbilities "Movement types", Crown 2026-10-27). */
UENUM(BlueprintType)
enum class EFieldMovementType : uint8
{
	Dash,
	EnhancedSprint,
	Glide,
	Flight,
	Teleport,
	HighJump,
	AirDash,
	SuperLaunch,
	PhaseStep,
	MarkAndRecall,
	Regroup
};

/** Where a field skill draws its element from. Append only: saved as a byte (FSavedPartyMember). */
UENUM(BlueprintType)
enum class EFieldSkillSource : uint8
{
	Innate, // a Caster's innate element (UCharacterData::GetElement; Generic for other classes)
	Weapon, // the crystal in the weapon in hand (none when broken)
	Ring    // a Resonator's active adapter, another class's primary ring
};

/** Why a pick or a start was refused. None = allowed. */
UENUM(BlueprintType)
enum class EFieldSkillRefusal : uint8
{
	None,
	NotBuiltYet,          // its slice (B-214c..e) hasn't landed
	NeedsElementalSource, // the source has no element (Generic, None, empty or broken crystal)
	NotEnoughEP,
	OnCooldown,
	NoMovement,           // the pawn isn't a character (no movement to dash with)
	NotUnlocked,          // B-214b: no aura spell of the source's element has reached the rank yet
	NeedsAir,             // B-214c: glide and air dash start only in the air
	AlreadyUsedInAir,     // B-214c: the double jump or air dash was used since the last landing
	NotActiveSkill,       // B-214c: a move other than the character's active field skill was called
	NoFlyZone,            // B-214d: inside a Zone.NoFly volume
	InFight,              // B-214e: Regroup isn't used in or into a fight
	NoTarget,             // B-214e: Regroup with no other party member on the map
	Blocked               // B-214e: no room at the destination
};

/** B-214b (FieldAbilities "Movement -> aura"): the three elemental enhancements whose spells unlock movement types. */
UENUM(BlueprintType)
enum class EFieldAura : uint8
{
	None,
	Elemental,
	Enhancement,
	Manipulation
};

/** B-214d (FieldAbilities choice 4, Crown 2026-10-27): what lifts flight's limits. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FFieldFlightLimits
{
	GENERATED_BODY()

	/** Flight costs no EP. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	bool bUnlimitedEP = false;

	/** No height ceiling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	bool bNoCeiling = false;

	/** Zone.NoFly volumes don't stop it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	bool bIgnoreNoFly = false;

	/** Raises the ceiling (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field", meta = (ClampMin = 0))
	float ExtraCeiling = 0.0f;
};

/** B-214f (Metaphor: ReFantazio's field strike): what a field hit carries into the fight it starts: the party strikes first, and every enemy of the struck team takes this status buildup at the start. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FFieldStrike
{
	GENERATED_BODY()

	/** The attack source's element; None for a source with no element (the hit is physical only). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	ESpellElement Element = ESpellElement::None;

	/** The weapon in hand's attack type (Slash / Pierce / Impact); None with no weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	EPhysicalDamageType Physical = EPhysicalDamageType::None;

	/** Held with a Water source: the hit deals Ice (D-029's Water-deals-Ice rule). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	bool bIce = false;

	/** Buildup each enemy takes at the start; 0 = no field strike. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	float Buildup = 0.0f;

	bool IsSet() const { return Buildup > 0.0f; }
};

/** B-503 (D-215): what a stop of the field attack's cycle is. (D-217) */
UENUM(BlueprintType)
enum class EFieldAttackKind : uint8
{
	Weapon,
	Ring,
	Innate,
	Evolution
};

/** B-503 (D-215): one stop of the field attack's cycle (IA_Field_SwitchSource: LB / R). (D-217) */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FFieldAttackEntry
{
	GENERATED_BODY()

	/** Weapon by default: with nothing to cycle the attack is a plain swing with no element. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	EFieldAttackKind Kind = EFieldAttackKind::Weapon;

	/** B-503k (D-217): the strip above the card: "Sword", "Fire Sword"; a pulse just "Fire". Empty unarmed and plain. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	FText Name;

	/** The strike's element; None when the entry has none (no crystal, a broken one). */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	ESpellElement Element = ESpellElement::None;

	/** A weapon's attack type; None for every other kind. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	EPhysicalDamageType Physical = EPhysicalDamageType::None;

	/** B-503i: a weapon's type, for its icon-table icon when the weapon has no icon of its own; unused for other kinds. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	EWeaponType WeaponType = EWeaponType::Sword;

	/** The item's icon; null for the innate element and an item with none. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	TObjectPtr<class UTexture2D> Icon = nullptr;

	/** B-503b: a weapon's swing on the map (its attack's USkillDataBase::FieldMontage); unset for every other kind. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	TSoftObjectPtr<class UAnimMontage> SwingMontage;

	/** B-503l (Q-503l): a hold step of the stop before it ("(R) Fire", "Dark Fire"): a hold of R / LB reaches it, a press skips it. (D-217) */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	bool bHoldStep = false;

	/** B-503m4 (D-217): the loadout entry this option belongs to, the wheel slice's name ("Sword", "Storm Ring"). */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	FText SliceName;

	/** B-503m4 (D-217): the option's own word on the wheel's centre ("Plain", "Fire", "Ice", "(R) Fire", "Dark Fire"). */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	FText OptionName;

	/** B-503m4 (D-217 "Ice"): the Water option's Ice (was the held attack, B-214f). */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	bool bIce = false;

	/** B-503s (D-218): the weapon a weapon slice swings (its PersistentID); picking it puts that weapon in hand. Unset
	 *  for an infusion of the weapon already in hand and for a pulse. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	FGuid WeaponId;

	/** B-514 (D-222): the quick strip's tile for this entry's slice: the piece's own icon (the main hand's for a weapon), and a pair's off-hand piece beside it. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	TObjectPtr<class UTexture2D> SliceIcon = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	TObjectPtr<class UTexture2D> SliceOffHandIcon = nullptr;

	/** B-530 (D-229): the slice is an adapter: its tile is the socket frame with the slice's element badge inside
	 *  (WoRIcons::MakeAdapterIcon), not a piece icon. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	bool bSliceAdapter = false;

	/** B-514 (D-222 "The text and the frame"): the piece's type on the strip's second line: the held type ("Sword and
	 *  Shield"), an adapter's form ("Ring"), "Evolution"; empty for the innate. */
	UPROPERTY(BlueprintReadOnly, Category = "Field")
	FText SliceType;

	// D-215
	bool IsSwing() const { return Kind == EFieldAttackKind::Weapon; }
};

/** A character's active field skill. Its home is FPartyMember::FieldSkill (saved, v36). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FFieldSkillChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	EFieldSkillSource Source = EFieldSkillSource::Innate;

	/** Dash by default: the one movement type everyone has (FieldAbilities "all locked except the normal dash"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Field")
	EFieldMovementType Type = EFieldMovementType::Dash;

	bool operator==(const FFieldSkillChoice &Other) const { return Source == Other.Source && Type == Other.Type; }
	bool operator!=(const FFieldSkillChoice &Other) const { return !(*this == Other); }
};

namespace FieldSkillRules
{
	constexpr float DASH_COOLDOWN_SECONDS = 1.0f;  // TODO: tune
	constexpr float DASH_LAUNCH_SPEED = 1800.0f;   // cm/s along the ground. TODO: tune

	constexpr int32 ENHANCED_SPRINT_EP_PER_SECOND = 1;     // TODO: tune
	constexpr float ENHANCED_SPRINT_DRAIN_INTERVAL = 1.0f;

	// Q-214a
	constexpr float ENHANCED_SPRINT_MIN_MOVING_SPEED = 600.0f; // cm/s along the ground. TODO: tune

	constexpr float ENHANCED_SPRINT_LIGHTNING_MULTIPLIER = 1.5f; // TODO: tune
	constexpr float ENHANCED_SPRINT_WIND_MULTIPLIER = 1.4f;      // TODO: tune
	constexpr float ENHANCED_SPRINT_OTHER_MULTIPLIER = 1.25f;    // TODO: tune
	constexpr float NO_SPRINT_BOOST = 1.0f;

	// TODO: tune, Q-214c) ----

	constexpr int32 GLIDE_EP_COST = 1;
	constexpr float GLIDE_GRAVITY_SCALE = 0.15f;
	constexpr float GLIDE_MAX_FALL_SPEED = 250.0f;
	constexpr float GLIDE_AIR_CONTROL = 0.8f;

	constexpr int32 HIGH_JUMP_EP_COST = 1;
	constexpr float HIGH_JUMP_SPEED = 1200.0f;
	constexpr float DOUBLE_JUMP_SPEED = 900.0f;

	constexpr int32 AIR_DASH_EP_COST = 2;
	constexpr float AIR_DASH_SPEED = 2000.0f;
	constexpr int32 AIR_DASH_BLINK_COUNT = 3;
	constexpr float AIR_DASH_BLINK_DISTANCE = 250.0f;

	constexpr float WALL_RUN_TRACE_DISTANCE = 80.0f;
	constexpr float WALL_RUN_GRAVITY_SCALE = 0.0f;
	constexpr float WALL_RUN_MAX_SECONDS = 1.5f;

	constexpr float MOVE_STEP_INTERVAL = 0.05f;

	// TODO: tune, Q-214d) ----

	constexpr int32 FLIGHT_EP_PER_SECOND = 2;
	constexpr float FLIGHT_DRAIN_INTERVAL = 1.0f;
	constexpr float FLIGHT_MAX_HEIGHT = 1500.0f;
	constexpr float FLIGHT_SPEED = 900.0f;
	constexpr float FLIGHT_HOVER_BRAKING = 4000.0f;
	constexpr float FLIGHT_GROUND_TRACE_DISTANCE = 10000.0f;
	constexpr float FLIGHT_TAKEOFF_LIFT_SPEED = 600.0f;
	constexpr float FLIGHT_VERTICAL_NUDGE_SPEED = 500.0f;
	constexpr float FLIGHT_CEILING_SNAP_MARGIN = 100.0f;
	inline constexpr const TCHAR *NO_FLY_ZONE_TAG = TEXT("Zone.NoFly");

	WORLD_OF_REFRACTION_API EFieldSkillRefusal CheckFlightStart(bool bInNoFlyZone, int32 CurrentEP, const FFieldFlightLimits &Limits);

	WORLD_OF_REFRACTION_API double GetFlightCeilingZ(double TakeOffGroundZ, const FFieldFlightLimits &Limits);

	// TODO: tune, Q-214e) ----

	constexpr int32 TELEPORT_EP_COST = 3;
	constexpr float TELEPORT_DISTANCE = 1500.0f;
	constexpr float TELEPORT_COOLDOWN_SECONDS = 2.0f;
	constexpr float TELEPORT_MIN_DISTANCE = 100.0f;
	constexpr int32 PHASE_STEP_EP_COST = 2;
	constexpr float PHASE_STEP_DISTANCE = 400.0f;
	constexpr float PHASE_STEP_COOLDOWN_SECONDS = 1.0f;
	constexpr int32 RECALL_EP_COST = 3;
	constexpr float RECALL_COOLDOWN_SECONDS = 1.0f;
	constexpr int32 SUPER_LAUNCH_EP_COST = 3;
	constexpr float SUPER_LAUNCH_SPEED = 2500.0f;
	constexpr float SUPER_LAUNCH_COOLDOWN_SECONDS = 2.0f;
	constexpr int32 REGROUP_EP_COST = 3;
	constexpr float REGROUP_OFFSET = 150.0f;
	constexpr float REGROUP_COOLDOWN_SECONDS = 5.0f;
	constexpr float NO_COOLDOWN_SECONDS = 0.0f;

	WORLD_OF_REFRACTION_API int32 GetAdvancedMoveEPCost(EFieldMovementType Type);

	WORLD_OF_REFRACTION_API float GetAdvancedMoveCooldown(EFieldMovementType Type);

	WORLD_OF_REFRACTION_API EFieldSkillRefusal CheckAdvancedMove(EFieldMovementType Type, int32 CurrentEP,
																double SecondsSinceLastUse, bool bInFight);

	// Q-214f
	// TODO: tune) ----

	constexpr float FIELD_ATTACK_RANGE = 200.0f;
	constexpr float FIELD_ATTACK_RADIUS = 80.0f;
	constexpr float FIELD_ATTACK_COOLDOWN_SECONDS = 0.6f;
	constexpr float FIELD_STRIKE_BUILDUP = 25.0f;
	constexpr int32 FIELD_ATTACK_SOURCE_COUNT = 3;
	static_assert(static_cast<int32>(EFieldSkillSource::Ring) + 1 == FIELD_ATTACK_SOURCE_COUNT, "A new field source: update the count");

	constexpr float NO_SWING_DELAY = 0.0f;
	WORLD_OF_REFRACTION_API float GetSwingImpactSeconds(const class UAnimMontage *Montage);

	// D-215
	// TODO: tune in PIE) ----

	constexpr float FIELD_PULSE_RANGE = 700.0f;  // D-215
	constexpr float FIELD_PULSE_RADIUS = 50.0f;

	inline float GetFieldAttackRange(bool bSwing) { return bSwing ? FIELD_ATTACK_RANGE : FIELD_PULSE_RANGE; }
	inline float GetFieldAttackRadius(bool bSwing) { return bSwing ? FIELD_ATTACK_RADIUS : FIELD_PULSE_RADIUS; }

	// D-215

	constexpr int32 FIRST_FIELD_ATTACK_INDEX = 0;
	// OBSOLETE since B-503h (the chip is always up and flashes on a cycle): delete after Crown's PIE pass.
	constexpr float FIELD_ATTACK_POPUP_SECONDS = 2.0f;  // D-215

	inline int32 ClampFieldAttackIndex(int32 Index, int32 EntryCount)
	{
		return Index >= FIRST_FIELD_ATTACK_INDEX && Index < EntryCount ? Index : FIRST_FIELD_ATTACK_INDEX;
	}

	inline int32 NextFieldAttackIndex(int32 Index, int32 EntryCount)
	{
		return EntryCount > 0 ? (ClampFieldAttackIndex(Index, EntryCount) + 1) % EntryCount : FIRST_FIELD_ATTACK_INDEX;
	}

	WORLD_OF_REFRACTION_API TArray<FFieldAttackEntry> BuildFieldAttackEntries(const AActor *Character);

	// D-217
	WORLD_OF_REFRACTION_API int32 NextFieldAttackSourceIndex(const TArray<FFieldAttackEntry> &Entries, int32 Index);

	// Q-503l
	WORLD_OF_REFRACTION_API int32 NextFieldAttackHoldIndex(const TArray<FFieldAttackEntry> &Entries, int32 Index);

	// D-217

	constexpr float FIELD_WHEEL_STICK_DEADZONE = 0.5f;

	// OBSOLETE (B-514, D-222): the quick strip steps along its pieces; delete after B-514's PIE pass.
	WORLD_OF_REFRACTION_API int32 GetFieldWheelIndexFromStick(const FVector2D &Stick, int32 EntryCount);

	// D-222
	WORLD_OF_REFRACTION_API int32 StepFieldWheelIndex(int32 Index, int32 Delta, int32 EntryCount);

	// D-217

	WORLD_OF_REFRACTION_API TArray<int32> GetFieldSliceStarts(const TArray<FFieldAttackEntry> &Entries);

	WORLD_OF_REFRACTION_API int32 GetFieldSliceOf(const TArray<FFieldAttackEntry> &Entries, int32 Index);

	// D-222
	WORLD_OF_REFRACTION_API int32 StepFieldSliceOption(const TArray<FFieldAttackEntry> &Entries, int32 Index, int32 Delta);

	// D-222
	WORLD_OF_REFRACTION_API FText GetFieldStripTypeLine(const FFieldAttackEntry &Entry);

	// D-218
	// OBSOLETE (B-514, D-222): the quick strip hit-tests its tiles; delete after B-514's PIE pass.
	WORLD_OF_REFRACTION_API int32 GetFieldWheelSliceAt(const FVector2D &FromCentre, float HubRadius, float RimRadius, int32 SliceCount);

	// OBSOLETE (B-503m5): the wheel shows the cursor and picks the slice under it (GetFieldWheelSliceAt); delete after B-503m5's PIE pass.
	constexpr float FIELD_WHEEL_MOUSE_SCALE = 0.05f; // TODO: tune in PIE (about 20 units of mouse travel to the rim)
	WORLD_OF_REFRACTION_API FVector2D MoveFieldWheelPointer(const FVector2D &Pointer, const FVector2D &MouseDelta);

	// Q-214h
	// TODO: tune) ----

	constexpr float EVOLUTION_SPRINT_BONUS_PERCENT = 15.0f;
	constexpr float EVOLUTION_FIELD_EP_DISCOUNT_PERCENT = 25.0f;
	constexpr int32 MIN_FIELD_EP_COST = 1;

	WORLD_OF_REFRACTION_API float GetEvolutionSprintMultiplier(float BonusPercent);

	WORLD_OF_REFRACTION_API int32 ApplyFieldEPDiscount(int32 BaseCost, float DiscountPercent);

	WORLD_OF_REFRACTION_API FFieldFlightLimits CombineFlightLimits(const FFieldFlightLimits &A, const FFieldFlightLimits &B);

	// OBSOLETE since B-503m4 (D-217 "Ice"): a hold of RB is the wheel and Ice is the Water entry's option (FFieldAttackEntry::bIce); nothing in the game reads a held attack.
	constexpr double FIELD_ATTACK_HOLD_SECONDS = 0.4;

	inline bool IsFieldAttackHeld(double PressedSeconds) { return PressedSeconds >= FIELD_ATTACK_HOLD_SECONDS; }

	// D-217
	// TODO: a hold-time setting in Options can replace it later.
	constexpr double FIELD_SOURCE_HOLD_SECONDS = 0.5;

	// TODO: retire with CycleFieldAttack's bHold after B-503m3's PIE pass: only the specs and wor.Field.CycleAttack use it.
	inline bool IsFieldSourceHeld(double PressedSeconds) { return PressedSeconds >= FIELD_SOURCE_HOLD_SECONDS; }

	WORLD_OF_REFRACTION_API FFieldStrike MakeFieldStrike(ESpellElement SourceElement, EPhysicalDamageType Physical, bool bHeld);

	// OBSOLETE (B-503, D-215): the field attack cycles the loadout's entries now (NextFieldAttackIndex); no caller left but the spec.
	WORLD_OF_REFRACTION_API EFieldSkillSource NextSource(EFieldSkillSource Source);

	WORLD_OF_REFRACTION_API EFieldSkillRefusal CheckGlideStart(bool bFalling, int32 CurrentEP);

	WORLD_OF_REFRACTION_API EFieldSkillRefusal CheckJump(bool bOnGround, bool bAirJumpUsed, int32 CurrentEP);

	WORLD_OF_REFRACTION_API EFieldSkillRefusal CheckAirDash(bool bFalling, bool bAirDashUsed, int32 CurrentEP);

	WORLD_OF_REFRACTION_API bool CanWallRun(bool bEnhancedSprintActive, bool bFalling, float GroundSpeed, bool bWallBeside,
											float SecondsOnWall);

	WORLD_OF_REFRACTION_API bool IsBlinkAirDash(ESpellElement Element);

	WORLD_OF_REFRACTION_API bool IsElemental(ESpellElement Element);

	WORLD_OF_REFRACTION_API bool IsBuilt(EFieldMovementType Type);

	WORLD_OF_REFRACTION_API bool NeedsElementalSource(EFieldMovementType Type);

	WORLD_OF_REFRACTION_API EFieldSkillRefusal CheckPick(EFieldMovementType Type, ESpellElement SourceElement, bool bUnlocked);

	WORLD_OF_REFRACTION_API EFieldSkillRefusal CheckEnhancedSprintStart(ESpellElement SourceElement, int32 CurrentEP, bool bUnlocked);

	constexpr int32 SIMPLE_UNLOCK_RANK = 3;
	constexpr int32 ADVANCED_UNLOCK_RANK = 7;
	constexpr ESpellElement TELEPORT_ELEMENT = ESpellElement::Void;

	WORLD_OF_REFRACTION_API int32 TierToRank(EItemTier Tier);

	WORLD_OF_REFRACTION_API bool NeedsUnlock(EFieldMovementType Type);

	WORLD_OF_REFRACTION_API TArray<EFieldAura> GetUnlockAuras(EFieldMovementType Type);

	WORLD_OF_REFRACTION_API int32 GetUnlockRank(EFieldMovementType Type);

	WORLD_OF_REFRACTION_API bool CanElementUnlock(EFieldMovementType Type, ESpellElement Element);

	WORLD_OF_REFRACTION_API bool IsUnlockedByRanks(EFieldMovementType Type, ESpellElement Element,
												   TFunctionRef<int32(EFieldAura)> BestRank);

	WORLD_OF_REFRACTION_API bool IsMovingAtSprintSpeed(float GroundSpeed);

	WORLD_OF_REFRACTION_API float GetEnhancedSprintMultiplier(ESpellElement Element);

	WORLD_OF_REFRACTION_API FString TypeName(EFieldMovementType Type);
	WORLD_OF_REFRACTION_API FString SourceName(EFieldSkillSource Source);
	WORLD_OF_REFRACTION_API FString FieldAttackEntryString(const FFieldAttackEntry &Entry);
	WORLD_OF_REFRACTION_API FString RefusalName(EFieldSkillRefusal Refusal);
	WORLD_OF_REFRACTION_API FString AuraName(EFieldAura Aura);
}
