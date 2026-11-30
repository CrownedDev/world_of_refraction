
#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Equipment/Weapons/EWeaponSlotType.h"
#include "Loadout/FCombatLoadout.h"
#include "Equipment/FEquippedItemSlot.h"
#include "FSavedLoadout.generated.h"

class UApparelData;

class UWeaponData;
class URingData;
class UEvolutionItemData;
class USpellData;
class UAbilityData;

/** FSpellRef Saved-side spell + per-instance identity pairing (cluster ii-a). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSpellRef
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Spell")
    USpellData *Spell = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Spell")
    FGuid InstanceID;

    FSpellRef() = default;
    explicit FSpellRef(USpellData *InSpell) : Spell(InSpell) {}

    static TArray<USpellData *> ExtractSpells(const TArray<FSpellRef> &Refs)
    {
        TArray<USpellData *> Out;
        Out.Reserve(Refs.Num());
        for (const FSpellRef &Ref : Refs)
        {
            Out.Add(Ref.Spell);
        }
        return Out;
    }
};

/** FSavedBDElementSpellPool Saved-side Broken Darkness element pool (cluster ii-a2). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSavedBDElementSpellPool
{
    GENERATED_BODY()

    /** Element this pool channels (matches the runtime pool's Element). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spells")
    ESpellElement Element = ESpellElement::Generic;

    /** Spells in this pool (max 6, each matching Element) + their owned-instance identities. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spells")
    TArray<FSpellRef> Spells;

    FBDElementSpellPool ToRuntimePool() const
    {
        FBDElementSpellPool Pool;
        Pool.Element = Element;
        Pool.Spells = FSpellRef::ExtractSpells(Spells);
        return Pool;
    }
};

/** FResonatorRingSlot One Resonator ring slot — pairs a ring asset with the spell-override list that applies to that ring in this loadout. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FResonatorRingSlot
{
    GENERATED_BODY()

    /** The ring asset assigned to this slot */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ring")
    URingData* Ring = nullptr;

    /** Optional owned-instance reference (shape B): pairs with Ring — the asset says WHICH ring type, this (when valid) says WHICH owned copy, matched against FRingInventoryEntry::PersistentID at inflation (U1c). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Ring")
    FGuid RingInstance;

    /** Spells assigned to this ring's slots in this loadout (overrides the ring's defaults). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ring")
    TArray<FSpellRef> AssignedSpells;
};

/** FSavedLoadout Inline asset-side loadout configuration. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSavedLoadout
{
    GENERATED_BODY()

    /** Display name for UI. Empty on construction so UInventoryData's
     *  PostEditChangeProperty auto-fills "Loadout N" for new entries;
     *  designers can override and renames are preserved. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1. Identity")
    FString LoadoutName;

    /** Which character class this loadout is designed for */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1. Identity")
    ECharacterClass RequiredClass = ECharacterClass::Generic;

    /** If true, character starts combat showing primary equipment stance. If false, starts showing secondary (Generic) or unarmed (Caster/Resonator). Visual/stance flag — does not gate combat capability. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1. Identity", meta = (DisplayName = "Starts Showing Primary"))
    bool bShowPrimary = true;

    /** Innate spells (Caster only - up to 24, must match InnateElement).
     *  For a Broken Darkness template this is the Darkness pool (max 6). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2. Class|Caster Spells",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Caster", EditConditionHides))
    TArray<FSpellRef> InnateSpells;

    /** Broken Darkness per-element spell pools (Fire/Water/Earth/Wind/Light/
     *  Lightning/Void). Authored for BD enemy templates; leave empty for a
     *  normal Caster. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2. Class|Caster Spells",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Caster", EditConditionHides))
    TArray<FSavedBDElementSpellPool> BDSpellPools;

    /** Each entry's skill and spell picks by piece (only GearID, AssignedAbilities and SpellOverrides are read), so a custom loadout keeps them through the pool and the save. (D-224) */
    UPROPERTY()
    TArray<FLoadoutSlot> EntryPicks;

    /** Equipped adapters: a Resonator's (at most 5, D-206), or B-480 (D-210) a Generic's one adapter entry beside its
     *  weapons. Each slot pairs a ring with its per-loadout spell overrides. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2. Class|Resonator Rings",
              meta = (EditCondition = "RequiredClass != ECharacterClass::Caster", EditConditionHides))
    TArray<FResonatorRingSlot> EquippedRings;

    /** Apparel worn with this loadout (outside the budget), each with its owned instance (invalid: an authored piece, built from the asset). Parallel arrays. (D-164) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2. Class|Apparel")
    TArray<TObjectPtr<UApparelData>> Apparel;

    UPROPERTY(BlueprintReadOnly, Category = "2. Class|Apparel")
    TArray<FGuid> ApparelInstances;

    /** Primary slot type (Generic/Caster: Weapon/Ring/Evolution, Resonator: Weapon/Evolution only) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3. Primary",
              meta = (EditCondition = "RequiredClass != ECharacterClass::Resonator", EditConditionHides))
    EPrimarySlotType PrimarySlotType = EPrimarySlotType::None;

    /** Primary weapon (when PrimarySlotType == Weapon) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3. Primary",
              meta = (EditCondition = "PrimarySlotType == EPrimarySlotType::Weapon", EditConditionHides))
    UWeaponData *PrimaryWeapon = nullptr;

    /** Optional owned-instance reference (shape B): pairs with PrimaryWeapon — the asset says WHICH weapon type, this (when valid) says WHICH owned copy, matched against FWeaponInventoryEntry::PersistentID at inflation (U1c). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "3. Primary",
              meta = (EditCondition = "PrimarySlotType == EPrimarySlotType::Weapon", EditConditionHides))
    FGuid PrimaryWeaponInstance;

    /** The primary set's off hand (Generic only; a same-type pair, WeaponSetRules::CheckPair). Null for a weapon alone. (D-209) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3. Primary",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Generic && PrimarySlotType == EPrimarySlotType::Weapon", EditConditionHides))
    UWeaponData *PrimaryOffHandWeapon = nullptr;

    /** Owned-instance reference pairing with PrimaryOffHandWeapon (see PrimaryWeaponInstance). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "3. Primary",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Generic && PrimarySlotType == EPrimarySlotType::Weapon", EditConditionHides))
    FGuid PrimaryOffHandInstance;

    /** Primary ring (Generic/Caster only, when PrimarySlotType == Ring) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3. Primary",
              meta = (EditCondition = "RequiredClass != ECharacterClass::Resonator && PrimarySlotType == EPrimarySlotType::Ring", EditConditionHides))
    URingData *PrimaryRing = nullptr;

    /** Optional owned-instance reference pairing with PrimaryRing (see
     *  PrimaryWeaponInstance). Invalid = asset inflation. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "3. Primary",
              meta = (EditCondition = "RequiredClass != ECharacterClass::Resonator && PrimarySlotType == EPrimarySlotType::Ring", EditConditionHides))
    FGuid PrimaryRingInstance;

    /** Primary evolution crystal (when PrimarySlotType == Evolution) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3. Primary",
              meta = (EditCondition = "PrimarySlotType == EPrimarySlotType::Evolution", EditConditionHides))
    UEvolutionItemData *PrimaryEvolution = nullptr;

    /** Optional owned-instance reference pairing with PrimaryEvolution — matched
     *  against FEvolutionInventoryEntry::InstanceID (evolution's existing FGuid)
     *  at inflation (U1c). Invalid = asset inflation. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "3. Primary",
              meta = (EditCondition = "PrimarySlotType == EPrimarySlotType::Evolution", EditConditionHides))
    FGuid PrimaryEvolutionInstance;

    /** Abilities assigned to primary weapon (max 6) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3. Primary|Config",
              meta = (EditCondition = "PrimarySlotType == EPrimarySlotType::Weapon", EditConditionHides))
    TArray<UAbilityData *> PrimaryWeaponAbilities;

    /** Evolution spells (player-found world drops with RequiredEvolutionCrystal validation). FSpellRef
     *  pairs each with its owned-instance identity (ii-a); inflation copies .Spell out to the runtime. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3. Primary|Config",
              meta = (EditCondition = "PrimarySlotType == EPrimarySlotType::Evolution", EditConditionHides))
    TArray<FSpellRef> EvolutionSpells;

    /** Secondary slot type (Generic only - None or Weapon) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4. Secondary",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Generic", EditConditionHides))
    ESecondarySlotType SecondarySlotType = ESecondarySlotType::None;

    /** Secondary weapon (Generic only, when SecondarySlotType == Weapon) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4. Secondary",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Generic && SecondarySlotType == ESecondarySlotType::Weapon", EditConditionHides))
    UWeaponData *SecondaryWeapon = nullptr;

    /** Optional owned-instance reference pairing with SecondaryWeapon (see
     *  PrimaryWeaponInstance). Invalid = asset inflation. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "4. Secondary",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Generic && SecondarySlotType == ESecondarySlotType::Weapon", EditConditionHides))
    FGuid SecondaryWeaponInstance;

    /** The secondary set's off hand (see PrimaryOffHandWeapon). (D-209) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4. Secondary",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Generic && SecondarySlotType == ESecondarySlotType::Weapon", EditConditionHides))
    UWeaponData *SecondaryOffHandWeapon = nullptr;

    /** Owned-instance reference pairing with SecondaryOffHandWeapon (see PrimaryWeaponInstance). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "4. Secondary",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Generic && SecondarySlotType == ESecondarySlotType::Weapon", EditConditionHides))
    FGuid SecondaryOffHandInstance;

    /** Abilities assigned to secondary weapon (Generic only, max 6) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4. Secondary|Config",
              meta = (EditCondition = "RequiredClass == ECharacterClass::Generic && SecondarySlotType == ESecondarySlotType::Weapon", EditConditionHides))
    TArray<UAbilityData *> SecondaryWeaponAbilities;

    /** Equipped item slots (max 6, max 3 quantity per slot, unique by ECrystalType). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "5. Items")
    TArray<FEquippedItemSlot> EquippedItems;

    /** When true, runtime auto-equips items from inventory at combat start (and refills empty/partial slots between combats), ignoring each slot's designer-authored Quantity. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "5. Items",
              meta = (DisplayName = "Auto-Equip Items at Combat Start"))
    bool bAutoEquipItemsOnCombatStart = false;

    bool IsValidForClass(ECharacterClass CharacterClass) const;

    // D-073, D-080, Q-161
    TArray<FString> GetValidationErrors(TOptional<bool> bCharacterIsBrokenDarkness = TOptional<bool>(), int32 SpellDiscount = 0,
                                       bool bCheckSpellBudget = true) const;

    bool HasValidationErrors() const;

    TArray<USpellData *> GetAllSpells() const;

    TArray<UAbilityData *> GetAllAbilities() const;

    UWeaponData *GetPrimaryWeapon() const;

    URingData *GetPrimaryRing() const;

    UEvolutionItemData *GetPrimaryEvolution() const;

    bool IsEvolutionLoadout() const { return PrimarySlotType == EPrimarySlotType::Evolution; }
};
