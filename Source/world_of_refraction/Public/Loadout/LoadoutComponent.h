
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/ECharacterClass.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutRules.h"
#include "Loadout/Entries/FItemLoadoutSlot.h"
#include "Equipment/FEquippedItemSlot.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Equipment/EAttachedItemKind.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Skills/Definitions/ESpellSource.h"
#include "Loadout/CarriedGearState.h"
#include "Equipment/Crystals/EvolutionPlacement.h"
#include "Inventory/EInventoryChangeType.h"
#include "Combat/Defense/EGuardStyle.h"
#include "Combat/Defense/EParryElementPriority.h"
#include "LoadoutComponent.generated.h"

struct FBrokenCrystalPayload;

class UInventoryComponent;
class UCharacterDataComponent;
enum class ESubStat : uint8;
class USpellData;
class UAbilityData;
class UEvolutionItemData;
class URingData;
class UEvolutionItemData;
struct FWeaponLoadoutEntry;
struct FPartyMember;
struct FFieldAttackEntry;
struct FRingLoadoutEntry;
struct FRuntimeAttachedItem;
class UStanceData;
class USkillDataBase;
class UAnimMontage;
class USpellData;
class UInfusionDisplayData;
class UWeaponData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLoadoutChanged, int32, NewLoadoutIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnLoadoutItemUsed, int32, SlotIndex, FCrystalId, ItemId, int32, NewQuantity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLoadoutValidationFailed, const FString &, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLoadoutPartsDropped, int32, LoadoutIndex, const TArray<FText> &, Messages);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnActiveWeaponChanged, UWeaponData *, NewWeapon);

/** A single crystal-bearing slot — discriminated by Kind. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEquippedCrystalSlot
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Crystal")
    EAttachedItemKind Kind = EAttachedItemKind::None;

    /** Meaningful when Kind == Refined. */
    UPROPERTY(BlueprintReadOnly, Category = "Crystal")
    FCrystalId CrystalId;

    /** Meaningful when Kind == Evolution. */
    UPROPERTY(BlueprintReadOnly, Category = "Crystal")
    UEvolutionItemData *Item = nullptr;

    UPROPERTY(BlueprintReadOnly, Category = "Crystal")
    UObject *Holder = nullptr;

    /** The owned item the attachment sits on, so two identical holders stay apart; invalid for asset-built gear and the evolution seat (then Holder alone). (D-111) */
    UPROPERTY(BlueprintReadOnly, Category = "Crystal")
    FGuid GearID;
};

/**
 * ULoadoutComponent
 * Manages active combat loadout and runtime battle state
 *
 * Responsibilities:
 * - Store saved loadout configurations
 * - Track active loadout for current battle
 * - Validate loadouts against inventory
 * - Track runtime state (item uses, etc.)
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API ULoadoutComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    ULoadoutComponent();

    /** The owner's CharacterData class (determines loadout rules); Generic when there is no CharacterData. */
    UFUNCTION(BlueprintPure, Category = "Loadout")
    ECharacterClass GetCharacterClass() const;

    const FCombatLoadout &GetActiveLoadout() const;

    bool GetActiveLoadoutRef(FCombatLoadout &OutLoadout) const;

    /** Set active loadout index */
    UFUNCTION(BlueprintCallable, Category = "Loadout")
    bool SetActiveLoadoutIndex(int32 Index);

    /** Get active loadout index */
    UFUNCTION(BlueprintPure, Category = "Loadout")
    int32 GetActiveLoadoutIndex() const;

    /** Get active loadout name */
    UFUNCTION(BlueprintPure, Category = "Loadout")
    FString GetActiveLoadoutName() const;

    void SetActiveRingIndex(int32 NewIndex);

    /** Element of the active ring's attached crystal (Resonator); None without one. */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    ESpellElement GetActiveRingElement() const;

    /** OBSOLETE (B-309b): forwards to SwitchToNextUsableSlot(Adapter), which C++ calls. Kept only as the Blueprint node;
     *  delete once Find in Blueprints shows no "Switch To Next Usable Ring" node. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Combat")
    bool SwitchToNextUsableRing();

    void HandleCrystalBroken(UObject *Holder, const FBrokenCrystalPayload &Payload);

    /** Create a new empty loadout */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Management")
    int32 CreateNewLoadout(const FString &LoadoutName);

    /** Create and populate a new loadout with spells, abilities, and items. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Management")
    int32 CreateAndConfigureLoadout(
        const FString &LoadoutName,
        UInventoryComponent *Inventory,
        const TArray<USpellData *> &SpellsToAdd,
        const TArray<UAbilityData *> &AbilitiesToAdd,
        const TArray<FEquippedItemSlot> &ItemsToAdd);

    /** Delete a saved loadout */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Management")
    bool DeleteLoadout(int32 Index);

    /** Duplicate a loadout */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Management")
    int32 DuplicateLoadout(int32 SourceIndex, const FString &NewName);

    /** Rename a loadout */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Management")
    bool RenameLoadout(int32 Index, const FString &NewName);

    /** Get loadout count */
    UFUNCTION(BlueprintPure, Category = "Loadout|Management")
    int32 GetLoadoutCount() const;

    /** Get loadout names for UI */
    UFUNCTION(BlueprintPure, Category = "Loadout|Management")
    TArray<FString> GetLoadoutNames() const;

    /** Validate active loadout against inventory */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Validation")
    bool ValidateActiveLoadout(UInventoryComponent *Inventory);

    /** Validate specific loadout against inventory */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Validation")
    bool ValidateLoadout(int32 Index, UInventoryComponent *Inventory);

    /** Get validation errors for loadout */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Validation")
    TArray<FString> GetValidationErrors(int32 Index, UInventoryComponent *Inventory) const;

    TArray<FInvalidSlotFinding> CollectInvalidSlotFindings() const;

    TArray<FInvalidSlotFinding> CollectInvalidSlotFindings(int32 Index, const UInventoryComponent *OwnershipSource = nullptr) const;

    FLoadoutRuleContext BuildRuleContext(const UInventoryComponent *Inventory) const;

    /** Clears every clearable finding from CollectInvalidSlotFindings on the
     *  active loadout (DropInvalidParts on the active index), announcing each
     *  drop through OnPartsDropped. */
    UFUNCTION(BlueprintCallable, Category = "Loadout")
    void ClearInvalidSlots();

    // D-081
    TArray<FInvalidSlotFinding> DropInvalidParts(int32 Index, const TArray<ELoadoutSlotType> &OnlySlotTypes = TArray<ELoadoutSlotType>());

    /** DropInvalidParts on every saved loadout, announcing each drop (B-159: run after a load). */
    UFUNCTION(BlueprintCallable, Category = "Loadout")
    void DropInvalidPartsFromAllLoadouts();

    // D-081

    /** Each adds one part to the saved loadout at LoadoutIndex. Refused, with the reason in
     *  OutRefusal, if the loadout would break a rule it didn't break before. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Picks")
    bool TryAssignWeaponAbility(int32 LoadoutIndex, UAbilityData *Ability, FText &OutRefusal);

    UFUNCTION(BlueprintCallable, Category = "Loadout|Picks")
    bool TryAssignWeaponSpell(int32 LoadoutIndex, USpellData *Spell, FText &OutRefusal);

    /** The Generic/Caster primary ring. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Picks")
    bool TryAssignRingSpell(int32 LoadoutIndex, USpellData *Spell, FText &OutRefusal);

    UFUNCTION(BlueprintCallable, Category = "Loadout|Picks")
    bool TryAssignInnateSpell(int32 LoadoutIndex, USpellData *Spell, FText &OutRefusal);

    bool TryChangeGear(int32 LoadoutIndex, TFunctionRef<void(FCombatLoadout &)> Change, FText &OutRefusal);

    FText FindNewFinding(const FCombatLoadout &Before, const FCombatLoadout &After) const;

    /** Prepare loadout for battle (reset item uses, validate) */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Battle")
    bool PrepareForBattle(UInventoryComponent *Inventory);

    /** Check if loadout is ready for battle */
    UFUNCTION(BlueprintPure, Category = "Loadout|Battle")
    bool IsReadyForBattle() const { return bIsReadyForBattle; }

    /** Use an item from loadout (decrements uses).
     *  OBSOLETE (B-313) for a member with a pouch: its fight items are the pouch (UseCarriedItem). Kept for actors
     *  with no pouch (enemies, unbound test actors); delete with FCombatLoadout::ItemSlots after Crown's PIE pass. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Combat")
    bool UseItem(int32 SlotIndex);

    // D-111, D-117, Q-313, D-250, Q-250, D-143, D-097

    bool UsesPouchItems() const;

    bool CanUseCarriedItem(const FCrystalId &Id) const;

    // D-250
    int32 GetFightItemsLeft(const FCrystalId &Id) const;

    bool UseCarriedItem(const FCrystalId &Id);

    /** Get remaining uses for item slot */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    int32 GetItemRemainingUses(int32 SlotIndex) const;

    /** Get attacks from ALL equipped weapons (for AI evaluation). Base type (attack/ability merge) —
     *  each is a UAbilityData with bIsAttack=true. */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    TArray<USkillDataBase *> GetAllWeaponAttacks() const;

    /** Get all available abilities from active loadout */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    TArray<UAbilityData *> GetAvailableAbilities() const;

    /** Get all available spells from active loadout */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    TArray<USpellData *> GetAvailableSpells() const;

    /** Per-fight (S-79): a boss phase's added skill, usable for the rest of the fight beside the loadout's own; a spell casts from the innate source. */
    void AddFightSkill(USkillDataBase *Skill);

    /** Resolve which source a spell came from on the active loadout. */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    ESpellSource ResolveSpellSource(USpellData *Spell) const;

    UObject *FindSpellCatalystHolder(USpellData *Spell) const;

    FRuntimeAttachedItem *FindSpellCatalystAttachment(USpellData *Spell);

    // D-224
    TOptional<EItemTier> GetBuiltTierOfSocket(const FRuntimeAttachedItem *Attachment) const;

    // OBSOLETE (B-503q): GetPrimarySlotSpells / GetSecondarySlotSpells / GetActiveSlotSpells have no C++ game caller
    // (only the orchestrator debug print; Blueprints unchecked); the fight reads GetAvailableSpells. Delete after PIE.
    /** Get spells from primary slot only (Ring or evolved Weapon) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    TArray<USpellData *> GetPrimarySlotSpells() const;

    /** Get spells from secondary slot only (Generic with secondary weapon's crystal) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    TArray<USpellData *> GetSecondarySlotSpells() const;

    /** Get spells based on bShowPrimary state */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    TArray<USpellData *> GetActiveSlotSpells() const;

    // D-250
    // OBSOLETE (B-313) path, kept for enemies).
    TArray<FItemLoadoutSlot> GetUsableItems() const;

    UFUNCTION(BlueprintPure, Category = "Loadout|Cosmetics")
    UAnimMontage *GetItemUseAnimation(bool bIsSelfTarget) const;

    /** Get count of usable item slots (Blueprint friendly) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    int32 GetUsableItemCount() const;

    /** Get active weapon based on current loadout and bShowPrimary state */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    UWeaponData *GetActiveWeapon() const;

    /** Get primary weapon (nullptr if using ring/evolution) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    UWeaponData *GetPrimaryWeapon() const;

    /** Get secondary weapon (Generic only) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    UWeaponData *GetSecondaryWeapon() const;

    /** Get primary ring (Generic/Caster with ring in primary slot) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    URingData *GetPrimaryRing() const;

    /** Get active ring for Resonator (from ring loadout) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    URingData *GetActiveRing() const;

    /** Get primary evolution crystal */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    UEvolutionItemData *GetPrimaryEvolution() const;

    /** Enumerate every crystal-bearing slot currently equipped on this actor. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Crystals")
    TArray<FEquippedCrystalSlot> GetEquippedCrystals() const;

    static bool HasEquippedSourceForElement(AActor *Actor, ESpellElement Element);

    /** Get primary slot type */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    EPrimarySlotType GetPrimarySlotType() const;

    /** Get secondary slot type */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    ESecondarySlotType GetSecondarySlotType() const;

    /** Is currently using primary equipment? */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    bool IsShowingPrimary() const;

    /** Switch between primary/secondary (Generic) or armed/unarmed (Caster/Resonator) */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Combat")
    void ToggleEquipment();

    // D-008
    void SwapGearEffects(const TArray<FGatheredEffect> &OldGearEffects) const;

    /** Check if character has weapon access in current state */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    bool HasWeaponAccess() const;

    /** Check if character is currently armed */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    bool IsArmed() const;

    /** Check if current loadout has evolution */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    bool IsEvolved() const;

    /** Check if character has secondary equipment (Generic only; kept with an evolution primary, D-027) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    bool HasSecondaryEquipment() const;

    /** Always false: the secondary slot holds a weapon only (ESecondarySlotType) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    bool HasRingInSecondary() const;

    /** Get current stance based on armed state and active weapon */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    UStanceData *GetCurrentStance() const;

    /** Get current idle montage from stance */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    UAnimMontage *GetCurrentIdleMontage() const;

    /** Get current attack data from active weapon. Base type (attack/ability merge step 5a). */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    USkillDataBase *GetCurrentAttack() const;

    /** Get spells from evolved weapon crystal */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    TArray<USpellData *> GetWeaponResonateSpells() const;

    /** Get spells from ring (Generic secondary or Caster primary) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Combat")
    TArray<USpellData *> GetRingResonateSpells() const;

    /** Check if should use weapon's parry animation */
    UFUNCTION(BlueprintPure, Category = "Loadout|Defense")
    bool ShouldUseWeaponParry() const;

    /** Get dodge left animation */
    UFUNCTION(BlueprintPure, Category = "Loadout|Defense")
    UAnimMontage *GetDodgeLeftMontage() const;

    /** Get dodge right animation */
    UFUNCTION(BlueprintPure, Category = "Loadout|Defense")
    UAnimMontage *GetDodgeRightMontage() const;

    /** Get block animation */
    UFUNCTION(BlueprintPure, Category = "Loadout|Defense")
    UAnimMontage *GetBlockMontage() const;

    /** OBSOLETE (B-202, Q-182 changed by Crown): every Guard plays GetBlockMontage; no caller.
     *  Remove after PIE. Get parry animation (checks weapon override if loadout prefers it) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Defense")
    UAnimMontage *GetParryMontage() const;

    // D-170

    /** The guard this character parries with now. (D-170, Q-392) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Defense")
    EGuardStyle GetGuardStyle() const;

    // D-218, Q-503s
    bool GetFieldAttackPick(FFieldAttackEntry &OutPick) const;

    /** Choose the guard. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Defense")
    bool SetGuardStyle(EGuardStyle Style);

    /** The one guard-montage resolver. */
    UFUNCTION(BlueprintPure, Category = "Loadout|Defense")
    UAnimMontage *GetGuardMontage() const;

    static EGuardStyle ResolveGuardStyle(bool bWeaponInHand, const FGuid &ActiveWeaponId, EGuardStyle Chosen,
                                         const FGuid &ChosenWithWeaponId);

    /** Which element colours this character's landed-parry effect when the weapon guard has two sources (the weapon's crystal, or its own magic). (D-170, Q-393) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Defense")
    EParryElementPriority GetParryElementPriority() const;

    /** Choose the parry colour priority (the loadout screen's setting, D-024; wor.Guard.SetParryPriority until then). */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Defense")
    void SetParryElementPriority(EParryElementPriority Priority);

    /** Get unarmed stance */
    UFUNCTION(BlueprintPure, Category = "Loadout|Cosmetics")
    UStanceData *GetUnarmedStance() const;

    /** Get infusion display */
    UFUNCTION(BlueprintPure, Category = "Loadout|Cosmetics")
    UInfusionDisplayData *GetInfusionDisplay() const;

    /** Get ring switch animation (Resonator only) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Cosmetics")
    UAnimMontage *GetRingSwitchMontage() const;

    const FWeaponLoadoutEntry *GetActiveWeaponLoadout() const;

    const FRuntimeAttachedItem *GetActiveWeaponAttachment() const;

    // D-009
    const FRuntimeAttachedItem *GetStoneRingAttachment() const;

    // D-141
    const FRuntimeAttachedItem *GetActiveWeaponStoneSocket() const;
    const FRuntimeAttachedItem *GetStoneRingStoneSocket() const;

    float GetAttachedStonePercent(ESubStat Stat) const;

    float GetAttachedStonePercentForType(ECrystalType StoneType) const;

    const FWeaponLoadoutEntry *GetPrimaryWeaponLoadout() const;

    const FWeaponLoadoutEntry *GetSecondaryWeaponLoadout() const;

    const FRingLoadoutEntry *GetPrimaryRingLoadout() const;

    const FRingLoadoutEntry *GetActiveRingLoadout() const;

    // D-110
    const FLoadoutSlot *GetActiveSlot(EGearKind Kind) const;

    // Q-244, D-110
    void ForEachContributingGear(TFunctionRef<void(const FWeaponLoadoutEntry *Weapon, const FRingLoadoutEntry *Adapter)> Visit) const;

    // D-209
    bool IsWeaponSetPaired(const FWeaponLoadoutEntry &Weapon) const;

    // D-083
    FText GetBrokenSourceReason(const USpellData *Spell) const;

    /** D-240 (S-59): a party member's spell budget from its live pillar levels (run levels in a run); anyone
     *  else (an enemy, whose kit is fitted when rolled) keeps the full 24, or 48 for Broken Darkness. */
    int32 GetSpellBudget() const;

    /** S-59 (Q-S59): why an equipped innate / pool spell past the budget can't be cast; empty when it can. */
    FText GetOverBudgetReason(const USpellData *Spell) const;

    // Q-163b
    bool IsSpellFromBrokenRing(const USpellData *Spell) const;

    // ET-19

    // ET-19
    FText GetTurnSwitchRefusedReason() const;

    // D-110
    bool TrySwitchActiveSlot(EGearKind Kind, FText &OutReason);

    bool SwitchToNextUsableSlot(EGearKind Kind);

    // D-207
    TArray<UAbilityData *> GetOtherWeaponSkills() const;

    // D-207, ET-19
    bool SwitchToWeaponOfSkill(const USkillDataBase *Skill);

    void RevertSkillWeaponSwitch();

    void ResetTurnSwitch();

    /** Combined FEquipmentStatBonus for the actor's currently active equipment.
     *  Per-class resolution:
     *   - Generic dual weapon: active weapon StatBonus (which is which is gated by bShowPrimary)
     *   - Generic ring + weapon (primary ring + secondary weapon): both StatBonuses summed
     *   - Generic weapon-only / ring-only: that one slot only
     *   - Caster: primary-slot StatBonus only (weapon or ring)
     *   - Resonator: active-ring StatBonus + primary-weapon StatBonus (if a weapon is equipped)
     *  Returns a zero-initialized FEquipmentStatBonus if no equipment matches.
     *  Actor parameter is for caller clarity (always == GetOwner()). */
    UFUNCTION(BlueprintPure, Category = "Loadout|Stats")
    FEquipmentStatBonus GetActiveStatBonus(AActor *Actor) const;

    /** Aggregated per-instance status-buildup resistance across the actor's active equipment — same per-class resolution as GetActiveStatBonus, summing the ResistanceBonus of each contributing weapon/ring entry. */
    UFUNCTION(BlueprintPure, Category = "Loadout|Stats")
    FResistanceBonus GetActiveResistanceBonus(AActor *Actor) const;

    /** STARTING effects (non-conditional) from the actor's currently active gear,
     *  applied once at combat start. Coverage mirrors GetActiveStatBonus:
     *   - Generic   → active weapon; ring-primary adds primary ring + secondary weapon
     *   - Caster    → primary-slot gear (weapon OR ring, not both)
     *   - Resonator → active ring + primary weapon
     *   - Innate (primary-slot) evolution included; ATTACHED evolutions contribute
     *     NO effects (deliberate exception).
     *  Actor parameter is for caller clarity (always == GetOwner()). */
    UFUNCTION(BlueprintPure, Category = "Loadout|Effects")
    TArray<FSkillEffect> GetActiveEffects(AActor *Actor) const;

    TArray<FGatheredEffect> GetActiveEffectsGathered(AActor *Actor) const;

    TArray<FGatheredEffect> GetActiveConditionalEffectsGathered(AActor *Actor) const;

    /** OBSOLETE (B-357e): no C++ reader left; read GatherAttachedEvolutions (Place Weapon) instead. Kept for any
     *  Blueprint caller until Crown's PIE.
     *  Evolution crystal slotted in the PRIMARY WEAPON slot only.
     *  Returns nullptr for: secondary weapon crystal, ring crystal, non-evolution
     *  crystal in primary weapon, no weapon equipped, or non-Weapon primary slot. */
    UFUNCTION(BlueprintPure, Category = "Loadout|Stats")
    UEvolutionItemData *GetActivePrimaryEvolutionCrystal(AActor *Actor) const;

    /** OBSOLETE (B-357e): as GetActivePrimaryEvolutionCrystal; read GatherAttachedEvolutions instead.
     *  The full FEvolutionAttachment behind GetActivePrimaryEvolutionCrystal —
     *  same weapon-slot resolution, but returns the ATTACHMENT (by value), which
     *  carries the per-instance rolled state (GeneratedStatBonus/Resistance +
     *  pools) that the bare asset pointer cannot. Item == nullptr means none.
     *  U3c read sites combine asset Base + this attachment's Generated. */
    UFUNCTION(BlueprintPure, Category = "Loadout|Stats")
    FEvolutionAttachment GetActivePrimaryEvolutionAttachment(AActor *Actor) const;

    // D-147
    TArray<FAttachedEvolution> GatherAttachedEvolutions() const;

    FEvolutionAttachment GetCharacterSlotEvolution() const;

    // D-147, Q-357b
    TArray<FGatheredEffect> GetGearEvolutionPassivesForAction(EActionType ActionType, EInfusionSourceOption Source, int32 ChargeLevel) const;

    FString GetAttachedEvolutionsString() const;

    /** InstanceID of the owned FEvolutionInventoryEntry the active PRIMARY-SLOT evolution (PrimarySlotType == Evolution) was inflated from (iii-b — retained on FCombatLoadout). */
    UFUNCTION(BlueprintPure, Category = "Loadout|Stats")
    FGuid GetActivePrimaryEvolutionInstance() const;

    FRuntimeAttachedItem GetCrystalEntryByHolder(UObject *Holder) const;

    FRuntimeAttachedItem *FindAttachedItemByHolder(UObject *Holder);

    FRuntimeAttachedItem *FindAttachedItemForSlot(const FEquippedCrystalSlot &Slot);
    FRuntimeAttachedItem GetCrystalEntryForSlot(const FEquippedCrystalSlot &Slot) const;
    void ResetCrystalEntryForSlot(const FEquippedCrystalSlot &Slot);
    int32 RepairCrystalEntryForSlot(const FEquippedCrystalSlot &Slot, int32 Amount);

    /** Resets the attachment to its default (empty) state. Used by end-of-combat
     *  crystal destruction. No-op if no matching entry exists. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Crystal")
    void ResetCrystalEntryByHolder(UObject *Holder);

    /** Repairs the attachment by Amount, clamped to MaxDurability.
     *  Returns the new CurrentDurability after the repair. Returns -1 if
     *  no matching entry exists. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Crystal")
    int32 RepairCrystalEntryByHolder(UObject *Holder, int32 Amount);

    /** Applies wear to the attachment by Amount. Returns true if the
     *  wear caused the attachment to break. Returns false if no matching entry
     *  exists or if it didn't break. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Crystal")
    bool ApplyWearToCrystalEntryByHolder(UObject *Holder, int32 Amount);

    /** Applies wear to the active loadout's standalone primary-slot evolution (PrimarySlotType==Evolution, e.g. Broken Darkness). */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Crystal")
    bool ApplyWearToActivePrimaryEvolution(int32 Amount, bool bForceWear = false);

    /** Between-combat repair of the active loadout's standalone primary-slot evolution, broken included (Q-159c), clamped to its MaxDurability. */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Crystal")
    int32 RepairActivePrimaryEvolution(int32 Amount);

    /** Clears the active loadout's primary evolution slot if its attachment is broken (durability <= 0 and breakable). */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Crystal")
    bool ClearBrokenPrimaryEvolution();

    FCarriedGearState SnapshotCarriedGear() const;

    int32 ApplyCarriedGear(const FCarriedGearState &Carried);

    /** Unconditionally empties the active loadout's primary evolution slot (player-initiated removal, not a break sweep). */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Crystal")
    bool ClearPrimaryEvolution();

    /** Reset battle state (call after battle ends). */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Battle")
    void ResetBattleState();

    /** Initialize loadout from CharacterData and Inventory */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Setup")
    void InitializeFromCharacterData(UCharacterData *CharacterData, UInventoryComponent *Inventory);

    /** Auto-populate loadout from inventory (best available) */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Setup")
    bool AutoPopulateLoadout(int32 LoadoutIndex, UInventoryComponent *Inventory);

    /** Clear all equipment from loadout */
    UFUNCTION(BlueprintCallable, Category = "Loadout|Setup")
    void ClearLoadout(int32 LoadoutIndex);

    /** Fired when active loadout changes (use GetActiveLoadout() to get data) */
    UPROPERTY(BlueprintAssignable, Category = "Loadout|Events")
    FOnLoadoutChanged OnLoadoutChanged;

    /** Fired when item is used in combat */
    UPROPERTY(BlueprintAssignable, Category = "Loadout|Events")
    FOnLoadoutItemUsed OnItemUsed;

    /** Fired when loadout validation fails */
    UPROPERTY(BlueprintAssignable, Category = "Loadout|Events")
    FOnLoadoutValidationFailed OnValidationFailed;

    /** Fired when parts of a loadout are dropped, one message per part ("Removed: ..."). */
    UPROPERTY(BlueprintAssignable, Category = "Loadout|Events")
    FOnLoadoutPartsDropped OnPartsDropped;

    /** Fired when the active weapon changes (B-138): loadout switch, weapon toggle, slot edits,
     *  init, carried gear, evolution cleared, and any inventory change (a load, gear removed). */
    UPROPERTY(BlueprintAssignable, Category = "Loadout|Events")
    FOnActiveWeaponChanged OnActiveWeaponChanged;

    void NotifyActiveWeaponChanged();

    // D-218
    void RecordWeaponInHand() const;

    void NotifyApparelChanged();

    /** Debug: Log current loadout state */
    UFUNCTION(BlueprintCallable, Category = "Debug")
    void DebugLogLoadout();

    /** Debug: print the active loadout's validation findings, run ClearInvalidSlots, then re-print to show the cleared result. */
    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Debug")
    void DebugClearAndReportValidation();

    UCharacterData *GetOwnerCharacterData() const;

private:
    // ET-19
    bool bUsedTurnSwitch = false;

    /** The weapon OnActiveWeaponChanged last announced. */
    UPROPERTY(Transient)
    TObjectPtr<UWeaponData> LastNotifiedWeapon;

    // S-79
    UPROPERTY(Transient)
    TArray<TObjectPtr<UAbilityData>> FightAbilities;

    UPROPERTY(Transient)
    TArray<TObjectPtr<USpellData>> FightSpells;

    EGuardStyle LocalGuardStyle = EGuardStyle::Weapon;
    FGuid LocalGuardWeaponId;

    EParryElementPriority LocalParryElementPriority = EParryElementPriority::Weapon;

    const FPartyMember *FindGuardRecord() const;

    /** Inventory edits (loads, gear removed) write SavedLoadouts directly; re-check the weapon. */
    UFUNCTION()
    void HandleInventoryChanged(EInventoryChangeType ChangeType);

    /** An owned weapon's or ring's socket changed; the loadouts holding it drop the parts the change broke (wrong-element spells, an over-cap list), with a message. (D-081) */
    UFUNCTION()
    void HandleGearSocketChanged(FGuid GearID);

    UInventoryComponent *GetInventoryComponent() const;

    FCombatLoadout *GetActiveLoadoutInStep() const;

    bool IsWornByAnother(const FGuid &GearID) const;

    mutable TWeakObjectPtr<const UCharacterData> WearerKeyData;
    mutable FName WearerKey;

    const FRingLoadoutEntry *GetActiveAdapterLegacyEntry() const;

    bool TrySwitchSlotTo(EGearKind Kind, int32 AdapterIndex, FText &OutReason);

    const FLoadoutSlot *GetActiveSlotIn(const FCombatLoadout &Loadout, EGearKind Kind) const;
    mutable TWeakObjectPtr<UInventoryComponent> CachedInventory;
    mutable TWeakObjectPtr<UCharacterDataComponent> CachedCharacterDataComponent;

    static void InitializeBDPools(FCombatLoadout &Loadout);

    void ApplyBDPoolsIfBroken();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Is loadout ready for battle? */
    UPROPERTY(BlueprintReadOnly, Category = "Loadout|Runtime")
    bool bIsReadyForBattle = false;

    // D-250, Q-250, D-064
    TMap<FCrystalId, int32> FightItemUses;

    // OBSOLETE (B-354, D-143): B-313's pouch uses this fight per D-072 tier band.
    TMap<int32, int32> BattleBandUses;

    // OBSOLETE (B-354, D-143; unused since D-250, GetFightItemsLeft): how many of Id this fight still allows from the pouch.
    int32 GetCarriedBandRoom(const FCrystalId &Id) const;

    void EnsureDefaultLoadout();

    bool TryChangeLoadout(int32 LoadoutIndex, bool bHasPick,
                          TFunctionRef<FText(const FCombatLoadout &, ECharacterClass)> CheckTarget,
                          TFunctionRef<void(FCombatLoadout &)> Change, FText &OutRefusal);

    void AnnounceDroppedParts(int32 LoadoutIndex, const TArray<FInvalidSlotFinding> &Dropped);

    void ClaimSharedGear();
};