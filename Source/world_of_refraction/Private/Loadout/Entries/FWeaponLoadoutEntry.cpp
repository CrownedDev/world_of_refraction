
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Loadout/WeaponSetRules.h"
#include "Loadout/SkillRequirementRules.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Loadout/Entries/FAbilityCollection.h"
#include "Loadout/Entries/FSpellCollection.h"
#include "Skills/Definitions/ElementHelpers.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Loadout/SkillSlotList.h"
#include "Loadout/WeaponSpellRules.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "WeaponLoadoutEntry"

int32 FWeaponLoadoutEntry::GetLockedAbilityCount() const
{
    return 0;  // D-224
}

int32 FWeaponLoadoutEntry::GetCustomizableAbilityCount() const
{
    const int32 StarterFloor = WeaponEntry.bGateStarter ? WeaponSetRules::STARTER_SET_MIN_SKILL_SLOTS : 0;  // D-305
    const int32 Cap = WeaponEntry.Weapon
                          ? FMath::Max(CrystalEffectTable::SlotsForContainerTier(WeaponEntry.Tier), StarterFloor)
                          : LoadoutConstants::MAX_WEAPON_ABILITIES;
    return Cap - GetLockedAbilityCount();
}

int32 FWeaponLoadoutEntry::GetSkillSlotCount() const
{
    const int32 TierSlots = GetTierSkillSlotCount();
    // Q-098
    constexpr int32 NO_SPELL_SOURCE_SLOTS = 0;
    const int32 ConvertedSpellSlots = WeaponSpellRules::WeaponsGiveSpells()
                                          ? 0
                                          : CrystalEffectTable::ResolveSpellSlotCap(WeaponEntry.GetAttachedItem(), NO_SPELL_SOURCE_SLOTS);
    return TierSlots + ConvertedSpellSlots;
}

int32 FWeaponLoadoutEntry::GetTierSkillSlotCount() const
{
    // D-175, D-211
    return WeaponSetRules::GetSetTierSlots(*this);
}

bool FWeaponLoadoutEntry::IsGemSkillSlot(int32 Slot) const
{
    return Slot >= GetTierSkillSlotCount() && Slot < GetSkillSlotCount();
}

bool FWeaponLoadoutEntry::CanHoldSkill(int32 Slot, const UAbilityData *Ability, FText *OutReason) const
{
    if (!Ability || !IsGemSkillSlot(Slot))
    {
        return true;
    }
    const ESpellElement GemElement = WeaponEntry.GetAttachedItem().GetElement();
    if (Ability->Element == ESpellElement::None || Ability->Element == ESpellElement::Generic || Ability->Element == GemElement)
    {
        return true;
    }
    if (OutReason)
    {
        *OutReason = FText::Format(LOCTEXT("GemSlotElement", "{0} is {1}: this slot takes only {2} skills or skills with no element."),
                                   FText::FromString(Ability->Name), WoRGameNames::GetElementName(Ability->Element),
                                   WoRGameNames::GetElementName(GemElement));
    }
    return false;
}

FString FWeaponLoadoutEntry::GetSkillSlotString() const
{
    const TArray<UAbilityData *> Slots = GetSkillSlots();
    FString Out = FString::Printf(TEXT("%s skill slots: %d (picks only, B-518)"), *GetNameSafe(WeaponEntry.Weapon), Slots.Num());
    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
    {
        Out += FString::Printf(TEXT("\n  [%d] %s%s"), Slot, Slots[Slot] ? *Slots[Slot]->Name : TEXT("-"),
                               IsGemSkillSlot(Slot) ? *FString::Printf(TEXT(" [gem slot: %s, None or Generic]"),
                                                                       *UEnum::GetDisplayValueAsText(WeaponEntry.GetAttachedItem().GetElement()).ToString())
                                                    : TEXT(""));
    }
    return Out;
}

TArray<UAbilityData *> FWeaponLoadoutEntry::GetSkillSlots() const
{
    // D-224
    return SkillSlotList::Resolve(TArray<UAbilityData *>(), WeaponEntry.SkillPicks, GetSkillSlotCount());
}

TArray<UAbilityData *> FWeaponLoadoutEntry::GetSkillSlotAbilities() const
{
    TArray<UAbilityData *> Abilities = GetSkillSlots();
    Abilities.RemoveAll([](const UAbilityData *Ability) { return Ability == nullptr; });
    return Abilities;
}

bool FWeaponLoadoutEntry::ReplaceSkill(int32 Slot, UAbilityData *Ability)
{
    if (Slot >= GetSkillSlotCount() || !CanHoldSkill(Slot, Ability) || !SkillSlotList::Replace(WeaponEntry.SkillPicks, Slot, Ability))
    {
        return false;
    }
    WeaponEntry.bSkillSlotsActive = true;
    return true;
}

bool FWeaponLoadoutEntry::RestoreSkill(int32 Slot)
{
    if (!SkillSlotList::Restore(WeaponEntry.SkillPicks, Slot))
    {
        return false;
    }
    WeaponEntry.bSkillSlotsActive = true;
    return true;
}

TArray<UAbilityData *> FWeaponLoadoutEntry::GetAllAbilities() const
{
    return GetSkillSlotAbilities();
}

TArray<USpellData *> FWeaponLoadoutEntry::GetAllSpells() const
{
    if (!WeaponSpellRules::WeaponsGiveSpells())
    {
        return TArray<USpellData *>();  // D-027
    }
    TArray<USpellData *> Result = GetAllSpellsUncapped();
    if (Result.Num() > GetSpellSlotCap())
    {
        Result.SetNum(GetSpellSlotCap());
    }
    return Result;
}

int32 FWeaponLoadoutEntry::GetSpellSlotCap() const
{
    // Q-147
    return CrystalEffectTable::ResolveSpellSlotCap(
        WeaponEntry.GetAttachedItem(),
        WeaponEntry.Weapon ? CrystalEffectTable::SlotsForContainerTier(WeaponEntry.Tier)
                           : LoadoutConstants::MAX_SPELL_SLOTS);
}

int32 FWeaponLoadoutEntry::GetSpellsOverCap() const
{
    if (!WeaponSpellRules::WeaponsGiveSpells())
    {
        return 0;
    }
    return FMath::Max(0, GetAllSpellsUncapped().Num() - GetSpellSlotCap());
}

TArray<USpellData *> FWeaponLoadoutEntry::GetSpellSlots() const
{
    if (!WeaponSpellRules::WeaponsGiveSpells() || !WeaponEntry.AttachedItem.CanProvideSpells())
    {
        return TArray<USpellData *>();
    }
    return SkillSlotList::Resolve(TArray<USpellData *>(), WeaponEntry.SpellPicks, GetSpellSlotCap());
}

bool FWeaponLoadoutEntry::ReplaceSpell(int32 Slot, USpellData *Spell)
{
    if (!WeaponSpellRules::WeaponsGiveSpells() || !WeaponEntry.AttachedItem.CanProvideSpells() || Slot >= GetSpellSlotCap() ||
        !SkillSlotList::Replace(WeaponEntry.SpellPicks, Slot, Spell))
    {
        return false;
    }
    WeaponEntry.bSpellSlotsActive = true;
    return true;
}

bool FWeaponLoadoutEntry::RestoreSpell(int32 Slot)
{
    if (!WeaponSpellRules::WeaponsGiveSpells() || !SkillSlotList::Restore(WeaponEntry.SpellPicks, Slot))
    {
        return false;
    }
    WeaponEntry.bSpellSlotsActive = true;
    return true;
}

FString FWeaponLoadoutEntry::GetSpellSlotString() const
{
    const TArray<USpellData *> Slots = GetSpellSlots();
    FString Out = FString::Printf(TEXT("%s spell slots: %d (picks only, B-518)"), *GetNameSafe(WeaponEntry.Weapon), Slots.Num());
    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
    {
        Out += FString::Printf(TEXT("\n  [%d] %s"), Slot, *GetNameSafe(Slots[Slot]));
    }
    return Out;
}

TArray<USpellData *> FWeaponLoadoutEntry::GetAllSpellsUncapped() const
{
    TArray<USpellData *> Spells = GetSpellSlots();
    Spells.RemoveAll([](const USpellData *Spell) { return Spell == nullptr; });
    return Spells;
}

TArray<UAbilityData *> FWeaponLoadoutEntry::GetLockedAbilities() const
{
    TArray<UAbilityData *> Result;

    if (!WeaponEntry.Weapon)
    {
        return Result;
    }

    int32 LockedCount = GetLockedAbilityCount();
    for (int32 i = 0; i < LockedCount && i < WeaponEntry.Weapon->PresetAbilities.Num(); ++i)
    {
        Result.Add(WeaponEntry.Weapon->PresetAbilities[i]);
    }

    return Result;
}

TArray<UAbilityData *> FWeaponLoadoutEntry::GetCustomizableAbilities() const
{
    return AssignedAbilities;
}

bool FWeaponLoadoutEntry::ValidateAbilities(const FAbilityCollection &OwnedAbilities) const
{
    if (!WeaponEntry.Weapon)
    {
        return true;
    }

    for (UAbilityData *Ability : AssignedAbilities)
    {
        if (!Ability)
        {
            continue;
        }

        if (Ability->IsAttack())
        {
            return false;
        }

        if (!OwnedAbilities.HasAbility(Ability))
        {
            return false;
        }

        // D-224
        if (!SkillRequirementRules::IsMet(Ability, FSkillGearHost::FromWeapon(WeaponEntry)))
        {
            return false;
        }

        if (!Ability->AllowsWieldMode(WeaponSetRules::GetSetWieldMode(*this)))
        {
            return false;
        }
    }

    if (AssignedAbilities.Num() > GetCustomizableAbilityCount())
    {
        return false;
    }

    return true;
}

bool FWeaponLoadoutEntry::ValidateSpells(const FSpellCollection &OwnedSpells) const
{
    const FRuntimeAttachedItem &Attachment = WeaponEntry.GetAttachedItem();
    const bool bIsAugmentStone = Attachment.IsAugmentStone();

    if (!CanHaveSpells() || bIsAugmentStone)
    {
        return WeaponEntry.AssignedSpells.Num() == 0;
    }

    const ESpellElement WeaponElement = WeaponEntry.GetElement();

    for (USpellData *Spell : WeaponEntry.AssignedSpells)
    {
        if (!Spell)
            continue;
        if (!OwnedSpells.HasSpell(Spell))
            return false;
        if (!ElementHelpers::SpellElementMatchesHost(Spell->Element, WeaponElement))
            return false;
    }

    if (WeaponEntry.AssignedSpells.Num() > CrystalEffectTable::ResolveSpellSlotCap(
            Attachment,
            WeaponEntry.Weapon ? CrystalEffectTable::SlotsForContainerTier(WeaponEntry.Tier)
                               : LoadoutConstants::MAX_SPELL_SLOTS))
        return false;
    return true;
}

void FWeaponLoadoutEntry::InitializeFromWeapon()
{
    AssignedAbilities.Empty();
}

#undef LOCTEXT_NAMESPACE
