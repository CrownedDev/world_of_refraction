
#pragma once

#include "CoreMinimal.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "FWeaponLoadoutEntry.generated.h"

class UAbilityData;
class USpellData;
class USkillDataBase;

/**
 * FWeaponLoadoutEntry
 * Weapon configured for combat with assigned abilities and spells
 *
 * Ability slots: 6 total, first N locked by weapon's PresetAbilities
 * Spell slots: 6 total, only if weapon has crystal attached
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWeaponLoadoutEntry
{
    GENERATED_BODY()

    /** The weapon from inventory (includes crystal/evolution state) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FWeaponInventoryEntry WeaponEntry;

    /** The off hand of a weapon set (dual wield), empty for a weapon alone. (D-209, D-210) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FWeaponInventoryEntry OffHandEntry;

    /** OBSOLETE (B-351, D-145; delete in the D-124 sweep): the position-merge override list. Read only while the
     *  weapon's one skill-slot list is not active (WeaponEntry.bSkillSlotsActive). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities")
    TArray<UAbilityData *> AssignedAbilities;

    /** Assigned spells (max 6, only valid if weapon has crystal).
     *  Sequential override list — see GetAllSpells(). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spells")
    TArray<USpellData *> AssignedSpells;

    /** Per-loadout attack override. If set, replaces the weapon asset's
     *  WeaponAttack for this entry in combat. Base type (attack/ability merge) holding a UAbilityData
     *  with bIsAttack=true. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Overrides")
    USkillDataBase *OverrideAttack = nullptr;

    /** OBSOLETE (B-392, D-170): the guard is a per-character setting now (ULoadoutComponent::GetGuardStyle); only the
     *  obsolete GetParryMontage reads this. Remove with it after PIE.
     *  Use this weapon's own parry animation instead of the character's. Per-equipped-weapon decision. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Overrides")
    bool bUseWeaponParryAnimation = true;

    bool IsValid() const
    {
        return WeaponEntry.IsValid();
    }

    bool HasOffHand() const
    {
        return WeaponEntry.IsValid() && OffHandEntry.IsValid();
    }

    bool CanHaveSpells() const
    {
        return WeaponEntry.CanCastSpells();
    }

    // OBSOLETE (B-351, D-145; delete in the D-124 sweep): built-ins are never locked; the player can replace any.
    int32 GetLockedAbilityCount() const;

    // D-145

    // D-175
    int32 GetSkillSlotCount() const;

    int32 GetTierSkillSlotCount() const;

    bool IsGemSkillSlot(int32 Slot) const;

    // Q-098
    bool CanHoldSkill(int32 Slot, const UAbilityData *Ability, FText *OutReason = nullptr) const;

    TArray<UAbilityData *> GetSkillSlots() const;

    // D-145
    TArray<UAbilityData *> GetSkillSlotAbilities() const;

    bool ReplaceSkill(int32 Slot, UAbilityData *Ability);

    bool RestoreSkill(int32 Slot);

    FString GetSkillSlotString() const;

    int32 GetCustomizableAbilityCount() const;

    // OBSOLETE (B-351, D-145; delete in the D-124 sweep): the position merge.
    TArray<UAbilityData *> GetAllAbilities() const;

    TArray<UAbilityData *> GetLockedAbilities() const;

    TArray<UAbilityData *> GetCustomizableAbilities() const;

    bool IsAbilitySlotLocked(int32 SlotIndex) const
    {
        return SlotIndex < GetLockedAbilityCount();
    }

    TArray<USpellData *> GetAllSpells() const;

    TArray<USpellData *> GetAllSpellsUncapped() const;

    // Q-147
    int32 GetSpellSlotCap() const;

    int32 GetSpellsOverCap() const;

    // D-145

    TArray<USpellData *> GetSpellSlots() const;

    bool ReplaceSpell(int32 Slot, USpellData *Spell);

    bool RestoreSpell(int32 Slot);

    FString GetSpellSlotString() const;

    int32 GetSpellCount() const
    {
        return WeaponEntry.GetSpellCount();
    }

    bool ValidateAbilities(const struct FAbilityCollection &OwnedAbilities) const;

    bool ValidateSpells(const struct FSpellCollection &OwnedSpells) const;

    bool Validate(const FAbilityCollection &OwnedAbilities, const FSpellCollection &OwnedSpells) const
    {
        return ValidateAbilities(OwnedAbilities) && ValidateSpells(OwnedSpells);
    }

    void InitializeFromWeapon();

    void Clear()
    {
        WeaponEntry = FWeaponInventoryEntry();
        OffHandEntry = FWeaponInventoryEntry();
        AssignedAbilities.Empty();
        AssignedSpells.Empty();
        OverrideAttack = nullptr;
        bUseWeaponParryAnimation = true;
    }
};
