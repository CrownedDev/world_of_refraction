
#include "Currency/EconomyService.h"
#include "Equipment/Crystals/FFusionId.h"
#include "Currency/EconomyYield.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/CurrencyWallet.h"
#include "WoRAuthority.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryConstants.h"
#include "Templates/Function.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/FEvolutionInventoryEntry.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Loadout/LoadoutComponent.h"
#include "Combat/TurnManager.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Rings/RingData.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "GameFramework/Actor.h"
#include "Currency/CurrencyComponentDebug.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Field/FieldSkillUnlockSubsystem.h"
#include "Memory/MemoryConditions.h"
#include "Memory/MemoryUnlock.h"
#include "Pool/PoolSubsystem.h"
#include "Inventory/GearGive.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Trial/TrialRunSubsystem.h"
#include "Trial/PrebuiltFindData.h"
#include "Trial/TrialLoot.h"
#include "WoRGameNames.h"

namespace
{
    // D-100, Q-209d
    void CheckUpgradeMemories(const AActor *Owner, const UEquipmentDataBase *Item, const UEvolutionItemData *Evolution, EItemTier Tier)
    {
        UGameInstance *GameInstance = Owner->GetGameInstance();
        FMemoryEvent Event = MemoryConditions::MakeEvent(GameInstance, EMemorySource::BoundGear);
        Event.UpgradedItem = Item;
        Event.UpgradedEvolution = Evolution;
        Event.UpgradedTier = Tier;
        const UCharacterDataComponent *OwnerData = Owner->FindComponentByClass<UCharacterDataComponent>();
        Event.UpgradedBy = OwnerData ? OwnerData->CharacterData : nullptr;
        MemoryConditions::CheckEvent(GameInstance, Event);
    }

    bool EconomyHasAuthority(AActor *Owner, const TCHAR *Op)
    {
        if (!WoRAuthority::HasAuthority(Owner))
        {
            if (Owner)
            {
                UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s: no authority on %s — ignored"), Op, *Owner->GetName());
            }
            return false;
        }
        return true;
    }

    template <class TComponent>
    TComponent *EconomyFindComponent(AActor *Owner)
    {
        return Owner->FindComponentByClass<TComponent>();
    }

    // D-046
    template <>
    UCurrencyComponent *EconomyFindComponent<UCurrencyComponent>(AActor *Owner)
    {
        return CurrencyWallet::FindFor(Owner);
    }

    template <class... TComponents>
    bool EconomyFindComponents(AActor *Owner, const TCHAR *Op, TComponents *&...OutComponents)
    {
        ((OutComponents = EconomyFindComponent<TComponents>(Owner)), ...);
        if ((OutComponents && ...))
        {
            return true;
        }
        FString Missing;
        ((Missing += OutComponents ? FString() : TComponents::StaticClass()->GetName() + TEXT(" ")), ...);
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s: %s missing %s"), Op, *Owner->GetName(), *Missing.TrimEnd());
        return false;
    }

    constexpr float ECONOMY_REFUSAL_MESSAGE_SECONDS = 3.0f;

    constexpr int32 LOADOUT_DISPLAY_OFFSET = 1;

    // Q-252
    bool EconomyMayAct(AActor *Owner, const TCHAR *Op)
    {
        return EconomyHasAuthority(Owner, Op) && UEconomyService::IsOutOfCombat(Owner, Op);
    }

    // D-116
    bool EconomyRefusesPrimary(const UInventoryComponent &Inv, const FGuid &PersistentID, const TCHAR *Op)
    {
        if (!Inv.IsPrimaryInAnyLoadout(PersistentID))
        {
            return false;
        }
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s refused: GUID %s is a loadout's primary - swap in another first (D-116)"),
               Op, *PersistentID.ToString());
        return true;
    }

    // Q-314b, D-137, D-111
    bool EconomyRefusesOnRun(const AActor *Owner, const FGuid &GearID, const TCHAR *Op)
    {
        const UWorld *World = Owner ? Owner->GetWorld() : nullptr;
        const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
        const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
        if (Pool && Pool->IsHubGear(GearID))  // D-221
        {
            UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s refused: GUID %s is hub gear (kept from a run) - it can't be sold or dismantled (D-221)"),
                   Op, *GearID.ToString());
            return true;
        }
        if (Pool && Pool->IsClassDefault(GearID))  // D-221
        {
            UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s refused: GUID %s is a class default kit piece - it can't be sold or dismantled (D-221)"),
                   Op, *GearID.ToString());
            return true;
        }
        if (!Pool || !Pool->IsRunLayerActive() || Pool->IsRunOnly(GearID))
        {
            return false;
        }
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s refused: GUID %s is a home piece and a run is under way - it can go once the run ends (Q-314b)"),
               Op, *GearID.ToString());
        return true;
    }

    // D-016
    void EconomyStripFromLoadouts(AActor *Owner, UInventoryComponent *Inv, const FGuid &PersistentID)
    {
        const bool bActiveHeldIt = Inv->GetLoadoutsUsing(PersistentID).Contains(Inv->ActiveLoadoutIndex);
        const bool bHadPrimary = Inv->SavedLoadouts.IsValidIndex(Inv->ActiveLoadoutIndex) &&
                                 UInventoryComponent::LoadoutHasPrimary(Inv->SavedLoadouts[Inv->ActiveLoadoutIndex]);
        Inv->RemoveFromSavedLoadouts(PersistentID);
        const bool bRefilled = !bHadPrimary && Inv->SavedLoadouts.IsValidIndex(Inv->ActiveLoadoutIndex) &&
                               UInventoryComponent::LoadoutHasPrimary(Inv->SavedLoadouts[Inv->ActiveLoadoutIndex]);
        if (bActiveHeldIt || bRefilled)
        {
            if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
            {
                Loadout->OnLoadoutChanged.Broadcast(Inv->ActiveLoadoutIndex);
                Loadout->NotifyActiveWeaponChanged();
            }
        }
    }

    void EconomyRefreshEvolutionInLoadouts(AActor *Owner, const FGuid &InstanceID)
    {
        if (UInventoryComponent *Inv = Owner->FindComponentByClass<UInventoryComponent>())
        {
            Inv->RefreshEvolutionInLoadouts(InstanceID);
        }
    }
}


// Q-252, D-024
bool UEconomyService::IsOutOfCombat(const AActor *Owner, const TCHAR *Op)
{
    const UWorld *World = Owner ? Owner->GetWorld() : nullptr;
    const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
    const UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(GI);
    if (TurnManager && TurnManager->IsCombatActive())
    {
        const FText Refusal = NSLOCTEXT("EconomyService", "RefusedInCombat", "Not during a fight.");
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s: refused during combat"), Op);
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, ECONOMY_REFUSAL_MESSAGE_SECONDS, FColor::Yellow, Refusal.ToString());
        }
        return false;
    }
    return true;
}

bool UEconomyService::DismantleCrystal(AActor *Owner, const FCrystalId &Id, int32 Count)
{
    if (Count <= 0 || !EconomyMayAct(Owner, TEXT("DismantleCrystal")))
    {
        return false;
    }
    if (CrystalTypeHelpers::IsPotionType(Id.Type))
    {
        // Q-579
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DismantleCrystal: a potion can't be dismantled"));
        return false;
    }

    UCrystalInventoryComponent *CrystalInv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    UInventoryComponent *Inv = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("DismantleCrystal"), CrystalInv, Currency, Inv))
    {
        return false;
    }

    const int32 Available = CrystalInv->GetCount(Id);
    if (Available < Count)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DismantleCrystal: %s has %d/%d %s — insufficient"),
               *Owner->GetName(), Available, Count, *ItemIdentity::GetDisplayName(Id));
        return false;
    }

    // D-125
    const ECurrencyType Essence = EconomyYield::GetCrystalEssence(Id.Type);

    const int32 Removed = Inv->RemoveCrystal(Id, Count);
    if (Removed <= 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DismantleCrystal: removal returned %d for %s — no grant"),
               Removed, *ItemIdentity::GetDisplayName(Id));
        return false;
    }

    const int32 Yield = EconomyYield::GetTypedEssenceYieldForTier(Id.Tier) * Removed;
    Currency->Add(Essence, Yield);

    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Dismantled %dx %s -> %d %s"),
           Removed, *ItemIdentity::GetDisplayName(Id), Yield,
           *StaticEnum<ECurrencyType>()->GetAuthoredNameStringByValue(static_cast<int64>(Essence)));
    return true;
}

bool UEconomyService::MergeCrystals(AActor *Owner, ECrystalType Type, EItemTier TargetTier)
{
    if (!EconomyMayAct(Owner, TEXT("MergeCrystals")))
    {
        return false;
    }

    FCrystalMergePlan Plan;
    const FText Refusal = GetMergeRefusal(Owner, Type, TargetTier, &Plan);
    if (!Refusal.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] MergeCrystals: %s, %s to %s refused: %s"), *Owner->GetName(),
               *StaticEnum<ECrystalType>()->GetAuthoredNameStringByValue(static_cast<int64>(Type)),
               *TierHelpers::GetTierName(TargetTier), *Refusal.ToString());
        return false;
    }

    UCrystalInventoryComponent *CrystalInv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    UInventoryComponent *Inv = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("MergeCrystals"), CrystalInv, Currency, Inv))
    {
        return false;
    }

    const int32 MoneyCost = Plan.Price;
    const ECurrencyType Pays = Plan.Pays;  // Q-366
    const FString PaysName = WoRGameNames::GetCurrencyName(Pays).ToString();  // D-159
    const int32 TargetTierIndex = TierHelpers::GetTierValue(TargetTier);
    const FCrystalId OutputId(Type, TargetTier);
    const int32 *ConsumeCounts = Plan.Uses;

    TArray<FCrystalId> Inputs;
    for (int32 t = 0; t < TargetTierIndex; ++t)
    {
        const FCrystalId Key(Type, TierHelpers::GetTierFromValue(t));
        for (int32 i = 0; i < ConsumeCounts[t]; ++i)
        {
            Inputs.Add(Key);
        }
    }

    Currency->Spend(Pays, MoneyCost);
    Inv->RemoveCrystals(Inputs);

    // ER-28
    TArray<FCrystalId> Outputs = {OutputId};
    int32 ChangeValue = 0;
    for (const EItemTier ChangeTier : Plan.Change)
    {
        Outputs.Add(FCrystalId(Type, ChangeTier));
        ChangeValue += EconomyYield::GetCrystalValue(ChangeTier);
    }

    const bool bAdded = Inv->AddCrystals(Outputs);
    if (!bAdded)
    {
        Inv->AddCrystals(Inputs);
        Currency->Add(Pays, MoneyCost);
        UE_LOG(LogTemp, Warning,
               TEXT("[EconomyService] MergeCrystals: add of %s + %d change crystal(s) failed (output or change tier at cap, Q-177) — refunded inputs + %d %s"),
               *ItemIdentity::GetDisplayName(OutputId), Outputs.Num() - 1, MoneyCost, *PaysName);
        return false;
    }

    FString ConsumedStr;
    for (int32 t = 0; t < TargetTierIndex; ++t)
    {
        if (ConsumeCounts[t] > 0)
        {
            if (!ConsumedStr.IsEmpty())
            {
                ConsumedStr += TEXT(" + ");
            }
            ConsumedStr += FString::Printf(TEXT("%dx%s"), ConsumeCounts[t],
                                           *TierHelpers::GetTierName(TierHelpers::GetTierFromValue(t)));
        }
    }

    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Merged %s -> 1x %s (+%d change crystal(s), %d value back) for %d %s"),
           *ConsumedStr, *ItemIdentity::GetDisplayName(OutputId), Outputs.Num() - 1, ChangeValue, MoneyCost,
           *PaysName);
    return true;
}

FText UEconomyService::GetMergeRefusal(AActor *Owner, ECrystalType Type, EItemTier TargetTier, FCrystalMergePlan *OutPlan)
{
    FCrystalMergePlan Plan;
    Plan.Price = EconomyYield::GetMergeCostForTier(TargetTier);
    Plan.Pays = GetPlaceCurrency(Owner);  // Q-366
    if (OutPlan)
    {
        *OutPlan = Plan;
    }
    if (!Owner || Type == ECrystalType::None || TargetTier == EItemTier::F_Tier || CrystalTypeHelpers::IsPotionType(Type))
    {
        return NSLOCTEXT("EconomyService", "MergeNotPossible", "That can't be merged.");
    }
    const UCrystalInventoryComponent *CrystalInv = Owner->FindComponentByClass<UCrystalInventoryComponent>();
    const UCurrencyComponent *Currency = CurrencyWallet::FindFor(Owner);
    if (!CrystalInv || !Currency || !Owner->FindComponentByClass<UInventoryComponent>())
    {
        return NSLOCTEXT("EconomyService", "MergeUnavailable", "That can't be merged here.");
    }
    if (!WoRAuthority::HasAuthority(Owner))
    {
        return NSLOCTEXT("EconomyService", "RefusedHostOnly", "Only the host can buy for now.");
    }

    // ER-28
    const int32 TargetValue = EconomyYield::GetCrystalValue(TargetTier);
    int32 Accumulated = 0;
    for (int32 t = 0; t < TierHelpers::GetTierValue(TargetTier) && Accumulated < TargetValue; ++t)
    {
        const EItemTier Tier = TierHelpers::GetTierFromValue(t);
        const int32 Value = EconomyYield::GetCrystalValue(Tier);
        for (int32 Count = CrystalInv->GetCount(FCrystalId(Type, Tier)); Count > 0 && Accumulated < TargetValue; --Count)
        {
            ++Plan.Uses[t];
            Accumulated += Value;
        }
    }
    if (Accumulated < TargetValue)
    {
        return FText::Format(NSLOCTEXT("EconomyService", "MergeTooFew", "Not enough {0}."), WoRGameNames::GetCrystalTypeName(Type));
    }
    Plan.Change = EconomyYield::GetMergeChange(Accumulated - TargetValue, TargetTier);
    if (OutPlan)
    {
        *OutPlan = Plan;
    }
    if (!Currency->CanAfford(Plan.Pays, Plan.Price))
    {
        return FText::Format(NSLOCTEXT("EconomyService", "RefusedCantAfford", "Not enough {0}."), WoRGameNames::GetCurrencyName(Plan.Pays));
    }
    // Q-177
    if (!CrystalInv->CanAddCount(FCrystalId(Type, TargetTier), 1))
    {
        return FText::Format(NSLOCTEXT("EconomyService", "MergeNoRoom", "No room for another {0} ({1})."), WoRGameNames::GetCrystalTypeName(Type),
                             WoRGameNames::GetTierLetter(TargetTier));
    }
    return FText::GetEmpty();
}

namespace
{
    template <class TEntry>
    struct OwnedGearOps;

    template <>
    struct OwnedGearOps<FWeaponInventoryEntry>
    {
        static constexpr const TCHAR *Noun = TEXT("weapon");
        static FWeaponInventoryEntry *Find(UInventoryComponent &Inv, const FGuid &ID) { return Inv.FindOwnedWeapon(ID); }
        static bool Remove(UInventoryComponent &Inv, const FGuid &ID) { return Inv.RemoveWeaponByPersistentID(ID); }
        static const UWeaponData *Asset(const FWeaponInventoryEntry &Entry) { return Entry.Weapon; }
        static const FWeaponInventoryEntry *FindInPool(const UPoolSubsystem &Pool, const FGuid &ID) { return Pool.FindWeaponInPool(ID); }
        static void UpdateInPool(UPoolSubsystem &Pool, const FWeaponInventoryEntry &Entry) { Pool.UpdateWeapon(Entry); }
    };

    template <>
    struct OwnedGearOps<FRingInventoryEntry>
    {
        static constexpr const TCHAR *Noun = TEXT("ring");
        static FRingInventoryEntry *Find(UInventoryComponent &Inv, const FGuid &ID) { return Inv.FindOwnedRing(ID); }
        static bool Remove(UInventoryComponent &Inv, const FGuid &ID) { return Inv.RemoveRingByPersistentID(ID); }
        static const URingData *Asset(const FRingInventoryEntry &Entry) { return Entry.Ring; }
        static const FRingInventoryEntry *FindInPool(const UPoolSubsystem &Pool, const FGuid &ID) { return Pool.FindRingInPool(ID); }
        static void UpdateInPool(UPoolSubsystem &Pool, const FRingInventoryEntry &Entry) { Pool.UpdateRing(Entry); }
    };

    template <class TEntry>
    TEntry *FindOwnedGearForVerb(AActor *Owner, UInventoryComponent &Inv, const FGuid &PersistentID, const TCHAR *Verb)
    {
        TEntry *Entry = OwnedGearOps<TEntry>::Find(Inv, PersistentID);
        if (!Entry || !OwnedGearOps<TEntry>::Asset(*Entry))
        {
            UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s: %s has no %s instance for GUID %s (or null asset)"), Verb,
                   *Owner->GetName(), OwnedGearOps<TEntry>::Noun, *PersistentID.ToString());
            return nullptr;
        }
        return Entry;
    }
}

template <class TEntry>
bool UEconomyService::DismantleOwnedGear(AActor *Owner, FGuid PersistentID, const TCHAR *Verb)
{
    if (!EconomyMayAct(Owner, Verb))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, Verb, Inv, Currency))
    {
        return false;
    }

    const TEntry *Entry = FindOwnedGearForVerb<TEntry>(Owner, *Inv, PersistentID, Verb);
    if (!Entry)
    {
        return false;
    }
    if (EconomyRefusesPrimary(*Inv, PersistentID, Verb) || EconomyRefusesOnRun(Owner, PersistentID, Verb))
    {
        return false;
    }
    const EItemTier Tier = Entry->Tier;
    const int32 Yield = EconomyYield::GetLevelingEssenceYieldForTier(Tier);

    // D-016
    EconomyStripFromLoadouts(Owner, Inv, PersistentID);

    if (!OwnedGearOps<TEntry>::Remove(*Inv, PersistentID))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s: removal failed for GUID %s - no grant"), Verb, *PersistentID.ToString());
        return false;
    }

    Currency->AddGearEssence(Yield);
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Dismantled %s (GUID %s, tier %d) -> %d Gear essence"), OwnedGearOps<TEntry>::Noun,
           *PersistentID.ToString(), static_cast<int32>(Tier), Yield);
    return true;
}

template <class TEntry>
bool UEconomyService::LevelUpOwnedGear(AActor *Owner, FGuid PersistentID, const TCHAR *Verb)
{
    if (!EconomyMayAct(Owner, Verb))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, Verb, Inv, Currency))
    {
        return false;
    }

    // S-71 (S-69 PIE check 6): in a run a home piece is not in the run's inventory; its owner record is the pool's,
    // so the member's own piece there is raised in place
    UGameInstance *GI = Owner->GetGameInstance();
    UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
    const FName OwnerKey = UPoolSubsystem::GetCharacterKey(Owner->FindComponentByClass<UCharacterDataComponent>());
    const TEntry *PoolRecord = !OwnedGearOps<TEntry>::Find(*Inv, PersistentID) && Pool && !OwnerKey.IsNone() && Pool->GetGearOwner(PersistentID) == OwnerKey
                                   ? OwnedGearOps<TEntry>::FindInPool(*Pool, PersistentID)
                                   : nullptr;
    TEntry PoolCopy = PoolRecord ? *PoolRecord : TEntry();
    TEntry *Entry = PoolRecord ? &PoolCopy : FindOwnedGearForVerb<TEntry>(Owner, *Inv, PersistentID, Verb);
    if (!Entry || !OwnedGearOps<TEntry>::Asset(*Entry) || !TryLevelUpEntry(Currency, Entry->Tier))
    {
        return false;
    }
    if (PoolRecord)
    {
        OwnedGearOps<TEntry>::UpdateInPool(*Pool, PoolCopy);
        UE_LOG(LogTemp, Log, TEXT("[EconomyService] %s: %s's %s raised in the pool to %s"), Verb, *OwnerKey.ToString(), *PersistentID.ToString(),
               *UEnum::GetValueAsString(PoolCopy.Tier));
    }
    Inv->RefreshLoadoutsFromOwned(PersistentID);
    // D-100
    MemoryUnlock::UnlockBoundOnLevelUp(Owner->GetGameInstance(), OwnedGearOps<TEntry>::Asset(*Entry), Entry->Tier);
    CheckUpgradeMemories(Owner, OwnedGearOps<TEntry>::Asset(*Entry), nullptr, Entry->Tier);
    return true;
}

template <class TEntry>
bool UEconomyService::DowngradeOwnedGear(AActor *Owner, FGuid PersistentID, const TCHAR *Verb)
{
    if (!EconomyMayAct(Owner, Verb))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, Verb, Inv, Currency))
    {
        return false;
    }

    TEntry *Entry = FindOwnedGearForVerb<TEntry>(Owner, *Inv, PersistentID, Verb);
    if (!Entry || !TryDowngradeEntry(Currency, Entry->Tier, OwnedGearOps<TEntry>::Asset(*Entry)->Tier, ECurrencyType::GearEssence))
    {
        return false;
    }
    Inv->RefreshLoadoutsFromOwned(PersistentID);
    return true;
}

bool UEconomyService::DismantleWeapon(AActor *Owner, FGuid PersistentID)
{
    return DismantleOwnedGear<FWeaponInventoryEntry>(Owner, PersistentID, TEXT("DismantleWeapon"));
}

bool UEconomyService::DismantleRing(AActor *Owner, FGuid PersistentID)
{
    return DismantleOwnedGear<FRingInventoryEntry>(Owner, PersistentID, TEXT("DismantleRing"));
}

namespace
{
    // Q-319
    constexpr int32 DUPLICATE_GOLD_DIVISOR = 2;

    template <class TEntry>
    bool ConvertOwnedGearToGold(AActor *Owner, UInventoryComponent &Inv, UCurrencyComponent &Currency, const FGuid &PersistentID, const TCHAR *Verb)
    {
        const TEntry *Entry = FindOwnedGearForVerb<TEntry>(Owner, Inv, PersistentID, Verb);
        if (!Entry || EconomyRefusesPrimary(Inv, PersistentID, Verb) || EconomyRefusesOnRun(Owner, PersistentID, Verb))
        {
            return false;
        }
        const int32 Gold = UEconomyService::GetDuplicateGoldForTier(Entry->Tier);
        const ECurrencyType Pays = UEconomyService::GetPlaceCurrency(Owner);
        EconomyStripFromLoadouts(Owner, &Inv, PersistentID);
        if (!OwnedGearOps<TEntry>::Remove(Inv, PersistentID))
        {
            UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s: removal failed for GUID %s - no Gold"), Verb, *PersistentID.ToString());
            return false;
        }
        Currency.Add(Pays, Gold);
        UE_LOG(LogTemp, Log, TEXT("[EconomyService] %s: %s (GUID %s) -> %d %s"), Verb, OwnedGearOps<TEntry>::Noun, *PersistentID.ToString(), Gold,
               *UEnum::GetValueAsString(Pays));
        return true;
    }
}

int32 UEconomyService::GetDuplicateGoldForTier(EItemTier Tier)
{
    return EconomyYield::GetPrismsBaseForTier(Tier) / DUPLICATE_GOLD_DIVISOR;
}

ECurrencyType UEconomyService::GetPlaceCurrency(const UObject *WorldContext)
{
    const UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
    const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
    const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
    return Run && Run->IsRunActive() ? ECurrencyType::Gold : ECurrencyType::Prisms;
}

bool UEconomyService::ResolveDuplicate(AActor *Owner, FGuid WeakerID, bool bConvertToGold)
{
    const TCHAR *Verb = TEXT("ResolveDuplicate");
    if (!EconomyMayAct(Owner, Verb))
    {
        return false;
    }
    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, Verb, Inv, Currency))
    {
        return false;
    }
    const TArray<FDuplicateGearPair> Pairs = Inv->FindDuplicateGear();
    const FDuplicateGearPair *Pair = Pairs.FindByPredicate([&WeakerID](const FDuplicateGearPair &Candidate) { return Candidate.WeakerID == WeakerID; });
    if (!Pair)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s: GUID %s is no weaker duplicate"), Verb, *WeakerID.ToString());
        return false;
    }
    const FDuplicateGearPair Chosen = *Pair;
    // D-116
    const bool bActiveHeldWeaker = Inv->GetLoadoutsUsing(Chosen.WeakerID).Contains(Inv->ActiveLoadoutIndex);
    if (Inv->MoveLoadoutSlots(Chosen.WeakerID, Chosen.KeptID) > 0 && bActiveHeldWeaker)
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            Loadout->OnLoadoutChanged.Broadcast(Inv->ActiveLoadoutIndex);
            Loadout->NotifyActiveWeaponChanged();
        }
    }
    // TODO: B-530 (D-223): no ring pair is made any more (FindDuplicateGear is weapons only); remove the ring branches after Crown's PIE pass.
    if (bConvertToGold)
    {
        return Chosen.bRing ? ConvertOwnedGearToGold<FRingInventoryEntry>(Owner, *Inv, *Currency, Chosen.WeakerID, Verb)
                            : ConvertOwnedGearToGold<FWeaponInventoryEntry>(Owner, *Inv, *Currency, Chosen.WeakerID, Verb);
    }
    return Chosen.bRing ? DismantleRing(Owner, Chosen.WeakerID) : DismantleWeapon(Owner, Chosen.WeakerID);
}

bool UEconomyService::SellGear(AActor *Owner, FGuid PersistentID)
{
    const TCHAR *Verb = TEXT("SellGear");
    if (!EconomyMayAct(Owner, Verb))
    {
        return false;
    }
    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, Verb, Inv, Currency))
    {
        return false;
    }
    // Q-319
    const bool bRing = Inv->Rings.ContainsByPredicate([&PersistentID](const FRingInventoryEntry &Entry) { return Entry.PersistentID == PersistentID; });
    return bRing ? ConvertOwnedGearToGold<FRingInventoryEntry>(Owner, *Inv, *Currency, PersistentID, Verb)
                 : ConvertOwnedGearToGold<FWeaponInventoryEntry>(Owner, *Inv, *Currency, PersistentID, Verb);
}

bool UEconomyService::SellCrystal(AActor *Owner, const FCrystalId &Id, int32 Count)
{
    const TCHAR *Verb = TEXT("SellCrystal");
    if (Count <= 0 || !EconomyMayAct(Owner, Verb))
    {
        return false;
    }
    if (CrystalTypeHelpers::IsPotionType(Id.Type))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] SellCrystal: a potion can't be sold (Q-579)"));
        return false;
    }
    UCrystalInventoryComponent *CrystalInv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    UInventoryComponent *Inv = nullptr;
    if (!EconomyFindComponents(Owner, Verb, CrystalInv, Currency, Inv))
    {
        return false;
    }
    if (CrystalInv->GetCount(Id) < Count)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s: %s has fewer than %d %s"), Verb, *Owner->GetName(), Count, *ItemIdentity::GetDisplayName(Id));
        return false;
    }
    const int32 Removed = Inv->RemoveCrystal(Id, Count);
    if (Removed <= 0)
    {
        return false;
    }
    const ECurrencyType Pays = GetPlaceCurrency(Owner);
    const int32 Paid = GetSellPriceForTier(Id.Tier) * Removed;
    Currency->Add(Pays, Paid);
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Sold %dx %s -> %d %s"), Removed, *ItemIdentity::GetDisplayName(Id), Paid, *UEnum::GetValueAsString(Pays));
    return true;
}

#define LOCTEXT_NAMESPACE "EconomyService"

FText UEconomyService::GetDismantleWarning(const AActor *Owner, FGuid PersistentID)
{
    const UInventoryComponent *Inv = Owner ? Owner->FindComponentByClass<UInventoryComponent>() : nullptr;
    const TArray<int32> Using = Inv ? Inv->GetLoadoutsUsing(PersistentID) : TArray<int32>();
    if (Using.IsEmpty())
    {
        return FText::GetEmpty();
    }
    if (Inv->IsPrimaryInAnyLoadout(PersistentID))
    {
        return LOCTEXT("DismantlePrimary", "Every loadout needs a weapon or adapter. Put another in first.");
    }

    TArray<FText> LoadoutNumbers;
    for (const int32 Index : Using)
    {
        LoadoutNumbers.Add(FText::AsNumber(Index + LOADOUT_DISPLAY_OFFSET));
    }
    TArray<FText> Lines;
    Lines.Add(FText::Format(LOCTEXT("DismantleEquipped", "This is equipped in {0}|plural(one=loadout,other=loadouts) {1}. Dismantle anyway?"),
                            Using.Num(), FText::Join(LOCTEXT("LoadoutListSeparator", ", "), LoadoutNumbers)));
    Lines.Add(LOCTEXT("DismantleLosesUpgrades", "You'll lose its upgrades."));

    const UCharacterDataComponent *CharComp = Owner->FindComponentByClass<UCharacterDataComponent>();
    const UCharacterData *Data = CharComp ? CharComp->CharacterData : nullptr;
    if (Data && Data->CharacterClass != ECharacterClass::Caster && Using.Contains(Inv->ActiveLoadoutIndex))
    {
        FCombatLoadout After = Inv->SavedLoadouts[Inv->ActiveLoadoutIndex];
        UInventoryComponent::StripFromLoadout(After, PersistentID);
        if (!UInventoryComponent::LoadoutHasGear(After))
        {
            Lines.Add(FText::Format(LOCTEXT("DismantleLeavesGearless", "{0} will have no gear and can't fight until you equip something."),
                                    FText::FromString(Data->Name)));
        }
    }
    return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

#undef LOCTEXT_NAMESPACE

bool UEconomyService::DismantleEvolution(AActor *Owner, FGuid InstanceID)
{
    if (!EconomyMayAct(Owner, TEXT("DismantleEvolution")))
    {
        return false;
    }

    UEvolutionInventoryComponent *EvoInv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    UInventoryComponent *Inv = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("DismantleEvolution"), EvoInv, Currency, Inv))
    {
        return false;
    }

    const FEvolutionInventoryEntry *Entry = EvoInv->Entries.FindByPredicate(
        [&InstanceID](const FEvolutionInventoryEntry &E) { return E.InstanceID == InstanceID; });
    if (!Entry || !Entry->Item)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DismantleEvolution: %s has no evolution instance for GUID %s (or null asset)"),
               *Owner->GetName(), *InstanceID.ToString());
        return false;
    }
    if (EconomyRefusesPrimary(*Inv, InstanceID, TEXT("DismantleEvolution")) || EconomyRefusesOnRun(Owner, InstanceID, TEXT("DismantleEvolution")))
    {
        return false;
    }
    const EItemTier Tier = Entry->Tier;
    // Q-333
    const int32 Yield = EconomyYield::GetLevelingEssenceYieldForTier(Tier);
    const ECurrencyType Essence = EconomyYield::HasElement(Entry->Item->GetAssociatedElement())
                                      ? ECurrencyType::ElementalEssence
                                      : ECurrencyType::GearEssence;

    if (!Inv->RemoveEvolutionInstance(InstanceID))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DismantleEvolution: removal failed for GUID %s — no grant"),
               *InstanceID.ToString());
        return false;
    }

    Currency->Add(Essence, Yield);
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Dismantled evolution (GUID %s, tier %d) -> %d %s"),
           *InstanceID.ToString(), static_cast<int32>(Tier), Yield,
           *StaticEnum<ECurrencyType>()->GetAuthoredNameStringByValue(static_cast<int64>(Essence)));
    return true;
}

bool UEconomyService::RemovePrimaryEvolution(AActor *Owner)
{
    if (!EconomyMayAct(Owner, TEXT("RemovePrimaryEvolution")))
    {
        return false;
    }

    ULoadoutComponent *LC = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("RemovePrimaryEvolution"), LC))
    {
        return false;
    }

    const FGuid InstanceID = LC->GetActivePrimaryEvolutionInstance();
    if (!InstanceID.IsValid())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[EconomyService] RemovePrimaryEvolution: %s has no instance-resolved primary evolution to remove"),
               *Owner->GetName());
        return false;
    }

    // D-116
    const UInventoryComponent *Inv = Owner->FindComponentByClass<UInventoryComponent>();
    if ((Inv && EconomyRefusesPrimary(*Inv, InstanceID, TEXT("RemovePrimaryEvolution"))) ||
        EconomyRefusesOnRun(Owner, InstanceID, TEXT("RemovePrimaryEvolution")))
    {
        return false;
    }

    LC->ClearPrimaryEvolution();

    return DismantleEvolution(Owner, InstanceID);
}

bool UEconomyService::DismantleSpell(AActor *Owner, USpellData *Spell)
{
    if (!Spell || !EconomyMayAct(Owner, TEXT("DismantleSpell")))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("DismantleSpell"), Inv, Currency))
    {
        return false;
    }

    const EItemTier Tier = UInventoryComponent::ResolveSpellTier(Owner, Spell);
    const int32 Yield = EconomyYield::GetLevelingEssenceYieldForTier(Tier);

    if (!Inv->UnlearnSpell(Spell))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DismantleSpell: %s did not know %s — no grant"),
               *Owner->GetName(), *Spell->GetName());
        return false;
    }

    Currency->AddSkillEssence(Yield);
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Dismantled spell %s (tier %d) -> %d Skill essence"),
           *Spell->GetName(), static_cast<int32>(Tier), Yield);
    return true;
}

bool UEconomyService::DismantleAbility(AActor *Owner, UAbilityData *Ability)
{
    if (!Ability || !EconomyMayAct(Owner, TEXT("DismantleAbility")))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("DismantleAbility"), Inv, Currency))
    {
        return false;
    }

    const EItemTier Tier = UInventoryComponent::ResolveAbilityTier(Owner, Ability);
    const int32 Yield = EconomyYield::GetLevelingEssenceYieldForTier(Tier);

    if (!Inv->UnlearnAbility(Ability))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DismantleAbility: %s did not know %s — no grant"),
               *Owner->GetName(), *Ability->GetName());
        return false;
    }

    Currency->AddSkillEssence(Yield);
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Dismantled ability %s (tier %d) -> %d Skill essence"),
           *Ability->GetName(), static_cast<int32>(Tier), Yield);
    return true;
}

namespace
{
    // D-226, Q-522b
    TArray<FMerchantStockEntry> SplitPrebuilt(const TArray<FMerchantStockEntry> &Items)
    {
        TArray<FMerchantStockEntry> Parts;
        for (const FMerchantStockEntry &E : Items)
        {
            const UPrebuiltFindData *Find = E.IsAssetEntry() ? Cast<UPrebuiltFindData>(E.Asset) : nullptr;
            if (!Find)
            {
                Parts.Add(E);
                continue;
            }
            FMerchantStockEntry &Piece = Parts.AddDefaulted_GetRef();
            Piece.Asset = Find->Piece;
            Piece.Count = E.Count;
            if (Find->Crystal.Type != ECrystalType::None || Find->Evolution)
            {
                FMerchantStockEntry &Socket = Parts.AddDefaulted_GetRef();
                Socket.Count = E.Count;
                if (Find->Crystal.Type != ECrystalType::None)
                {
                    Socket.Crystal = Find->Crystal;
                }
                else
                {
                    Socket.Asset = Find->Evolution;
                }
            }
        }
        return Parts;
    }
}

FPurchaseCost UEconomyService::BuildCartCost(const TArray<FMerchantStockEntry> &Items) const
{
    FPurchaseCost Cost;
    for (const FMerchantStockEntry &E : SplitPrebuilt(Items))
    {
        if (E.IsCrystalEntry())
        {
            // D-125, Q-333
            const int32 Units = FMath::Max(1, E.Count);
            if (CrystalTypeHelpers::IsPotionType(E.Crystal.Type))
            {
                // D-253, Q-579
                Cost.Prisms += EconomyYield::GetPotionPrisms() * Units;
                continue;
            }
            Cost.Prisms += EconomyYield::GetPrismsBaseForTier(E.Crystal.Tier) * Units;
            Cost.AddEssence(EconomyYield::GetCrystalEssence(E.Crystal.Type),
                            EconomyYield::GetTypedEssencePurchaseCostForTier(E.Crystal.Tier) * Units);
            continue;
        }
        if (!E.IsAssetEntry())
        {
            continue;
        }

        UPrimaryDataAsset *Asset = E.Asset;
        if (UWeaponData *W = Cast<UWeaponData>(Asset))
        {
            // D-224
            const int32 PerUnit = EconomyYield::GetPrismsBaseForTier(W->Tier);
            Cost.Prisms += PerUnit * FMath::Max(1, E.Count);
        }
        else if (URingData *R = Cast<URingData>(Asset))
        {
            const int32 PerUnit = EconomyYield::GetPrismsBaseForTier(R->Tier);
            Cost.Prisms += PerUnit * FMath::Max(1, E.Count);
        }
        else if (USpellData *S = Cast<USpellData>(Asset))
        {
            Cost.Prisms += EconomyYield::GetPrismsBaseForTier(S->Tier);
            // D-125, Q-333, D-105
            const int32 EssenceAtTier = EconomyYield::GetTypedEssencePurchaseCostForTier(S->Tier);
            Cost.SkillEssence += EssenceAtTier;
            if (EconomyYield::SpellHasElement(S->Element))
            {
                Cost.ElementalEssence += EssenceAtTier;
            }
            for (const FStatScaling &Sc : S->StatScaling)
            {
                if (Sc.Stat == ESubStat::None)
                {
                    continue;
                }
                Cost.Prisms += EconomyYield::Constants::PRISMS_SCALING_SURCHARGE_PER_GRADE *
                               EconomyYield::GetScalingGradeNumber(Sc.Tier);
            }
        }
        else if (UAbilityData *A = Cast<UAbilityData>(Asset))
        {
            Cost.Prisms += EconomyYield::GetPrismsBaseForTier(A->Tier);
            Cost.SkillEssence += EconomyYield::GetTypedEssencePurchaseCostForTier(A->Tier);
        }
        else if (UEvolutionItemData *Ev = Cast<UEvolutionItemData>(Asset))
        {
            Cost.Prisms += 2 * EconomyYield::GetPrismsBaseForTier(Ev->Tier);
            // Q-333
            if (EconomyYield::HasElement(Ev->GetAssociatedElement()))
            {
                const int32 ElementAmount = EconomyYield::GetTypedEssencePurchaseCostForTier(Ev->Tier);
                Cost.ElementalEssence += ElementAmount + EconomyYield::GetElementalCoCost(ElementAmount);
            }
        }
    }
    return Cost;
}

#define WOR_REFUSE_PURCHASE(Why, Format, ...)                 \
    {                                                         \
        if (OutRefusal)                                       \
        {                                                     \
            *OutRefusal = Why;                                \
        }                                                     \
        if (!bCheckOnly)                                      \
        {                                                     \
            UE_LOG(LogTemp, Warning, Format, ##__VA_ARGS__);  \
        }                                                     \
        return false;                                         \
    }

namespace
{
    FText PurchaseRefusalNoRoomForGear() { return NSLOCTEXT("EconomyService", "RefusedNoGearRoom", "No room for more gear."); }
    FText PurchaseRefusalUnavailable() { return NSLOCTEXT("EconomyService", "RefusedUnavailable", "This can't be bought right now."); }
    FText PurchaseRefusalKnown() { return NSLOCTEXT("EconomyService", "RefusedKnown", "Already known."); }
    FText PurchaseRefusalInCart() { return NSLOCTEXT("EconomyService", "RefusedInCart", "Already in the cart."); }

    const FPartyMember *BuyForMemberOf(const AActor *Payer, FName Key)
    {
        const UWorld *World = Payer ? Payer->GetWorld() : nullptr;
        const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
        const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
        const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
        return Party ? Party->Members.FindByPredicate([Key](const FPartyMember &Member)
                                                      { return UPoolSubsystem::GetCharacterKey(Member) == Key; })
                     : nullptr;
    }

    bool BuyForReceiverHasRoom(const UPoolSubsystem &Pool, FName ForKey, const TArray<FMerchantStockEntry> &Items, FText *OutRefusal, bool bCheckOnly)
    {
        int32 WeaponCost = 0;
        int32 AdapterCost = 0;
        TMap<FCrystalId, int32> ItemDemand;
        for (const FMerchantStockEntry &Entry : Items)
        {
            const int32 Count = FMath::Max(1, Entry.Count);
            if (Entry.IsCrystalEntry())
            {
                ItemDemand.FindOrAdd(Entry.Crystal) += Count;
            }
            else if (Cast<UWeaponData>(Entry.Asset.Get()))
            {
                WeaponCost += Count * InventoryConstants::WEAPON_BASE_SLOT_COST;
            }
            else if (Cast<URingData>(Entry.Asset.Get()))
            {
                AdapterCost += Count * InventoryConstants::RING_BASE_SLOT_COST;
            }
        }
        const FPoolGearView Owned = Pool.GetOwnedGearOf(ForKey);
        for (const FWeaponInventoryEntry *Weapon : Owned.Weapons)
        {
            WeaponCost += Weapon->GetSlotCost();
        }
        for (const FRingInventoryEntry *Adapter : Owned.Adapters)
        {
            AdapterCost += Adapter->GetSlotCost();
        }
        // OBSOLETE (D-250): nothing limits what a character carries, so neither room check below can refuse.
        if (InventoryConstants::CARRY_IS_CAPPED &&
            (WeaponCost > InventoryConstants::MAX_WEAPON_INVENTORY_SLOTS || AdapterCost > InventoryConstants::MAX_RING_INVENTORY_SLOTS))
        {
            WOR_REFUSE_PURCHASE(PurchaseRefusalNoRoomForGear(), TEXT("[EconomyService] PurchaseFor: %s has no room for the gear - refused, nothing spent"),
                                *ForKey.ToString());
        }
        // D-097
        int32 NewSlots = 0;
        for (const TPair<FCrystalId, int32> &Demand : ItemDemand)
        {
            NewSlots += Pool.GetCarriedCount(ForKey, Demand.Key) > 0 ? 0 : 1;
            if (Pool.GetCarryRoom(ForKey, Demand.Key) < Demand.Value)
            {
                WOR_REFUSE_PURCHASE(NSLOCTEXT("EconomyService", "RefusedPouchRoom", "Their pouch can't take that many."),
                                    TEXT("[EconomyService] PurchaseFor: %s's pouch can't take %d %s - refused, nothing spent"), *ForKey.ToString(),
                                    Demand.Value, *ItemIdentity::GetDisplayName(Demand.Key));
            }
        }
        if (InventoryConstants::CARRY_IS_CAPPED && Pool.GetUsedItemSlots(ForKey) + NewSlots > Pool.GetItemSlotCount(ForKey))
        {
            WOR_REFUSE_PURCHASE(NSLOCTEXT("EconomyService", "RefusedPouchSlots", "Their pouch has no free slot."),
                                TEXT("[EconomyService] PurchaseFor: %s's pouch has too few free slots - refused, nothing spent"), *ForKey.ToString());
        }
        return true;
    }

    TSet<FGuid> BuyForGearIDs(const UPoolSubsystem &Pool)
    {
        TSet<FGuid> IDs;
        for (const FWeaponInventoryEntry &Entry : Pool.GetOwnedWeapons())
        {
            IDs.Add(Entry.PersistentID);
        }
        for (const FRingInventoryEntry &Entry : Pool.GetOwnedRings())
        {
            IDs.Add(Entry.PersistentID);
        }
        return IDs;
    }
}

bool UEconomyService::PurchaseFor(AActor *Payer, FName ForKey, const TArray<FMerchantStockEntry> &Items)
{
    return PurchaseForImpl(Payer, ForKey, Items, nullptr, /*bCheckOnly=*/false);
}

FText UEconomyService::GetPurchaseRefusal(AActor *Payer, FName ForKey, const TArray<FMerchantStockEntry> &Items)
{
    FText Refusal;
    if (!PurchaseForImpl(Payer, ForKey, Items, &Refusal, /*bCheckOnly=*/true) && Refusal.IsEmpty())
    {
        Refusal = PurchaseRefusalUnavailable();
    }
    return Refusal;
}

FText UEconomyService::GetAffordRefusal(AActor *Owner, const FPurchaseCost &Cost)
{
    const UCurrencyComponent *Currency = CurrencyWallet::FindFor(Owner);
    const ECurrencyType Place = GetPlaceCurrency(Owner);
    for (const ECurrencyType Balance : PurchaseCostBalances::CHARGED)
    {
        const int32 Amount = Cost.Get(Balance);
        const ECurrencyType Paid = PurchaseCostBalances::PaidFrom(Balance, Place);
        if ((Balance == ECurrencyType::Prisms || Amount > 0) && (!Currency || !Currency->CanAfford(Paid, Amount)))
        {
            return FText::Format(NSLOCTEXT("EconomyService", "RefusedCantAfford", "Not enough {0}."), WoRGameNames::GetCurrencyName(Paid));
        }
    }
    return FText::GetEmpty();
}

bool UEconomyService::PurchaseForImpl(AActor *Payer, FName ForKey, const TArray<FMerchantStockEntry> &Items, FText *OutRefusal, bool bCheckOnly)
{
    const UCharacterDataComponent *PayerChar = Payer ? Payer->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    const FName PayerKey = UPoolSubsystem::GetCharacterKey(PayerChar);
    if (ForKey.IsNone() || ForKey == PayerKey)
    {
        return PurchaseImpl(Payer, Items, NAME_None, OutRefusal, bCheckOnly);
    }
    UWorld *World = Payer ? Payer->GetWorld() : nullptr;
    const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
    UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
    const FPartyMember *Receiver = BuyForMemberOf(Payer, ForKey);
    if (PayerKey.IsNone())
    {
        WOR_REFUSE_PURCHASE(PurchaseRefusalUnavailable(),
                            TEXT("[EconomyService] PurchaseFor: %s has no character (no UCharacterDataComponent), so it can't hand goods to another member - refused"),
                            *GetNameSafe(Payer));
    }
    if (!Pool || !Receiver)
    {
        WOR_REFUSE_PURCHASE(NSLOCTEXT("EconomyService", "RefusedNotInParty", "They aren't in your party."),
                            TEXT("[EconomyService] PurchaseFor: %s is not a party member the payer can buy for - refused"), *ForKey.ToString());
    }
    for (const FMerchantStockEntry &Entry : SplitPrebuilt(Items))
    {
        const UPrimaryDataAsset *Asset = Entry.IsAssetEntry() ? Entry.Asset.Get() : nullptr;
        if (Cast<UEvolutionItemData>(Asset))
        {
            WOR_REFUSE_PURCHASE(NSLOCTEXT("EconomyService", "RefusedEvolutionForOther", "An evolution can only be bought for yourself."),
                                TEXT("[EconomyService] PurchaseFor: %s can't be bought for another character yet (no evolution give, Q-323) - refused"),
                                *GetNameSafe(Asset));
        }
        const bool bSkill = Cast<USpellData>(Asset) || Cast<UAbilityData>(Asset);
        if (bSkill && !Pool->HasBankedSkills(ForKey))
        {
            WOR_REFUSE_PURCHASE(FText::Format(NSLOCTEXT("EconomyService", "RefusedSkillsNotBanked", "{0} keeps skills from the next level."),
                                              FText::FromString(Receiver->CharacterData ? Receiver->CharacterData->Name : ForKey.ToString())),
                                TEXT("[EconomyService] PurchaseFor: %s can't learn %s for keeps (not drawn yet, Q-316b) - refused"), *ForKey.ToString(),
                                *GetNameSafe(Asset));
        }
        if (Receiver->bRunOnly && (Cast<UWeaponData>(Asset) || Cast<URingData>(Asset)))
        {
            WOR_REFUSE_PURCHASE(FText::Format(NSLOCTEXT("EconomyService", "RefusedRunOnlyGear", "{0} is only here for the run and can't own gear."),
                                              FText::FromString(Receiver->CharacterData ? Receiver->CharacterData->Name : ForKey.ToString())),
                                TEXT("[EconomyService] PurchaseFor: %s is only here for the run and can't own gear (Q-321) - refused"), *ForKey.ToString());
        }
    }

    // D-152
    const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    const FName ForPouch = PartySession ? PartySession->GetPouchKey(ForKey) : ForKey;
    const FName PayerPouch = PartySession ? PartySession->GetPouchKey(PayerKey) : PayerKey;
    if (!BuyForReceiverHasRoom(*Pool, ForPouch, SplitPrebuilt(Items), OutRefusal, bCheckOnly))
    {
        return false;
    }
    if (bCheckOnly)
    {
        return PurchaseImpl(Payer, Items, ForKey, OutRefusal, bCheckOnly);
    }

    const TSet<FGuid> GearBefore = BuyForGearIDs(*Pool);
    const TMap<FCrystalId, int32> CarriedBefore = Pool->GetCarriedItems(PayerPouch);
    UInventoryComponent *PayerInv = Payer->FindComponentByClass<UInventoryComponent>();
    const bool bWasQuiet = PayerInv && PayerInv->bSuppressDuplicateNotice;
    const bool bWasPassing = PayerInv && PayerInv->bPassingGearThrough;
    if (PayerInv)
    {
        PayerInv->bSuppressDuplicateNotice = true;
        PayerInv->bPassingGearThrough = true;
    }
    const bool bBought = PurchaseImpl(Payer, Items, ForKey);
    if (PayerInv)
    {
        PayerInv->bSuppressDuplicateNotice = bWasQuiet;
        PayerInv->bPassingGearThrough = bWasPassing;
    }
    if (!bBought)
    {
        return false;
    }

    int32 GearMoved = 0;
    for (const FGuid &ID : BuyForGearIDs(*Pool).Difference(GearBefore))
    {
        const FText Refusal = WoRGive::TryGiveGear(World, Pool->GetGearOwner(ID), ForKey, ID);
        if (Refusal.IsEmpty())
        {
            ++GearMoved;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("[EconomyService] PurchaseFor: %s stays with the payer (who may now be over its armoury limit): %s"),
                   *ID.ToString(), *Refusal.ToString());
        }
    }
    int32 ItemsMoved = 0;
    const bool bSharedPouch = ForPouch == PayerPouch;
    for (const TPair<FCrystalId, int32> &Stack : TMap<FCrystalId, int32>(Pool->GetCarriedItems(PayerPouch)))
    {
        if (bSharedPouch)
        {
            break;
        }
        const int32 *Before = CarriedBefore.Find(Stack.Key);
        const int32 Bought = Stack.Value - (Before ? *Before : 0);
        const int32 Moving = FMath::Min(Bought, Pool->GetCarryRoom(ForPouch, Stack.Key));
        if (Moving > 0 && Pool->GiveCarried(PayerPouch, ForPouch, Stack.Key, Moving))
        {
            ItemsMoved += Moving;
        }
        if (Bought > Moving)
        {
            UE_LOG(LogTemp, Warning, TEXT("[EconomyService] PurchaseFor: %d %s didn't fit %s's pouch (or went to storage) - left with the payer"),
                   Bought - Moving, *ItemIdentity::GetDisplayName(Stack.Key), *ForKey.ToString());
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] %s bought for %s: %d piece(s) of gear and %d item(s) handed over (skills learned by %s)"),
           *PayerKey.ToString(), *ForKey.ToString(), GearMoved, ItemsMoved, *ForKey.ToString());
    return true;
}

FPurchaseCost UEconomyService::PreviewCartCost(const TArray<FMerchantStockEntry> &Items) const
{
    return BuildCartCost(Items);
}

bool UEconomyService::Purchase(AActor *Owner, const TArray<FMerchantStockEntry> &Items)
{
    return PurchaseImpl(Owner, Items, NAME_None);
}

bool UEconomyService::PurchaseImpl(AActor *Owner, const TArray<FMerchantStockEntry> &Items, FName SkillReceiver, FText *OutRefusal, bool bCheckOnly)
{
    if (Items.Num() == 0)
    {
        return false;
    }
    if (bCheckOnly)
    {
        if (!WoRAuthority::HasAuthority(Owner))
        {
            if (OutRefusal && Owner)
            {
                // TODO: a purchase RPC so guests can buy.
                *OutRefusal = NSLOCTEXT("EconomyService", "RefusedHostOnly", "Only the host can buy for now.");
            }
            return false;
        }
        if (!Owner->FindComponentByClass<UInventoryComponent>() || !CurrencyWallet::FindFor(Owner))
        {
            return false;
        }
    }
    else if (!EconomyMayAct(Owner, TEXT("Purchase")))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("Purchase"), Inv, Currency))
    {
        return false;
    }
    UPoolSubsystem *ReceiverPool = nullptr;
    FSpellCollection ReceiverSpells;
    FAbilityCollection ReceiverAbilities;
    if (!SkillReceiver.IsNone())
    {
        const UGameInstance *GI = Owner->GetWorld() ? Owner->GetWorld()->GetGameInstance() : nullptr;
        ReceiverPool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
        const FPoolSkills *Skills = ReceiverPool ? ReceiverPool->FindSkills(SkillReceiver) : nullptr;
        if (!Skills)
        {
            ReceiverPool = nullptr;
        }
        else
        {
            ReceiverSpells.LearnedSpells = Skills->Spells;
            ReceiverAbilities.LearnedAbilities = Skills->Abilities;
        }
    }
    const FSpellCollection &SpellLearner = ReceiverPool ? ReceiverSpells : Inv->Spells;
    const FAbilityCollection &AbilityLearner = ReceiverPool ? ReceiverAbilities : Inv->Abilities;
    UCrystalInventoryComponent *CrystalInv = Owner->FindComponentByClass<UCrystalInventoryComponent>();
    UEvolutionInventoryComponent *EvolutionInv = Owner->FindComponentByClass<UEvolutionInventoryComponent>();

    const FPurchaseCost Cost = BuildCartCost(Items);

    int32 WeaponDemand = 0, RingDemand = 0, SpellDemand = 0, AbilityDemand = 0, EvolutionDemand = 0;
    TMap<FCrystalId, int32> CrystalDemand;
    TSet<const USpellData *> CartSpells;
    TSet<const UAbilityData *> CartAbilities;

    const TArray<FMerchantStockEntry> Parts = SplitPrebuilt(Items);
    for (int32 i = 0; i < Parts.Num(); ++i)
    {
        const FMerchantStockEntry &E = Parts[i];

        if (E.IsCrystalEntry())
        {
            CrystalDemand.FindOrAdd(E.Crystal) += FMath::Max(1, E.Count);
            continue;
        }
        if (!E.IsAssetEntry())
        {
            UE_LOG(LogTemp, Warning, TEXT("[EconomyService] Purchase: Items[%d] is empty (no Asset or Crystal) — aborting."), i);
            return false;
        }

        UPrimaryDataAsset *Asset = E.Asset;
        if (Cast<UWeaponData>(Asset))
        {
            WeaponDemand += FMath::Max(1, E.Count);
        }
        else if (Cast<URingData>(Asset))
        {
            RingDemand += FMath::Max(1, E.Count);
        }
        else if (USpellData *S = Cast<USpellData>(Asset))
        {
            if (SpellLearner.HasSpell(S) || CartSpells.Contains(S))
            {
                WOR_REFUSE_PURCHASE(SpellLearner.HasSpell(S) ? PurchaseRefusalKnown() : PurchaseRefusalInCart(),
                                    TEXT("[EconomyService] Purchase: spell %s already owned or duplicated in cart — aborting."), *S->GetName());
            }
            CartSpells.Add(S);
            SpellDemand += 1;
        }
        else if (UAbilityData *A = Cast<UAbilityData>(Asset))
        {
            if (AbilityLearner.HasAbility(A) || CartAbilities.Contains(A))
            {
                WOR_REFUSE_PURCHASE(AbilityLearner.HasAbility(A) ? PurchaseRefusalKnown() : PurchaseRefusalInCart(),
                                    TEXT("[EconomyService] Purchase: ability %s already owned or duplicated in cart — aborting."), *A->GetName());
            }
            CartAbilities.Add(A);
            AbilityDemand += 1;
        }
        else if (Cast<UEvolutionItemData>(Asset))
        {
            EvolutionDemand += 1;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("[EconomyService] Purchase: Items[%d] asset %s is not a sellable type — aborting."), i, *Asset->GetName());
            return false;
        }
    }

    if (!SkillReceiver.IsNone() && !ReceiverPool && SpellDemand + AbilityDemand > 0)
    {
        WOR_REFUSE_PURCHASE(PurchaseRefusalUnavailable(),
                            TEXT("[EconomyService] Purchase: %s's skills aren't in the store, so the cart's skills can't be learned by it - aborting."),
                            *SkillReceiver.ToString());
    }

    const bool bGearForReceiver = !SkillReceiver.IsNone();
    if (!bGearForReceiver && WeaponDemand > 0 && Inv->GetRemainingWeaponCapacity() < WeaponDemand * InventoryConstants::WEAPON_BASE_SLOT_COST)
    {
        WOR_REFUSE_PURCHASE(PurchaseRefusalNoRoomForGear(), TEXT("[EconomyService] Purchase: %s weapon capacity short (need %d slots) — aborting."),
                            *Owner->GetName(), WeaponDemand);
    }
    if (!bGearForReceiver && RingDemand > 0 && Inv->GetRemainingRingCapacity() < RingDemand * InventoryConstants::RING_BASE_SLOT_COST)
    {
        WOR_REFUSE_PURCHASE(PurchaseRefusalNoRoomForGear(), TEXT("[EconomyService] Purchase: %s ring capacity short (need %d slots) — aborting."),
                            *Owner->GetName(), RingDemand);
    }
    if (SpellDemand > 0 && SpellLearner.GetRemainingCapacity() < SpellDemand)
    {
        WOR_REFUSE_PURCHASE(NSLOCTEXT("EconomyService", "RefusedSpellRoom", "No room for another spell."),
                            TEXT("[EconomyService] Purchase: %s spell capacity short (need %d) — aborting."), *Owner->GetName(), SpellDemand);
    }
    if (AbilityDemand > 0 && AbilityLearner.GetRemainingCapacity() < AbilityDemand)
    {
        WOR_REFUSE_PURCHASE(NSLOCTEXT("EconomyService", "RefusedAbilityRoom", "No room for another ability."),
                            TEXT("[EconomyService] Purchase: %s ability capacity short (need %d) — aborting."), *Owner->GetName(), AbilityDemand);
    }
    if (EvolutionDemand > 0)
    {
        if (!EvolutionInv)
        {
            WOR_REFUSE_PURCHASE(PurchaseRefusalUnavailable(),
                                TEXT("[EconomyService] Purchase: %s missing EvolutionInventoryComponent for evolution stock — aborting."), *Owner->GetName());
        }
        if (InventoryConstants::MAX_EVOLUTION_ITEMS - EvolutionInv->CountRunEvolutions() < EvolutionDemand)
        {
            WOR_REFUSE_PURCHASE(NSLOCTEXT("EconomyService", "RefusedEvolutionRoom", "No room for another evolution."),
                                TEXT("[EconomyService] Purchase: %s evolution cap short (need %d) — aborting."), *Owner->GetName(), EvolutionDemand);
        }
    }
    if (CrystalDemand.Num() > 0)
    {
        if (!CrystalInv)
        {
            WOR_REFUSE_PURCHASE(PurchaseRefusalUnavailable(),
                                TEXT("[EconomyService] Purchase: %s missing CrystalInventoryComponent for crystal stock — aborting."), *Owner->GetName());
        }
        for (const TPair<FCrystalId, int32> &Pair : CrystalDemand)
        {
            if (!CrystalInv->CanAddCount(Pair.Key, Pair.Value))
            {
                WOR_REFUSE_PURCHASE(NSLOCTEXT("EconomyService", "RefusedCrystalRoom", "No room for that many."),
                                    TEXT("[EconomyService] Purchase: %s crystal cap short for %s (need %d) — aborting."), *Owner->GetName(),
                                    *ItemIdentity::GetDisplayName(Pair.Key), Pair.Value);
            }
        }
    }

    const ECurrencyType Place = GetPlaceCurrency(Owner);
    if (const FText CantAfford = GetAffordRefusal(Owner, Cost); !CantAfford.IsEmpty())
    {
        WOR_REFUSE_PURCHASE(CantAfford, TEXT("[EconomyService] Purchase: %s can't pay for the cart (%s) — aborting."), *Owner->GetName(),
                            *CantAfford.ToString());
    }
    if (bCheckOnly)
    {
        return true;
    }

    // S-19: gear bought in a run goes at its end, even worn (only worn finds are kept, D-221).
    const UGameInstance *OwnerGI = Owner->GetWorld() ? Owner->GetWorld()->GetGameInstance() : nullptr;
    UPoolSubsystem *RunPool = OwnerGI ? OwnerGI->GetSubsystem<UPoolSubsystem>() : nullptr;
    RunPool = RunPool && RunPool->IsRunLayerActive() ? RunPool : nullptr;
    const auto RunGearIDs = [RunPool]()
    {
        if (!RunPool)
        {
            return TSet<FGuid>();
        }
        TSet<FGuid> IDs = BuyForGearIDs(*RunPool);
        for (const FEvolutionInventoryEntry &Entry : RunPool->GetOwnedEvolutions())
        {
            IDs.Add(Entry.InstanceID);
        }
        return IDs;
    };
    const TSet<FGuid> RunGearBefore = RunGearIDs();

    for (const ECurrencyType Balance : PurchaseCostBalances::CHARGED)
    {
        Currency->Spend(PurchaseCostBalances::PaidFrom(Balance, Place), Cost.Get(Balance));
    }

    auto RefundAll = [&]()
    {
        for (const ECurrencyType Balance : PurchaseCostBalances::CHARGED)
        {
            Currency->Add(PurchaseCostBalances::PaidFrom(Balance, Place), Cost.Get(Balance));
        }
    };

    TArray<TFunction<void()>> Undo;
    bool bGrantOk = true;
    FString FailName;

    for (const FMerchantStockEntry &E : Items)
    {
        if (!bGrantOk)
        {
            break;
        }
        if (E.IsCrystalEntry())
        {
            const int32 Count = FMath::Max(1, E.Count);
            const FCrystalId Id = E.Crystal;
            if (Inv->AddCrystal(Id, Count))
            {
                Undo.Add([Inv, Id, Count]()
                {
                    TArray<FCrystalId> R;
                    R.Init(Id, Count);
                    if (!Inv->RemoveCrystals(R))
                    {
                        UE_LOG(LogTemp, Warning, TEXT("[Economy] Purchase undo: %s x%d not all carried, left where it landed"),
                               *ItemIdentity::GetDisplayName(Id), Count);
                    }
                });
            }
            else
            {
                bGrantOk = false;
                FailName = ItemIdentity::GetDisplayName(Id);
            }
            continue;
        }

        UPrimaryDataAsset *Asset = E.Asset;
        if (UPrebuiltFindData *Find = Cast<UPrebuiltFindData>(Asset))
        {
            // D-226
            // shortcut: an undo removes the piece only; its gem or evolution isn't taken back (the cart was pre-checked).
            const bool bWeapon = Cast<UWeaponData>(Find->Piece) != nullptr;
            const int32 Count = FMath::Max(1, E.Count);
            for (int32 c = 0; c < Count && bGrantOk; ++c)
            {
                if (TrialLoot::GrantTo(Owner, Find))
                {
                    const FGuid AddedID = bWeapon ? Inv->Weapons.Last().PersistentID : Inv->Rings.Last().PersistentID;
                    Undo.Add([Inv, AddedID, bWeapon]()
                             { bWeapon ? Inv->RemoveWeaponByPersistentID(AddedID) : Inv->RemoveRingByPersistentID(AddedID); });
                }
                else
                {
                    bGrantOk = false;
                    FailName = Find->GetName();
                }
            }
        }
        else if (UWeaponData *W = Cast<UWeaponData>(Asset))
        {
            const int32 Count = FMath::Max(1, E.Count);
            for (int32 c = 0; c < Count && bGrantOk; ++c)
            {
                if (Inv->AddWeapon(W))
                {
                    const FGuid AddedID = Inv->Weapons.Last().PersistentID;
                    Undo.Add([Inv, AddedID]() { Inv->RemoveWeaponByPersistentID(AddedID); });
                }
                else
                {
                    bGrantOk = false;
                    FailName = W->GetName();
                }
            }
        }
        else if (URingData *R = Cast<URingData>(Asset))
        {
            const int32 Count = FMath::Max(1, E.Count);
            for (int32 c = 0; c < Count && bGrantOk; ++c)
            {
                if (Inv->AddRing(R))
                {
                    const FGuid AddedID = Inv->Rings.Last().PersistentID;
                    Undo.Add([Inv, AddedID]() { Inv->RemoveRingByPersistentID(AddedID); });
                }
                else
                {
                    bGrantOk = false;
                    FailName = R->GetName();
                }
            }
        }
        else if (USpellData *S = Cast<USpellData>(Asset))
        {
            if (ReceiverPool ? ReceiverSpells.LearnSpell(S) : Inv->LearnSpell(S))
            {
                if (!ReceiverPool)
                {
                    Undo.Add([Inv, S]() { Inv->UnlearnSpell(S); });
                }
            }
            else
            {
                bGrantOk = false;
                FailName = S->GetName();
            }
        }
        else if (UAbilityData *A = Cast<UAbilityData>(Asset))
        {
            if (ReceiverPool ? ReceiverAbilities.LearnAbility(A) : Inv->LearnAbility(A))
            {
                if (!ReceiverPool)
                {
                    Undo.Add([Inv, A]() { Inv->UnlearnAbility(A); });
                }
            }
            else
            {
                bGrantOk = false;
                FailName = A->GetName();
            }
        }
    }

    if (bGrantOk)
    {
        for (const FMerchantStockEntry &E : Items)
        {
            if (!bGrantOk)
            {
                break;
            }
            if (E.IsAssetEntry())
            {
                if (UEvolutionItemData *Ev = Cast<UEvolutionItemData>(E.Asset))
                {
                    if (!Inv->AddEvolutionInstance(Ev))
                    {
                        bGrantOk = false;
                        FailName = Ev->GetName();
                    }
                }
            }
        }
    }

    if (!bGrantOk)
    {
        for (int32 u = Undo.Num() - 1; u >= 0; --u)
        {
            Undo[u]();
        }
        RefundAll();
        UE_LOG(LogTemp, Error,
               TEXT("[EconomyService] Purchase: grant failed for %s AFTER full pre-validation — rolled back %d grants + refunded everything. Indicates a pre-check gap."),
               *FailName, Undo.Num());
        return false;
    }

    if (ReceiverPool && SpellDemand + AbilityDemand > 0)
    {
        ReceiverPool->SetSkills(SkillReceiver, ReceiverSpells.LearnedSpells, ReceiverAbilities.LearnedAbilities);
    }
    if (RunPool)
    {
        for (const FGuid &ID : RunGearIDs().Difference(RunGearBefore))
        {
            RunPool->MarkRunBought(ID);
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Purchase: granted %d cart entries to %s for %d %s (+ essence)."),
           Items.Num(), *Owner->GetName(), Cost.Prisms,
           *WoRGameNames::GetCurrencyName(Place).ToString());
    return true;
}

// OBSOLETE (B-363, D-156, Q-156; B-502, D-214): points are bought at the shrine that sells them this run (WoRRestSpot::TryBuyPointHere); the vendor's sale stays until Crown's PIE pass, then goes.
bool UEconomyService::BuyWorldStat(AActor *Owner, EWorldPillar Pillar)
{
    if (!EconomyMayAct(Owner, TEXT("BuyWorldStat")))
    {
        return false;
    }

    UCharacterDataComponent *CharComp = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("BuyWorldStat"), CharComp, Currency))
    {
        return false;
    }

    if (CharComp->GetWorldStat(Pillar) >= WorldStatConstants::LIVE_MAX)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] BuyWorldStat: %s pillar already at cap (%d) — rejected"),
               *Owner->GetName(), WorldStatConstants::LIVE_MAX);
        return false;
    }

    const int32 Cost = EconomyYield::Constants::WORLDSTAT_BUY_BASE_COST +
                       CharComp->GetWorldStatPurchaseCount() * EconomyYield::Constants::WORLDSTAT_BUY_COST_STEP;
    if (!Currency->CanAfford(ECurrencyType::Gold, Cost))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] BuyWorldStat: %s cannot afford %d Gold"),
               *Owner->GetName(), Cost);
        return false;
    }

    Currency->Spend(ECurrencyType::Gold, Cost);
    if (!CharComp->AddEarnedWorldStat(Pillar, 1))
    {
        Currency->Add(ECurrencyType::Gold, Cost);
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] BuyWorldStat: grant failed post-spend — refunded %d Gold"), Cost);
        return false;
    }
    CharComp->IncrementPurchaseCount();

    UE_LOG(LogTemp, Log, TEXT("[EconomyService] %s bought +1 world stat for %d Gold (buy #%d this run)"),
           *Owner->GetName(), Cost, CharComp->GetWorldStatPurchaseCount());
    return true;
}

bool UEconomyService::TryLevelUpEntry(UCurrencyComponent *Currency, EItemTier &InOutTier,
                                      ECurrencyType LevelingEssence, bool bHasElement) const
{
    if (!Currency)
    {
        return false;
    }

    const EItemTier CurrentTier = InOutTier;

    if (CurrentTier == EItemTier::S_Tier)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] TryLevelUpEntry: already S_Tier — cannot level past max"));
        return false;
    }

    // Q-333
    const int32 LevelingCost = EconomyYield::GetTierUpCostForTier(CurrentTier);
    const int32 ElementalCost = bHasElement ? EconomyYield::GetElementalCoCost(LevelingCost) : 0;

    if (!Currency->CanAfford(LevelingEssence, LevelingCost))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] TryLevelUpEntry: cannot afford %d leveling essence (from %s)"),
               LevelingCost, *TierHelpers::GetTierName(CurrentTier));
        return false;
    }
    if (ElementalCost > 0 && !Currency->CanAfford(ECurrencyType::ElementalEssence, ElementalCost))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] TryLevelUpEntry: cannot afford %d Elemental essence (from %s)"),
               ElementalCost, *TierHelpers::GetTierName(CurrentTier));
        return false;
    }

    Currency->Spend(LevelingEssence, LevelingCost);
    Currency->Spend(ECurrencyType::ElementalEssence, ElementalCost);

    const EItemTier NextTier = TierHelpers::GetTierFromValue(TierHelpers::GetTierValue(CurrentTier) + 1);
    InOutTier = NextTier;

    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Tier-up: %s -> %s (spent %d leveling + %d Elemental essence)"),
           *TierHelpers::GetTierName(CurrentTier), *TierHelpers::GetTierName(NextTier), LevelingCost, ElementalCost);
    return true;
}

bool UEconomyService::TryDowngradeEntry(UCurrencyComponent *Currency, EItemTier &InOutTier,
                                        EItemTier FloorTier, ECurrencyType LevelingEssence) const
{
    if (!Currency)
    {
        return false;
    }

    const EItemTier CurrentTier = InOutTier;

    if (TierHelpers::GetTierValue(CurrentTier) <= TierHelpers::GetTierValue(FloorTier))
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] TryDowngradeEntry: %s is at/below its base %s — nothing to revert"),
               *TierHelpers::GetTierName(CurrentTier), *TierHelpers::GetTierName(FloorTier));
        return false;
    }

    const EItemTier DownTier = TierHelpers::GetTierFromValue(TierHelpers::GetTierValue(CurrentTier) - 1);
    const int32 StepCost = EconomyYield::GetTierUpCostForTier(DownTier);
    const int32 Refund = StepCost / 2;

    InOutTier = DownTier;
    Currency->Add(LevelingEssence, Refund);

    UE_LOG(LogTemp, Log, TEXT("[EconomyService] Tier-down: %s -> %s (refunded %d leveling essence; Elemental co-cost not refunded)"),
           *TierHelpers::GetTierName(CurrentTier), *TierHelpers::GetTierName(DownTier), Refund);
    return true;
}

bool UEconomyService::LevelUpWeapon(AActor *Owner, FGuid PersistentID)
{
    return LevelUpOwnedGear<FWeaponInventoryEntry>(Owner, PersistentID, TEXT("LevelUpWeapon"));
}

bool UEconomyService::LevelUpRing(AActor *Owner, FGuid PersistentID)
{
    return LevelUpOwnedGear<FRingInventoryEntry>(Owner, PersistentID, TEXT("LevelUpRing"));
}

bool UEconomyService::LevelUpApparel(AActor *Owner, FGuid PersistentID)
{
    const TCHAR *Verb = TEXT("LevelUpApparel");
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyMayAct(Owner, Verb) || !EconomyFindComponents(Owner, Verb, Currency))
    {
        return false;
    }
    UGameInstance *GI = Owner->GetGameInstance();
    UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
    const FName OwnerKey = UPoolSubsystem::GetCharacterKey(Owner->FindComponentByClass<UCharacterDataComponent>());
    const FApparelEntry *Owned = Pool && !OwnerKey.IsNone() && Pool->GetGearOwner(PersistentID) == OwnerKey ? Pool->FindApparelInPool(PersistentID) : nullptr;
    if (!Owned || !Owned->Apparel)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] %s refused: %s owns no apparel %s"), Verb, *Owner->GetName(), *PersistentID.ToString());
        return false;
    }
    FApparelEntry Raised = *Owned;
    if (!TryLevelUpEntry(Currency, Raised.Tier))
    {
        return false;
    }
    // UpdateApparel's OnPoolGearChanged refreshes worn copies (UInventoryComponent::HandlePoolGearChanged)
    if (!Pool->UpdateApparel(Raised))
    {
        UE_LOG(LogTemp, Error, TEXT("[EconomyService] %s: apparel %s left the pool mid-raise; the essence is spent"), Verb, *PersistentID.ToString());
        return false;
    }
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] %s: %s's %s raised to %s"), Verb, *OwnerKey.ToString(), *PersistentID.ToString(), *UEnum::GetValueAsString(Raised.Tier));
    // D-100
    MemoryUnlock::UnlockBoundOnLevelUp(GI, Raised.Apparel, Raised.Tier);
    CheckUpgradeMemories(Owner, Raised.Apparel, nullptr, Raised.Tier);
    return true;
}

bool UEconomyService::LevelUpEvolution(AActor *Owner, FGuid InstanceID)
{
    if (!EconomyMayAct(Owner, TEXT("LevelUpEvolution")))
    {
        return false;
    }

    UEvolutionInventoryComponent *EvoInv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("LevelUpEvolution"), EvoInv, Currency))
    {
        return false;
    }

    FEvolutionInventoryEntry *Entry = EvoInv->Entries.FindByPredicate(
        [&InstanceID](const FEvolutionInventoryEntry &E) { return E.InstanceID == InstanceID; });
    if (!Entry || !Entry->Item)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] LevelUpEvolution: %s has no evolution instance for GUID %s (or null asset)"),
               *Owner->GetName(), *InstanceID.ToString());
        return false;
    }

    // Q-333
    if (!TryLevelUpEntry(Currency, Entry->Tier, ECurrencyType::GearEssence,
                         EconomyYield::HasElement(Entry->Item->GetAssociatedElement())))
    {
        return false;
    }
    EconomyRefreshEvolutionInLoadouts(Owner, InstanceID);
    CheckUpgradeMemories(Owner, nullptr, Entry->Item, Entry->Tier);
    return true;
}

bool UEconomyService::LevelUpSpell(AActor *Owner, const USpellData *Spell)
{
    if (!EconomyMayAct(Owner, TEXT("LevelUpSpell")))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("LevelUpSpell"), Inv, Currency))
    {
        return false;
    }

    FSpellInstance *Instance = Inv->Spells.FindSpellInstanceMutable(Spell);
    if (!Instance)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] LevelUpSpell: %s does not own %s"),
               *Owner->GetName(), Spell ? *Spell->GetName() : TEXT("(null)"));
        return false;
    }

    // Q-333
    if (!TryLevelUpEntry(Currency, Instance->Tier, ECurrencyType::SkillEssence,
                         Spell && EconomyYield::SpellHasElement(Spell->Element)))
    {
        return false;
    }
    if (UFieldSkillUnlockSubsystem *Unlocks = Owner->GetGameInstance() ? Owner->GetGameInstance()->GetSubsystem<UFieldSkillUnlockSubsystem>() : nullptr)
    {
        Unlocks->RecordSpellTier(Spell, Instance->Tier);
    }
    return true;
}

bool UEconomyService::LevelUpAbility(AActor *Owner, const UAbilityData *Ability)
{
    if (!EconomyMayAct(Owner, TEXT("LevelUpAbility")))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("LevelUpAbility"), Inv, Currency))
    {
        return false;
    }

    FAbilityInstance *Instance = Inv->Abilities.FindAbilityInstanceMutable(Ability);
    if (!Instance)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] LevelUpAbility: %s does not own %s"),
               *Owner->GetName(), Ability ? *Ability->GetName() : TEXT("(null)"));
        return false;
    }

    return TryLevelUpEntry(Currency, Instance->Tier, ECurrencyType::SkillEssence);
}

bool UEconomyService::LevelUpPoolSkill(AActor *Owner, FName CharacterKey, const USkillDataBase *Skill)
{
    if (!EconomyMayAct(Owner, TEXT("LevelUpPoolSkill")) || !Skill)
    {
        return false;
    }
    UGameInstance *GameInstance = Owner->GetGameInstance();
    UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
    const FPoolSkills *Stored = Pool ? Pool->FindSkills(CharacterKey) : nullptr;
    if (!Stored)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] LevelUpPoolSkill: no learned skills for %s"), *CharacterKey.ToString());
        return false;
    }
    FPoolSkills Skills = *Stored;
    const USpellData *Spell = Cast<USpellData>(Skill);
    const UAbilityData *Ability = Cast<UAbilityData>(Skill);
    FSpellInstance *SpellEntry = Spell ? Skills.Spells.FindByPredicate([Spell](const FSpellInstance &Entry) { return Entry.Spell == Spell; }) : nullptr;
    FAbilityInstance *AbilityEntry = Ability ? Skills.Abilities.FindByPredicate([Ability](const FAbilityInstance &Entry) { return Entry.Ability == Ability; }) : nullptr;
    EItemTier *Tier = SpellEntry ? &SpellEntry->Tier : AbilityEntry ? &AbilityEntry->Tier : nullptr;
    if (!Tier)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] LevelUpPoolSkill: %s hasn't learned %s"), *CharacterKey.ToString(), *Skill->GetName());
        return false;
    }
    if (!TryLevelUpEntry(CurrencyWallet::FindFor(Owner), *Tier, ECurrencyType::SkillEssence, Spell && EconomyYield::SpellHasElement(Spell->Element)))
    {
        return false;
    }
    const EItemTier NewTier = *Tier;
    Pool->SetSkills(CharacterKey, Skills.Spells, Skills.Abilities);
    if (UFieldSkillUnlockSubsystem *Unlocks = Spell ? GameInstance->GetSubsystem<UFieldSkillUnlockSubsystem>() : nullptr)
    {
        Unlocks->RecordSpellTier(Spell, NewTier);
    }
    UE_LOG(LogTemp, Log, TEXT("[EconomyService] LevelUpPoolSkill: %s's %s is now %s"), *CharacterKey.ToString(), *Skill->GetName(), *TierHelpers::GetTierName(NewTier));
    return true;
}

bool UEconomyService::DowngradeWeapon(AActor *Owner, FGuid PersistentID)
{
    return DowngradeOwnedGear<FWeaponInventoryEntry>(Owner, PersistentID, TEXT("DowngradeWeapon"));
}

bool UEconomyService::DowngradeRing(AActor *Owner, FGuid PersistentID)
{
    return DowngradeOwnedGear<FRingInventoryEntry>(Owner, PersistentID, TEXT("DowngradeRing"));
}

bool UEconomyService::DowngradeEvolution(AActor *Owner, FGuid InstanceID)
{
    if (!EconomyMayAct(Owner, TEXT("DowngradeEvolution")))
    {
        return false;
    }

    UEvolutionInventoryComponent *EvoInv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("DowngradeEvolution"), EvoInv, Currency))
    {
        return false;
    }

    FEvolutionInventoryEntry *Entry = EvoInv->Entries.FindByPredicate(
        [&InstanceID](const FEvolutionInventoryEntry &E) { return E.InstanceID == InstanceID; });
    if (!Entry || !Entry->Item)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DowngradeEvolution: %s has no evolution instance for GUID %s (or null asset)"),
               *Owner->GetName(), *InstanceID.ToString());
        return false;
    }

    if (!TryDowngradeEntry(Currency, Entry->Tier, Entry->Item->Tier, ECurrencyType::GearEssence))
    {
        return false;
    }
    EconomyRefreshEvolutionInLoadouts(Owner, InstanceID);
    return true;
}

bool UEconomyService::DowngradeSpell(AActor *Owner, const USpellData *Spell)
{
    if (!EconomyMayAct(Owner, TEXT("DowngradeSpell")))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("DowngradeSpell"), Inv, Currency))
    {
        return false;
    }

    FSpellInstance *Instance = Inv->Spells.FindSpellInstanceMutable(Spell);
    if (!Instance || !Instance->Spell)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DowngradeSpell: %s does not own %s"),
               *Owner->GetName(), Spell ? *Spell->GetName() : TEXT("(null)"));
        return false;
    }

    return TryDowngradeEntry(Currency, Instance->Tier, Instance->Spell->Tier, ECurrencyType::SkillEssence);
}

bool UEconomyService::DowngradeAbility(AActor *Owner, const UAbilityData *Ability)
{
    if (!EconomyMayAct(Owner, TEXT("DowngradeAbility")))
    {
        return false;
    }

    UInventoryComponent *Inv = nullptr;
    UCurrencyComponent *Currency = nullptr;
    if (!EconomyFindComponents(Owner, TEXT("DowngradeAbility"), Inv, Currency))
    {
        return false;
    }

    FAbilityInstance *Instance = Inv->Abilities.FindAbilityInstanceMutable(Ability);
    if (!Instance || !Instance->Ability)
    {
        UE_LOG(LogTemp, Warning, TEXT("[EconomyService] DowngradeAbility: %s does not own %s"),
               *Owner->GetName(), Ability ? *Ability->GetName() : TEXT("(null)"));
        return false;
    }

    return TryDowngradeEntry(Currency, Instance->Tier, Instance->Ability->Tier, ECurrencyType::SkillEssence);
}

FString UEconomyService::GetEconomyString(AActor *Owner) const
{
    if (!Owner)
    {
        return TEXT("[Economy] Owner=<null>");
    }

    UCurrencyComponent *Currency = CurrencyWallet::FindFor(Owner);
    UCrystalInventoryComponent *CrystalInv = Owner->FindComponentByClass<UCrystalInventoryComponent>();
    UInventoryComponent *Inv = Owner->FindComponentByClass<UInventoryComponent>();
    UEvolutionInventoryComponent *EvoInv = Owner->FindComponentByClass<UEvolutionInventoryComponent>();
    ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>();

    const TCHAR *Y = TEXT("Y");
    const TCHAR *N = TEXT("N");

    return FString::Printf(
        TEXT("[Economy] Owner=%s | Authority=%s\n")
        TEXT("  Components: Currency=%s CrystalInv=%s Inventory=%s EvolutionInv=%s Loadout=%s\n")
        TEXT("  Wallet: %s"),
        *Owner->GetName(), WoRAuthority::HasAuthority(Owner) ? Y : N,
        Currency ? Y : N, CrystalInv ? Y : N, Inv ? Y : N, EvoInv ? Y : N, Loadout ? Y : N,
        *UCurrencyComponentDebug::GetWalletString(Currency));
}

void UEconomyService::PrintEconomy(AActor *Owner) const
{
    const FString Snapshot = GetEconomyString(Owner);
    UE_LOG(LogTemp, Display, TEXT("%s"), *Snapshot);
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 15.0f, FColor::Green, Snapshot);
    }
}

#if !UE_BUILD_SHIPPING
namespace
{
    static FAutoConsoleCommandWithWorld GPrintEconomyCmd(
        TEXT("wor.Economy.Print"),
        TEXT("Snapshot the played character's economy: authority, component checklist, wallet (PIE debug)."),
        FConsoleCommandWithWorldDelegate::CreateLambda(
            [](UWorld *World)
            {
                UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
                UEconomyService *Economy = GI ? GI->GetSubsystem<UEconomyService>() : nullptr;
                if (!Economy)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[EconomyService] wor.Economy.Print: no subsystem (no PIE world?)."));
                    return;
                }
                APlayerController *PC = World->GetFirstPlayerController();
                APawn *Pawn = PC ? PC->GetPawn() : nullptr;
                if (!Pawn)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[EconomyService] wor.Economy.Print: no played pawn to inspect."));
                    return;
                }
                Economy->PrintEconomy(Pawn);
            }));

    static FAutoConsoleCommandWithWorldAndArgs GBuyWorldStatCmd(
        TEXT("wor.WorldStat.Buy"),
        TEXT("DEBUG: buy +1 world stat for the played pawn (arg: Mind|Body|Spirit, default Mind). Tests the escalating Gold cost — run it 3x and watch the cost rise + the stat + count climb."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [](const TArray<FString> &Args, UWorld *World)
            {
                EWorldPillar Pillar = EWorldPillar::Mind;
                if (Args.Num() > 0)
                {
                    if (Args[0].Equals(TEXT("Body"), ESearchCase::IgnoreCase))
                    {
                        Pillar = EWorldPillar::Body;
                    }
                    else if (Args[0].Equals(TEXT("Spirit"), ESearchCase::IgnoreCase))
                    {
                        Pillar = EWorldPillar::Spirit;
                    }
                }

                UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
                UEconomyService *Economy = GI ? GI->GetSubsystem<UEconomyService>() : nullptr;
                APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
                APawn *Pawn = PC ? PC->GetPawn() : nullptr;
                if (!Economy || !Pawn)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[EconomyService] wor.WorldStat.Buy: no subsystem or played pawn."));
                    return;
                }
                const bool bOK = Economy->BuyWorldStat(Pawn, Pillar);
                UE_LOG(LogTemp, Display, TEXT("[EconomyService] wor.WorldStat.Buy %s -> %s"),
                       *UEnum::GetValueAsString(Pillar), bOK ? TEXT("OK") : TEXT("FAILED (cap / can't afford / missing component)"));
            }));

    int64 EconomyDebugParseCrystalType(const TArray<FString> &Args, int32 Index)
    {
        const UEnum *Enum = StaticEnum<ECrystalType>();
        const int64 Value = Args.IsValidIndex(Index) ? Enum->GetValueByNameString(Args[Index]) : INDEX_NONE;
        return Value < Enum->GetMaxEnumValue() ? Value : INDEX_NONE;
    }

    static FAutoConsoleCommandWithWorldAndArgs GGiveCrystalCmd(
        TEXT("wor.Economy.GiveCrystal"),
        TEXT("DEBUG: give the played pawn <Count> crystals of <Type> <Tier> (e.g. Garnet D 2) to set up a merge check."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [](const TArray<FString> &Args, UWorld *World)
            {
                const int64 TypeValue = EconomyDebugParseCrystalType(Args, 0);
                const int64 TierValue = Args.Num() > 1 ? StaticEnum<EItemTier>()->GetValueByNameString(Args[1] + TEXT("_Tier")) : INDEX_NONE;
                const int32 Count = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 1;
                if (TypeValue == INDEX_NONE || TypeValue == static_cast<int64>(ECrystalType::None) || TierValue == INDEX_NONE || Count <= 0)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[EconomyService] wor.Economy.GiveCrystal: usage <Type> <Tier> [Count], e.g. wor.Economy.GiveCrystal Garnet D 2"));
                    return;
                }

                APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
                APawn *Pawn = PC ? PC->GetPawn() : nullptr;
                UInventoryComponent *Inv = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
                if (!Inv)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[EconomyService] wor.Economy.GiveCrystal: no played pawn with an Inventory component."));
                    return;
                }
                TArray<FCrystalId> Ids;
                Ids.Init(FCrystalId(static_cast<ECrystalType>(TypeValue), static_cast<EItemTier>(TierValue)), Count);
                const bool bOK = Inv->AddCrystals(Ids);
                UE_LOG(LogTemp, Display, TEXT("[EconomyService] wor.Economy.GiveCrystal %d x %s -> %s"), Count,
                       *ItemIdentity::GetDisplayName(Ids[0]), bOK ? TEXT("OK") : TEXT("FAILED (tier at cap)"));
            }));

    static FAutoConsoleCommandWithWorldAndArgs GMergeCrystalsCmd(
        TEXT("wor.Economy.Merge"),
        TEXT("DEBUG: merge the played pawn's crystals up to one of <Type> <Tier> (e.g. Garnet C). Logs what was spent and the change given back (ER-28)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [](const TArray<FString> &Args, UWorld *World)
            {
                const int64 TypeValue = EconomyDebugParseCrystalType(Args, 0);
                const int64 TierValue = Args.Num() > 1 ? StaticEnum<EItemTier>()->GetValueByNameString(Args[1] + TEXT("_Tier")) : INDEX_NONE;
                if (TypeValue == INDEX_NONE || TierValue == INDEX_NONE)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[EconomyService] wor.Economy.Merge: usage <Type> <Tier>, e.g. wor.Economy.Merge Garnet C"));
                    return;
                }

                UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
                UEconomyService *Economy = GI ? GI->GetSubsystem<UEconomyService>() : nullptr;
                APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
                APawn *Pawn = PC ? PC->GetPawn() : nullptr;
                if (!Economy || !Pawn)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[EconomyService] wor.Economy.Merge: no subsystem or played pawn."));
                    return;
                }
                const bool bOK = Economy->MergeCrystals(Pawn, static_cast<ECrystalType>(TypeValue), static_cast<EItemTier>(TierValue));
                UE_LOG(LogTemp, Display, TEXT("[EconomyService] wor.Economy.Merge %s %s -> %s"), *Args[0], *Args[1],
                       bOK ? TEXT("OK") : TEXT("FAILED (see the warning above)"));
            }));
}
#endif

#undef WOR_REFUSE_PURCHASE
