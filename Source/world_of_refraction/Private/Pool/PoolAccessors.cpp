// PoolAccessors.cpp
// Bodies for the accessor/translator layer. The asset-dereffing accessors include the data-asset
// headers here (kept out of the public header). All assets are always-loaded → derefs are cheap.

#include "Pool/PoolAccessors.h"

#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"

namespace PoolAccessors
{

    ESpellElement GetElement(const FWeaponInventoryEntry &Entry)
    {
        return Entry.GetElement();
    }

    ESpellElement GetElement(const FRingInventoryEntry &Entry)
    {
        return Entry.GetElement();
    }

    ESpellElement GetElement(const FEvolutionInventoryEntry &Entry)
    {
        return Entry.Item ? Entry.Item->GetAssociatedElement() : ESpellElement::Generic;
    }

    ESpellElement GetElement(const FSpellInstance &Instance)
    {
        return Instance.Spell ? Instance.Spell->Element : ESpellElement::Generic;
    }

    ESpellElement GetElement(const FCrystalId &Id)
    {
        return ItemIdentity::GetElement(Id);
    }

    EItemTier GetTier(const FWeaponInventoryEntry &Entry) { return Entry.Tier; }
    EItemTier GetTier(const FRingInventoryEntry &Entry) { return Entry.Tier; }
    EItemTier GetTier(const FEvolutionInventoryEntry &Entry) { return Entry.Tier; }
    EItemTier GetTier(const FSpellInstance &Instance) { return Instance.Tier; }
    EItemTier GetTier(const FAbilityInstance &Instance) { return Instance.Tier; }
    EItemTier GetTier(const FCrystalId &Id) { return Id.Tier; }

    EItemQuality GetQuality(const FWeaponInventoryEntry &Entry) { return Entry.Quality; }
    EItemQuality GetQuality(const FRingInventoryEntry &Entry) { return Entry.Quality; }
    EItemQuality GetQuality(const FEvolutionInventoryEntry &Entry) { return Entry.Quality; }
    EItemQuality GetQuality(const FSpellInstance &Instance) { return Instance.Quality; }
    EItemQuality GetQuality(const FAbilityInstance &Instance) { return Instance.Quality; }

    EWeaponType GetWeaponType(const FWeaponInventoryEntry &Entry)
    {
        return Entry.Weapon ? Entry.Weapon->WeaponType : EWeaponType::Sword;
    }

    EWeaponType GetWeaponType(const FAbilityInstance &Instance)
    {
        return Instance.Ability ? Instance.Ability->RequiredWeaponType : EWeaponType::Sword;
    }

    ESpellSchool GetSchool(const FSpellInstance &Instance)
    {
        return Instance.Spell ? Instance.Spell->GetSchool() : ESpellSchool::Conjuration;
    }

    EItemBucket GetBucket(const FCrystalId &Id)
    {
        return CrystalTypeHelpers::IsGemType(Id.Type) ? EItemBucket::Crystal : EItemBucket::AugmentStone;
    }

    bool MatchesFilter(const FPoolFilter &F, const FWeaponInventoryEntry &Entry)
    {
        if (F.bUseSchool) return false;
        if (F.bUseElement && GetElement(Entry) != F.Element) return false;
        if (F.bUseWeaponType && (!Entry.Weapon || Entry.Weapon->WeaponType != F.WeaponType)) return false;
        if (F.bUseTier && Entry.Tier != F.Tier) return false;
        if (F.bUseQuality && Entry.Quality != F.Quality) return false;
        return true;
    }

    bool MatchesFilter(const FPoolFilter &F, const FRingInventoryEntry &Entry)
    {
        if (F.bUseSchool) return false;
        if (F.bUseWeaponType) return false;
        if (F.bUseElement && GetElement(Entry) != F.Element) return false;
        if (F.bUseTier && Entry.Tier != F.Tier) return false;
        if (F.bUseQuality && Entry.Quality != F.Quality) return false;
        return true;
    }

    bool MatchesFilter(const FPoolFilter &F, const FEvolutionInventoryEntry &Entry)
    {
        if (F.bUseSchool) return false;
        if (F.bUseWeaponType) return false;
        if (F.bUseElement && GetElement(Entry) != F.Element) return false;
        if (F.bUseTier && Entry.Tier != F.Tier) return false;
        if (F.bUseQuality && Entry.Quality != F.Quality) return false;
        return true;
    }

    bool MatchesFilter(const FPoolFilter &F, const FSpellInstance &Instance)
    {
        if (F.bUseWeaponType) return false;
        if (F.bUseElement && (!Instance.Spell || Instance.Spell->Element != F.Element)) return false;
        if (F.bUseSchool && (!Instance.Spell || Instance.Spell->GetSchool() != SpellSchools::ToCurrent(F.School))) return false;
        if (F.bUseTier && Instance.Tier != F.Tier) return false;
        if (F.bUseQuality && Instance.Quality != F.Quality) return false;
        return true;
    }

    bool MatchesFilter(const FPoolFilter &F, const FAbilityInstance &Instance)
    {
        if (F.bUseElement) return false;
        if (F.bUseSchool) return false;
        if (F.bUseWeaponType && (!Instance.Ability || Instance.Ability->RequiredWeaponType != F.WeaponType)) return false;
        if (F.bUseTier && Instance.Tier != F.Tier) return false;
        if (F.bUseQuality && Instance.Quality != F.Quality) return false;
        return true;
    }

    bool MatchesFilter(const FPoolFilter &F, const FCrystalId &Id)
    {
        if (F.bUseSchool) return false;
        if (F.bUseWeaponType) return false;
        if (F.bUseQuality) return false;
        if (F.bUseElement && ItemIdentity::GetElement(Id) != F.Element) return false;
        if (F.bUseTier && Id.Tier != F.Tier) return false;
        return true;
    }
}
