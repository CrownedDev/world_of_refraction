
#include "Inventory/InventoryComponent.h"
#include "Inventory/GearFind.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Character/CharacterData.h"
#include "Inventory/InventoryData.h"
#include "Loadout/FSavedLoadout.h"
#include "Loadout/WornGear.h"
#include "Loadout/WeaponSetRules.h"
#include "Trial/EnemyKit.h"
#include "Trial/EnemyKitRoll.h"
#include "WoRLog.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Currency/EconomyService.h"
#include "Equipment/Durability/GearRepair.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/Crystals/FFusionId.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Pool/PoolSubsystem.h"
#include "Loadout/LoadoutComponent.h"
#include "Party/Party.h"
#include "Party/PartyInteractionComponent.h"
#include "Party/PartySessionSubsystem.h"
#include "Equipment/EquipmentDataBase.h"
#include "Inventory/ItemTier.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/GearSockets.h"  // D-231
#include "Combat/CombatConstants.h"
#include "Combat/TurnManager.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Character/FPillarWeights.h"
#include "Character/CharacterDataComponent.h"
#include "Currency/EconomyYield.h"
#include "WoRAuthority.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include <type_traits>

namespace
{
    // OBSOLETE (B-335, D-127; delete in the D-124 sweep): per-instance random rolls retire; gear keeps tier + quality.
    void ApplyPickupRoll(const UEquipmentDataBase *Asset,
                         FEquipmentStatBonus &StatBonus, FResistanceBonus &ResistanceBonus,
                         int32 &StatMaxPool, int32 &ResistanceMaxPool)
    {
        StatMaxPool = (Asset->StatMaxPoolOverride != CombatConstants::POOL_OVERRIDE_USE_TIER)
                          ? Asset->StatMaxPoolOverride
                          : FEquipmentStatBonus::GetSubstatBudget(Asset->Tier);
        ResistanceMaxPool = (Asset->ResistanceMaxPoolOverride != CombatConstants::POOL_OVERRIDE_USE_TIER)
                                ? Asset->ResistanceMaxPoolOverride
                                : FResistanceBonus::GetResistanceBudget(Asset->Tier);

        FEquipmentStatBonus FreshStats;
        FreshStats.RerollSubstats(StatMaxPool, FPillarWeights());
        FreshStats.RerollPillars(Asset->Tier);

        FResistanceBonus FreshResistance;
        FreshResistance.RerollResistance(ResistanceMaxPool);

        StatBonus = Asset->BaseStatBonus;
        StatBonus.Accumulate(FreshStats);
        ResistanceBonus = Asset->BaseResistance;
        ResistanceBonus.Accumulate(FreshResistance);
    }

    float ResolveInventoryOwnerLuck(const UActorComponent *Comp)
    {
        if (Comp)
        {
            if (const AActor *Owner = Comp->GetOwner())
            {
                if (const UCharacterDataComponent *CDC = Owner->FindComponentByClass<UCharacterDataComponent>())
                {
                    return CDC->GetEquipmentModifiedLuck();
                }
            }
        }
        return 0.0f;
    }

    FRuntimeAttachedItem MakeEvolutionAttachment(const FEvolutionInventoryEntry &Entry, FGuid EvoInstanceID)
    {
        FRuntimeAttachedItem Runtime;
        Runtime.Kind = EAttachedItemKind::Evolution;
        FEvolutionAttachment &Att = Runtime.Evolution;
        Att.Item = Entry.Item;
        Att.InstanceID = EvoInstanceID;
        Att.Tier = Entry.Tier;
        Att.CurrentDurability = Entry.CurrentDurability;

        Att.GeneratedStatBonus = Entry.GeneratedStatBonus;
        Att.GeneratedResistance = Entry.GeneratedResistance;
        Att.StatPool = Entry.StatPool;
        Att.StatMaxPool = Entry.StatMaxPool;
        Att.ResistancePool = Entry.ResistancePool;
        Att.ResistanceMaxPool = Entry.ResistanceMaxPool;
        return Runtime;
    }

    FRuntimeAttachedItem MakeCrystalAttachment(FCrystalId Id, bool bIsStone)
    {
        Id = StatStone::Normalize(Id);  // D-142
        FRuntimeAttachedItem Runtime;
        Runtime.Kind = bIsStone ? EAttachedItemKind::AugmentStone : EAttachedItemKind::Crystal;
        Runtime.Crystal.Id = Id;
        Runtime.Crystal.CurrentDurability = bIsStone ? 0 : ItemIdentity::GetMaxDurability(Id);
        return Runtime;
    }

    [[maybe_unused]] FRuntimeAttachedItem MakeFusionAttachment(const FFusionId &FusionId) // OBSOLETE (B-352): only the discarded branch calls it
    {
        FRuntimeAttachedItem Runtime;
        Runtime.Kind = EAttachedItemKind::Fusion;
        Runtime.Fusion.Id = FusionId;
        Runtime.Fusion.CurrentDurability = Runtime.Fusion.GetMaxDurability();
        return Runtime;
    }

    bool IsEvolutionSlottedAnywhere(const UInventoryComponent &Inv, FGuid EvoInstanceID)
    {
        for (const FCombatLoadout &L : Inv.SavedLoadouts)
        {
            if (L.PrimaryEvolutionInstance == EvoInstanceID)
            {
                return true;
            }
            for (const FApparelEntry &Piece : L.Apparel)
            {
                if (Piece.AttachedItem.IsEvolution() && Piece.AttachedItem.Evolution.InstanceID == EvoInstanceID)
                {
                    return true;
                }
            }
        }
        for (const FWeaponInventoryEntry &W : Inv.Weapons)
        {
            if (W.AttachedItem.IsEvolution() && W.AttachedItem.Evolution.InstanceID == EvoInstanceID)
            {
                return true;
            }
        }
        for (const FRingInventoryEntry &R : Inv.Rings)
        {
            if (R.AttachedItem.IsEvolution() && R.AttachedItem.Evolution.InstanceID == EvoInstanceID)
            {
                return true;
            }
        }
        return false;
    }

    constexpr float EVOLUTION_REMOVAL_WEAR_FRACTION = 0.10f;

    template <class TEntry>
    constexpr bool IsRingGear = std::is_same_v<TEntry, FRingInventoryEntry>;

    template <class TEntry>
    const TCHAR *GearLabel()
    {
        return IsRingGear<TEntry> ? TEXT("ring") : TEXT("weapon");
    }

    bool GearOpHasAuthority(const AActor *Owner, const TCHAR *Op)
    {
        if (!WoRAuthority::HasAuthority(Owner))
        {
            if (Owner)
            {
                UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: no authority — ignored"), Op);
            }
            return false;
        }
        return true;
    }

    template <class TEntry>
    int32 FindGearIndex(const TArray<TEntry> &Gear, FGuid GearID, const TCHAR *Op)
    {
        const int32 Index = WoRGearFind::IndexOf(Gear, GearID);
        if (Index == INDEX_NONE)
        {
            UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: no %s for GUID %s"), Op, GearLabel<TEntry>(),
                   *GearID.ToString());
        }
        return Index;
    }

    template <class TEntry>
    int32 FindEmptyGearSlot(const TArray<TEntry> &Gear, FGuid GearID, const TCHAR *Op)
    {
        const int32 Index = FindGearIndex(Gear, GearID, Op);
        if (Index != INDEX_NONE && !Gear[Index].AttachedItem.IsEmpty())
        {
            UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: %s slot already occupied"), Op, GearLabel<TEntry>());
            return INDEX_NONE;
        }
        return Index;
    }

    FEvolutionInventoryEntry *FindOwnedEvolution(AActor *Owner, FGuid EvoInstanceID)
    {
        UEvolutionInventoryComponent *EvoInv = Owner ? Owner->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
        return EvoInv ? EvoInv->Entries.FindByPredicate(
                            [&EvoInstanceID](const FEvolutionInventoryEntry &E) { return E.InstanceID == EvoInstanceID; })
                      : nullptr;
    }
}

template <class TEntry>
bool UInventoryComponent::AttachEvolutionToGear(TArray<TEntry> &Gear, FGuid GearID, FGuid EvoInstanceID, const TCHAR *Op)
{
    if (!GearOpHasAuthority(GetOwner(), Op) || !EvoInstanceID.IsValid())
    {
        return false;
    }

    const FEvolutionInventoryEntry *Entry = FindOwnedEvolution(GetOwner(), EvoInstanceID);
    if (!Entry || !Entry->Item)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: no owned evolution for GUID %s"), Op,
               *EvoInstanceID.ToString());
        return false;
    }

    if (IsEvolutionSlottedAnywhere(*this, EvoInstanceID))
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: evolution %s already slotted elsewhere"), Op,
               *EvoInstanceID.ToString());
        return false;
    }

    const int32 Index = FindEmptyGearSlot(Gear, GearID, Op);
    if (Index == INDEX_NONE)
    {
        return false;
    }

    Gear[Index].AttachedItem = MakeEvolutionAttachment(*Entry, EvoInstanceID);
    HandleGearSocketChanged(GearID);
    UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] Attached evolution %s (tier %d) to %s %s"),
           *EvoInstanceID.ToString(), static_cast<int32>(Entry->Tier), GearLabel<TEntry>(), *GearID.ToString());
    BroadcastInventoryChanged(EInventoryChangeType::Equipped);
    return true;
}

template <class TEntry>
bool UInventoryComponent::AttachCrystalToGear(TArray<TEntry> &Gear, FGuid GearID, FCrystalId Id, const TCHAR *Op)
{
    if (!GearOpHasAuthority(GetOwner(), Op))
    {
        return false;
    }

    // D-141, D-009, D-210
    if (CrystalTypeHelpers::IsPotionType(Id.Type))
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: %s fits no socket (a potion, D-253)"), Op, *ItemIdentity::GetDisplayName(Id));
        return false;
    }
    // Q-S68
    if (GearSockets::IsConsumeOnly(Id.Type))
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: %s fits no socket (consume only, Q-S68)"), Op, *ItemIdentity::GetDisplayName(Id));
        return false;
    }
    const bool bIsStone = !CrystalTypeHelpers::IsGemType(Id.Type);
    const int32 Index = bIsStone ? FindGearIndex(Gear, GearID, Op) : FindEmptyGearSlot(Gear, GearID, Op);
    if (Index == INDEX_NONE)
    {
        return false;
    }
    // D-231
    const UEquipmentDataBase *Asset = nullptr;
    if constexpr (std::is_same_v<TEntry, FWeaponInventoryEntry>)
    {
        Asset = Gear[Index].Weapon;
    }
    else
    {
        Asset = Gear[Index].Ring;
    }
    if (Asset && !GearSockets::AcceptsCrystal(Asset->AcceptedCrystalType, Id.Type))
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: %s takes only %s, not %s"), Op, *Asset->GetName(),
               *UEnum::GetValueAsString(Asset->AcceptedCrystalType), *ItemIdentity::GetDisplayName(Id));
        return false;
    }
    const bool bStoneInElementSocket = bIsStone && !Gear[Index].StoneSocket.IsEmpty();
    if (bStoneInElementSocket && !Gear[Index].AttachedItem.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: %s has no free socket for a stone"), Op, GearLabel<TEntry>());
        return false;
    }

    if (!CommitRemoveCrystals({Id}))
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: %s not owned — nothing debited, socket rejected"), Op,
               *ItemIdentity::GetDisplayName(Id));
        return false;
    }

    FRuntimeAttachedItem &Socket = bIsStone && !bStoneInElementSocket ? Gear[Index].StoneSocket : Gear[Index].AttachedItem;
    Socket = MakeCrystalAttachment(Id, bIsStone);
    HandleGearSocketChanged(GearID);
    UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] Attached %s %s to %s %s"),
           bIsStone ? TEXT("augment stone") : TEXT("refined crystal"),
           *ItemIdentity::GetDisplayName(Id), GearLabel<TEntry>(), *GearID.ToString());
    BroadcastInventoryChanged(EInventoryChangeType::Equipped);
    return true;
}

template <class TEntry>
bool UInventoryComponent::AttachFusionToGear(TArray<TEntry> &Gear, FGuid GearID, FFusionId FusionId, const TCHAR *Op)
{
    if (!GearOpHasAuthority(GetOwner(), Op))
    {
        return false;
    }
    if constexpr (FusionRules::RETIRED)
    {
        // D-141
        // OBSOLETE body below, deleted in the D-124 sweep.
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: fusions are retired (D-141) - refused, nothing debited"), Op);
        return false;
    }
    else
    {
        // OBSOLETE (B-352, D-141; delete in the D-124 sweep): the fuse.

        if (!CrystalTypeHelpers::IsValidFusionPair(FusionId.HalfA.Type, FusionId.HalfB.Type))
        {
            UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: invalid fusion pair — rejected"), Op);
            return false;
        }

        if constexpr (IsRingGear<TEntry>)
        {
            if (!CrystalTypeHelpers::IsElementalFusion(FusionId.HalfA.Type, FusionId.HalfB.Type))
            {
                UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: augmented fusions are weapon-only — rejected on ring"), Op);
                return false;
            }
        }

        const int32 Index = FindEmptyGearSlot(Gear, GearID, Op);
        if (Index == INDEX_NONE)
        {
            return false;
        }

        if (!CommitRemoveCrystals({FusionId.HalfA, FusionId.HalfB}))
        {
            return false;
        }

        Gear[Index].AttachedItem = MakeFusionAttachment(FusionId);
        HandleGearSocketChanged(GearID);
        UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] Fused %s + %s onto %s %s"),
               *ItemIdentity::GetDisplayName(FusionId.HalfA), *ItemIdentity::GetDisplayName(FusionId.HalfB),
               GearLabel<TEntry>(), *GearID.ToString());
        BroadcastInventoryChanged(EInventoryChangeType::Equipped);
        return true;
    }
}

template <class TEntry>
bool UInventoryComponent::RemoveEvolutionFromGear(TArray<TEntry> &Gear, FGuid GearID, const TCHAR *Op)
{
    if (!GearOpHasAuthority(GetOwner(), Op))
    {
        return false;
    }

    const int32 Index = FindGearIndex(Gear, GearID, Op);
    if (Index == INDEX_NONE)
    {
        return false;
    }

    if (GearSockets::IsCrystalFixed(Gear[Index]))  // D-231
    {
        UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] %s: %s %s is prebuilt with a fixed evolution"), Op, GearLabel<TEntry>(), *GearID.ToString());
        return false;
    }
    FRuntimeAttachedItem &Attached = Gear[Index].AttachedItem;
    if (!Attached.IsEvolution() || !Attached.Evolution.InstanceID.IsValid())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[InventoryComponent] %s: %s %s has no player-attached evolution (authored-locked or none)"),
               Op, GearLabel<TEntry>(), *GearID.ToString());
        return false;
    }
    const FGuid EvoInstanceID = Attached.Evolution.InstanceID;

    FEvolutionInventoryEntry *Entry = FindOwnedEvolution(GetOwner(), EvoInstanceID);
    if (!Entry)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] %s: attachment InstanceID %s resolves to no owned entry"), Op,
               *EvoInstanceID.ToString());
        return false;
    }

    const int32 MaxDur = Entry->Item ? Entry->Item->MaxDurability : 0;
    Entry->CurrentDurability =
        FMath::Max(0, Attached.Evolution.CurrentDurability - FMath::CeilToInt(MaxDur * EVOLUTION_REMOVAL_WEAR_FRACTION));

    Gear[Index].RemoveCrystal();
    HandleGearSocketChanged(GearID);

    // Q-159
    UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] Removed evolution %s from %s %s -> inventory (durability %d%s, %.0f%% wear)"),
           *EvoInstanceID.ToString(), GearLabel<TEntry>(), *GearID.ToString(), Entry->CurrentDurability,
           Entry->CurrentDurability <= 0 ? TEXT(", broken") : TEXT(""), EVOLUTION_REMOVAL_WEAR_FRACTION * 100.0f);
    BroadcastInventoryChanged(EInventoryChangeType::Removed);
    return true;
}

template <class TEntry>
bool UInventoryComponent::RemoveCrystalFromGear(TArray<TEntry> &Gear, int32 Index, bool bStoneSocket)
{
    if (!Gear.IsValidIndex(Index))
    {
        return false;
    }

    if (!bStoneSocket && GearSockets::IsCrystalFixed(Gear[Index]))  // D-231
    {
        UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] RemoveCrystal: %s is prebuilt with a fixed crystal"), *Gear[Index].PersistentID.ToString());
        return false;
    }
    // D-231
    FRuntimeAttachedItem &Socket = bStoneSocket ? Gear[Index].StoneSocket : Gear[Index].AttachedItem;
    const bool bHadAttachment = !Socket.IsEmpty();
    const bool bWasSpeedStone = CrystalEffectTable::GetAttachedStonePercent(Socket, ESubStat::TurnSpeed) > 0.0f;

    if (bStoneSocket)
    {
        Socket = FRuntimeAttachedItem();
    }
    else
    {
        Gear[Index].RemoveCrystal();
    }
    if (bHadAttachment)
    {
        HandleGearSocketChanged(Gear[Index].PersistentID);
    }

    if (bWasSpeedStone)
    {
        if (UWorld *World = GetWorld())
        {
            if (UGameInstance *GI = World->GetGameInstance())
            {
                if (UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(GI))
                {
                    TurnManager->OnActorSpeedChanged(GetOwner());
                }
            }
        }
    }

    if (bHadAttachment)
    {
        BroadcastInventoryChanged(EInventoryChangeType::Removed);
    }
    return bHadAttachment;
}

UInventoryComponent::UInventoryComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UInventoryComponent::BeginPlay()
{
    Super::BeginPlay();
}

namespace
{
    // Q-347
    bool HoldsPieceLeftHome(const UPoolSubsystem &Pool, const FSavedLoadout &Saved)
    {
        const auto LeftHome = [&Pool](const FGuid &ID) { return ID.IsValid() && !Pool.IsInRunView(ID); };
        if (LeftHome(Saved.PrimaryWeaponInstance) || LeftHome(Saved.PrimaryRingInstance) ||
            LeftHome(Saved.PrimaryEvolutionInstance) || LeftHome(Saved.SecondaryWeaponInstance) ||
            LeftHome(Saved.PrimaryOffHandInstance) || LeftHome(Saved.SecondaryOffHandInstance))
        {
            return true;
        }
        return Saved.EquippedRings.ContainsByPredicate([&LeftHome](const FResonatorRingSlot &Slot) { return LeftHome(Slot.RingInstance); });
    }

    ECharacterClass LoadoutClassOf(const AActor *Owner)
    {
        const UCharacterDataComponent *CharComp = Owner ? Owner->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        return CharComp && CharComp->CharacterData ? CharComp->CharacterData->CharacterClass : ECharacterClass::Generic;
    }
}

void UInventoryComponent::PushCustomLoadoutsToPool()
{
    UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool || !bKeepsCustomLoadouts)
    {
        return;
    }
    const UCharacterDataComponent *CharComp = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    // S-63: a hub recruit standing in the hub is not the member's body (no member id); its stale copy never writes over the member's loadouts
    // TODO: co-op (D-103): a guest playing a found recruit's body unstamped would never push; stamp it or key this off the stand-in when guests get companions.
    if (CharComp && !CharComp->PartyMemberId.IsValid() && GetOwner()->FindComponentByClass<UPartyInteractionComponent>())
    {
        return;
    }
    const ECharacterClass Class = CharComp && CharComp->CharacterData ? CharComp->CharacterData->CharacterClass : ECharacterClass::Generic;
    // Q-347
    TArray<FSavedLoadout> Custom;
    int32 Kept = 0;
    for (const FCombatLoadout &Loadout : SavedLoadouts)
    {
        if (Loadout.bLore)
        {
            continue;
        }
        if (Loadout.HeldHomeLoadout.IsValid())
        {
            Custom.Add(*Loadout.HeldHomeLoadout);
            ++Kept;
        }
        else
        {
            Custom.Add(Loadout.ToSavedLoadout(Class));
        }
    }
    if (Kept > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: %d loadout(s) name gear left at home - kept as stored until the run ends"),
               *GetNameSafe(GetOwner()), Kept);
    }
    Pool->SetCustomLoadouts(SharedGearKey, Custom);
}

bool UInventoryComponent::WearWornGear(FCombatLoadout &Active)
{
    const UPoolSubsystem *Pool = SharedPool.Get();
    const FWornGear *Worn = Pool && (bKeepsCustomLoadouts || bWearsRunRecord) ? Pool->GetWornGear(SharedGearKey) : nullptr;
    const UCharacterDataComponent *CharComp = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    if (!Worn || !CharComp)
    {
        return false;
    }
    const ECharacterClass Class = CharComp->CharacterData ? CharComp->CharacterData->CharacterClass : ECharacterClass::Generic;
    const UEvolutionInventoryComponent *EvoInv = GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>();
    FCombatLoadout Built = FCombatLoadout::CreateFromWornGear(*Worn, Class, this, EvoInv, Active.bShowPrimary);
    Built.LoadoutName = Active.LoadoutName;
    Built.ItemSlots = Active.ItemSlots;
    Built.bAutoEquipItemsOnCombatStart = Active.bAutoEquipItemsOnCombatStart;
    Built.bLore = Active.bLore;
    Active = MoveTemp(Built);
    TArray<FGuid> Pieces = Worn->GetPieceIDs();
    Pieces.RemoveAll([Worn](const FGuid &ID) { return Worn->Apparel.Contains(ID); });
    const FName Key = SharedGearKey;
    bWornGearHeld = Pieces.ContainsByPredicate([Pool, Key](const FGuid &ID) { return Pool->GetGearOwner(ID) == Key && !Pool->IsInRunView(ID); });
    KnownWornGear = MakeShared<const FWornGear>(*Worn);
    UE_LOG(LogTemp, Log, TEXT("[Inventory] %s wears its record (D-221)%s"), *GetNameSafe(GetOwner()),
           bWornGearHeld ? TEXT(": it names gear left at home, kept as stored until the run ends") : TEXT(""));
    return true;
}

void UInventoryComponent::WriteWornGear()
{
    UPoolSubsystem *Pool = SharedPool.Get();
    const UCharacterDataComponent *CharComp = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    if (!Pool || !(bKeepsCustomLoadouts || bWearsRunRecord) || bWornGearHeld || !CharComp || !CharComp->PartyMemberId.IsValid() ||
        !GetOwner()->HasAuthority() || !SavedLoadouts.IsValidIndex(ActiveLoadoutIndex))
    {
        return;
    }
    // S-6b: a record changed elsewhere since this pawn wore it (a Gate kit, a run's end) is newer than its gear; never write over it.
    if (const FWornGear *Stored = Pool->GetWornGear(SharedGearKey); Stored && KnownWornGear.IsValid())
    {
        FWornGear Known = *KnownWornGear;
        Known.WheelPick = Stored->WheelPick;  // written apart from the gear (D-218)
        if (!Stored->SameAs(Known))
        {
            UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: its worn record changed elsewhere; not written over (the next pawn wears it)"),
                   *GetNameSafe(GetOwner()));
            return;
        }
    }
    const ECharacterClass Class = CharComp->CharacterData ? CharComp->CharacterData->CharacterClass : ECharacterClass::Generic;
    Pool->SetWornGear(SharedGearKey, SavedLoadouts[ActiveLoadoutIndex].ToWornGear(Class));
    const FWornGear *Written = Pool->GetWornGear(SharedGearKey);
    KnownWornGear = Written ? TSharedPtr<const FWornGear>(MakeShared<const FWornGear>(*Written)) : nullptr;
}

void UInventoryComponent::HandleWornGearChanged(FName CharacterKey)
{
    const UPoolSubsystem *Pool = SharedPool.Get();
    const FWornGear *Stored = Pool && CharacterKey == SharedGearKey ? Pool->GetWornGear(CharacterKey) : nullptr;
    if (!Stored || !KnownWornGear.IsValid() || bSyncingWithPool || !IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed() ||
        !GetOwner()->HasAuthority() || !SavedLoadouts.IsValidIndex(ActiveLoadoutIndex))
    {
        return;
    }
    const UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(GetWorld() ? GetWorld()->GetGameInstance() : nullptr);
    if (TurnManager && TurnManager->IsCombatActive())
    {
        return;  // never swaps gear mid-fight; the next pawn wears the record
    }
    FWornGear Known = *KnownWornGear;
    Known.WheelPick = Stored->WheelPick;  // written apart from the gear (D-218)
    if (Stored->SameAs(Known))
    {
        return;  // its own write, or a wheel pick
    }
    TGuardValue<bool> Syncing(bSyncingWithPool, true);
    if (WearWornGear(SavedLoadouts[ActiveLoadoutIndex]))
    {
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: its worn record changed elsewhere; worn again so the pawn and the record agree (S-28)"),
               *GetNameSafe(GetOwner()));
        BroadcastInventoryChanged(EInventoryChangeType::Loaded);
    }
}

void UInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    PushCustomLoadoutsToPool();
    if (UPoolSubsystem *Pool = SharedPool.Get())
    {
        Pool->OnPoolGearChanged.RemoveDynamic(this, &UInventoryComponent::HandlePoolGearChanged);
        Pool->OnWornGearChanged.RemoveDynamic(this, &UInventoryComponent::HandleWornGearChanged);
        Pool->OnPoolSkillsChanged.RemoveDynamic(this, &UInventoryComponent::HandlePoolSkillsChanged);
    }
    SharedPool.Reset();
    bSkillsInStore = false;
    Super::EndPlay(EndPlayReason);
}

void UInventoryComponent::BroadcastInventoryChanged(EInventoryChangeType ChangeType) const
{
    OnInventoryChanged.Broadcast(ChangeType);
}

bool UInventoryComponent::LearnSpell(USpellData *Spell)
{
    const bool bLearned = Spells.LearnSpell(Spell);
    if (bLearned)
    {
        PushSkillsToPool();
        BroadcastInventoryChanged(EInventoryChangeType::Added);
    }
    return bLearned;
}

bool UInventoryComponent::UnlearnSpell(USpellData *Spell)
{
    const bool bUnlearned = Spells.UnlearnSpell(Spell);
    if (bUnlearned)
    {
        PushSkillsToPool();
        BroadcastInventoryChanged(EInventoryChangeType::Removed);
    }
    return bUnlearned;
}

bool UInventoryComponent::HasSpell(USpellData *Spell) const
{
    return Spells.HasSpell(Spell);
}

TArray<USpellData *> UInventoryComponent::GetSpellsByElement(ESpellElement Element) const
{
    return Spells.GetSpellsByElement(Element);
}

bool UInventoryComponent::LearnAbility(UAbilityData *Ability)
{
    const bool bLearned = Abilities.LearnAbility(Ability);
    if (bLearned)
    {
        PushSkillsToPool();
        BroadcastInventoryChanged(EInventoryChangeType::Added);
    }
    return bLearned;
}

bool UInventoryComponent::UnlearnAbility(UAbilityData *Ability)
{
    const bool bUnlearned = Abilities.UnlearnAbility(Ability);
    if (bUnlearned)
    {
        PushSkillsToPool();
        BroadcastInventoryChanged(EInventoryChangeType::Removed);
    }
    return bUnlearned;
}

// Q-316

void UInventoryComponent::PullSkillsFromPool()
{
    const UPoolSubsystem *Pool = SharedPool.Get();
    const FPoolSkills *Skills = Pool && bSkillsInStore ? Pool->FindSkills(SharedGearKey) : nullptr;
    if (!Skills)
    {
        return;
    }
    Spells.LearnedSpells = Skills->Spells;
    Abilities.LearnedAbilities = Skills->Abilities;
}

void UInventoryComponent::PushSkillsToPool()
{
    UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool || !bSkillsInStore)
    {
        return;
    }
    TGuardValue<bool> Pushing(bPushingSkills, true);
    Pool->SetSkills(SharedGearKey, Spells.LearnedSpells, Abilities.LearnedAbilities);
}

void UInventoryComponent::HandlePoolSkillsChanged(FName CharacterKey)
{
    if (CharacterKey != SharedGearKey || !bSkillsInStore || bPushingSkills)
    {
        return;
    }
    PullSkillsFromPool();
    UE_LOG(LogTemp, Log, TEXT("[Inventory] %s's skills reloaded from the store: %d spell(s), %d ability(ies)"),
           *GetNameSafe(GetOwner()), Spells.LearnedSpells.Num(), Abilities.LearnedAbilities.Num());
    BroadcastInventoryChanged(EInventoryChangeType::Loaded);
}

bool UInventoryComponent::HasAbility(UAbilityData *Ability) const
{
    return Abilities.HasAbility(Ability);
}

TArray<UAbilityData *> UInventoryComponent::GetAbilitiesForWeaponType(EWeaponType WeaponType) const
{
    return Abilities.GetAbilitiesForWeaponType(WeaponType);
}

EItemTier UInventoryComponent::ResolveSpellTier(const AActor *Caster, const USpellData *Spell)
{
    if (!Spell)
    {
        return EItemTier::F_Tier;
    }
    if (Caster)
    {
        if (const UInventoryComponent *Inv = Caster->FindComponentByClass<UInventoryComponent>())
        {
            EItemTier InstanceTier;
            if (Inv->Spells.TryGetSpellTier(Spell, InstanceTier))
            {
                return InstanceTier;
            }
        }
    }
    return Spell->Tier;
}

EItemTier UInventoryComponent::ResolveAbilityTier(const AActor *Caster, const USkillDataBase *Skill)
{
    if (!Skill)
    {
        return EItemTier::F_Tier;
    }
    if (Caster)
    {
        if (const UInventoryComponent *Inv = Caster->FindComponentByClass<UInventoryComponent>())
        {
            EItemTier InstanceTier;
            if (Inv->Abilities.TryGetAbilityTier(Cast<UAbilityData>(Skill), InstanceTier))
            {
                return InstanceTier;
            }
        }
    }
    return Skill->Tier;
}

namespace
{
    template <class TEntry>
    const UEquipmentDataBase *GearEntryAsset(const TEntry &Entry)
    {
        if constexpr (std::is_same_v<TEntry, FWeaponInventoryEntry>)
        {
            return Entry.Weapon;
        }
        else
        {
            return Entry.Ring;
        }
    }
}

template <class TEntry>
bool UInventoryComponent::AddGearEntry(TArray<TEntry> &Gear, TEntry Entry, const UEquipmentDataBase &Asset, bool bPickupRoll)
{
    Entry.PersistentID = FGuid::NewGuid();
    if (Asset.bRandomGenerateOnPickup && bPickupRoll)
    {
        // Q-335
        // OBSOLETE (B-335, D-127; delete in the D-124 sweep): the stat / resistance roll.
        ApplyPickupRoll(&Asset, Entry.StatBonus, Entry.ResistanceBonus, Entry.StatMaxPool, Entry.ResistanceMaxPool);
        Entry.Quality = EconomyYield::RollQuality(ResolveInventoryOwnerLuck(this));
    }
    // D-223
    constexpr bool bDuplicateRule = std::is_same_v<TEntry, FWeaponInventoryEntry>;
    const TEntry *Owned = bDuplicateRule ? Gear.FindByPredicate([&Asset](const TEntry &Other) { return GearEntryAsset(Other) == &Asset; }) : nullptr;
    const FGuid OwnedID = Owned ? Owned->PersistentID : FGuid();
    Gear.Add(Entry);
    PushGearToPool(Entry.PersistentID);
    BroadcastInventoryChanged(EInventoryChangeType::Added);
    if (OwnedID.IsValid() && !bSuppressDuplicateNotice)
    {
        // D-115; S-73: no prompt since D-293.7, the copy stays beside the first
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: received a second %s - it stays in the inventory; in a run, Convert to Essence takes it (D-293.7)"),
               *GetNameSafe(GetOwner()), *Asset.GetName());
        OnDuplicateGearReceived.Broadcast(Entry.PersistentID, OwnedID);
    }
    return true;
}

template <class TEntry>
bool UInventoryComponent::RemoveGearAt(TArray<TEntry> &Gear, int32 Index)
{
    if (!Gear.IsValidIndex(Index))
    {
        return false;
    }
    const FGuid RemovedID = Gear[Index].PersistentID;
    Gear.RemoveAt(Index);
    PushGearToPool(RemovedID);
    BroadcastInventoryChanged(EInventoryChangeType::Removed);
    return true;
}

bool UInventoryComponent::AddWeapon(UWeaponData *Weapon)
{
    if (!Weapon || !CanAddWeapon(Weapon))
    {
        return false;
    }
    return AddGearEntry(Weapons, FWeaponInventoryEntry::CreateFromWeapon(Weapon), *Weapon);
}

bool UInventoryComponent::RemoveWeapon(int32 WeaponIndex)
{
    return RemoveGearAt(Weapons, WeaponIndex);
}

bool UInventoryComponent::RemoveWeaponByPersistentID(FGuid PersistentID)
{
    const int32 Index = WoRGearFind::IndexOf(Weapons, PersistentID);
    return Index != INDEX_NONE && RemoveWeapon(Index);
}

FWeaponInventoryEntry *UInventoryComponent::FindOwnedWeapon(const FGuid &PersistentID)
{
    return WoRGearFind::Find(Weapons, PersistentID);
}

const FWeaponInventoryEntry *UInventoryComponent::FindOwnedWeapon(const FGuid &PersistentID) const
{
    return const_cast<UInventoryComponent *>(this)->FindOwnedWeapon(PersistentID);
}

FRingInventoryEntry *UInventoryComponent::FindOwnedRing(const FGuid &PersistentID)
{
    return WoRGearFind::Find(Rings, PersistentID);
}

const FRingInventoryEntry *UInventoryComponent::FindOwnedRing(const FGuid &PersistentID) const
{
    return const_cast<UInventoryComponent *>(this)->FindOwnedRing(PersistentID);
}

FWeaponInventoryEntry UInventoryComponent::GetWeaponAt(int32 Index) const
{
    if (Weapons.IsValidIndex(Index))
    {
        return Weapons[Index];
    }
    return FWeaponInventoryEntry();
}

int32 UInventoryComponent::GetWeaponSlotCostTotal() const
{
    int32 Total = 0;
    for (const FWeaponInventoryEntry &Entry : Weapons)
    {
        Total += Entry.GetSlotCost();
    }
    return Total;
}

int32 UInventoryComponent::GetRemainingWeaponCapacity() const
{
    return InventoryConstants::CARRY_IS_CAPPED ? InventoryConstants::MAX_WEAPON_INVENTORY_SLOTS - GetWeaponSlotCostTotal()
                                               : InventoryConstants::UNLIMITED_CARRY_ROOM;  // D-250
}

bool UInventoryComponent::CanAddWeapon(UWeaponData *Weapon) const
{
    if (!Weapon)
    {
        return false;
    }

    if (bPassingGearThrough)
    {
        return true;
    }

    int32 Cost = InventoryConstants::WEAPON_BASE_SLOT_COST;
    return GetRemainingWeaponCapacity() >= Cost;
}

bool UInventoryComponent::RemoveCrystalFromWeapon(int32 WeaponIndex)
{
    return RemoveCrystalFromGear(Weapons, WeaponIndex, false);
}

bool UInventoryComponent::RemoveStoneFromWeapon(int32 WeaponIndex)
{
    return RemoveCrystalFromGear(Weapons, WeaponIndex, true);
}

bool UInventoryComponent::AddDroppedGear(UEquipmentDataBase *Piece, EItemTier Tier)
{
    if (UWeaponData *Weapon = Cast<UWeaponData>(Piece); Weapon && CanAddWeapon(Weapon))
    {
        FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(Weapon);
        Entry.Tier = Tier;
        return AddGearEntry(Weapons, Entry, *Weapon, /*bPickupRoll=*/false);
    }
    if (URingData *Ring = Cast<URingData>(Piece); Ring && CanAddRing(Ring))
    {
        FRingInventoryEntry Entry = FRingInventoryEntry::CreateFromRing(Ring);
        Entry.Tier = Tier;
        return AddGearEntry(Rings, Entry, *Ring, /*bPickupRoll=*/false);
    }
    return false;
}

bool UInventoryComponent::AddRing(URingData *Ring)
{
    if (!Ring || !CanAddRing(Ring))
    {
        return false;
    }
    return AddGearEntry(Rings, FRingInventoryEntry::CreateFromRing(Ring), *Ring);
}

bool UInventoryComponent::RemoveRing(int32 RingIndex)
{
    return RemoveGearAt(Rings, RingIndex);
}

bool UInventoryComponent::RemoveRingByPersistentID(FGuid PersistentID)
{
    const int32 Index = WoRGearFind::IndexOf(Rings, PersistentID);
    return Index != INDEX_NONE && RemoveRing(Index);
}

TArray<int32> UInventoryComponent::GetLoadoutsUsing(const FGuid &PersistentID) const
{
    TArray<int32> Result;
    for (int32 Index = 0; Index < SavedLoadouts.Num(); ++Index)
    {
        FCombatLoadout Copy = SavedLoadouts[Index];
        if (StripFromLoadout(Copy, PersistentID, LoadoutClassOf(GetOwner())))
        {
            Result.Add(Index);
        }
    }
    return Result;
}

int32 UInventoryComponent::RemoveFromSavedLoadouts(const FGuid &PersistentID)
{
    int32 Changed = 0;
    for (FCombatLoadout &Loadout : SavedLoadouts)
    {
        Changed += StripFromLoadout(Loadout, PersistentID, LoadoutClassOf(GetOwner())) ? 1 : 0;
    }
    if (Changed > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: took instance %s out of %d saved loadout(s)"),
               *GetNameSafe(GetOwner()), *PersistentID.ToString(), Changed);
    }
    // D-116
    Changed += RefillActivePrimary(PersistentID) ? 1 : 0;
    return Changed;
}

namespace InventoryStrip
{
    bool StripSlots(FCombatLoadout &Loadout, const FGuid &PersistentID)
    {
        bool bRemoved = false;
        for (int32 Index = Loadout.Slots.Num() - 1; Index >= 0; --Index)
        {
            FLoadoutSlot &Slot = Loadout.Slots[Index];
            if (Slot.OffHandID == PersistentID)
            {
                Slot.OffHandID.Invalidate();
                Slot.OffHand = FGearInstance();
                bRemoved = true;
            }
            if (Slot.GearID != PersistentID)
            {
                continue;
            }
            const int32 Place = Slot.Place;
            Loadout.Slots.RemoveAt(Index);
            bRemoved = true;
            if (Place < WornGearLayout::FIRST_ADAPTER_INDEX)
            {
                continue;
            }
            for (FLoadoutSlot &Later : Loadout.Slots)
            {
                Later.Place -= Later.Place > Place ? 1 : 0;
            }
        }
        return bRemoved;
    }

    bool StripOldFields(FCombatLoadout &Loadout, const FGuid &PersistentID);
}

bool UInventoryComponent::StripFromLoadout(FCombatLoadout &Loadout, const FGuid &PersistentID, ECharacterClass Class)
{
    if (!PersistentID.IsValid())
    {
        return false;
    }
    bool bRemoved = false;
    Loadout.EditSlots(Class, [&PersistentID, &bRemoved](FCombatLoadout &Edited)
    {
        bRemoved = InventoryStrip::StripOldFields(Edited, PersistentID);
        bRemoved |= InventoryStrip::StripSlots(Edited, PersistentID);
    });
    return bRemoved;
}

bool InventoryStrip::StripOldFields(FCombatLoadout &Loadout, const FGuid &PersistentID)
{
    bool bRemoved = false;
    // D-209
    for (FWeaponLoadoutEntry *Set : {&Loadout.PrimaryWeapon, &Loadout.SecondaryWeapon})
    {
        if (Set->OffHandEntry.PersistentID == PersistentID)
        {
            Set->OffHandEntry = FWeaponInventoryEntry();
            bRemoved = true;
        }
    }
    if (Loadout.PrimaryWeapon.WeaponEntry.PersistentID == PersistentID)
    {
        Loadout.PrimaryWeapon.Clear();
        if (Loadout.PrimarySlotType == EPrimarySlotType::Weapon)
        {
            Loadout.PrimarySlotType = EPrimarySlotType::None;
        }
        bRemoved = true;
    }
    if (Loadout.PrimaryRing.RingEntry.PersistentID == PersistentID)
    {
        Loadout.PrimaryRing.Clear();
        if (Loadout.PrimarySlotType == EPrimarySlotType::Ring)
        {
            Loadout.PrimarySlotType = EPrimarySlotType::None;
        }
        bRemoved = true;
    }
    if (Loadout.SecondaryWeapon.WeaponEntry.PersistentID == PersistentID)
    {
        Loadout.SecondaryWeapon.Clear();
        Loadout.SecondarySlotType = ESecondarySlotType::None;
        bRemoved = true;
    }
    for (int32 RingIndex = Loadout.RingLoadout.Num() - 1; RingIndex >= 0; --RingIndex)
    {
        if (Loadout.RingLoadout[RingIndex].RingEntry.PersistentID != PersistentID)
        {
            continue;
        }
        Loadout.RingLoadout.RemoveAt(RingIndex);
        if (RingIndex < Loadout.ActiveRingIndex)
        {
            --Loadout.ActiveRingIndex;
        }
        bRemoved = true;
    }
    Loadout.ActiveRingIndex = FMath::Clamp(Loadout.ActiveRingIndex, 0, FMath::Max(0, Loadout.RingLoadout.Num() - 1));
    return bRemoved;
}

bool UInventoryComponent::LoadoutHasPrimary(const FCombatLoadout &Loadout)
{
    const bool bWeaponType = Loadout.PrimarySlotType == EPrimarySlotType::Weapon || Loadout.PrimarySlotType == EPrimarySlotType::None;
    return (bWeaponType && Loadout.PrimaryWeapon.IsValid()) ||
           (Loadout.PrimarySlotType == EPrimarySlotType::Ring && Loadout.PrimaryRing.IsValid()) ||
           (Loadout.PrimarySlotType == EPrimarySlotType::Evolution && Loadout.PrimaryEvolution.Item);
}

bool UInventoryComponent::IsPrimaryInAnyLoadout(FGuid PersistentID) const
{
    return PersistentID.IsValid() &&
           SavedLoadouts.ContainsByPredicate([&PersistentID](const FCombatLoadout &Loadout)
           {
               const bool bWeaponType = Loadout.PrimarySlotType == EPrimarySlotType::Weapon || Loadout.PrimarySlotType == EPrimarySlotType::None;
               return (bWeaponType && Loadout.PrimaryWeapon.WeaponEntry.PersistentID == PersistentID) ||
                      (Loadout.PrimarySlotType == EPrimarySlotType::Ring && Loadout.PrimaryRing.RingEntry.PersistentID == PersistentID) ||
                      (Loadout.PrimarySlotType == EPrimarySlotType::Evolution && Loadout.PrimaryEvolutionInstance == PersistentID);
           });
}

bool UInventoryComponent::LoadoutHasGear(const FCombatLoadout &Loadout)
{
    const bool bPrimary = LoadoutHasPrimary(Loadout);
    const bool bSecondary = Loadout.SecondarySlotType == ESecondarySlotType::Weapon && Loadout.SecondaryWeapon.IsValid();
    const bool bRings = Loadout.RingLoadout.IsValidIndex(Loadout.ActiveRingIndex) && Loadout.RingLoadout[Loadout.ActiveRingIndex].IsValid();
    return bPrimary || bSecondary || bRings;
}

// Q-085

namespace InventoryGearSync
{
    const UObject *GetGearAsset(const FWeaponInventoryEntry &Entry) { return Entry.Weapon; }
    const UObject *GetGearAsset(const FRingInventoryEntry &Entry) { return Entry.Ring; }

    template <typename TArrayType>
    auto FindOwned(TArrayType &Owned, const FGuid &ID)
    {
        return ID.IsValid() ? WoRGearFind::Find(Owned, ID) : nullptr;
    }

    template <typename TLoadout, typename FWeaponFunc, typename FRingFunc>
    void ForEachGearSlot(TLoadout &Loadout, FWeaponFunc &&WeaponFunc, FRingFunc &&RingFunc)
    {
        WeaponFunc(Loadout.PrimaryWeapon.WeaponEntry);
        WeaponFunc(Loadout.SecondaryWeapon.WeaponEntry);
        // D-209
        WeaponFunc(Loadout.PrimaryWeapon.OffHandEntry);
        WeaponFunc(Loadout.SecondaryWeapon.OffHandEntry);
        RingFunc(Loadout.PrimaryRing.RingEntry);
        for (auto &Ring : Loadout.RingLoadout)
        {
            RingFunc(Ring.RingEntry);
        }
    }

    template <typename FWeaponFunc, typename FRingFunc>
    void EditGearSlots(FCombatLoadout &Loadout, ECharacterClass Class, FWeaponFunc &&WeaponFunc, FRingFunc &&RingFunc)
    {
        Loadout.EditGearEntries(Class, [&WeaponFunc, &RingFunc](int32, FWeaponLoadoutEntry *Weapon, FRingLoadoutEntry *Ring)
        {
            if (Weapon)
            {
                WeaponFunc(Weapon->WeaponEntry);
                WeaponFunc(Weapon->OffHandEntry);
                return;
            }
            RingFunc(Ring->RingEntry);
        });
    }

    template <typename TEntry>
    void CopyOwned(TEntry &Slot, const TEntry &Owned)
    {
        TArray<USpellData *> Picks = MoveTemp(Slot.AssignedSpells);
        // D-145
        const bool bSameSpellSource = Slot.AttachedItem.Kind == Owned.AttachedItem.Kind &&
                                      (!Slot.AttachedItem.IsCrystal() || Slot.AttachedItem.Crystal.Id == Owned.AttachedItem.Crystal.Id) &&
                                      (!Slot.AttachedItem.IsEvolution() || Slot.AttachedItem.Evolution.Item == Owned.AttachedItem.Evolution.Item);
        const bool bKeepSpellPicks = Slot.bSpellSlotsActive && bSameSpellSource;
        TArray<USpellData *> SpellPicks = MoveTemp(Slot.SpellPicks);
        if constexpr (std::is_same_v<TEntry, FWeaponInventoryEntry>)
        {
            // D-145
            if (Slot.bSkillSlotsActive)
            {
                TArray<UAbilityData *> SkillPicks = MoveTemp(Slot.SkillPicks);
                Slot = Owned;
                Slot.AssignedSpells = MoveTemp(Picks);
                Slot.SkillPicks = MoveTemp(SkillPicks);
                Slot.bSkillSlotsActive = true;
                if (bKeepSpellPicks)
                {
                    Slot.SpellPicks = MoveTemp(SpellPicks);
                    Slot.bSpellSlotsActive = true;
                }
                return;
            }
        }
        Slot = Owned;
        Slot.AssignedSpells = MoveTemp(Picks);
        if (bKeepSpellPicks)
        {
            Slot.SpellPicks = MoveTemp(SpellPicks);
            Slot.bSpellSlotsActive = true;
        }
    }

    void CopyOwnedEvolution(FEvolutionAttachment &Slot, const FEvolutionInventoryEntry &Owned)
    {
        Slot.Tier = Owned.Tier;
        Slot.CurrentDurability = Owned.CurrentDurability;
        Slot.GeneratedStatBonus = Owned.GeneratedStatBonus;
        Slot.GeneratedResistance = Owned.GeneratedResistance;
        Slot.StatPool = Owned.StatPool;
        Slot.StatMaxPool = Owned.StatMaxPool;
        Slot.ResistancePool = Owned.ResistancePool;
        Slot.ResistanceMaxPool = Owned.ResistanceMaxPool;
    }

    template <typename TEntry>
    bool LinkSlot(TEntry &Slot, const TArray<TEntry> &Owned, TSet<FGuid> &UsedHere)
    {
        if (!GetGearAsset(Slot) || FindOwned(Owned, Slot.PersistentID))
        {
            return false;
        }
        const TEntry *Match = Owned.FindByPredicate([&Slot, &UsedHere](const TEntry &Entry)
        {
            return Entry.PersistentID.IsValid() && GetGearAsset(Entry) == GetGearAsset(Slot) &&
                   !UsedHere.Contains(Entry.PersistentID);
        });
        if (!Match)
        {
            return false;
        }
        UsedHere.Add(Match->PersistentID);
        CopyOwned(Slot, *Match);
        return true;
    }

    template <typename TEntry, typename TArrayType>
    FString DescribeSlot(const TCHAR *Label, const TEntry &Slot, const TArrayType &Owned)
    {
        if (!GetGearAsset(Slot))
        {
            return FString();
        }
        const auto *Match = FindOwned(Owned, Slot.PersistentID);
        if (!Match)
        {
            return FString::Printf(TEXT("\n    %s %s: not linked (own copy)"), Label, *GetNameSafe(GetGearAsset(Slot)));
        }
        const int32 SlotDurability = Slot.AttachedItem.GetCurrentDurability();
        const int32 OwnedDurability = Match->AttachedItem.GetCurrentDurability();
        const bool bInSync = Match->Tier == Slot.Tier && Match->AttachedItem.Kind == Slot.AttachedItem.Kind &&
                             OwnedDurability == SlotDurability && Match->StoneSocket == Slot.StoneSocket;
        return FString::Printf(TEXT("\n    %s %s (stone socket %s) -> owned %s: %s"), Label, *GetNameSafe(GetGearAsset(Slot)),
                               Slot.StoneSocket.IsEmpty() ? TEXT("empty") : *ItemIdentity::GetDisplayName(Slot.StoneSocket.Crystal.Id),
                               *Slot.PersistentID.ToString(EGuidFormats::Short),
                               bInSync ? TEXT("in sync")
                                       : *FString::Printf(TEXT("DIFFERS (tier %d / owned %d, durability %d / owned %d)"),
                                                          static_cast<int32>(Slot.Tier), static_cast<int32>(Match->Tier),
                                                          SlotDurability, OwnedDurability));
    }
}

int32 UInventoryComponent::LinkLoadoutsToOwned()
{
    using namespace InventoryGearSync;
    UEvolutionInventoryComponent *EvoInv = GetOwner() ? GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
    int32 Linked = 0;
    for (FCombatLoadout &Loadout : SavedLoadouts)
    {
        TSet<FGuid> UsedHere;
        ForEachGearSlot(Loadout,
                        [this, &UsedHere](const FWeaponInventoryEntry &Slot) { if (FindOwned(Weapons, Slot.PersistentID)) { UsedHere.Add(Slot.PersistentID); } },
                        [this, &UsedHere](const FRingInventoryEntry &Slot) { if (FindOwned(Rings, Slot.PersistentID)) { UsedHere.Add(Slot.PersistentID); } });
        EditGearSlots(Loadout, LoadoutClassOf(GetOwner()),
                        [this, &UsedHere, &Linked](FWeaponInventoryEntry &Slot) { Linked += LinkSlot(Slot, Weapons, UsedHere) ? 1 : 0; },
                        [this, &UsedHere, &Linked](FRingInventoryEntry &Slot) { Linked += LinkSlot(Slot, Rings, UsedHere) ? 1 : 0; });

        const bool bEvolutionSlot = Loadout.PrimarySlotType == EPrimarySlotType::Evolution && Loadout.PrimaryEvolution.Item;
        if (!EvoInv || !bEvolutionSlot || FindOwnedEvolution(GetOwner(), Loadout.PrimaryEvolutionInstance))
        {
            continue;
        }
        const FEvolutionInventoryEntry *Match = EvoInv->Entries.FindByPredicate([this, &Loadout](const FEvolutionInventoryEntry &Entry)
        {
            return Entry.Item == Loadout.PrimaryEvolution.Item && !IsEvolutionSlottedAnywhere(*this, Entry.InstanceID);
        });
        if (Match)
        {
            Loadout.PrimaryEvolutionInstance = Match->InstanceID;
            CopyOwnedEvolution(Loadout.PrimaryEvolution, *Match);
            ++Linked;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("[Inventory] %s: loadout '%s' evolution %s matches no free owned evolution - kept as its own copy"),
                   *GetNameSafe(GetOwner()), *Loadout.LoadoutName, *GetNameSafe(Loadout.PrimaryEvolution.Item));
        }
    }
    if (Linked > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: linked %d loadout slot(s) to owned gear"), *GetNameSafe(GetOwner()), Linked);
    }
    return Linked;
}

int32 UInventoryComponent::RefreshLoadoutsFromOwned(const FGuid &GearID)
{
    using namespace InventoryGearSync;
    PushGearToPool(GearID);
    const FWeaponInventoryEntry *OwnedWeapon = FindOwned(Weapons, GearID);
    const FRingInventoryEntry *OwnedRing = FindOwned(Rings, GearID);
    if (!OwnedWeapon && !OwnedRing)
    {
        return RemoveFromSavedLoadouts(GearID);
    }
    int32 Changed = 0;
    for (FCombatLoadout &Loadout : SavedLoadouts)
    {
        EditGearSlots(Loadout, LoadoutClassOf(GetOwner()),
                        [&GearID, OwnedWeapon, &Changed](FWeaponInventoryEntry &Slot)
                        {
                            if (OwnedWeapon && Slot.PersistentID == GearID)
                            {
                                CopyOwned(Slot, *OwnedWeapon);
                                ++Changed;
                            }
                        },
                        [&GearID, OwnedRing, &Changed](FRingInventoryEntry &Slot)
                        {
                            if (OwnedRing && Slot.PersistentID == GearID)
                            {
                                CopyOwned(Slot, *OwnedRing);
                                ++Changed;
                            }
                        });
    }
    return Changed;
}

void UInventoryComponent::HandleGearSocketChanged(const FGuid &GearID)
{
    RefreshLoadoutsFromOwned(GearID);
    const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    if (UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr)
    {
        if (const FWeaponInventoryEntry *Weapon = FindOwnedWeapon(GearID))
        {
            PartySession->RefreshCarriedSocket(GearID, Weapon->AttachedItem, Weapon->StoneSocket);
        }
        else if (const FRingInventoryEntry *Ring = FindOwnedRing(GearID))
        {
            PartySession->RefreshCarriedSocket(GearID, Ring->AttachedItem, Ring->StoneSocket);
        }
    }
    OnGearSocketChanged.Broadcast(GearID);
}

int32 UInventoryComponent::RefreshEvolutionInLoadouts(const FGuid &EvoInstanceID)
{
    if (!EvoInstanceID.IsValid())
    {
        return 0;
    }
    const FEvolutionInventoryEntry *Owned = FindOwnedEvolution(GetOwner(), EvoInstanceID);
    PushGearToPool(EvoInstanceID);
    int32 Changed = 0;
    for (FCombatLoadout &Loadout : SavedLoadouts)
    {
        if (Loadout.PrimaryEvolutionInstance != EvoInstanceID)
        {
            continue;
        }
        if (Owned)
        {
            InventoryGearSync::CopyOwnedEvolution(Loadout.PrimaryEvolution, *Owned);
        }
        else
        {
            Loadout.PrimaryEvolution = FEvolutionAttachment();
            Loadout.PrimaryEvolutionInstance = FGuid();
        }
        ++Changed;
    }
    if (!Owned && Changed > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: evolution %s no longer owned, taken out of %d loadout(s)"),
               *GetNameSafe(GetOwner()), *EvoInstanceID.ToString(), Changed);
    }
    return Changed;
}

int32 UInventoryComponent::DetachEvolutionFromOwnedGear(const FGuid &EvoInstanceID)
{
    if (!EvoInstanceID.IsValid())
    {
        return 0;
    }
    TArray<FGuid> Detached;
    const auto DetachFrom = [&EvoInstanceID, &Detached](auto &Gear)
    {
        for (auto &Entry : Gear)
        {
            if (Entry.AttachedItem.IsEvolution() && Entry.AttachedItem.Evolution.InstanceID == EvoInstanceID)
            {
                Entry.RemoveCrystal();
                Detached.Add(Entry.PersistentID);
            }
        }
    };
    DetachFrom(Weapons);
    DetachFrom(Rings);
    for (const FGuid &GearID : Detached)
    {
        HandleGearSocketChanged(GearID);
    }
    if (Detached.Num() > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: evolution %s no longer owned, taken off %d weapon(s) / ring(s)"),
               *GetNameSafe(GetOwner()), *EvoInstanceID.ToString(), Detached.Num());
    }
    return Detached.Num();
}

int32 UInventoryComponent::WriteLoadoutToOwned(int32 LoadoutIndex)
{
    using namespace InventoryGearSync;
    if (!SavedLoadouts.IsValidIndex(LoadoutIndex))
    {
        return 0;
    }
    const FCombatLoadout &Loadout = SavedLoadouts[LoadoutIndex];
    TArray<FGuid> Written;
    ForEachGearSlot(Loadout,
                    [this, &Written](const FWeaponInventoryEntry &Slot)
                    {
                        if (FWeaponInventoryEntry *Owned = FindOwned(Weapons, Slot.PersistentID))
                        {
                            Owned->AttachedItem = Slot.AttachedItem;
                            Owned->StoneSocket = Slot.StoneSocket;
                            // D-224
                            Written.Add(Slot.PersistentID);
                        }
                    },
                    [this, &Written](const FRingInventoryEntry &Slot)
                    {
                        if (FRingInventoryEntry *Owned = FindOwned(Rings, Slot.PersistentID))
                        {
                            Owned->AttachedItem = Slot.AttachedItem;
                            Owned->StoneSocket = Slot.StoneSocket;
                            Written.Add(Slot.PersistentID);
                        }
                    });
    int32 WrittenCount = Written.Num();
    if (Loadout.PrimarySlotType == EPrimarySlotType::Evolution)
    {
        if (FEvolutionInventoryEntry *Owned = FindOwnedEvolution(GetOwner(), Loadout.PrimaryEvolutionInstance))
        {
            Owned->CurrentDurability = Loadout.PrimaryEvolution.CurrentDurability;
            PushGearToPool(Loadout.PrimaryEvolutionInstance);
            ++WrittenCount;
        }
    }
    for (const FGuid &GearID : Written)
    {
        RefreshLoadoutsFromOwned(GearID);
    }
    UE_LOG(LogTemp, Verbose, TEXT("[Inventory] %s: loadout %d wrote %d owned entr(ies)"), *GetNameSafe(GetOwner()),
           LoadoutIndex, WrittenCount);
    return WrittenCount;
}

FString UInventoryComponent::GetOwnedGearSyncString() const
{
    using namespace InventoryGearSync;
    FString Out = FString::Printf(TEXT("Owned gear sync (%s): %d loadout(s), active %d"), *GetNameSafe(GetOwner()),
                                  SavedLoadouts.Num(), ActiveLoadoutIndex);
    for (int32 Index = 0; Index < SavedLoadouts.Num(); ++Index)
    {
        const FCombatLoadout &Loadout = SavedLoadouts[Index];
        Out += FString::Printf(TEXT("\n  [%d] %s"), Index, *Loadout.LoadoutName);
        Out += DescribeSlot(TEXT("Primary weapon"), Loadout.PrimaryWeapon.WeaponEntry, Weapons);
        Out += DescribeSlot(TEXT("Secondary weapon"), Loadout.SecondaryWeapon.WeaponEntry, Weapons);
        Out += DescribeSlot(TEXT("Primary adapter"), Loadout.PrimaryRing.RingEntry, Rings);
        for (const FRingLoadoutEntry &Ring : Loadout.RingLoadout)
        {
            Out += DescribeSlot(TEXT("Adapter"), Ring.RingEntry, Rings);
        }
        if (Loadout.PrimarySlotType == EPrimarySlotType::Evolution && Loadout.PrimaryEvolution.Item)
        {
            const FEvolutionInventoryEntry *Owned =
                FindOwnedEvolution(GetOwner(), Loadout.PrimaryEvolutionInstance);
            Out += Owned ? FString::Printf(TEXT("\n    Evolution %s -> owned %s: %s"), *GetNameSafe(Loadout.PrimaryEvolution.Item),
                                           *Loadout.PrimaryEvolutionInstance.ToString(EGuidFormats::Short),
                                           Owned->Tier == Loadout.PrimaryEvolution.Tier &&
                                                   Owned->CurrentDurability == Loadout.PrimaryEvolution.CurrentDurability
                                               ? TEXT("in sync")
                                               : TEXT("DIFFERS (written back at the fight's end)"))
                         : FString::Printf(TEXT("\n    Evolution %s: not linked (own copy)"), *GetNameSafe(Loadout.PrimaryEvolution.Item));
        }
    }
    return Out;
}

// D-020, Q-091

#define LOCTEXT_NAMESPACE "InventorySharedGear"

namespace InventoryGearSync
{
    template <typename TEntry>
    void MirrorShared(TArray<TEntry> &Owned, const TEntry &Shared)
    {
        if (TEntry *Mine = FindOwned(Owned, Shared.PersistentID))
        {
            *Mine = Shared;
        }
        else
        {
            Owned.Add(Shared);
        }
    }

    FText GetGearDisplayName(const UObject *Asset)
    {
        if (const UEquipmentDataBase *Equipment = Cast<UEquipmentDataBase>(Asset))
        {
            return FText::FromString(Equipment->Name);
        }
        if (const UEvolutionItemData *Evolution = Cast<UEvolutionItemData>(Asset))
        {
            return FText::FromString(Evolution->ItemName);
        }
        return FText::FromString(GetNameSafe(Asset));
    }
}

namespace InventoryGearSync
{
    const TCHAR *const RUN_PRESET_NAME = TEXT("Run gear");

    // Q-076
    FCombatLoadout MakeRunPreset(const FPartyMember &Member, ECharacterClass Class, const FCombatLoadout *Authored,
                                 const TArray<FWeaponInventoryEntry> &Weapons, const TArray<FRingInventoryEntry> &Rings)
    {
        FCombatLoadout Preset;
        Preset.InitializeForClass(Class);
        if (Authored)
        {
            Preset.InnateSpells = Authored->InnateSpells;
            Preset.BDSpellPools = Authored->BDSpellPools;
            if (Authored->ItemSlots.Num() > 0)
            {
                Preset.ItemSlots = Authored->ItemSlots;
            }
            Preset.bAutoEquipItemsOnCombatStart = Authored->bAutoEquipItemsOnCombatStart;
            Preset.bShowPrimary = Authored->bShowPrimary;
        }
        Preset.LoadoutName = RUN_PRESET_NAME;
        const FWeaponInventoryEntry *Weapon = FindOwned(Weapons, Member.RunWeapon);
        const FRingInventoryEntry *Ring = FindOwned(Rings, Member.RunRing);
        Preset.EditSlots(Class, [Class, Weapon, Ring](FCombatLoadout &Edited)
        {
            using namespace WornGearLayout;
            if (Weapon)
            {
                Edited.PrimarySlotType = EPrimarySlotType::Weapon;
                FWeaponLoadoutEntry Entry;
                Entry.WeaponEntry = *Weapon;
                Edited.PutSlotAt(PRIMARY_INDEX, FLoadoutSlot::FromWeaponLoadoutEntry(Entry));
            }
            if (!Ring || (Class != ECharacterClass::Resonator && Weapon))
            {
                return;
            }
            FRingLoadoutEntry Entry;
            Entry.RingEntry = *Ring;
            if (Class == ECharacterClass::Resonator)
            {
                Edited.PutSlotAt(FIRST_ADAPTER_INDEX, FLoadoutSlot::FromRingLoadoutEntry(Entry));
                Edited.ActiveRingIndex = 0;
                return;
            }
            Edited.PrimarySlotType = EPrimarySlotType::Ring;
            Edited.PutSlotAt(PRIMARY_INDEX, FLoadoutSlot::FromRingLoadoutEntry(Entry));
        });
        return Preset;
    }

    FName GetLocalLeaderKey(const UGameInstance *GI, FName Fallback)
    {
        const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
        const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
        if (Party)
        {
            for (const FPartyMember &Member : Party->Members)
            {
                if (!Member.bRunOnly && Member.CharacterData)
                {
                    return UPoolSubsystem::GetCharacterKey(Member);
                }
            }
        }
        return Fallback;
    }

    const FPartyMember *FindLocalPartyMember(const UGameInstance *GI, const UCharacterDataComponent *Comp)
    {
        const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
        const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
        const int32 Slot = Party && Comp ? PartySession->GetMemberSlotOf(Comp) : INDEX_NONE;
        return Party && Party->Members.IsValidIndex(Slot) ? &Party->Members[Slot] : nullptr;
    }
}

TMap<FName, const UCharacterData *> UInventoryComponent::GetPartyMembersByKey() const
{
    TMap<FName, const UCharacterData *> Members;
    const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    if (const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr)
    {
        for (const FPartyMember &Member : Party->Members)
        {
            if (Member.CharacterData)
            {
                Members.Add(UPoolSubsystem::GetCharacterKey(Member), Member.CharacterData);
            }
        }
    }
    return Members;
}

bool UInventoryComponent::DrawSharedGear()
{
    const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
    const UCharacterDataComponent *CharComp = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    const FName Key = UPoolSubsystem::GetCharacterKey(CharComp);
    const TMap<FName, const UCharacterData *> Party = GetPartyMembersByKey();
    if (!Pool || !Party.Contains(Key))
    {
        return false;
    }
    UEvolutionInventoryComponent *EvoInv = GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>();
    // D-026
    const FPartyMember *RunMember = InventoryGearSync::FindLocalPartyMember(GI, CharComp);
    const bool bRunOnly = RunMember && RunMember->bRunOnly;
    if (!bRunOnly && !Pool->HasBankedGear(Key))
    {
        AdoptPresetOnlyGear(*Pool);
    }
    if (!bRunOnly)
    {
        Pool->BankStartingGear(Key, Weapons, Rings, EvoInv ? EvoInv->Entries : TArray<FEvolutionInventoryEntry>());
    }
    // D-117
    // TODO: B-323's give).
    Pool->AssignUnownedGear(InventoryGearSync::GetLocalLeaderKey(GI, Key));
    // D-223
    const UInventoryData *StartAsset = CharComp->CharacterData ? CharComp->CharacterData->Inventory : nullptr;
    if (!bRunOnly && StartAsset && StartAsset->StartingGear.Pieces.Num() > 0 && !Pool->GetWornGear(Key) && GetOwner()->HasAuthority())
    {
        const ECharacterClass StartClass = CharComp->CharacterData->CharacterClass;
        FWornGear Innate = SavedLoadouts.IsValidIndex(ActiveLoadoutIndex) ? SavedLoadouts[ActiveLoadoutIndex].ToWornGear(StartClass) : FWornGear();
        if (RunMember)
        {
            Innate.WheelPick.FieldSkill = RunMember->FieldSkill;
            Innate.WheelPick.FieldAttackIndex = RunMember->FieldAttackIndex;
            Innate.WheelPick.bPicked = RunMember->bFieldAttackPicked;
        }
        Pool->SeedStartingGear(Key, StartAsset, Innate);
    }
    bDrawsWholeArmoury = bRunOnly;
    // Q-347
    const auto IsMine = [this, Pool, Key](const FGuid &ID)
    { return (bDrawsWholeArmoury ? !Pool->IsInChest(ID) : Pool->GetGearOwner(ID) == Key) && Pool->IsInRunView(ID); };

    const auto Rank = [Pool, Key, &Party](const FGuid &ID)
    {
        const FName Wearer = Pool->GetWearer(ID);
        return Wearer == Key ? 0 : (Wearer.IsNone() || !Party.Contains(Wearer)) ? 1 : 2;
    };
    Weapons = Pool->GetOwnedWeapons().FilterByPredicate([&IsMine](const FWeaponInventoryEntry &E) { return IsMine(E.PersistentID); });
    Weapons.StableSort([&Rank](const FWeaponInventoryEntry &A, const FWeaponInventoryEntry &B) { return Rank(A.PersistentID) < Rank(B.PersistentID); });
    Rings = Pool->GetOwnedRings().FilterByPredicate([&IsMine](const FRingInventoryEntry &E) { return IsMine(E.PersistentID); });
    Rings.StableSort([&Rank](const FRingInventoryEntry &A, const FRingInventoryEntry &B) { return Rank(A.PersistentID) < Rank(B.PersistentID); });
    if (EvoInv)
    {
        EvoInv->Entries = Pool->GetOwnedEvolutions().FilterByPredicate([&IsMine](const FEvolutionInventoryEntry &E) { return IsMine(E.InstanceID); });
        EvoInv->Entries.StableSort([&Rank](const FEvolutionInventoryEntry &A, const FEvolutionInventoryEntry &B) { return Rank(A.InstanceID) < Rank(B.InstanceID); });
    }
    if (bRunOnly)
    {
        const FCombatLoadout *Authored = SavedLoadouts.IsValidIndex(ActiveLoadoutIndex) ? &SavedLoadouts[ActiveLoadoutIndex] : nullptr;
        SavedLoadouts = {InventoryGearSync::MakeRunPreset(*RunMember, CharComp->CharacterData->CharacterClass, Authored, Weapons, Rings)};
        ActiveLoadoutIndex = 0;
    }
    else if (const TArray<FSavedLoadout> *Custom = bKeepsCustomLoadouts ? nullptr : Pool->GetCustomLoadouts(Key))
    {
        // D-111
        for (const FSavedLoadout &Saved : *Custom)
        {
            FCombatLoadout &Added = SavedLoadouts.Add_GetRef(FCombatLoadout::CreateFromSavedLoadout(Saved, this, EvoInv));
            if (HoldsPieceLeftHome(*Pool, Saved))
            {
                Added.HeldHomeLoadout = MakeShared<const FSavedLoadout>(Saved);
            }
        }
    }
    bKeepsCustomLoadouts = !bRunOnly;
    // only a record the run's kit wrote (a recruit on its class kit, a run-only member's Gate kit); never a hub record of the same character
    bWearsRunRecord = bRunOnly && Pool->GetWornGear(Key) && Pool->GetClassDefaultKit(Key);
    UE_LOG(LogTemp, Verbose, TEXT("[Inventory] %s: run-only %d, wears its run kit record %d (S-83c)"), *GetNameSafe(GetOwner()), bRunOnly, bWearsRunRecord);

    LinkLoadoutsToOwned();
    const int32 Stripped = StripUnownedGear();
    SharedPool = Pool;
    SharedGearKey = Key;
    // D-221
    const ECharacterClass Class = CharComp->CharacterData ? CharComp->CharacterData->CharacterClass : ECharacterClass::Generic;
    bWornGearHeld = false;
    bWoreRecord = CharComp->PartyMemberId.IsValid() && SavedLoadouts.IsValidIndex(ActiveLoadoutIndex) &&
                  WearWornGear(SavedLoadouts[ActiveLoadoutIndex]);
    RefillActivePrimary();
    // D-221
    if (!bRunOnly && !Pool->GetWornGear(Key) && SavedLoadouts.IsValidIndex(ActiveLoadoutIndex) && GetOwner()->HasAuthority())
    {
        FWornGear Seed = SavedLoadouts[ActiveLoadoutIndex].ToWornGear(Class);
        if (RunMember)
        {
            Seed.WheelPick.FieldSkill = RunMember->FieldSkill;
            Seed.WheelPick.FieldAttackIndex = RunMember->FieldAttackIndex;
            Seed.WheelPick.bPicked = RunMember->bFieldAttackPicked;
        }
        Pool->SetWornGear(Key, Seed);
        const FWornGear *Seeded = Pool->GetWornGear(Key);
        KnownWornGear = Seeded ? TSharedPtr<const FWornGear>(MakeShared<const FWornGear>(*Seeded)) : nullptr;
    }
    Pool->OnPoolGearChanged.AddUniqueDynamic(this, &UInventoryComponent::HandlePoolGearChanged);
    Pool->OnWornGearChanged.AddUniqueDynamic(this, &UInventoryComponent::HandleWornGearChanged);
    // Q-316, Q-316b, D-152
    bSkillsInStore = true;
    if (!Pool->BankSkills(Key, Spells.LearnedSpells, Abilities.LearnedAbilities))
    {
        PullSkillsFromPool();
    }
    Pool->OnPoolSkillsChanged.AddUniqueDynamic(this, &UInventoryComponent::HandlePoolSkillsChanged);
    // D-097, D-117, D-152, Q-361c
    if (UCrystalInventoryComponent *CrystalInv = GetOwner()->FindComponentByClass<UCrystalInventoryComponent>())
    {
        if (!bRunOnly && !Pool->HasBankedItems(Key))
        {
            Pool->BankStartingItems(Key, CrystalInv->GetHeldStacks());
        }
        const UPartySessionSubsystem *PartySession = GI->GetSubsystem<UPartySessionSubsystem>();
        CrystalInv->BindSharedItems(Pool, PartySession ? PartySession->GetPouchKey(Key) : Key);
    }
    ClaimActiveSharedGear();

    UE_LOG(LogTemp, Log, TEXT("[Inventory] %s draws the shared armoury: %d weapon(s), %d ring(s), %d evolution(s); %d preset slot(s) emptied"),
           *GetNameSafe(GetOwner()), Weapons.Num(), Rings.Num(), EvoInv ? EvoInv->Num() : 0, Stripped);
    BroadcastInventoryChanged(EInventoryChangeType::Loaded);
    return true;
}

namespace
{
    struct FStoreCompareEntry
    {
        FString Label;
        EItemTier Tier = EItemTier::F_Tier;
        EItemQuality Quality = EItemQuality::C_Quality;
        EAttachedItemKind Attached = EAttachedItemKind::None;
    };

    template <class TEntry>
    FStoreCompareEntry StoreCompareEntryOf(const TEntry &Entry, const TCHAR *Kind)
    {
        FStoreCompareEntry Out;
        Out.Label = FString::Printf(TEXT("%s %s"), Kind, *GetNameSafe(InventoryGearSync::GetGearAsset(Entry)));
        Out.Tier = Entry.Tier;
        Out.Quality = Entry.Quality;
        Out.Attached = Entry.AttachedItem.Kind;
        return Out;
    }

    FStoreCompareEntry StoreCompareEntryOf(const FEvolutionInventoryEntry &Entry)
    {
        FStoreCompareEntry Out;
        Out.Label = FString::Printf(TEXT("evolution %s"), *GetNameSafe(Entry.Item));
        Out.Tier = Entry.Tier;
        Out.Quality = Entry.Quality;
        return Out;
    }
}

bool UInventoryComponent::IsMineInStore(const UPoolSubsystem &Pool, const FGuid &GearID) const
{
    // Q-347
    return (bDrawsWholeArmoury ? !Pool.IsInChest(GearID) : Pool.GetGearOwner(GearID) == SharedGearKey) &&
           Pool.IsInRunView(GearID);
}

bool UInventoryComponent::OwnsWeaponAsset(const UWeaponData *Weapon) const
{
    if (!Weapon)
    {
        return false;
    }
    const UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool)
    {
        return Weapons.ContainsByPredicate([Weapon](const FWeaponInventoryEntry &Entry) { return Entry.Weapon == Weapon; });
    }
    return Pool->GetOwnedWeapons().ContainsByPredicate(
        [this, Pool, Weapon](const FWeaponInventoryEntry &Entry) { return Entry.Weapon == Weapon && IsMineInStore(*Pool, Entry.PersistentID); });
}

bool UInventoryComponent::OwnsRingAsset(const URingData *Ring) const
{
    if (!Ring)
    {
        return false;
    }
    const UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool)
    {
        return Rings.ContainsByPredicate([Ring](const FRingInventoryEntry &Entry) { return Entry.Ring == Ring; });
    }
    return Pool->GetOwnedRings().ContainsByPredicate(
        [this, Pool, Ring](const FRingInventoryEntry &Entry) { return Entry.Ring == Ring && IsMineInStore(*Pool, Entry.PersistentID); });
}

FString UInventoryComponent::CompareWithStore() const
{
    const UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool)
    {
        return FString();
    }
    TMap<FGuid, FStoreCompareEntry> Mine;
    for (const FWeaponInventoryEntry &Entry : Weapons)
    {
        Mine.Add(Entry.PersistentID, StoreCompareEntryOf(Entry, TEXT("weapon")));
    }
    for (const FRingInventoryEntry &Entry : Rings)
    {
        Mine.Add(Entry.PersistentID, StoreCompareEntryOf(Entry, TEXT("adapter")));
    }
    if (const UEvolutionInventoryComponent *EvoInv = GetOwner() ? GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr)
    {
        for (const FEvolutionInventoryEntry &Entry : EvoInv->Entries)
        {
            Mine.Add(Entry.InstanceID, StoreCompareEntryOf(Entry));
        }
    }
    TMap<FGuid, FStoreCompareEntry> Store;
    if (bDrawsWholeArmoury)
    {
        // Q-321
        for (const FWeaponInventoryEntry &Entry : Pool->GetOwnedWeapons())
        {
            if (!Pool->IsInChest(Entry.PersistentID))
            {
                Store.Add(Entry.PersistentID, StoreCompareEntryOf(Entry, TEXT("weapon")));
            }
        }
        for (const FRingInventoryEntry &Entry : Pool->GetOwnedRings())
        {
            if (!Pool->IsInChest(Entry.PersistentID))
            {
                Store.Add(Entry.PersistentID, StoreCompareEntryOf(Entry, TEXT("adapter")));
            }
        }
        for (const FEvolutionInventoryEntry &Entry : Pool->GetOwnedEvolutions())
        {
            if (!Pool->IsInChest(Entry.InstanceID))
            {
                Store.Add(Entry.InstanceID, StoreCompareEntryOf(Entry));
            }
        }
    }
    else
    {
        const FPoolGearView View = Pool->GetOwnedGearOf(SharedGearKey);
        for (const FWeaponInventoryEntry *Entry : View.Weapons)
        {
            Store.Add(Entry->PersistentID, StoreCompareEntryOf(*Entry, TEXT("weapon")));
        }
        for (const FRingInventoryEntry *Entry : View.Adapters)
        {
            Store.Add(Entry->PersistentID, StoreCompareEntryOf(*Entry, TEXT("adapter")));
        }
        for (const FEvolutionInventoryEntry *Entry : View.Evolutions)
        {
            Store.Add(Entry->InstanceID, StoreCompareEntryOf(*Entry));
        }
    }
    for (auto It = Store.CreateIterator(); It; ++It)
    {
        if (!Pool->IsInRunView(It->Key))
        {
            It.RemoveCurrent();
        }
    }
    FString Out;
    if (Mine.Contains(FGuid()))
    {
        Out += TEXT("a copy with no ID (unlinked): it can never match the store\n");
        Mine.Remove(FGuid());
    }
    for (const TPair<FGuid, FStoreCompareEntry> &Pair : Mine)
    {
        const FStoreCompareEntry *InStore = Store.Find(Pair.Key);
        if (!InStore)
        {
            Out += FString::Printf(TEXT("%s %s: a copy here, not in this member's store view\n"), *Pair.Value.Label, *Pair.Key.ToString());
        }
        else if (InStore->Tier != Pair.Value.Tier || InStore->Quality != Pair.Value.Quality || InStore->Attached != Pair.Value.Attached)
        {
            Out += FString::Printf(TEXT("%s %s: the copy differs from the store (tier, quality or attachment)\n"), *Pair.Value.Label, *Pair.Key.ToString());
        }
    }
    for (const TPair<FGuid, FStoreCompareEntry> &Pair : Store)
    {
        if (!Mine.Contains(Pair.Key))
        {
            Out += FString::Printf(TEXT("%s %s: in the store view, no copy here\n"), *Pair.Value.Label, *Pair.Key.ToString());
        }
    }
    return Out;
}

int32 UInventoryComponent::AdoptPresetOnlyGear(const UPoolSubsystem &Pool)
{
    using namespace InventoryGearSync;
    (void)Pool;  // D-117
    int32 Adopted = 0;
    TSet<FGuid> AdoptedIDs;
    for (FCombatLoadout &Loadout : SavedLoadouts)
    {
        TSet<FGuid> UsedHere;
        const auto Adopt = [&Adopted, &AdoptedIDs, &UsedHere](auto &Slot, auto &Owned)
        {
            const UObject *Asset = GetGearAsset(Slot);
            if (!Asset || FindOwned(Owned, Slot.PersistentID))
            {
                return;
            }
            const auto *Earlier = Owned.FindByPredicate([Asset, &AdoptedIDs, &UsedHere](const auto &Entry)
            {
                return GetGearAsset(Entry) == Asset && AdoptedIDs.Contains(Entry.PersistentID) && !UsedHere.Contains(Entry.PersistentID);
            });
            if (Earlier)
            {
                CopyOwned(Slot, *Earlier);
            }
            else
            {
                Slot.PersistentID = FGuid::NewGuid();
                Owned.Add(Slot);
                AdoptedIDs.Add(Slot.PersistentID);
                ++Adopted;
            }
            UsedHere.Add(Slot.PersistentID);
        };
        EditGearSlots(Loadout, LoadoutClassOf(GetOwner()),
                        [this, &Adopt](FWeaponInventoryEntry &Slot) { Adopt(Slot, Weapons); },
                        [this, &Adopt](FRingInventoryEntry &Slot) { Adopt(Slot, Rings); });
    }
    if (Adopted > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: %d preset piece(s) not in the authored inventory join the starting gear"),
               *GetNameSafe(GetOwner()), Adopted);
    }
    return Adopted;
}

int32 UInventoryComponent::StripUnownedGear()
{
    using namespace InventoryGearSync;
    int32 Stripped = 0;
    for (FCombatLoadout &Loadout : SavedLoadouts)
    {
        TArray<FGuid> Unowned;
        const auto Collect = [&Unowned](auto &Slot, const auto &Owned)
        {
            if (GetGearAsset(Slot) && !FindOwned(Owned, Slot.PersistentID))
            {
                if (!Slot.PersistentID.IsValid())
                {
                    Slot.PersistentID = FGuid::NewGuid();
                }
                Unowned.Add(Slot.PersistentID);
            }
        };
        EditGearSlots(Loadout, LoadoutClassOf(GetOwner()),
                        [this, &Collect](FWeaponInventoryEntry &Slot) { Collect(Slot, Weapons); },
                        [this, &Collect](FRingInventoryEntry &Slot) { Collect(Slot, Rings); });
        for (const FGuid &ID : Unowned)
        {
            Stripped += StripFromLoadout(Loadout, ID, LoadoutClassOf(GetOwner())) ? 1 : 0;
        }
        const bool bEvolutionSlot = Loadout.PrimarySlotType == EPrimarySlotType::Evolution && Loadout.PrimaryEvolution.Item;
        if (bEvolutionSlot && !FindOwnedEvolution(GetOwner(), Loadout.PrimaryEvolutionInstance))
        {
            Loadout.PrimaryEvolution = FEvolutionAttachment();
            Loadout.PrimaryEvolutionInstance = FGuid();
            ++Stripped;
        }
    }
    return Stripped;
}

bool UInventoryComponent::RefillActivePrimary(const FGuid &Excluded)
{
    using namespace InventoryGearSync;
    if (!SavedLoadouts.IsValidIndex(ActiveLoadoutIndex) || LoadoutHasPrimary(SavedLoadouts[ActiveLoadoutIndex]))
    {
        return false;
    }
    const ECharacterClass Class = LoadoutClassOf(GetOwner());
    const bool bTakesAdapterPrimary = Class != ECharacterClass::Resonator;
    const TMap<FName, const UCharacterData *> Party = GetPartyMembersByKey();
    FCombatLoadout &Loadout = SavedLoadouts[ActiveLoadoutIndex];
    {
        TSet<FGuid> InLoadout;
        ForEachGearSlot(Loadout,
                        [&InLoadout](const FWeaponInventoryEntry &Slot) { InLoadout.Add(Slot.PersistentID); },
                        [&InLoadout](const FRingInventoryEntry &Slot) { InLoadout.Add(Slot.PersistentID); });
        const auto Usable = [this, &Excluded, &InLoadout, &Party](const auto &Entry)
        {
            return GetGearAsset(Entry) && Entry.PersistentID.IsValid() && Entry.PersistentID != Excluded &&
                   !InLoadout.Contains(Entry.PersistentID) && !IsWornByOtherMemberOf(Entry.PersistentID, Party);
        };
        const FWeaponInventoryEntry *Weapon = Weapons.FindByPredicate(Usable);
        const FRingInventoryEntry *Ring = !Weapon && bTakesAdapterPrimary ? Rings.FindByPredicate(Usable) : nullptr;
        if (!Weapon && !Ring)
        {
            return false;  // Q-304
        }
        Loadout.EditSlots(Class, [Weapon, Ring](FCombatLoadout &Edited)
        {
            Edited.PrimaryWeapon.Clear();
            Edited.PrimaryRing.Clear();
            Edited.PrimaryEvolution = FEvolutionAttachment();
            Edited.PrimaryEvolutionInstance = FGuid();
            if (Weapon)
            {
                Edited.PrimarySlotType = EPrimarySlotType::Weapon;
                FWeaponLoadoutEntry Entry;
                Entry.WeaponEntry = *Weapon;
                Entry.InitializeFromWeapon();
                Edited.PutSlotAt(WornGearLayout::PRIMARY_INDEX, FLoadoutSlot::FromWeaponLoadoutEntry(Entry));
                return;
            }
            Edited.PrimarySlotType = EPrimarySlotType::Ring;
            FRingLoadoutEntry Entry;
            Entry.RingEntry = *Ring;
            Entry.InitializeFromRing();
            Edited.PutSlotAt(WornGearLayout::PRIMARY_INDEX, FLoadoutSlot::FromRingLoadoutEntry(Entry));
        });
        const FString Filler = Weapon ? GetNameSafe(Weapon->Weapon) : GetNameSafe(Ring->Ring);
        UE_LOG(LogTemp, Warning, TEXT("[Inventory] %s: loadout '%s' had no primary - filled with %s (D-116)"),
               *GetNameSafe(GetOwner()), *Loadout.LoadoutName, *Filler);
    }
    return true;
}

TArray<FDuplicateGearPair> UInventoryComponent::FindDuplicateGear() const
{
    TArray<FDuplicateGearPair> Pairs;
    const auto Collect = [&Pairs](const auto &Gear, bool bRing)
    {
        const auto Stronger = [](const auto &A, const auto &B) { return A.Tier != B.Tier ? A.Tier > B.Tier : A.Quality > B.Quality; };
        TMap<const UEquipmentDataBase *, int32> KeptIndex;
        for (int32 Index = 0; Index < Gear.Num(); ++Index)
        {
            const UEquipmentDataBase *Asset = GearEntryAsset(Gear[Index]);
            if (!Asset || !Gear[Index].PersistentID.IsValid())
            {
                continue;
            }
            int32 &Kept = KeptIndex.FindOrAdd(Asset, Index);
            if (Kept != Index && Stronger(Gear[Index], Gear[Kept]))
            {
                Kept = Index;
            }
        }
        for (int32 Index = 0; Index < Gear.Num(); ++Index)
        {
            const int32 *Kept = KeptIndex.Find(GearEntryAsset(Gear[Index]));
            if (Kept && *Kept != Index && Gear[Index].PersistentID.IsValid())
            {
                FDuplicateGearPair &Pair = Pairs.AddDefaulted_GetRef();
                Pair.KeptID = Gear[*Kept].PersistentID;
                Pair.WeakerID = Gear[Index].PersistentID;
                Pair.bRing = bRing;
            }
        }
    };
    // D-223
    // TODO: drop Collect's bRing (and FDuplicateGearPair::bRing) after Crown's PIE pass.
    Collect(Weapons, false);
    return Pairs;
}

int32 UInventoryComponent::MoveLoadoutSlots(const FGuid &From, const FGuid &To)
{
    using namespace InventoryGearSync;
    if (!From.IsValid() || !To.IsValid() || From == To)
    {
        return 0;
    }
    int32 Moved = 0;
    for (FCombatLoadout &Loadout : SavedLoadouts)
    {
        bool bHoldsTo = false;
        ForEachGearSlot(Loadout,
                        [&To, &bHoldsTo](const FWeaponInventoryEntry &Slot) { bHoldsTo |= Slot.PersistentID == To; },
                        [&To, &bHoldsTo](const FRingInventoryEntry &Slot) { bHoldsTo |= Slot.PersistentID == To; });
        const bool bWeaponPrimary = Loadout.PrimarySlotType == EPrimarySlotType::Weapon || Loadout.PrimarySlotType == EPrimarySlotType::None;
        const bool bFromIsPrimary = (bWeaponPrimary && Loadout.PrimaryWeapon.WeaponEntry.PersistentID == From) ||
                                    (Loadout.PrimarySlotType == EPrimarySlotType::Ring && Loadout.PrimaryRing.RingEntry.PersistentID == From);
        if (bHoldsTo && !bFromIsPrimary)
        {
            continue;
        }
        if (bHoldsTo)
        {
            StripFromLoadout(Loadout, To, LoadoutClassOf(GetOwner()));  // D-116
        }
        const auto Repoint = [&From, &To, &Moved](auto &Slot)
        {
            if (Slot.PersistentID == From)
            {
                Slot.PersistentID = To;
                ++Moved;
            }
        };
        EditGearSlots(Loadout, LoadoutClassOf(GetOwner()), [&Repoint](FWeaponInventoryEntry &Slot) { Repoint(Slot); },
                      [&Repoint](FRingInventoryEntry &Slot) { Repoint(Slot); });
    }
    if (Moved > 0)
    {
        RefreshLoadoutsFromOwned(To);
        UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: %d loadout slot(s) moved from %s to %s"), *GetNameSafe(GetOwner()), Moved,
               *From.ToString(), *To.ToString());
    }
    return Moved;
}

bool UInventoryComponent::IsWornByOtherMember(const FGuid &PersistentID) const
{
    return IsWornByOtherMemberOf(PersistentID, GetPartyMembersByKey());
}

bool UInventoryComponent::IsWornByOtherMemberOf(const FGuid &PersistentID, const TMap<FName, const UCharacterData *> &Party) const
{
    const UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool || !PersistentID.IsValid())
    {
        return false;
    }
    const FName Wearer = Pool->GetWearer(PersistentID);
    // D-239
    (void)Party;
    return !Wearer.IsNone() && Wearer != SharedGearKey;
}

TArray<FWeaponInventoryEntry> UInventoryComponent::GetSelectableWeapons() const
{
    const TMap<FName, const UCharacterData *> Party = GetPartyMembersByKey();
    return Weapons.FilterByPredicate([this, &Party](const FWeaponInventoryEntry &Entry) { return !IsWornByOtherMemberOf(Entry.PersistentID, Party); });
}

TArray<FRingInventoryEntry> UInventoryComponent::GetSelectableRings() const
{
    const TMap<FName, const UCharacterData *> Party = GetPartyMembersByKey();
    return Rings.FilterByPredicate([this, &Party](const FRingInventoryEntry &Entry) { return !IsWornByOtherMemberOf(Entry.PersistentID, Party); });
}

// TODO: OBSOLETE after Crown's PIE of B-221b (Q-091 changed by Crown): with worn gear out of the other members' lists, the clash step below is only reached by a saved loadout; B-221b keeps that slot empty-while-worn instead of stripping it.
TArray<FText> UInventoryComponent::ClaimActiveSharedGear()
{
    using namespace InventoryGearSync;
    TArray<FText> Taken;
    UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool || !SavedLoadouts.IsValidIndex(ActiveLoadoutIndex))
    {
        return Taken;
    }
    const TMap<FName, const UCharacterData *> Party = GetPartyMembersByKey();
    FCombatLoadout &Active = SavedLoadouts[ActiveLoadoutIndex];
    TArray<TPair<FGuid, const UObject *>> Worn;
    ForEachGearSlot(Active,
                    [&Worn](const FWeaponInventoryEntry &Slot) { if (Slot.Weapon && Slot.PersistentID.IsValid()) { Worn.Emplace(Slot.PersistentID, Slot.Weapon); } },
                    [&Worn](const FRingInventoryEntry &Slot) { if (Slot.Ring && Slot.PersistentID.IsValid()) { Worn.Emplace(Slot.PersistentID, Slot.Ring); } });
    const bool bEvolutionWorn = Active.PrimarySlotType == EPrimarySlotType::Evolution && Active.PrimaryEvolutionInstance.IsValid();
    if (bEvolutionWorn)
    {
        Worn.Emplace(Active.PrimaryEvolutionInstance, Active.PrimaryEvolution.Item);
    }

    const UCharacterData *const *Self = Party.Find(SharedGearKey);
    // TODO: character and gear names are FString assets; FText with B-127 (D-061).
    const FText SelfName = FText::FromString(Self && *Self ? (*Self)->Name : SharedGearKey.ToString());
    TArray<FPoolGearClash> Clashes;
    TSet<FGuid> Kept;
    for (const TPair<FGuid, const UObject *> &Piece : Worn)
    {
        const FName Wearer = Pool->GetWearer(Piece.Key);
        // D-239
        if (Wearer.IsNone() || Wearer == SharedGearKey)
        {
            Pool->SetWearer(Piece.Key, SharedGearKey);
            Kept.Add(Piece.Key);
            continue;
        }
        if (bEvolutionWorn && Piece.Key == Active.PrimaryEvolutionInstance)
        {
            Active.PrimaryEvolution = FEvolutionAttachment();
            Active.PrimaryEvolutionInstance = FGuid();
        }
        else
        {
            StripFromLoadout(Active, Piece.Key, LoadoutClassOf(GetOwner()));
        }
        FPoolGearClash &Clash = Clashes.AddDefaulted_GetRef();
        Clash.GearID = Piece.Key;
        Clash.ItemName = GetGearDisplayName(Piece.Value);
        const UCharacterData *const *Other = Party.Find(Wearer);
        Clash.WearerName = FText::FromString(Other && *Other ? (*Other)->Name : Wearer.ToString());
        Clash.LoserKey = SharedGearKey;
        Clash.LoserName = SelfName;
        Taken.Add(FText::Format(LOCTEXT("WornByOther", "{0} (worn by {1})"), Clash.ItemName, Clash.WearerName));
    }

    TArray<FGuid> Released;
    for (const TPair<FGuid, FName> &Pair : Pool->GetWearers())
    {
        if (Pair.Value == SharedGearKey && !Kept.Contains(Pair.Key))
        {
            Released.Add(Pair.Key);
        }
    }
    for (const FGuid &ID : Released)
    {
        Pool->ReleaseWearer(ID);
    }
    Pool->NoteClashes(SharedGearKey, Clashes);
    for (const FText &Line : Taken)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Inventory] %s: taken out of the active loadout: %s"), *GetNameSafe(GetOwner()), *Line.ToString());
    }
    return Taken;
}

bool UInventoryComponent::AddDroppedApparel(UApparelData *Apparel, EItemTier Tier)
{
    UPoolSubsystem *Pool = SharedPool.Get();
    if (!Apparel || !Pool)
    {
        return false;
    }
    FApparelEntry Entry = FApparelEntry::CreateFromApparel(Apparel);
    Entry.Tier = Tier;
    // D-117, as PushGearToPool owns a found weapon
    const FName OwnerKey = bDrawsWholeArmoury ? InventoryGearSync::GetLocalLeaderKey(GetWorld() ? GetWorld()->GetGameInstance() : nullptr, SharedGearKey)
                                              : SharedGearKey;
    const FGuid ID = Pool->AddApparelToPool(Entry, OwnerKey);
    // D-221
    Pool->MarkRunOnly(ID);
    Pool->OnPoolGearChanged.Broadcast(ID);  // every member's screens, not only the finder's
    BroadcastInventoryChanged(EInventoryChangeType::Added);
    return true;
}

void UInventoryComponent::PushGearToPool(const FGuid &GearID)
{
    using namespace InventoryGearSync;
    UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool || bSyncingWithPool || !GearID.IsValid())
    {
        return;
    }
    TGuardValue<bool> Syncing(bSyncingWithPool, true);
    // D-111, D-097
    const bool bFoundOnRun = Pool->IsRunLayerActive() && Pool->GetGearOwner(GearID).IsNone();
    // Q-347
    const bool bInCopy = FindOwned(Weapons, GearID) || FindOwned(Rings, GearID) || FindOwnedEvolution(GetOwner(), GearID);
    if (!bInCopy && !bFoundOnRun && !Pool->IsInRunView(GearID))
    {
        UE_LOG(LogTemp, Verbose, TEXT("[Inventory] %s: %s is a home piece left out of the run - store unchanged"),
               *GetNameSafe(GetOwner()), *GearID.ToString());
        return;
    }
    // D-117
    if (Pool->GetGearOwner(GearID).IsNone())
    {
        Pool->SetGearOwner(GearID, bDrawsWholeArmoury ? InventoryGearSync::GetLocalLeaderKey(GetWorld() ? GetWorld()->GetGameInstance() : nullptr, SharedGearKey) : SharedGearKey);
    }
    // D-137
    if (!bFoundOnRun && Pool->IsRunLayerActive())
    {
        Pool->TakeOnRun(GearID);
    }
    if (FWeaponInventoryEntry *Weapon = FindOwned(Weapons, GearID))
    {
        if (bFoundOnRun && Pool->MarkRunOnly(GearID))
        {
            Pool->ApplyUpgradeMemory(*Weapon);
        }
        Pool->UpdateWeapon(*Weapon);
    }
    else if (FRingInventoryEntry *Ring = FindOwned(Rings, GearID))
    {
        if (bFoundOnRun && Pool->MarkRunOnly(GearID))
        {
            Pool->ApplyUpgradeMemory(*Ring);
        }
        Pool->UpdateRing(*Ring);
    }
    else if (FEvolutionInventoryEntry *Evolution = FindOwnedEvolution(GetOwner(), GearID))
    {
        if (bFoundOnRun && Pool->MarkRunOnly(GearID))
        {
            Pool->ApplyUpgradeMemory(*Evolution);
        }
        Pool->UpdateEvolution(*Evolution);
    }
    else
    {
        Pool->RemoveGear(GearID);
    }
}

void UInventoryComponent::HandlePoolGearChanged(FGuid GearID)
{
    using namespace InventoryGearSync;
    const UPoolSubsystem *Pool = SharedPool.Get();
    if (!Pool || bSyncingWithPool)
    {
        return;
    }
    TGuardValue<bool> Syncing(bSyncingWithPool, true);
    // D-164
    if (const FApparelEntry *Apparel = Pool->FindApparelInPool(GearID))
    {
        if (ApparelRules::RefreshFromStore(SavedLoadouts, *Apparel) > 0)
        {
            if (ULoadoutComponent *Loadout = GetOwner() ? GetOwner()->FindComponentByClass<ULoadoutComponent>() : nullptr)
            {
                Loadout->NotifyApparelChanged();
            }
            BroadcastInventoryChanged(EInventoryChangeType::Equipped);
        }
        return;
    }
    UEvolutionInventoryComponent *EvoInv = GetOwner() ? GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
    // D-117
    const FName GearOwner = Pool->GetGearOwner(GearID);
    // Q-347
    const bool bOthers = Pool->IsInChest(GearID) || !Pool->IsInRunView(GearID) ||
                         (!bDrawsWholeArmoury && !GearOwner.IsNone() && GearOwner != SharedGearKey);
    // D-115
    const bool bMineNow = !bDrawsWholeArmoury && !GearOwner.IsNone() && GearOwner == SharedGearKey;
    const auto NoteDuplicate = [this, &GearID, bMineNow](const FGuid &OwnedID, const FString &AssetName)
    {
        if (bMineNow && OwnedID.IsValid() && OwnedID != GearID)
        {
            UE_LOG(LogTemp, Log, TEXT("[Inventory] %s: received a second %s - it stays in the inventory; in a run, Convert to Essence takes it (D-293.7)"),
                   *GetNameSafe(GetOwner()), *AssetName);
            OnDuplicateGearReceived.Broadcast(GearID, OwnedID);
        }
    };
    if (const FWeaponInventoryEntry *SharedWeapon = bOthers ? nullptr : Pool->FindWeaponInPool(GearID))
    {
        const bool bNew = FindOwned(Weapons, GearID) == nullptr;
        const FWeaponInventoryEntry *Twin = Weapons.FindByPredicate([SharedWeapon](const FWeaponInventoryEntry &Other)
            { return Other.PersistentID != SharedWeapon->PersistentID && Other.Weapon && Other.Weapon == SharedWeapon->Weapon; });
        const FGuid TwinID = Twin ? Twin->PersistentID : FGuid();
        MirrorShared(Weapons, *SharedWeapon);
        RefreshLoadoutsFromOwned(GearID);
        if (bNew)
        {
            NoteDuplicate(TwinID, GetNameSafe(SharedWeapon->Weapon));
        }
    }
    else if (const FRingInventoryEntry *SharedRing = bOthers ? nullptr : Pool->FindRingInPool(GearID))
    {
        // D-223
        MirrorShared(Rings, *SharedRing);
        RefreshLoadoutsFromOwned(GearID);
    }
    else if (const FEvolutionInventoryEntry *SharedEvolution = bOthers ? nullptr : Pool->FindEvolutionInPool(GearID))
    {
        if (EvoInv)
        {
            if (FEvolutionInventoryEntry *Mine = FindOwnedEvolution(GetOwner(), GearID))
            {
                *Mine = *SharedEvolution;
            }
            else
            {
                EvoInv->Entries.Add(*SharedEvolution);
            }
            RefreshEvolutionInLoadouts(GearID);
        }
    }
    else
    {
        const auto Matches = [&GearID](const auto &Entry) { return Entry.PersistentID == GearID; };
        if (Weapons.RemoveAll(Matches) + Rings.RemoveAll(Matches) > 0)
        {
            RefreshLoadoutsFromOwned(GearID);
        }
        if (EvoInv && EvoInv->RemoveInstance(GearID))
        {
            RefreshEvolutionInLoadouts(GearID);
            DetachEvolutionFromOwnedGear(GearID);
        }
    }
    BroadcastInventoryChanged(EInventoryChangeType::Loaded);
}

#undef LOCTEXT_NAMESPACE

FRingInventoryEntry UInventoryComponent::GetRingAt(int32 Index) const
{
    if (Rings.IsValidIndex(Index))
    {
        return Rings[Index];
    }
    return FRingInventoryEntry();
}

int32 UInventoryComponent::GetRingSlotCostTotal() const
{
    int32 Total = 0;
    for (const FRingInventoryEntry &Entry : Rings)
    {
        Total += Entry.GetSlotCost();
    }
    return Total;
}

int32 UInventoryComponent::GetRemainingRingCapacity() const
{
    return InventoryConstants::CARRY_IS_CAPPED ? InventoryConstants::MAX_RING_INVENTORY_SLOTS - GetRingSlotCostTotal()
                                               : InventoryConstants::UNLIMITED_CARRY_ROOM;  // D-250
}

bool UInventoryComponent::AttachEvolutionToWeapon(FGuid WeaponPersistentID, FGuid EvoInstanceID)
{
    return AttachEvolutionToGear(Weapons, WeaponPersistentID, EvoInstanceID, TEXT("AttachEvolutionToWeapon"));
}

bool UInventoryComponent::IsEvolutionInUse(const FGuid &EvoInstanceID) const
{
    return IsEvolutionSlottedAnywhere(*this, EvoInstanceID);
}

bool UInventoryComponent::AttachEvolutionToRing(FGuid RingPersistentID, FGuid EvoInstanceID)
{
    return AttachEvolutionToGear(Rings, RingPersistentID, EvoInstanceID, TEXT("AttachEvolutionToRing"));
}

bool UInventoryComponent::AttachCrystalToWeapon(FGuid WeaponPersistentID, FCrystalId Id)
{
    return AttachCrystalToGear(Weapons, WeaponPersistentID, Id, TEXT("AttachCrystalToWeapon"));
}

bool UInventoryComponent::AttachCrystalToRing(FGuid RingPersistentID, FCrystalId Id)
{
    return AttachCrystalToGear(Rings, RingPersistentID, Id, TEXT("AttachCrystalToRing"));
}

bool UInventoryComponent::CommitRemoveCrystals(const TArray<FCrystalId> &Ids)
{
    if (Ids.Num() == 0)
    {
        return true;
    }

    UCrystalInventoryComponent *CrystalInv =
        GetOwner() ? GetOwner()->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
    if (!CrystalInv)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] RemoveCrystals: no UCrystalInventoryComponent — nothing removed"));
        return false;
    }

    TMap<FCrystalId, int32> Required;
    for (const FCrystalId &Id : Ids)
    {
        Required.FindOrAdd(Id)++;
    }

    for (const TPair<FCrystalId, int32> &Pair : Required)
    {
        const int32 Have = CrystalInv->GetCount(Pair.Key);
        if (Have < Pair.Value)
        {
            UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] RemoveCrystals: %s needs %d, have %d — atomic remove rejected, nothing removed"),
                   *ItemIdentity::GetDisplayName(Pair.Key), Pair.Value, Have);
            return false;
        }
    }

    for (const TPair<FCrystalId, int32> &Pair : Required)
    {
        CrystalInv->RemoveCount(Pair.Key, Pair.Value);
    }
    return true;
}

bool UInventoryComponent::RemoveCrystals(const TArray<FCrystalId> &Ids)
{
    if (!CommitRemoveCrystals(Ids))
    {
        return false;
    }
    if (Ids.Num() > 0)
    {
        BroadcastInventoryChanged(EInventoryChangeType::Removed);
    }
    return true;
}

bool UInventoryComponent::CommitAddCrystals(const TArray<FCrystalId> &Ids)
{
    if (Ids.Num() == 0)
    {
        return true;
    }

    UCrystalInventoryComponent *CrystalInv =
        GetOwner() ? GetOwner()->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
    if (!CrystalInv)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] AddCrystals: no UCrystalInventoryComponent — nothing added"));
        return false;
    }

    TMap<FCrystalId, int32> Required;
    for (const FCrystalId &Id : Ids)
    {
        Required.FindOrAdd(Id)++;
    }

    for (const TPair<FCrystalId, int32> &Pair : Required)
    {
        if (!CrystalInv->CanAddCount(Pair.Key, Pair.Value))
        {
            UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] AddCrystals: %s x%d exceeds the per-tier cap — atomic add rejected, nothing added"),
                   *ItemIdentity::GetDisplayName(Pair.Key), Pair.Value);
            return false;
        }
    }

    for (const TPair<FCrystalId, int32> &Pair : Required)
    {
        CrystalInv->AddCount(Pair.Key, Pair.Value);
    }
    return true;
}

bool UInventoryComponent::AddCrystals(const TArray<FCrystalId> &Ids)
{
    if (!CommitAddCrystals(Ids))
    {
        return false;
    }
    if (Ids.Num() > 0)
    {
        BroadcastInventoryChanged(EInventoryChangeType::Added);
    }
    return true;
}

bool UInventoryComponent::AttachFusionToWeapon(FGuid WeaponPersistentID, FFusionId FusionId)
{
    return AttachFusionToGear(Weapons, WeaponPersistentID, FusionId, TEXT("AttachFusionToWeapon"));
}

bool UInventoryComponent::AttachFusionToRing(FGuid RingPersistentID, FFusionId FusionId)
{
    return AttachFusionToGear(Rings, RingPersistentID, FusionId, TEXT("AttachFusionToRing"));
}

bool UInventoryComponent::ApplyEvolutionRemovalWear(const FGuid &InstanceID, int32 WornDurability)
{
    FEvolutionInventoryEntry *Entry = FindOwnedEvolution(GetOwner(), InstanceID);
    if (!Entry)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] ApplyEvolutionRemovalWear: %s is no owned evolution"), *InstanceID.ToString());
        return false;
    }
    const int32 MaxDur = Entry->Item ? Entry->Item->MaxDurability : 0;
    Entry->CurrentDurability = FMath::Max(0, WornDurability - FMath::CeilToInt(MaxDur * EVOLUTION_REMOVAL_WEAR_FRACTION));
    UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] Evolution %s left the primary place (durability %d, %.0f%% wear)"), *InstanceID.ToString(),
           Entry->CurrentDurability, EVOLUTION_REMOVAL_WEAR_FRACTION * 100.0f);
    BroadcastInventoryChanged(EInventoryChangeType::Removed);
    return true;
}

bool UInventoryComponent::RemoveEvolutionFromWeapon(FGuid WeaponPersistentID)
{
    return RemoveEvolutionFromGear(Weapons, WeaponPersistentID, TEXT("RemoveEvolutionFromWeapon"));
}

bool UInventoryComponent::RemoveEvolutionFromRing(FGuid RingPersistentID)
{
    return RemoveEvolutionFromGear(Rings, RingPersistentID, TEXT("RemoveEvolutionFromRing"));
}

bool UInventoryComponent::CanAddRing(URingData *Ring) const
{
    if (!Ring)
    {
        return false;
    }

    if (bPassingGearThrough)
    {
        return true;
    }

    int32 Cost = InventoryConstants::RING_BASE_SLOT_COST;
    return GetRemainingRingCapacity() >= Cost;
}

bool UInventoryComponent::RemoveCrystalFromRing(int32 RingIndex)
{
    return RemoveCrystalFromGear(Rings, RingIndex, false);
}

bool UInventoryComponent::RemoveStoneFromRing(int32 RingIndex)
{
    return RemoveCrystalFromGear(Rings, RingIndex, true);
}

bool UInventoryComponent::IsCrystalFixedOn(const FGuid &GearID) const
{
    if (const FWeaponInventoryEntry *Weapon = FindOwnedWeapon(GearID))
    {
        return GearSockets::IsCrystalFixed(*Weapon);
    }
    const FRingInventoryEntry *Ring = FindOwnedRing(GearID);
    return Ring && GearSockets::IsCrystalFixed(*Ring);
}

bool UInventoryComponent::RestoreCrystal(const FGuid &GearID)
{
    if (!GearOpHasAuthority(GetOwner(), TEXT("RestoreCrystal")))
    {
        return false;
    }
    FWeaponInventoryEntry *Weapon = FindOwnedWeapon(GearID);
    FRingInventoryEntry *Ring = Weapon ? nullptr : FindOwnedRing(GearID);
    FRuntimeAttachedItem *Gem = Weapon ? &Weapon->AttachedItem : Ring ? &Ring->AttachedItem : nullptr;
    const UCrystalInventoryComponent *Pouch = GetOwner() ? GetOwner()->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
    if (!Gem || !GearRepair::CanRestore(*Gem, IsCrystalFixedOn(GearID)) || !Pouch ||
        !UEconomyService::IsOutOfCombat(GetOwner(), TEXT("RestoreCrystal")))
    {
        UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] RestoreCrystal: %s has no gem to restore here (or a fight is on)"), *GearID.ToString());
        return false;
    }
    const GearRepair::FRestorePlan Plan = GearRepair::PlanRestore(*Gem, *Pouch);
    if (Plan.Uses.IsEmpty() || !CommitRemoveCrystals(Plan.Uses))
    {
        UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] RestoreCrystal: nothing to spend (%s)"), *GearRepair::GetRestorePlanString(*Gem, Plan));
        return false;
    }
    Gem->Crystal.CurrentDurability = Plan.NewDurability;
    UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] Restored %s: %s"), *GearID.ToString(), *GearRepair::GetRestorePlanString(*Gem, Plan));
    HandleGearSocketChanged(GearID);
    BroadcastInventoryChanged(EInventoryChangeType::Equipped);
    return true;
}

int32 UInventoryComponent::DebugBreakFixedCrystals()
{
    TArray<FGuid> Broken;
    auto BreakIfLocked = [&Broken](auto &Entry)
    {
        if (GearSockets::IsCrystalFixed(Entry) && Entry.AttachedItem.IsCrystal() && !Entry.AttachedItem.IsBroken())
        {
            Entry.AttachedItem.Crystal.CurrentDurability = 0;
            Broken.Add(Entry.PersistentID);
        }
    };
    for (FWeaponInventoryEntry &Weapon : Weapons)
    {
        BreakIfLocked(Weapon);
    }
    for (FRingInventoryEntry &Ring : Rings)
    {
        BreakIfLocked(Ring);
    }
    for (const FGuid &GearID : Broken)
    {
        HandleGearSocketChanged(GearID);
    }
    if (!Broken.IsEmpty())
    {
        BroadcastInventoryChanged(EInventoryChangeType::Equipped);
    }
    UE_LOG(LogTemp, Display, TEXT("[InventoryComponent] DebugBreakFixedCrystals: %d locked gem(s) broken"), Broken.Num());
    return Broken.Num();
}

int32 UInventoryComponent::DebugWearPrimaryCrystal(int32 Amount)
{
    const FCombatLoadout *Active = SavedLoadouts.IsValidIndex(ActiveLoadoutIndex) ? &SavedLoadouts[ActiveLoadoutIndex] : nullptr;
    // 5b PIE 94: the active loadout's first piece with a socketed gem, whatever its kind (an evolution line first has no main weapon)
    TArray<FGuid> Worn;
    if (Active)
    {
        Worn = {Active->PrimaryWeapon.WeaponEntry.PersistentID, Active->PrimaryRing.RingEntry.PersistentID, Active->SecondaryWeapon.WeaponEntry.PersistentID};
        for (const FRingLoadoutEntry &Ring : Active->RingLoadout)
        {
            Worn.Add(Ring.RingEntry.PersistentID);
        }
    }
    FGuid GearID;
    FRuntimeAttachedItem *Socket = nullptr;
    UObject *Piece = nullptr;
    for (const FGuid &Id : Worn)
    {
        FWeaponInventoryEntry *Weapon = Id.IsValid() ? Weapons.FindByPredicate([&Id](const FWeaponInventoryEntry &Entry) { return Entry.PersistentID == Id; }) : nullptr;
        FRingInventoryEntry *Ring = Id.IsValid() && !Weapon ? Rings.FindByPredicate([&Id](const FRingInventoryEntry &Entry) { return Entry.PersistentID == Id; }) : nullptr;
        FRuntimeAttachedItem *Attached = Weapon ? &Weapon->AttachedItem : Ring ? &Ring->AttachedItem : nullptr;
        if (Attached && !Attached->IsEmpty())
        {
            GearID = Id;
            Socket = Attached;
            Piece = Weapon ? static_cast<UObject *>(Weapon->Weapon) : static_cast<UObject *>(Ring->Ring);
            break;
        }
    }
    if (!Socket)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] DebugWearPrimaryCrystal: %s has no worn weapon or adapter with a socketed piece in its active loadout."), *GetNameSafe(GetOwner()));
        return INDEX_NONE;
    }
    const int32 Before = Socket->GetCurrentDurability();
    Socket->ApplyWear(Amount);
    const int32 After = Socket->GetCurrentDurability();
    UE_LOG(LogTemp, Display, TEXT("[InventoryComponent] DebugWearPrimaryCrystal: %s's %s, %d -> %d of %d (asked %d)"), *GetNameSafe(GetOwner()),
           *GetNameSafe(Piece), Before, After, Socket->GetMaxDurability(), Amount);
    HandleGearSocketChanged(GearID);
    BroadcastInventoryChanged(EInventoryChangeType::Equipped);
    return After;
}

#if !UE_BUILD_SHIPPING
namespace
{
    FAutoConsoleCommandWithWorld GBreakLockedCrystalsCmd(
        TEXT("wor.Crystal.BreakLocked"),
        TEXT("DEBUG (B-534): wear every locked prebuilt gem the played character owns to 0, to check Restore."),
        FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
        {
            const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
            const APawn *Pawn = PC ? PC->GetPawn() : nullptr;
            if (UInventoryComponent *Inv = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr)
            {
                Inv->DebugBreakFixedCrystals();
            }
            else
            {
                UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] wor.Crystal.BreakLocked: no played pawn with an Inventory component."));
            }
        }));
}
#endif

TArray<UEvolutionItemData *> UInventoryComponent::GetEvolutionCrystals() const
{
    TArray<UEvolutionItemData *> Result;

    const UEvolutionInventoryComponent *EvolutionInv =
        GetOwner() ? GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
    if (EvolutionInv)
    {
        for (const FEvolutionInventoryEntry &Entry : EvolutionInv->Entries)
        {
            if (Entry.Item)
            {
                Result.Add(Entry.Item);
            }
        }
    }
    return Result;
}

bool UInventoryComponent::AddCrystal(FCrystalId Id, int32 Count)
{
    UCrystalInventoryComponent *CrystalInv =
        GetOwner() ? GetOwner()->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
    if (!CrystalInv)
    {
        return false;
    }
    const bool bAdded = CrystalInv->AddCount(Id, Count);
    if (bAdded)
    {
        BroadcastInventoryChanged(EInventoryChangeType::Added);
    }
    return bAdded;
}

int32 UInventoryComponent::RemoveCrystal(FCrystalId Id, int32 Count)
{
    UCrystalInventoryComponent *CrystalInv =
        GetOwner() ? GetOwner()->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
    if (!CrystalInv)
    {
        return 0;
    }
    const int32 Removed = CrystalInv->RemoveCount(Id, Count);
    if (Removed > 0)
    {
        BroadcastInventoryChanged(EInventoryChangeType::Removed);
    }
    return Removed;
}

bool UInventoryComponent::AddEvolutionInstance(UEvolutionItemData *Item, bool bPastCap)
{
    UEvolutionInventoryComponent *EvolutionInv =
        GetOwner() ? GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
    if (!EvolutionInv)
    {
        return false;
    }
    const bool bAdded = EvolutionInv->AddInstance(Item, bPastCap);
    if (bAdded)
    {
        PushGearToPool(EvolutionInv->Entries.Last().InstanceID);
        BroadcastInventoryChanged(EInventoryChangeType::Added);
    }
    return bAdded;
}

bool UInventoryComponent::RemoveEvolutionInstance(FGuid InstanceID)
{
    UEvolutionInventoryComponent *EvolutionInv =
        GetOwner() ? GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
    if (!EvolutionInv)
    {
        return false;
    }
    // D-231
    const auto FixedHere = [&InstanceID](const auto &Gear)
    {
        return Gear.ContainsByPredicate([&InstanceID](const auto &Entry)
                                        { return GearSockets::IsCrystalFixed(Entry) && Entry.AttachedItem.IsEvolution() &&
                                                 Entry.AttachedItem.Evolution.InstanceID == InstanceID; });
    };
    if (FixedHere(Weapons) || FixedHere(Rings))
    {
        UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] RemoveEvolutionInstance: %s is fixed in a prebuilt piece"), *InstanceID.ToString());
        return false;
    }
    const bool bRemoved = EvolutionInv->RemoveInstance(InstanceID);
    if (bRemoved)
    {
        RefreshEvolutionInLoadouts(InstanceID);
        DetachEvolutionFromOwnedGear(InstanceID);
        BroadcastInventoryChanged(EInventoryChangeType::Removed);
    }
    return bRemoved;
}

FString UInventoryComponent::GetInventorySummary() const
{
    const int32 EvolutionCount = GetEvolutionCrystals().Num();

    const UCrystalInventoryComponent *CrystalInv =
        GetOwner() ? GetOwner()->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
    const int32 ItemCount = CrystalInv ? CrystalInv->GetTotalCount() : 0;

    return FString::Printf(
        TEXT("Inventory Summary:\n")
            TEXT("  Spells: %d/%d\n")
                TEXT("  Abilities: %d/%d\n")
                    TEXT("  Weapons: %d (cost %d/%d)\n")
                        TEXT("  Rings: %d (cost %d/%d)\n")
                            TEXT("  Items: %d/%d\n")
                                TEXT("  Evolution Crystals: %d"),
        Spells.GetCount(), InventoryConstants::MAX_LEARNED_SPELLS,
        Abilities.GetCount(), InventoryConstants::MAX_LEARNED_ABILITIES,
        Weapons.Num(), GetWeaponSlotCostTotal(), InventoryConstants::MAX_WEAPON_INVENTORY_SLOTS,
        Rings.Num(), GetRingSlotCostTotal(), InventoryConstants::MAX_RING_INVENTORY_SLOTS,
        ItemCount, InventoryConstants::ITEM_CAPACITY_TOTAL,
        EvolutionCount);
}

void UInventoryComponent::InitializeFromCharacterData(UCharacterData *CharacterData)
{
    if (!CharacterData)
    {
        UE_LOG(LogTemp, Warning, TEXT("InitializeFromCharacterData: Null CharacterData"));
        return;
    }

    if (!CharacterData->Inventory)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[InventoryComponent] Character '%s' has no Inventory asset - inventory will be empty"),
               *CharacterData->Name);
        UE_CLOG(RolledKit.IsValid(), LogWoRLoadout, Warning, TEXT("[InventoryComponent] %s: its rolled kit is not worn (B-568 needs an Inventory asset)"), *CharacterData->Name);
        RolledKit.Reset();
        return;
    }

    InitializeFromInventoryAsset(CharacterData);
}

void UInventoryComponent::InitializeFromInventoryAsset(UCharacterData *CharacterData)
{
    bSkillsInStore = false;
    UInventoryData *InventoryAsset = CharacterData ? CharacterData->Inventory : nullptr;
    if (!InventoryAsset)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[InventoryComponent] InitializeFromInventoryAsset: null Inventory asset (CharacterData=%s)"),
               CharacterData ? *CharacterData->Name : TEXT("null"));
        return;
    }

    const TOptional<bool> bCharacterIsBD = CharacterData ? TOptional<bool>(CharacterData->bBrokenDarknessInnate) : TOptional<bool>();
    const int32 AuthoredDiscount = CharacterData ? CharacterData->GetAuthoredSpellDiscount() : 0;
    for (const FString &Error : InventoryAsset->GetValidationErrors(bCharacterIsBD, AuthoredDiscount))
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryData] '%s' validation: %s"),
               *InventoryAsset->GetName(), *Error);
    }

    Spells.LearnedSpells.Empty();
    Abilities.LearnedAbilities.Empty();
    Weapons.Empty();
    Rings.Empty();

    AActor *Owner = GetOwner();
    UCrystalInventoryComponent *CrystalInv = Owner
        ? Owner->FindComponentByClass<UCrystalInventoryComponent>()
        : nullptr;
    UEvolutionInventoryComponent *EvolutionInv = Owner
        ? Owner->FindComponentByClass<UEvolutionInventoryComponent>()
        : nullptr;
    if (!CrystalInv || !EvolutionInv)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[InventoryComponent] InitializeFromInventoryAsset(%s): inventory components missing on owner (CrystalInv=%s, EvolutionInv=%s) — items routed to missing components will be dropped"),
               *CharacterData->Name,
               CrystalInv ? TEXT("present") : TEXT("MISSING"),
               EvolutionInv ? TEXT("present") : TEXT("MISSING"));
    }

    if (CrystalInv)
    {
        CrystalInv->ClearAll();
    }
    if (EvolutionInv)
    {
        EvolutionInv->Entries.Empty();
    }

    // D-224
    for (UWeaponData *Weapon : InventoryAsset->Weapons)
    {
        if (Weapon && CanAddWeapon(Weapon))
        {
            AddGearEntry(Weapons, FWeaponInventoryEntry::CreateFromAuthoredWeapon(Weapon), *Weapon);
        }
    }

    for (URingData *Ring : InventoryAsset->Rings)
    {
        if (Ring && CanAddRing(Ring))
        {
            AddGearEntry(Rings, FRingInventoryEntry::CreateFromAuthoredRing(Ring), *Ring);
        }
    }

    if (CrystalInv)
    {
        for (const TPair<FCrystalId, int32> &Pair : InventoryAsset->CrystalStock)
        {
            if (Pair.Value > 0 && !CrystalInv->AddCount(Pair.Key, Pair.Value))
            {
                UE_LOG(LogTemp, Warning,
                       TEXT("[InventoryComponent] InitializeFromInventoryAsset(%s): CrystalStock (Type=%d, Tier=%d) count %d rejected (per-tier cap)"),
                       *CharacterData->Name,
                       static_cast<int32>(Pair.Key.Type),
                       static_cast<int32>(Pair.Key.Tier),
                       Pair.Value);
            }
        }
    }
    else if (InventoryAsset->CrystalStock.Num() > 0)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[InventoryComponent] InitializeFromInventoryAsset(%s): CrystalStock authored but UCrystalInventoryComponent missing — data dropped"),
               *CharacterData->Name);
    }

    if (EvolutionInv)
    {
        for (UEvolutionItemData *Item : InventoryAsset->EvolutionEquipment)
        {
            if (Item && !EvolutionInv->AddInstance(Item))
            {
                UE_LOG(LogTemp, Warning,
                       TEXT("[InventoryComponent] InitializeFromInventoryAsset(%s): evolution item '%s' rejected (MAX_EVOLUTION_ITEMS reached)"),
                       *CharacterData->Name, *Item->ItemName);
            }
        }
    }
    else if (InventoryAsset->EvolutionEquipment.Num() > 0)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[InventoryComponent] InitializeFromInventoryAsset(%s): EvolutionEquipment authored but UEvolutionInventoryComponent missing — data dropped"),
               *CharacterData->Name);
    }

    for (USpellData *Spell : InventoryAsset->Spells)
    {
        if (Spell && !LearnSpell(Spell) && !HasSpell(Spell))
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[InventoryComponent] InitializeFromInventoryAsset(%s): spell capacity full, dropping %s"),
                   *CharacterData->Name, *Spell->Name);
        }
    }

    for (UAbilityData *Ability : InventoryAsset->Abilities)
    {
        if (Ability && !LearnAbility(Ability) && !HasAbility(Ability))
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("[InventoryComponent] InitializeFromInventoryAsset(%s): ability capacity full, dropping %s"),
                   *CharacterData->Name, *Ability->Name);
        }
    }

    SavedLoadouts.Empty();
    const UEvolutionInventoryComponent *OwnedEvolutions =
        GetOwner() ? GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
    for (const FSavedLoadout &SavedLoadout : InventoryAsset->SavedLoadouts)
    {
        SavedLoadouts.Add_GetRef(FCombatLoadout::CreateFromSavedLoadout(SavedLoadout, this, OwnedEvolutions)).bLore = true;
    }
    // TODO: (Q-518, B-518) remove in stage 5: gear has no built-ins now (D-224), so an enemy's empty pieces fill from its known skills until enemies carry their own.
    if (!CharacterData->IsPlayerOrigin())
    {
        for (FCombatLoadout &Loadout : SavedLoadouts)
        {
            Loadout.FillEmptyPicksFromKnown(InventoryAsset->Abilities, InventoryAsset->Spells);
            UE_LOG(LogTemp, Log, TEXT("[InventoryComponent] %s: Q-518 enemy fill, the loadout lists %d abilities and %d spells"),
                   *CharacterData->Name, Loadout.GetAllAbilities().Num(), Loadout.GetAllSpells().Num());
        }
    }

    if (SavedLoadouts.Num() > 0)
    {
        ActiveLoadoutIndex = FMath::Clamp(InventoryAsset->DefaultActiveLoadoutIndex, 0, SavedLoadouts.Num() - 1);
    }
    else
    {
        ActiveLoadoutIndex = 0;
    }

    // D-225
    // OBSOLETE for trial enemies once Crown's PIE pass on B-568 holds; kept for fights without a pool).
    if (const TSharedPtr<FRolledEnemyKit> Kit = MoveTemp(RolledKit); Kit && Kit->HasGear() && !CharacterData->IsPlayerOrigin())
    {
        ApplyRolledKit(*CharacterData, *Kit);
    }

    const int32 CrystalStacks = CrystalInv ? CrystalInv->GetStackCount() : 0;
    const int32 EvolutionCount = EvolutionInv ? EvolutionInv->Num() : 0;

    UE_LOG(LogTemp, Display,
           TEXT("[InventoryComponent] Initialized inventory from %s: %d weapons, %d rings, pool-entries=[crystal-stacks:%d evolution:%d], %d spells, %d abilities, %d loadouts (active=%d)"),
           *InventoryAsset->GetName(),
           Weapons.Num(),
           Rings.Num(),
           CrystalStacks,
           EvolutionCount,
           Spells.GetCount(),
           Abilities.GetCount(),
           SavedLoadouts.Num(),
           ActiveLoadoutIndex);

    LinkLoadoutsToOwned();

    BroadcastInventoryChanged(EInventoryChangeType::Loaded);
}

void UInventoryComponent::SetRolledKit(const FRolledEnemyKit &Kit)
{
    RolledKit = MakeShared<FRolledEnemyKit>(Kit);
}

void UInventoryComponent::ApplyRolledKit(const UCharacterData &CharacterData, const FRolledEnemyKit &Kit)
{
    using namespace WornGearLayout;
    const FCombatLoadout *Authored = SavedLoadouts.IsValidIndex(ActiveLoadoutIndex) ? &SavedLoadouts[ActiveLoadoutIndex] : nullptr;
    FWornGear Worn;
    if (Authored)
    {
        int32 Spent = 0;
        const int32 Discount = CharacterData.GetAuthoredSpellDiscount();
        const int32 Budget = EnemyKitRules::GetMostInnate(CharacterData);
        Worn.InnateSpells.Append(EnemyKitRules::FitInnateBudget(Authored->InnateSpells, Budget, Discount, Spent));
        for (const FBDElementSpellPool &Pool : Authored->BDSpellPools)
        {
            FBDElementSpellPool &Kept = Worn.BDSpellPools.Add_GetRef(Pool);
            Kept.Spells = EnemyKitRules::FitInnateBudget(Pool.Spells, Budget, Discount, Spent);
        }
    }
    Spells.LearnedSpells.Empty();
    Abilities.LearnedAbilities.Empty();
    Weapons.Empty();
    Rings.Empty();

    TArray<FGuid> WeaponIDs;
    TArray<FGuid> AdapterIDs;
    TMap<FGuid, const FRolledKitPiece *> PieceOf;
    for (const FRolledKitPiece &Piece : Kit.Pieces)
    {
        const FRuntimeAttachedItem Socket = EnemyKitRoll::MakeSocket(Piece);
        if (UWeaponData *Weapon = Cast<UWeaponData>(Piece.Piece))
        {
            FWeaponInventoryEntry &Entry = Weapons.Add_GetRef(FWeaponInventoryEntry::CreateFromWeapon(Weapon));
            Entry.PersistentID = FGuid::NewGuid();
            Entry.Tier = Piece.Tier;
            Entry.AttachedItem = Socket;
            WeaponIDs.Add(Entry.PersistentID);
            PieceOf.Add(Entry.PersistentID, &Piece);
        }
        else if (URingData *Ring = Cast<URingData>(Piece.Piece))
        {
            FRingInventoryEntry &Entry = Rings.Add_GetRef(FRingInventoryEntry::CreateFromRing(Ring));
            Entry.PersistentID = FGuid::NewGuid();
            Entry.Tier = Piece.Tier;
            Entry.AttachedItem = Socket;
            AdapterIDs.Add(Entry.PersistentID);
            PieceOf.Add(Entry.PersistentID, &Piece);
        }
    }
    const auto Place = [&Worn, &PieceOf](int32 Index, const FGuid &ID)
    {
        if (Worn.Equipment.Num() <= Index)
        {
            Worn.Equipment.SetNum(Index + 1);
        }
        FLoadoutSlot &Entry = Worn.Equipment[Index];
        Entry.GearID = ID;
        Entry.AssignedAbilities = PieceOf[ID]->Abilities;
        Entry.SpellOverrides = PieceOf[ID]->Spells;
        Entry.SpellOverrides.RemoveAll([&Worn](const USpellData *Spell) { return Worn.InnateSpells.Contains(Spell); });
    };
    int32 NextAdapter = FIRST_ADAPTER_INDEX;
    for (int32 i = 0; i < AdapterIDs.Num(); ++i)
    {
        Place(WeaponIDs.IsEmpty() && i == 0 ? PRIMARY_INDEX : NextAdapter++, AdapterIDs[i]);
    }
    // S-111: two rolled weapons that make a valid pair (same one-handed type, or a shield) are held as main + off hand in the main
    // set (D-209), as a Generic's pair is (LoadoutComponent IsWeaponSetPaired); otherwise the second is the second set, as before
    constexpr int32 PAIRED_WEAPON_COUNT = 2;
    constexpr int32 OFF_HAND_WEAPON = 1;
    const bool bTwoWeapons = WeaponIDs.Num() == PAIRED_WEAPON_COUNT;
    const WeaponSetRules::EPairRefusal PairRefusal = bTwoWeapons ? WeaponSetRules::CheckPair(Weapons[0], Weapons[OFF_HAND_WEAPON])
                                                                 : WeaponSetRules::EPairRefusal::MissingWeapon;
    const bool bPairsWeapons = PairRefusal == WeaponSetRules::EPairRefusal::None && CharacterData.CharacterClass == ECharacterClass::Generic;
    UE_CLOG(bTwoWeapons && !bPairsWeapons, LogWoRLoadout, Log, TEXT("[InventoryComponent] %s keeps %s and %s as two sets (%s)"),
            *CharacterData.GetName(), *GetNameSafe(Weapons[0].Weapon), *GetNameSafe(Weapons[OFF_HAND_WEAPON].Weapon),
            PairRefusal == WeaponSetRules::EPairRefusal::None ? TEXT("only a Generic holds a pair")
                                                              : *WeaponSetRules::GetPairRefusalText(PairRefusal).ToString());
    for (int32 i = 0; i < WeaponIDs.Num(); ++i)
    {
        if (i == OFF_HAND_WEAPON && bPairsWeapons)
        {
            // shortcut: the off hand's rolled skills and spells join the main slot's list, rolled for a lone weapon; what the pair's
            // slots can't hold is dropped by the loadout and logged below (found no slot). Roll pair-aware if enemies lose skills.
            FLoadoutSlot &Main = Worn.Equipment[PRIMARY_INDEX];
            const FRolledKitPiece &OffHandPiece = *PieceOf[WeaponIDs[i]];
            Main.OffHandID = WeaponIDs[i];
            Main.AssignedAbilities.Append(OffHandPiece.Abilities);
            Main.SpellOverrides.Append(OffHandPiece.Spells.FilterByPredicate([&Worn](const USpellData *Spell) { return !Worn.InnateSpells.Contains(Spell); }));
            UE_LOG(LogWoRLoadout, Log, TEXT("[InventoryComponent] %s holds %s with %s in its off hand"), *CharacterData.GetName(), *GetNameSafe(Weapons[0].Weapon),
                   *GetNameSafe(Weapons[OFF_HAND_WEAPON].Weapon));
            continue;
        }
        Place(i == 0 ? PRIMARY_INDEX : SECONDARY_INDEX, WeaponIDs[i]);
    }
    Worn.ActiveGearID = WeaponIDs.IsEmpty() ? FGuid() : WeaponIDs[0];

    for (UAbilityData *Ability : Kit.Abilities)
    {
        LearnAbility(Ability);
    }
    for (USpellData *Spell : Kit.Spells)
    {
        LearnSpell(Spell);
    }
    const UEvolutionInventoryComponent *OwnedEvolutions = GetOwner() ? GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
    FCombatLoadout Loadout = FCombatLoadout::CreateFromWornGear(Worn, CharacterData.CharacterClass, this, OwnedEvolutions);
    Loadout.bLore = true;
    const TArray<UAbilityData *> SlottedAbilities = Loadout.GetAllAbilities();
    const TArray<USpellData *> SlottedSpells = Loadout.GetAllSpells();
    for (const UAbilityData *Ability : Kit.Abilities)
    {
        UE_CLOG(!SlottedAbilities.Contains(Ability), LogWoRLoadout, Warning, TEXT("[InventoryComponent] %s: rolled %s found no slot"), *CharacterData.GetName(), *GetNameSafe(Ability));
    }
    for (const USpellData *Spell : Kit.Spells)
    {
        UE_CLOG(!SlottedSpells.Contains(Spell), LogWoRLoadout, Warning, TEXT("[InventoryComponent] %s: rolled %s found no slot"), *CharacterData.GetName(), *GetNameSafe(Spell));
    }
    SavedLoadouts = {Loadout};
    ActiveLoadoutIndex = 0;
    UE_LOG(LogWoRLoadout, Log, TEXT("[InventoryComponent] %s wears its rolled kit: %s"), *CharacterData.GetName(), *EnemyKitRoll::GetRolledKitString(Kit));
}

void UInventoryComponent::InitializeFromPool(UPoolSubsystem *Pool)
{
    if (!Pool)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryComponent] InitializeFromPool: null Pool subsystem"));
        return;
    }

    Spells.LearnedSpells.Empty();
    Abilities.LearnedAbilities.Empty();
    Weapons.Empty();
    Rings.Empty();

    AActor *Owner = GetOwner();
    UCrystalInventoryComponent *CrystalInv = Owner
        ? Owner->FindComponentByClass<UCrystalInventoryComponent>()
        : nullptr;
    UEvolutionInventoryComponent *EvolutionInv = Owner
        ? Owner->FindComponentByClass<UEvolutionInventoryComponent>()
        : nullptr;
    if (!CrystalInv || !EvolutionInv)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[InventoryComponent] InitializeFromPool: inventory components missing on owner (CrystalInv=%s, EvolutionInv=%s) — pool data routed to missing components will be dropped"),
               CrystalInv ? TEXT("present") : TEXT("MISSING"),
               EvolutionInv ? TEXT("present") : TEXT("MISSING"));
    }
    if (CrystalInv)
    {
        CrystalInv->ClearAll();
    }
    if (EvolutionInv)
    {
        EvolutionInv->Entries.Empty();
    }

    Weapons.Append(Pool->GetOwnedWeapons());
    Rings.Append(Pool->GetOwnedRings());
    Spells.LearnedSpells.Append(Pool->GetOwnedSpells());
    Abilities.LearnedAbilities.Append(Pool->GetOwnedAbilities());

    if (CrystalInv)
    {
        // D-097, D-117
        const UCharacterDataComponent *PouchOwner = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        const UGameInstance *PouchGI = Pool->GetGameInstance();
        const UPartySessionSubsystem *PartySession = PouchGI ? PouchGI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
        const FName OwnKey = UPoolSubsystem::GetCharacterKey(PouchOwner);
        const FName PouchKey = PartySession ? PartySession->GetPouchKey(OwnKey) : OwnKey;
        if (PouchKey.IsNone())
        {
            UE_LOG(LogTemp, Warning, TEXT("[Inventory] %s has no character data: its items stay its own, not a pouch"), *GetNameSafe(GetOwner()));
        }
        else
        {
            CrystalInv->BindSharedItems(Pool, PouchKey);
        }
    }
    if (EvolutionInv)
    {
        EvolutionInv->Entries.Append(Pool->GetOwnedEvolutions());
    }

    UCharacterDataComponent *CharComp = Owner
        ? Owner->FindComponentByClass<UCharacterDataComponent>()
        : nullptr;
    UCharacterData *CharData = CharComp ? CharComp->CharacterData : nullptr;
    UInventoryData *InventoryAsset = CharData ? CharData->Inventory : nullptr;

    SavedLoadouts.Empty();
    if (InventoryAsset)
    {
        for (const FSavedLoadout &SavedLoadout : InventoryAsset->SavedLoadouts)
        {
            SavedLoadouts.Add_GetRef(FCombatLoadout::CreateFromSavedLoadout(SavedLoadout, this, EvolutionInv)).bLore = true;
        }
        ActiveLoadoutIndex = SavedLoadouts.Num() > 0
            ? FMath::Clamp(InventoryAsset->DefaultActiveLoadoutIndex, 0, SavedLoadouts.Num() - 1)
            : 0;
    }
    else
    {
        ActiveLoadoutIndex = 0;
        UE_LOG(LogTemp, Warning,
               TEXT("[InventoryComponent] InitializeFromPool: no authored CharacterData->Inventory resolved on owner — SavedLoadouts left empty (owned inventory still drawn from pool)"));
    }

    const int32 CrystalStacks = CrystalInv ? CrystalInv->GetStackCount() : 0;
    const int32 EvolutionCount = EvolutionInv ? EvolutionInv->Num() : 0;

    UE_LOG(LogTemp, Display,
           TEXT("[InventoryComponent] Drew inventory FROM POOL: %d weapons, %d rings, pool-entries=[crystal-stacks:%d evolution:%d], %d spells, %d abilities, %d loadouts (active=%d)"),
           Weapons.Num(),
           Rings.Num(),
           CrystalStacks,
           EvolutionCount,
           Spells.GetCount(),
           Abilities.GetCount(),
           SavedLoadouts.Num(),
           ActiveLoadoutIndex);

    LinkLoadoutsToOwned();

    BroadcastInventoryChanged(EInventoryChangeType::Loaded);
}

FString UInventoryComponent::GetInventoryInstanceString() const
{
    const UEnum *CrystalEnum = StaticEnum<ECrystalType>();

    auto QualityName = [](EItemQuality Q) -> const TCHAR *
    {
        switch (Q)
        {
        case EItemQuality::F_Quality: return TEXT("F");
        case EItemQuality::E_Quality: return TEXT("E");
        case EItemQuality::D_Quality: return TEXT("D");
        case EItemQuality::C_Quality: return TEXT("C");
        case EItemQuality::B_Quality: return TEXT("B");
        case EItemQuality::A_Quality: return TEXT("A");
        case EItemQuality::S_Quality: return TEXT("S");
        default: return TEXT("?");
        }
    };

    auto ShortGuid = [](const FGuid &Id) -> FString
    {
        return Id.IsValid() ? Id.ToString(EGuidFormats::Digits).Left(8) : FString(TEXT("invalid"));
    };

    auto DescribeAttachment = [&](const FRuntimeAttachedItem &A) -> FString
    {
        if (A.IsEmpty())
        {
            return TEXT("none");
        }
        if (A.IsCrystal() || A.IsAugmentStone())
        {
            return FString::Printf(TEXT("%s %s %s"),
                                   A.IsAugmentStone() ? TEXT("stone") : TEXT("crystal"),
                                   *CrystalEnum->GetAuthoredNameStringByValue(static_cast<int64>(A.Crystal.Id.Type)),
                                   *TierHelpers::GetTierName(A.Crystal.Id.Tier));
        }
        if (A.IsEvolution())
        {
            return FString::Printf(TEXT("evolution %s"),
                                   A.Evolution.Item ? *A.Evolution.Item->GetFullItemName() : TEXT("(null)"));
        }
        if (A.IsFusion())
        {
            return TEXT("fusion");
        }
        return TEXT("unknown");
    };

    const auto DescribeSpellPicks = [](const TArray<USpellData *> &SpellPicks, bool bActive)
    {
        FString Text = bActive ? TEXT("one list ") : TEXT("old merge ");
        for (const USpellData *Pick : SpellPicks)
        {
            Text += Pick ? Pick->GetName() + TEXT(" ") : FString(TEXT("- "));
        }
        return Text;
    };

    FString Out = TEXT("[Inventory]");

    Out += FString::Printf(TEXT("\n  Weapons (%d):"), Weapons.Num());
    for (const FWeaponInventoryEntry &W : Weapons)
    {
        // D-141, D-145
        FString Picks;
        for (const UAbilityData *Pick : W.SkillPicks)
        {
            Picks += Pick ? Pick->GetName() + TEXT(" ") : FString(TEXT("- "));
        }
        Out += FString::Printf(TEXT("\n    %s  PID=%s Tier=%s Q=%s  crystal=%s  stone=%s  skills=%s%s  spells=%s"),
                               W.Weapon ? *W.Weapon->Name : TEXT("(null)"),
                               *ShortGuid(W.PersistentID),
                               *TierHelpers::GetTierName(W.Tier),
                               QualityName(W.Quality),
                               *DescribeAttachment(W.AttachedItem),
                               *DescribeAttachment(W.StoneSocket),
                               W.bSkillSlotsActive ? TEXT("one list ") : TEXT("old lists "),
                               *Picks, *DescribeSpellPicks(W.SpellPicks, W.bSpellSlotsActive));
    }

    Out += FString::Printf(TEXT("\n  Rings (%d):"), Rings.Num());
    for (const FRingInventoryEntry &R : Rings)
    {
        Out += FString::Printf(TEXT("\n    %s  PID=%s Tier=%s Q=%s  crystal=%s  stone=%s  spells=%s"),
                               R.Ring ? *R.Ring->Name : TEXT("(null)"),
                               *ShortGuid(R.PersistentID),
                               *TierHelpers::GetTierName(R.Tier),
                               QualityName(R.Quality),
                               *DescribeAttachment(R.AttachedItem),
                               *DescribeAttachment(R.StoneSocket),
                               *DescribeSpellPicks(R.SpellPicks, R.bSpellSlotsActive));
    }

    Out += FString::Printf(TEXT("\n  Spells (%d):"), Spells.LearnedSpells.Num());
    for (const FSpellInstance &S : Spells.LearnedSpells)
    {
        Out += FString::Printf(TEXT("\n    %s  IID=%s Tier=%s Q=%s"),
                               S.Spell ? *S.Spell->Name : TEXT("(null)"),
                               *ShortGuid(S.InstanceID),
                               *TierHelpers::GetTierName(S.Tier),
                               QualityName(S.Quality));
    }

    Out += FString::Printf(TEXT("\n  Abilities (%d):"), Abilities.LearnedAbilities.Num());
    for (const FAbilityInstance &A : Abilities.LearnedAbilities)
    {
        Out += FString::Printf(TEXT("\n    %s  IID=%s Tier=%s Q=%s"),
                               A.Ability ? *A.Ability->Name : TEXT("(null)"),
                               *ShortGuid(A.InstanceID),
                               *TierHelpers::GetTierName(A.Tier),
                               QualityName(A.Quality));
    }

    AActor *Owner = GetOwner();
    UEvolutionInventoryComponent *EvolutionInv = Owner
        ? Owner->FindComponentByClass<UEvolutionInventoryComponent>()
        : nullptr;
    UCrystalInventoryComponent *CrystalInv = Owner
        ? Owner->FindComponentByClass<UCrystalInventoryComponent>()
        : nullptr;

    if (EvolutionInv)
    {
        Out += FString::Printf(TEXT("\n  Evolutions (%d):"), EvolutionInv->Entries.Num());
        for (const FEvolutionInventoryEntry &E : EvolutionInv->Entries)
        {
            Out += FString::Printf(TEXT("\n    %s  IID=%s Tier=%s Q=%s  dur=%d"),
                                   E.Item ? *E.Item->GetFullItemName() : TEXT("(null)"),
                                   *ShortGuid(E.InstanceID),
                                   *TierHelpers::GetTierName(E.Tier),
                                   QualityName(E.Quality),
                                   E.CurrentDurability);
        }
    }
    else
    {
        Out += TEXT("\n  Evolutions: (no UEvolutionInventoryComponent)");
    }

    if (CrystalInv)
    {
        Out += CrystalInv->IsSharingItems() ? TEXT("\n  Crystals (pouch):") : TEXT("\n  Crystals:");
        for (const TPair<FCrystalId, int32> &Pair : CrystalInv->GetHeldStacks())
        {
            Out += FString::Printf(TEXT("\n      [%s] %s %s x%d"),
                                   CrystalTypeHelpers::IsGemType(Pair.Key.Type) ? TEXT("crystal") : TEXT("stone"),
                                   *CrystalEnum->GetAuthoredNameStringByValue(static_cast<int64>(Pair.Key.Type)),
                                   *TierHelpers::GetTierName(Pair.Key.Tier), Pair.Value);
        }
    }
    else
    {
        Out += TEXT("\n  Crystals: (no UCrystalInventoryComponent)");
    }

    Out += TEXT("\n") + GetOwnedGearSyncString();
    return Out;
}

#if WITH_EDITOR
void UInventoryComponent::DebugLogInventory()
{
    UE_LOG(LogTemp, Display, TEXT("%s"), *GetInventorySummary());

    UE_LOG(LogTemp, Display, TEXT("--- Weapons ---"));
    for (int32 i = 0; i < Weapons.Num(); ++i)
    {
        const FWeaponInventoryEntry &W = Weapons[i];
        FString WeaponName = W.Weapon ? W.Weapon->Name : TEXT("NULL");
        FString CrystalStr = W.HasCrystal() ? TEXT("Crystal") : TEXT("None");
        FString EvoStr = W.IsEvolved() ? TEXT("Evolved") : TEXT("");
        UE_LOG(LogTemp, Display, TEXT("  [%d] %s (%s %s) Cost:%d"),
               i, *WeaponName, *CrystalStr, *EvoStr, W.GetSlotCost());
    }

    UE_LOG(LogTemp, Display, TEXT("--- Rings ---"));
    for (int32 i = 0; i < Rings.Num(); ++i)
    {
        const FRingInventoryEntry &R = Rings[i];
        FString RingName = R.Ring ? R.Ring->Name : TEXT("NULL");
        FString CrystalStr = R.HasCrystal() ? TEXT("Crystal") : TEXT("None");
        FString EvoStr = R.IsEvolved() ? TEXT("Evolved") : TEXT("");
        UE_LOG(LogTemp, Display, TEXT("  [%d] %s (%s %s) Cost:%d"),
               i, *RingName, *CrystalStr, *EvoStr, R.GetSlotCost());
    }
}
#endif
