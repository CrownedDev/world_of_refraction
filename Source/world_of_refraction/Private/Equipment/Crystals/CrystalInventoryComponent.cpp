#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Inventory/InventoryConstants.h"
#include "Pool/PoolSubsystem.h"

UCrystalInventoryComponent::UCrystalInventoryComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

TMap<FCrystalId, int32> &UCrystalInventoryComponent::PoolFor(ECrystalType Type)
{
    return CrystalTypeHelpers::IsGemType(Type) ? Crystals : Stones;
}

const TMap<FCrystalId, int32> &UCrystalInventoryComponent::PoolFor(ECrystalType Type) const
{
    return CrystalTypeHelpers::IsGemType(Type) ? Crystals : Stones;
}

int32 UCrystalInventoryComponent::SumAtTier(const TMap<FCrystalId, int32> &Pool, EItemTier Tier)
{
    int32 Total = 0;
    for (const TPair<FCrystalId, int32> &Pair : Pool)
    {
        if (Pair.Key.Tier == Tier)
        {
            Total += Pair.Value;
        }
    }
    return Total;
}

bool UCrystalInventoryComponent::AddCount(FCrystalId Id, int32 Count)
{
    Id = StatStone::Normalize(Id);  // D-142
    if (Id.Type == ECrystalType::None)
    {
        return false;
    }
    if (!CanAddCount(Id, Count))
    {
        return false;
    }
    if (UPoolSubsystem *Pool = SharedPool.Get())
    {
        Pool->CarryOrStore(PouchKey, Id, Count);
        return true;
    }
    PoolFor(Id.Type).FindOrAdd(Id) += Count;
    return true;
}

int32 UCrystalInventoryComponent::RemoveCount(FCrystalId Id, int32 Count)
{
    Id = StatStone::Normalize(Id);  // D-142
    if (Id.Type == ECrystalType::None)
    {
        return 0;
    }
    if (Count <= 0)
    {
        return 0;
    }
    if (UPoolSubsystem *Shared = SharedPool.Get())
    {
        const int32 Taken = Shared->TakeCarried(PouchKey, Id, Count);
        Shared->UseRunSupply(Id, Taken);  // Q-S6d
        return Taken;
    }
    TMap<FCrystalId, int32> &Pool = PoolFor(Id.Type);
    int32 *Found = Pool.Find(Id);
    if (!Found)
    {
        return 0;
    }
    const int32 Removed = FMath::Min(*Found, Count);
    *Found -= Removed;
    if (*Found <= 0)
    {
        Pool.Remove(Id);
    }
    return Removed;
}

int32 UCrystalInventoryComponent::GetCount(FCrystalId Id) const
{
    Id = StatStone::Normalize(Id);  // D-142
    if (Id.Type == ECrystalType::None)
    {
        return 0;
    }
    const TMap<FCrystalId, int32> *Pouch = GetPouchStacks();
    const int32 *Found = (Pouch ? *Pouch : PoolFor(Id.Type)).Find(Id);
    return Found ? *Found : 0;
}

int32 UCrystalInventoryComponent::GetCountForTier(EItemTier Tier) const
{
    if (const TMap<FCrystalId, int32> *Pouch = GetPouchStacks())
    {
        return SumAtTier(*Pouch, Tier);
    }
    return SumAtTier(Crystals, Tier) + SumAtTier(Stones, Tier);
}

int32 UCrystalInventoryComponent::GetTotalCount() const
{
    int32 Total = 0;
    for (const TPair<FCrystalId, int32> &Pair : GetHeldStacks())
    {
        Total += Pair.Value;
    }
    return Total;
}

int32 UCrystalInventoryComponent::GetStackCount() const
{
    const TMap<FCrystalId, int32> *Pouch = GetPouchStacks();
    return Pouch ? Pouch->Num() : Crystals.Num() + Stones.Num();
}

TMap<FCrystalId, int32> UCrystalInventoryComponent::GetHeldStacks() const
{
    if (const TMap<FCrystalId, int32> *Pouch = GetPouchStacks())
    {
        return *Pouch;
    }
    TMap<FCrystalId, int32> Held = Crystals;
    Held.Append(Stones);
    return Held;
}

const TMap<FCrystalId, int32> *UCrystalInventoryComponent::GetPouchStacks() const
{
    const UPoolSubsystem *Pool = SharedPool.Get();
    return Pool ? &Pool->GetCarriedItems(PouchKey) : nullptr;
}

void UCrystalInventoryComponent::ClearAll()
{
    UnbindSharedItems();
    Crystals.Empty();
    Stones.Empty();
}

bool UCrystalInventoryComponent::CanAddCount(FCrystalId Id, int32 Count) const
{
    Id = StatStone::Normalize(Id);  // D-142
    if (Count <= 0)
    {
        return false;
    }
    // D-097
    if (SharedPool.IsValid())
    {
        return true;
    }
    return SumAtTier(PoolFor(Id.Type), Id.Tier) + Count <= InventoryConstants::CRYSTAL_PER_TIER_CAP;
}

void UCrystalInventoryComponent::BindSharedItems(UPoolSubsystem *Pool, FName CharacterKey)
{
    if (!Pool)
    {
        return;
    }
    SharedPool = Pool;
    PouchKey = CharacterKey;
    Crystals.Empty();
    Stones.Empty();
}

void UCrystalInventoryComponent::UnbindSharedItems()
{
    SharedPool.Reset();
    PouchKey = NAME_None;
}

void UCrystalInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UnbindSharedItems();
    Super::EndPlay(EndPlayReason);
}
