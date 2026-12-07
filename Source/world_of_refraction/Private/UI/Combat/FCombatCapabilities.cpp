
#include "UI/Combat/FCombatCapabilities.h"
#include "Loadout/WeaponSpellRules.h"
#include "Loadout/SkillRequirementRules.h"
#include "Loadout/LoadoutComponent.h"
#include "WoRLog.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Loadout/Entries/FItemLoadoutSlot.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "UI/Combat/PieMenuButtonData.h"

const TArray<USpellData *> FCombatCapabilities::EmptySpells = TArray<USpellData *>();

FCombatCapabilities FCombatCapabilities::BuildFrom(
    ULoadoutComponent *LC,
    ECharacterClass CharClass,
    FLinearColor InRefractionColor,
    TFunction<FLinearColor(int32)> GetElementColorFn)
{
    FCombatCapabilities Out;
    Out.CharacterClass = CharClass;

    if (!LC)
    {
        UE_LOG(LogTemp, Warning, TEXT("[FCombatCapabilities] BuildFrom: null LoadoutComponent"));
        return Out;
    }

    const FCombatLoadout &Loadout = LC->GetActiveLoadout();

    UE_LOG(LogWoRUI, Verbose, TEXT("[FCombatCapabilities] PrimarySlotType=%d PrimaryRingPtr=%s"),
           static_cast<int32>(Loadout.PrimarySlotType),
           LC->GetPrimaryRingLoadout() ? TEXT("valid") : TEXT("null"));

    const FWeaponLoadoutEntry *ActiveWeapon = LC->GetActiveWeaponLoadout();

    if (ActiveWeapon && ActiveWeapon->WeaponEntry.Weapon)
    {
        UE_LOG(LogWoRUI, Verbose, TEXT("[FCombatCapabilities] ActiveWeapon='%s' HasCrystal=%d"),
               *ActiveWeapon->WeaponEntry.Weapon->Name,
               ActiveWeapon->WeaponEntry.HasCrystal());
        // S-85: a weapon with no attack of its own (a test bow or gun, D-247) offers no Attack; it built an empty action
        Out.bCanAttack = LC->GetCurrentAttack() != nullptr;
        Out.ActiveWeaponName = ActiveWeapon->WeaponEntry.Weapon->Name;
        // D-224
        Out.WeaponAbilities = ActiveWeapon->GetSkillSlotAbilities();
        // D-224
        const FSkillGearHost WeaponHost = FSkillGearHost::FromWeapon(ActiveWeapon->WeaponEntry);
        Out.WeaponAbilities.RemoveAll([&WeaponHost](const UAbilityData *Ability) { return !SkillRequirementRules::IsMet(Ability, WeaponHost); });
        Out.bCanUseAbilities = Out.WeaponAbilities.Num() > 0;

        // D-083, D-027
        if (WeaponSpellRules::WeaponsGiveSpells() && ActiveWeapon->WeaponEntry.AttachedItem.IsSpellSource())
        {
            Out.WeaponCrystalSpells = ActiveWeapon->GetAllSpells();
            Out.bHasWeaponCrystal = true;
            Out.WeaponCrystalColor = GetElementColorFn(
                static_cast<int32>(ActiveWeapon->WeaponEntry.GetElement()));
        }
    }

    if (CharClass == ECharacterClass::Caster)
    {
        Out.RefractionSpells = Loadout.InnateSpells;

        if (AActor *OwnerActor = LC->GetOwner())
        {
            UCharacterDataComponent *CharComp = OwnerActor->FindComponentByClass<UCharacterDataComponent>();
            UBrokenDarknessManager *BDManager = OwnerActor->FindComponentByClass<UBrokenDarknessManager>();
            if (CharComp && CharComp->IsBrokenDarkness() && BDManager)
            {
                // S-55; D-301 point 3: a Darkness tab, and a tab for the absorbed element's list when it has one
                const ESpellElement Active = BDManager->GetActivePool();
                ESpellElement CastPool = ESpellElement::Darkness;
                TArray<USpellData *> AbsorbedSpells = Loadout.GetBDCastPool(Active, CastPool);
                Out.bBDPoolTabs = true;
                Out.BDDarknessSpells = Loadout.InnateSpells.FilterByPredicate([](const USpellData *Spell) { return Spell != nullptr; });
                if (CastPool != ESpellElement::Darkness)
                {
                    Out.BDAbsorbedElement = CastPool;
                    Out.BDAbsorbedSpells = MoveTemp(AbsorbedSpells);
                }
                Out.RefractionSpells = Loadout.GetBDCastableSpells(Active);
            }
        }

        Out.bHasRefractions = Out.RefractionSpells.Num() > 0;
        Out.RefractionColor = InRefractionColor;
    }

    if (Loadout.PrimarySlotType == EPrimarySlotType::Evolution)
    {
        Out.BreakthroughSpells = Loadout.EvolutionSpells;
        Out.bHasBreakthrough = Out.BreakthroughSpells.Num() > 0;

        if (const UEvolutionItemData *Seat = LC->GetCharacterSlotEvolution().Item)
        {
            Out.BreakthroughColor = GetElementColorFn(
                static_cast<int32>(Seat->GetAssociatedElement()));
        }
    }

    if (Loadout.PrimarySlotType == EPrimarySlotType::Ring)
    {
        const FRingLoadoutEntry *PrimaryRing = LC->GetPrimaryRingLoadout();

        if (PrimaryRing && PrimaryRing->RingEntry.Ring != nullptr)
        {
            Out.bHasPrimaryRing = true;

            UE_LOG(LogTemp, Log, TEXT("[FCombatCapabilities] PrimarySlot=%d PrimaryRing=%s RingValid=%s RingSpells=%d"),
                   static_cast<int32>(Loadout.PrimarySlotType),
                   LC->GetPrimaryRingLoadout() ? TEXT("exists") : TEXT("null"),
                   LC->GetPrimaryRingLoadout() && LC->GetPrimaryRingLoadout()->RingEntry.Ring != nullptr ? TEXT("true") : TEXT("false"),
                   Out.RingSpells.Num());
            // D-083
            if (PrimaryRing->RingEntry.AttachedItem.IsSpellSource())
            {
                Out.RingSpells = PrimaryRing->GetAllSpells(/*bAsIfIntact=*/true);
            }
            Out.bRingHasBreakChance = !PrimaryRing->RingEntry.IsEvolved();
            Out.RingColor = GetElementColorFn(
                static_cast<int32>(PrimaryRing->RingEntry.GetElement()));

            if (PrimaryRing->RingEntry.Ring)
            {
                Out.ActiveRingName = PrimaryRing->RingEntry.Ring->Name;
            }
        }
    }

    if (CharClass == ECharacterClass::Resonator)
    {
        int32 RingCount = 0;
        for (const FRingLoadoutEntry &Entry : Loadout.RingLoadout)
        {
            if (Entry.IsValid())
                RingCount++;
        }

        Out.bHasRingLoadout = RingCount > 0;
        Out.bCanSwitchRing = RingCount > 1;

        const FRingLoadoutEntry *ActiveRing = LC->GetActiveRingLoadout();
        if (ActiveRing && ActiveRing->IsValid())
        {
            // D-083
            if (ActiveRing->RingEntry.AttachedItem.IsSpellSource())
            {
                Out.RingSpells = ActiveRing->GetAllSpells(/*bAsIfIntact=*/true);
            }
            Out.bRingHasBreakChance = !ActiveRing->RingEntry.IsEvolved();
            Out.RingColor = GetElementColorFn(
                static_cast<int32>(ActiveRing->RingEntry.GetElement()));

            if (ActiveRing->RingEntry.Ring)
            {
                Out.ActiveRingName = ActiveRing->RingEntry.Ring->Name;
            }
        }
    }

    for (const FItemLoadoutSlot &Slot : LC->GetUsableItems())
    {
        Out.AvailableItems.Add(Slot.CrystalId);
    }
    Out.bHasItems = Out.AvailableItems.Num() > 0;

    // D-224

    const auto BlockUnmet = [&Out](const TArray<USpellData *> &Spells, const FSkillGearHost &Host)
    {
        for (USpellData *Spell : Spells)
        {
            if (Spell && !SkillRequirementRules::IsMet(Spell, Host))
            {
                Out.BlockedSpellReasons.Add(Spell, SkillRequirementRules::GetNeedText(Spell));
            }
        }
    };
    const FRingLoadoutEntry *ListedRing = CharClass == ECharacterClass::Resonator ? LC->GetActiveRingLoadout()
                                         : Loadout.PrimarySlotType == EPrimarySlotType::Ring ? LC->GetPrimaryRingLoadout()
                                                                                            : nullptr;
    if (ListedRing)
    {
        BlockUnmet(Out.RingSpells, FSkillGearHost::FromAdapter(ListedRing->RingEntry));
    }
    BlockUnmet(Out.BreakthroughSpells, FSkillGearHost::FromEvolutionSeat(LC->GetCharacterSlotEvolution().Item));

    // D-083

    for (const TArray<USpellData *> *Pool : {&Out.WeaponCrystalSpells, &Out.RingSpells, &Out.BreakthroughSpells})
    {
        for (USpellData *Spell : *Pool)
        {
            const FText Reason = LC->GetBrokenSourceReason(Spell);
            if (!Reason.IsEmpty())
            {
                Out.BlockedSpellReasons.Add(Spell, Reason);
            }
        }
    }

    // S-59 (Q-S59)
    for (const TArray<USpellData *> *Pool : {&Out.RefractionSpells, &Out.BDDarknessSpells, &Out.BDAbsorbedSpells})
    {
        for (USpellData *Spell : *Pool)
        {
            const FText Reason = LC->GetOverBudgetReason(Spell);
            if (!Reason.IsEmpty())
            {
                Out.BlockedSpellReasons.Add(Spell, Reason);
            }
        }
    }

    Out.bCanSwitchWeapon =
        Loadout.PrimarySlotType == EPrimarySlotType::Weapon &&
        Loadout.SecondarySlotType == ESecondarySlotType::Weapon &&
        Loadout.PrimaryWeapon.IsValid() &&
        Loadout.SecondaryWeapon.IsValid();

    // D-207
    if (Out.bCanSwitchWeapon)
    {
        Out.OtherWeaponAbilities = LC->GetOtherWeaponSkills();
        const FWeaponLoadoutEntry &Other = Loadout.bShowPrimary ? Loadout.SecondaryWeapon : Loadout.PrimaryWeapon;
        Out.OtherWeaponName = Other.WeaponEntry.Weapon ? Other.WeaponEntry.Weapon->Name : FString();
        const FSkillGearHost OtherHost = FSkillGearHost::FromWeapon(Other.WeaponEntry);
        Out.OtherWeaponAbilities.RemoveAll([&OtherHost](const UAbilityData *Ability) { return !SkillRequirementRules::IsMet(Ability, OtherHost); });
    }

    UE_LOG(LogTemp, Log, TEXT("[FCombatCapabilities] Built for %s: Attack=%d Abilities=%d WeaponCrystal=%d Refractions=%d Breakthrough=%d PrimaryRing=%d RingLoadout=%d SwitchWeapon=%d SwitchRing=%d BrokenSourceSpells=%d"),
           *UEnum::GetValueAsString(CharClass),
           Out.bCanAttack, Out.bCanUseAbilities, Out.bHasWeaponCrystal,
           Out.bHasRefractions, Out.bHasBreakthrough,
           Out.bHasPrimaryRing, Out.bHasRingLoadout,
           Out.bCanSwitchWeapon, Out.bCanSwitchRing,
           Out.BlockedSpellReasons.Num());

    return Out;
}

const TArray<USpellData *> &FCombatCapabilities::GetSpellsForCategory(EPieMenuCategory Category) const
{
    switch (Category)
    {
    case EPieMenuCategory::ResonateWeapon:
        return WeaponCrystalSpells;
    case EPieMenuCategory::ResonateRing:
        return RingSpells;
    case EPieMenuCategory::Refractions:
        return RefractionSpells;
    case EPieMenuCategory::Breakthrough:
        return BreakthroughSpells;
    default:
        UE_LOG(LogTemp, Warning, TEXT("[FCombatCapabilities] GetSpellsForCategory: no spell pool for category %d"),
               static_cast<int32>(Category));
        return EmptySpells;
    }
}