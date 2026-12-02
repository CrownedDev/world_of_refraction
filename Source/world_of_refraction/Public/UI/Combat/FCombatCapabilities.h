
#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "UI/Combat/PieMenuButtonData.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "FCombatCapabilities.generated.h"

class ULoadoutComponent;
class USpellData;
class UAbilityData;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FCombatCapabilities
{
    GENERATED_BODY()

    /** Active weapon exists - show Attack */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bCanAttack = false;

    /** Active weapon has abilities - show Abilities */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bCanUseAbilities = false;

    /** Active weapon has crystal with spells - show Resonate Weapon */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bHasWeaponCrystal = false;

    /** Caster with innate spells - show Refractions */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bHasRefractions = false;

    /** Evolution primary with spells - show Breakthrough */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bHasBreakthrough = false;

    /** Ring in primary slot (Generic/Caster) - show Resonate Ring */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bHasPrimaryRing = false;

    /** Resonator ring loadout has at least one ring - show Resonate Ring */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bHasRingLoadout = false;

    /** Generic with secondary weapon - show Switch Weapon */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bCanSwitchWeapon = false;

    /** Resonator with multiple rings - show Switch Ring */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bCanSwitchRing = false;

    /** Loadout has at least one usable item - show Items */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Actions")
    bool bHasItems = false;

    // Never re-query LoadoutComponent after BuildFrom() runs.

    /** Spells for Resonate Weapon submenu */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    TArray<USpellData *> WeaponCrystalSpells;

    /** Spells for Resonate Ring submenu (primary ring slot or Resonator active ring) */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    TArray<USpellData *> RingSpells;

    /** Spells for Refractions submenu (Caster innate) */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    TArray<USpellData *> RefractionSpells;

    /** D-301 point 3: a Broken Darkness caster's Refractions show pool tabs, not schools: Darkness (its Darkness pool)
     *  and, while an absorbed element has a list (FCombatLoadout::GetBDCastPool), that element. */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    bool bBDPoolTabs = false;

    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    TArray<USpellData *> BDDarknessSpells;

    /** None when nothing is absorbed (or the absorbed element's list is empty): only the Darkness tab shows. */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    ESpellElement BDAbsorbedElement = ESpellElement::None;

    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    TArray<USpellData *> BDAbsorbedSpells;

    /** The spells a pool tab lists (empty for any other element). */
    const TArray<USpellData *> &GetBDPoolSpells(ESpellElement Pool) const
    {
        return Pool == ESpellElement::Darkness ? BDDarknessSpells : Pool == BDAbsorbedElement ? BDAbsorbedSpells : EmptySpells;
    }

    /** Spells for Breakthrough submenu (Evolution) */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    TArray<USpellData *> BreakthroughSpells;

    /** Listed spells whose source is broken, with the reason. Shown greyed out. (D-083) */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Spells")
    TMap<TObjectPtr<USpellData>, FText> BlockedSpellReasons;

    /** Abilities for Abilities submenu (from active weapon) */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Abilities")
    TArray<UAbilityData *> WeaponAbilities;

    /** The skill list of the weapon not in hand (a Generic with two weapon entries). (D-207) */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Abilities")
    TArray<UAbilityData *> OtherWeaponAbilities;

    /** The weapon not in hand's name, for the other weapon's skill buttons. */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Display")
    FString OtherWeaponName;

    /** Usable items in the active loadout's item slots (CrystalId only —
     *  resolve display name via ItemIdentity::GetDisplayName). */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Items")
    TArray<FCrystalId> AvailableItems;

    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Display")
    FString ActiveWeaponName;

    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Display")
    FString ActiveRingName;

    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Display")
    FLinearColor WeaponCrystalColor = FLinearColor::White;

    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Display")
    FLinearColor RingColor = FLinearColor::White;

    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Display")
    FLinearColor RefractionColor = FLinearColor::White;

    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Display")
    FLinearColor BreakthroughColor = FLinearColor::White;

    /** Non-evolved ring has break chance - shown in button description */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities|Display")
    bool bRingHasBreakChance = false;

    /** Stored so submenus know which ring source to route to */
    UPROPERTY(BlueprintReadOnly, Category = "Capabilities")
    ECharacterClass CharacterClass = ECharacterClass::Generic;

    static FCombatCapabilities BuildFrom(
        ULoadoutComponent *LC,
        ECharacterClass CharClass,
        FLinearColor InRefractionColor,
        TFunction<FLinearColor(int32)> GetElementColorFn);

    bool HasAnyAction() const
    {
        return bCanAttack || bHasWeaponCrystal || bHasRefractions ||
               bHasBreakthrough || bHasPrimaryRing || bHasRingLoadout;
    }

    bool ShouldShowResonateRing() const
    {
        return bHasPrimaryRing || bHasRingLoadout;
    }

    // D-083
    FText GetBlockedReason(const USpellData *Spell) const
    {
        const FText *Reason = BlockedSpellReasons.Find(const_cast<USpellData *>(Spell));
        return Reason ? *Reason : FText::GetEmpty();
    }

    const TArray<USpellData *> &GetSpellsForCategory(EPieMenuCategory Category) const;

    static const TArray<USpellData *> EmptySpells;
};