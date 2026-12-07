// D-111, D-097, Q-314

#include "Pool/PoolSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/StatStone.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "HAL/IConsoleManager.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Inventory/InventoryConstants.h"
#include "Inventory/ItemTier.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Party/PartySessionSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Misc/Paths.h"

namespace
{
    const UObject *RunLayerDefinitionOf(const FWeaponInventoryEntry &Entry) { return Entry.Weapon; }
    const UObject *RunLayerDefinitionOf(const FRingInventoryEntry &Entry) { return Entry.Ring; }
    const UObject *RunLayerDefinitionOf(const FEvolutionInventoryEntry &Entry) { return Entry.Item; }

    template <class TEntry>
    bool RaiseToRememberedTier(const UPoolSubsystem &Pool, TEntry &Entry)
    {
        EItemTier Remembered = EItemTier::F_Tier;
        if (!Pool.FindRememberedTier(RunLayerDefinitionOf(Entry), Remembered) ||
            TierHelpers::GetTierValue(Remembered) <= TierHelpers::GetTierValue(Entry.Tier))
        {
            return false;
        }
        UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: %s arrives at %s, the tier an earlier run left it at (D-097)"),
               *GetNameSafe(RunLayerDefinitionOf(Entry)), *TierHelpers::GetTierName(Remembered));
        Entry.Tier = Remembered;
        return true;
    }

    bool RunLayerAttachmentDiffers(const FRuntimeAttachedItem &Now, const FRuntimeAttachedItem &Home)
    {
        return !(Now == Home) || Now.GetCurrentDurability() != Home.GetCurrentDurability();
    }

    // D-219, D-093
    FRuntimeAttachedItem KeptRunAttachment(const FRuntimeAttachedItem &Now, const FRuntimeAttachedItem &Home)
    {
        if (Now == Home)
        {
            return Home;
        }
        FRuntimeAttachedItem Kept = Now;
        Kept.RepairBetweenCombats(Kept.GetMaxDurability());
        return Kept;
    }

    template <class TEntry>
    bool DropLostRunTier(TEntry &Entry)
    {
        const EItemTier Lowered = TierHelpers::GetTierFromValue(TierHelpers::GetTierValue(Entry.Tier) - GearTierLoss::RANKS_LOST_ON_LOST_RUN);
        if (Lowered == Entry.Tier)
        {
            return false;
        }
        Entry.Tier = Lowered;
        return true;
    }

    // D-224, D-219
    template <class TInstance, class TGetSkill>
    void SettleRunSkillList(TArray<TInstance> &Hub, const TArray<TInstance> &Run, const TSet<const UObject *> &Slotted, bool bKeepsFound,
                            bool bDropsTier, int32 Capacity, TGetSkill GetSkill, int32 &OutKept, int32 &OutLowered)
    {
        for (const TInstance &Instance : Run)
        {
            const UObject *Skill = GetSkill(Instance);
            if (!Skill || !Slotted.Contains(Skill))
            {
                continue;
            }
            int32 Index = Hub.IndexOfByPredicate([&](const TInstance &I) { return GetSkill(I) == Skill; });
            if (Index == INDEX_NONE)
            {
                if (!bKeepsFound || Hub.Num() >= Capacity)
                {
                    continue;
                }
                Index = Hub.Add(Instance);
                ++OutKept;
            }
            OutLowered += bDropsTier && DropLostRunTier(Hub[Index]) ? 1 : 0;
        }
    }

    // Q-525: only slotted skills count at a run's end
    TSet<const UObject *> GetSlottedSkills(const FWornGear &Worn)
    {
        TSet<const UObject *> Slotted;
        for (const FLoadoutSlot &Slot : Worn.Equipment)
        {
            for (const UAbilityData *Ability : Slot.AssignedAbilities)
            {
                Slotted.Add(Ability);
            }
            for (const USpellData *Spell : Slot.SpellOverrides)
            {
                Slotted.Add(Spell);
            }
        }
        Slotted.Remove(nullptr);
        return Slotted;
    }

    FGuid SocketedEvolutionID(const FRuntimeAttachedItem &Attached)
    {
        return Attached.IsEvolution() ? Attached.Evolution.InstanceID : FGuid();
    }
}

void UPoolSubsystem::BeginRunLayer()
{
    if (bRunLayerActive)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Pool] Run layer: a new run starts while the last one is still open - its marks are discarded"));
        DiscardRunLayer();
    }
    RunMarks.Reset();
    RunStartItems = CountHeldItems();
    RunStartWornGear.Reset();
    RunInnatePicks.Reset();
    RunSupplyItems.Reset();
    RunHomeHold.Reset();
    RunStoragePull.Reset();
    bRunLayerActive = true;
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer open"));
}

void UPoolSubsystem::DiscardRunLayer()
{
    if (bRunLayerActive)
    {
        UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer discarded: %d mark(s) dropped, nothing put back"), RunMarks.Num());
        TakeBackRunSupply();  // Q-S6d
    }
    // D-297.2: a discarded layer (a reload, or a resumed run whose save brings its own hold) puts nothing back; held items stay in home storage.
    UE_CLOG(!RunHomeHold.IsEmpty(), LogTemp, Log, TEXT("[Pool] Run layer discarded: %d pouch(es) of held items stay in home storage"), RunHomeHold.Num());
    RunHomeHold.Reset();
    RunStoragePull.Reset();
    RunMarks.Reset();
    RunStartItems.Reset();
    RunStartWornGear.Reset();
    bRunLayerActive = false;
}

int32 UPoolSubsystem::RestoreRunLayer(const TMap<FGuid, FPoolRunMark> &SavedMarks)
{
    RunMarks.Reset();
    RunStartItems = CountHeldItems();
    RunStartWornGear.Reset();
    bRunLayerActive = true;
    int32 Dropped = 0;
    for (const TPair<FGuid, FPoolRunMark> &Saved : SavedMarks)
    {
        if (FindWeaponInPool(Saved.Key) || FindRingInPool(Saved.Key) || FindEvolutionInPool(Saved.Key))
        {
            RunMarks.Add(Saved.Key, Saved.Value);
        }
        else
        {
            ++Dropped;
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer restored from the save: %d mark(s) kept"), RunMarks.Num());
    if (Dropped > 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Pool] Run layer restore: %d saved mark(s) dropped (their gear is no longer in the store)"), Dropped);
    }
    return RunMarks.Num();
}

bool UPoolSubsystem::TakeOnRun(const FGuid &GearID)
{
    if (!bRunLayerActive || !GearID.IsValid() || RunMarks.Contains(GearID))
    {
        return false;
    }
    FPoolRunMark Mark;
    Mark.bOnRun = true;
    if (const FWeaponInventoryEntry *Weapon = FindWeaponInPool(GearID))
    {
        Mark.HomeAttached = Weapon->AttachedItem;  // Q-098
    }
    else if (const FRingInventoryEntry *Adapter = FindRingInPool(GearID))
    {
        Mark.HomeAttached = Adapter->AttachedItem;
        Mark.HomeSpells = Adapter->AssignedSpells;
    }
    else if (const FEvolutionInventoryEntry *Evolution = FindEvolutionInPool(GearID))
    {
        Mark.HomeDurability = Evolution->CurrentDurability;
    }
    else
    {
        return false;
    }
    RunMarks.Add(GearID, Mark);
    return true;
}

int32 UPoolSubsystem::TakeHomeGearOnRun(const TSet<FName> &WearerKeys)
{
    TArray<FGuid> WornIDs;
    const auto IsWorn = [this, &WearerKeys](const FGuid &ID) { return WearerKeys.Contains(GetWearer(ID)); };
    const auto AddWorn = [&WornIDs, &IsWorn](const FGuid &ID, const FRuntimeAttachedItem &Attached)
    {
        if (!IsWorn(ID))
        {
            return;
        }
        WornIDs.Add(ID);
        if (Attached.IsEvolution() && Attached.Evolution.InstanceID.IsValid())
        {
            WornIDs.Add(Attached.Evolution.InstanceID);
        }
    };
    for (const FWeaponInventoryEntry &Entry : OwnedWeapons)
    {
        AddWorn(Entry.PersistentID, Entry.AttachedItem);
    }
    for (const FRingInventoryEntry &Entry : OwnedRings)
    {
        AddWorn(Entry.PersistentID, Entry.AttachedItem);
    }
    for (const FEvolutionInventoryEntry &Entry : OwnedEvolutions)
    {
        if (IsWorn(Entry.InstanceID))
        {
            WornIDs.Add(Entry.InstanceID);
        }
    }
    int32 Taken = 0;
    for (const FGuid &ID : WornIDs)
    {
        Taken += TakeOnRun(ID) ? 1 : 0;
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: the worn loadout goes on the run, free (D-137): %d piece(s)"), Taken);
    return Taken;
}

bool UPoolSubsystem::MarkRunOnly(const FGuid &GearID)
{
    if (!bRunLayerActive || !GearID.IsValid())
    {
        return false;
    }
    FPoolRunMark &Mark = RunMarks.FindOrAdd(GearID);
    if (Mark.bOnRun)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Pool] Run layer: %s is a home piece on the run - not made run-only"), *GearID.ToString());
        return false;
    }
    Mark.bRunOnly = true;
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: %s found in the run (run-only)"), *GearID.ToString());
    return true;
}

bool UPoolSubsystem::MarkRunBought(const FGuid &GearID)
{
    FPoolRunMark *Mark = RunMarks.Find(GearID);
    if (!Mark || !Mark->bRunOnly)
    {
        return false;
    }
    Mark->bBought = true;
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: %s was bought - it goes at run end, even worn (S-19)"), *GearID.ToString());
    return true;
}

bool UPoolSubsystem::IsRunOnly(const FGuid &GearID) const
{
    const FPoolRunMark *Mark = RunMarks.Find(GearID);
    return Mark && Mark->bRunOnly;
}

bool UPoolSubsystem::IsOnRun(const FGuid &GearID) const
{
    const FPoolRunMark *Mark = RunMarks.Find(GearID);
    return Mark && Mark->bOnRun;
}

FPoolRunEndResult UPoolSubsystem::EndRunLayer(bool bKeepUpgrades, bool bKeepRunSockets, const TSet<FGuid> &KeepAsHubGear)
{
    FPoolRunEndResult Result;
    PutBackRunStartSkills();  // D-224
    if (!bRunLayerActive)
    {
        return Result;
    }
    TakeBackRunSupply();  // Q-S6d
    ReturnHomeHold();     // D-297.2: after CloseRun's quit take-back, so a held item is never counted as a find
    const TMap<FGuid, FPoolRunMark> Marks = MoveTemp(RunMarks);
    RunMarks.Reset();
    RunStartItems.Reset();
    RunStartWornGear.Reset();
    bRunLayerActive = false;

    TSet<FGuid> Keep;
    for (const TPair<FGuid, FPoolRunMark> &Pair : Marks)
    {
        const bool bKeptHere = Pair.Value.bRunOnly && !Pair.Value.bBought && KeepAsHubGear.Contains(Pair.Key);
        if (!bKeptHere && !(bKeepRunSockets && Pair.Value.bOnRun && KeepAsHubGear.Num() > 0))
        {
            continue;
        }
        if (bKeptHere)
        {
            Keep.Add(Pair.Key);
        }
        const FWeaponInventoryEntry *Weapon = FindWeaponInPool(Pair.Key);
        const FRingInventoryEntry *Adapter = Weapon ? nullptr : FindRingInPool(Pair.Key);
        const FGuid Socketed = Weapon ? SocketedEvolutionID(Weapon->AttachedItem) : Adapter ? SocketedEvolutionID(Adapter->AttachedItem) : FGuid();
        const FPoolRunMark *SocketedMark = Socketed.IsValid() ? Marks.Find(Socketed) : nullptr;
        if (Socketed.IsValid() && !(SocketedMark && SocketedMark->bBought))
        {
            Keep.Add(Socketed);
        }
    }
    const auto KeepsRunSocket = [bKeepRunSockets, &Marks, &Keep](const FRuntimeAttachedItem &Now)
    {
        const FGuid Socketed = SocketedEvolutionID(Now);
        const FPoolRunMark *SocketedMark = Socketed.IsValid() ? Marks.Find(Socketed) : nullptr;
        return bKeepRunSockets && !(SocketedMark && SocketedMark->bRunOnly && !Keep.Contains(Socketed));
    };

    for (const TPair<FGuid, FPoolRunMark> &Pair : Marks)
    {
        const FGuid &ID = Pair.Key;
        const FPoolRunMark &Mark = Pair.Value;
        if (Mark.bRunOnly)
        {
            const bool bFound = FindWeaponInPool(ID) || FindRingInPool(ID) || FindEvolutionInPool(ID) || FindApparelInPool(ID);  // S-78
            if (bFound)
            {
                Result.Remembered += bKeepUpgrades && RememberRunOnlyTier(ID) ? 1 : 0;
                if (Keep.Contains(ID))  // D-221
                {
                    HubGear.Add(ID);
                    ++Result.KeptAsHubGear;
                    continue;
                }
                RemoveGear(ID);
                ++Result.Dropped;
            }
            continue;
        }
        if (const FWeaponInventoryEntry *Weapon = FindWeaponInPool(ID))
        {
            // Q-098
            const FRuntimeAttachedItem After = KeepsRunSocket(Weapon->AttachedItem) ? KeptRunAttachment(Weapon->AttachedItem, Mark.HomeAttached) : Mark.HomeAttached;
            if (RunLayerAttachmentDiffers(Weapon->AttachedItem, After))
            {
                FWeaponInventoryEntry Home = *Weapon;
                Home.AttachedItem = After;
                UpdateWeapon(Home);
                ++Result.Restored;
            }
        }
        else if (const FRingInventoryEntry *Adapter = FindRingInPool(ID))
        {
            const bool bKeepsSocket = KeepsRunSocket(Adapter->AttachedItem);
            const FRuntimeAttachedItem After = bKeepsSocket ? KeptRunAttachment(Adapter->AttachedItem, Mark.HomeAttached) : Mark.HomeAttached;
            const TArray<USpellData *> &Spells = bKeepsSocket ? Adapter->AssignedSpells : Mark.HomeSpells;
            if (RunLayerAttachmentDiffers(Adapter->AttachedItem, After) || Adapter->AssignedSpells != Spells)
            {
                FRingInventoryEntry Home = *Adapter;
                Home.AttachedItem = After;
                Home.AssignedSpells = Spells;
                UpdateRing(Home);
                ++Result.Restored;
            }
        }
        else if (const FEvolutionInventoryEntry *Evolution = FindEvolutionInPool(ID))
        {
            if (Evolution->CurrentDurability != Mark.HomeDurability)
            {
                FEvolutionInventoryEntry Home = *Evolution;
                Home.CurrentDurability = Mark.HomeDurability;
                UpdateEvolution(Home);
                ++Result.Restored;
            }
        }
        // Q-314b
    }
    TSet<FGuid> RunPieces;
    Marks.GetKeys(RunPieces);
    FreeClassDefaultKitSockets(RunPieces);  // Q-S33 point 10: after the home states are back
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer closed (%s): %d home piece(s) changed, %d run-only piece(s) dropped, %d kept as hub gear, %d tier(s) remembered"),
           bKeepRunSockets ? TEXT("the run's sockets stay") : TEXT("home states back"), Result.Restored, Result.Dropped,
           Result.KeptAsHubGear, Result.Remembered);
    return Result;
}

void UPoolSubsystem::SnapshotRunStartGear(const TSet<FName> &CharacterKeys)
{
    RunStartWornGear.Reset();
    for (const FName &Key : CharacterKeys)
    {
        if (const FWornGear *Worn = WornGear.Find(Key))
        {
            RunStartWornGear.Add(Key, *Worn);
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: %d worn-gear record(s) kept as the run found them; a quit puts them back (D-219)"),
           RunStartWornGear.Num());
}

void UPoolSubsystem::CloseRun(EPoolRunEnding Ending)
{
    if (!bRunLayerActive)
    {
        return;
    }
    const bool bKept = Ending == EPoolRunEnding::Kept;
    TakeBackRunSupply();  // Q-S6d: before the finds are counted, so the supply is never a find
    if (Ending != EPoolRunEnding::Quit)
    {
        // shortcut: an item swapped out (destroyed, CL-28b) also counts, so one find of that item can stay; count destroyed items if that ever matters.
        for (const TPair<FGuid, FPoolRunMark> &Pair : RunMarks)
        {
            const FRuntimeAttachedItem &Home = Pair.Value.HomeAttached;
            const FWeaponInventoryEntry *Weapon = Pair.Value.bOnRun ? FindWeaponInPool(Pair.Key) : nullptr;
            const FRingInventoryEntry *Adapter = Pair.Value.bOnRun && !Weapon ? FindRingInPool(Pair.Key) : nullptr;
            const FRuntimeAttachedItem *Now = Weapon ? &Weapon->AttachedItem : Adapter ? &Adapter->AttachedItem : nullptr;
            if (Now && (Home.IsCrystal() || Home.IsAugmentStone()) && !(*Now == Home))
            {
                ++RunStartItems.FindOrAdd(StatStone::Normalize(Home.Crystal.Id));
            }
        }
    }
    // D-297.5: only a quit takes the finds back (ER-65b); a wipe keeps every unused item, as a kept run does.
    if (Ending == EPoolRunEnding::Quit)
    {
        TakeRunFoundItems();  // Q-439, D-176
    }
    const TMap<FName, FWornGear> RunStart = MoveTemp(RunStartWornGear);
    if (Ending == EPoolRunEnding::Lost)
    {
        // D-219; D-300: a quit restores the run-start gear instead
        for (const TPair<FName, FWornGear> &Start : RunStart)
        {
            ApplyLostRunTierDrop(Start.Key);
        }
    }
    SettleRunSkills(Ending);
    // D-219, D-221
    TSet<FGuid> WornNow;
    if (bKept)
    {
        for (const TPair<FName, FWornGear> &Record : WornGear)
        {
            WornNow.Append(Record.Value.GetPieceIDs());
        }
    }
    TSet<FGuid> RunOnly;
    for (const TPair<FGuid, FPoolRunMark> &Mark : RunMarks)
    {
        if (Mark.Value.bRunOnly)
        {
            RunOnly.Add(Mark.Key);
        }
    }
    EndRunLayer(/*bKeepUpgrades=*/bKept, /*bKeepRunSockets=*/Ending != EPoolRunEnding::Quit, WornNow);
    if (Ending != EPoolRunEnding::Quit)
    {
        // S-25
        TSet<FGuid> Dropped;
        for (const FGuid &ID : RunOnly)
        {
            if (!FindWeaponInPool(ID) && !FindRingInPool(ID) && !FindEvolutionInPool(ID) && !FindApparelInPool(ID))
            {
                Dropped.Add(ID);
            }
        }
        PutBackDroppedWornPieces(RunStart, Dropped);
        // D-288: the Gate's spells fill a Refractor's innate places for the run only.
        for (const FName &Key : RunInnatePicks)
        {
            const FWornGear *Start = RunStart.Find(Key);
            FWornGear *Now = WornGear.Find(Key);
            if (Start && Now)
            {
                Now->InnateSpells = Start->InnateSpells;
                OnWornGearChanged.Broadcast(Key);
            }
        }
        RunInnatePicks.Reset();
        return;
    }
    // D-219
    int32 PutBack = 0;
    for (const TPair<FName, FWornGear> &Start : RunStart)
    {
        const FWornGear *Now = WornGear.Find(Start.Key);
        if (Now && Now->SameAs(Start.Value))
        {
            continue;
        }
        WornGear.Add(Start.Key, Start.Value);
        OnWornGearChanged.Broadcast(Start.Key);
        ++PutBack;
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run quit: %d worn-gear record(s) put back as the run found them (D-219)"), PutBack);
}

int32 UPoolSubsystem::PutBackDroppedWornPieces(const TMap<FName, FWornGear> &RunStart, const TSet<FGuid> &Dropped)
{
    const auto IsOwned = [&Dropped](const FGuid &ID) { return !Dropped.Contains(ID); };
    const auto InPool = [this](const FGuid &ID)
    { return FindWeaponInPool(ID) || FindRingInPool(ID) || FindEvolutionInPool(ID) || FindApparelInPool(ID); };
    int32 Changed = 0;
    TArray<FName> ChangedKeys;
    for (TPair<FName, FWornGear> &Record : WornGear)
    {
        const FName Key = Record.Key;
        FWornGear &Now = Record.Value;
        const FWornGear *Start = RunStart.Find(Key);
        // Not if the run moved it to another of this character's places: one piece, one place.
        const auto CanPutBack = [this, Key, &Now, &IsOwned, &InPool](const FGuid &ID)
        {
            const FName Wearer = GetWearer(ID);
            return ID.IsValid() && IsOwned(ID) && InPool(ID) && (Wearer.IsNone() || Wearer == Key) &&
                   !Now.GetPieceIDs().Contains(ID);
        };
        TArray<FGuid> PutBack;
        int32 ChangedHere = 0;
        for (int32 Index = 0; Index < Now.Equipment.Num(); ++Index)
        {
            FLoadoutSlot &Place = Now.Equipment[Index];
            if (IsOwned(Place.GearID) && IsOwned(Place.OffHandID))
            {
                continue;
            }
            const FLoadoutSlot *Before = Start ? Start->GetEntry(Index) : nullptr;
            const bool bOffHandBack = Before && (!Before->OffHandID.IsValid() || (Before->OffHandID == Place.OffHandID && IsOwned(Place.OffHandID)) ||
                                                 CanPutBack(Before->OffHandID));
            if (Before && CanPutBack(Before->GearID) && bOffHandBack)
            {
                Place = *Before;
                PutBack.Add(Before->GearID);
            }
            else if (IsOwned(Place.GearID))
            {
                Place.OffHandID.Invalidate();
                Place.OffHand = FGearInstance();
            }
            else
            {
                Place = FLoadoutSlot();
            }
            ++ChangedHere;
        }
        if (!IsOwned(Now.EvolutionID))
        {
            const bool bBefore = Start && CanPutBack(Start->EvolutionID);
            Now.EvolutionID = bBefore ? Start->EvolutionID : FGuid();
            Now.EvolutionSpells = bBefore ? Start->EvolutionSpells : TArray<TObjectPtr<USpellData>>();
            if (bBefore)
            {
                PutBack.Add(Start->EvolutionID);
            }
            ++ChangedHere;
        }
        ChangedHere += Now.Apparel.RemoveAll([&IsOwned](const FGuid &ID) { return !IsOwned(ID); });
        if (!IsOwned(Now.ActiveGearID))
        {
            const FLoadoutSlot *Primary = Now.GetEntry(WornGearLayout::PRIMARY_INDEX);
            Now.ActiveGearID = Primary ? Primary->GearID : FGuid();
            ++ChangedHere;
        }
        if (ChangedHere == 0)
        {
            continue;
        }
        for (const FGuid &ID : PutBack)
        {
            SetWearer(ID, Key);
        }
        UE_LOG(LogTemp, Log, TEXT("[Pool] %s: %d worn place(s) named a dropped run piece; %d put back as the run began, the rest emptied (S-25)"),
               *FPaths::GetBaseFilename(Key.ToString()), ChangedHere, PutBack.Num());
        ChangedKeys.Add(Key);
        Changed += ChangedHere;
    }
    // After the loop: a listener may write WornGear.
    for (const FName &Key : ChangedKeys)
    {
        OnWornGearChanged.Broadcast(Key);
    }
    return Changed;
}

int32 UPoolSubsystem::SettleRunSkills(EPoolRunEnding Ending)
{
    const bool bKeepsFound = Ending != EPoolRunEnding::Quit;
    const bool bDropsTier = Ending == EPoolRunEnding::Lost;  // D-300: a quit keeps the run-start tiers
    int32 Kept = 0;
    int32 Lowered = 0;
    for (TPair<FName, FPoolSkills> &Pair : RunStartSkills)
    {
        const FPoolSkills *Run = CharacterSkills.Find(Pair.Key);
        const FWornGear *Worn = WornGear.Find(Pair.Key);
        if (!Run || !Worn)
        {
            continue;
        }
        const TSet<const UObject *> Slotted = GetSlottedSkills(*Worn);
        SettleRunSkillList(Pair.Value.Spells, Run->Spells, Slotted, bKeepsFound, bDropsTier, InventoryConstants::MAX_LEARNED_SPELLS,
                           [](const FSpellInstance &I) -> const UObject * { return I.Spell; }, Kept, Lowered);
        SettleRunSkillList(Pair.Value.Abilities, Run->Abilities, Slotted, bKeepsFound, bDropsTier, InventoryConstants::MAX_LEARNED_ABILITIES,
                           [](const FAbilityInstance &I) -> const UObject * { return I.Ability; }, Kept, Lowered);
    }
    if (!RunStartSkills.IsEmpty())
    {
        UE_LOG(LogTemp, Log, TEXT("[Pool] Run skills settled (D-224): %d slotted found skill(s) kept, %d slotted skill(s) drop %d tier(s)"),
               Kept, Lowered, GearTierLoss::RANKS_LOST_ON_LOST_RUN);
    }
    return Kept;
}

int32 UPoolSubsystem::HandOverRunLearnedSkills(FName FromKey, FName ToKey, const TArray<const UObject *> &RunOnly, EPoolRunEnding Ending)
{
    const FPoolSkills *From = CharacterSkills.Find(FromKey);
    // only a run list that began tells what was learned in the run; without one, all it holds is its asset's own (Q-S83)
    const FPoolSkills *FromHub = RunStartSkills.Find(FromKey);
    const FWornGear *FromWorn = WornGear.Find(FromKey);
    FPoolSkills *ToHub = RunStartSkills.Find(ToKey);
    FPoolSkills *To = ToHub ? ToHub : CharacterSkills.Find(ToKey);
    if (FromKey == ToKey || !From || !FromHub || !FromWorn || !To)
    {
        return 0;
    }
    // S-85b: learned in the run (not its own, not its kit's) and new to the host, so the Lost tier drop never lowers the host's own copy (Q-361c)
    const auto LearnedHere = [&RunOnly](const UObject *Skill, bool bInFromHub, bool bHostKnows)
    {
        return Skill && !RunOnly.Contains(Skill) && !bInFromHub && !bHostKnows;
    };
    TArray<FSpellInstance> Spells;
    for (const FSpellInstance &I : From->Spells)
    {
        const auto Same = [&I](const FSpellInstance &O) { return O.Spell == I.Spell; };
        if (LearnedHere(I.Spell, FromHub->Spells.ContainsByPredicate(Same), To->Spells.ContainsByPredicate(Same)))
        {
            Spells.Add(I);
        }
    }
    TArray<FAbilityInstance> Abilities;
    for (const FAbilityInstance &I : From->Abilities)
    {
        const auto Same = [&I](const FAbilityInstance &O) { return O.Ability == I.Ability; };
        if (LearnedHere(I.Ability, FromHub->Abilities.ContainsByPredicate(Same), To->Abilities.ContainsByPredicate(Same)))
        {
            Abilities.Add(I);
        }
    }
    // ER-65h (Q-525): the same rule as the host's own found skills: only slotted ones, none on a quit, 3 tiers off (never below F) out of wipes
    const TSet<const UObject *> Slotted = GetSlottedSkills(*FromWorn);
    int32 Given = 0;
    int32 Lowered = 0;
    SettleRunSkillList(To->Spells, Spells, Slotted, Ending != EPoolRunEnding::Quit, Ending == EPoolRunEnding::Lost, InventoryConstants::MAX_LEARNED_SPELLS,
                       [](const FSpellInstance &I) -> const UObject * { return I.Spell; }, Given, Lowered);
    SettleRunSkillList(To->Abilities, Abilities, Slotted, Ending != EPoolRunEnding::Quit, Ending == EPoolRunEnding::Lost, InventoryConstants::MAX_LEARNED_ABILITIES,
                       [](const FAbilityInstance &I) -> const UObject * { return I.Ability; }, Given, Lowered);
    UE_LOG(LogTemp, Log, TEXT("[Pool] %s leaves at the run's end (%s): %d of %d skill(s) learned in the run go to %s's %s list (slotted only, Q-525), %d lowered %d tier(s)"),
           *FromKey.ToString(), Ending == EPoolRunEnding::Lost ? TEXT("lost") : Ending == EPoolRunEnding::Quit ? TEXT("quit") : TEXT("kept"), Given, Spells.Num() + Abilities.Num(), *ToKey.ToString(), ToHub ? TEXT("hub") : TEXT("own"),
           Lowered, GearTierLoss::RANKS_LOST_ON_LOST_RUN);
    if (Given > 0)
    {
        OnPoolSkillsChanged.Broadcast(ToKey);
    }
    return Given;
}

int32 UPoolSubsystem::ApplyLostRunTierDrop(FName CharacterKey)
{
    const FWornGear *Worn = WornGear.Find(CharacterKey);
    if (!Worn)
    {
        return 0;
    }
    int32 Dropped = 0;
    for (const FGuid &ID : Worn->GetPieceIDs())
    {
        if (const FWeaponInventoryEntry *Weapon = FindWeaponInPool(ID))
        {
            FWeaponInventoryEntry Lowered = *Weapon;
            if (DropLostRunTier(Lowered))
            {
                UpdateWeapon(Lowered);
                ++Dropped;
            }
        }
        else if (const FRingInventoryEntry *Adapter = FindRingInPool(ID))
        {
            FRingInventoryEntry Lowered = *Adapter;
            if (DropLostRunTier(Lowered))
            {
                UpdateRing(Lowered);
                ++Dropped;
            }
        }
        else if (const FEvolutionInventoryEntry *Evolution = FindEvolutionInPool(ID))
        {
            FEvolutionInventoryEntry Lowered = *Evolution;
            if (DropLostRunTier(Lowered))
            {
                UpdateEvolution(Lowered);
                ++Dropped;
            }
        }
        else if (FApparelEntry *Apparel = OwnedApparel.FindByPredicate([&ID](const FApparelEntry &E) { return E.PersistentID == ID; }))
        {
            if (DropLostRunTier(*Apparel))
            {
                OnPoolGearChanged.Broadcast(ID);
                ++Dropped;
            }
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Lost run: %s's %d worn piece(s) drop %d tier(s), never below F (D-219)"),
           *FPaths::GetBaseFilename(CharacterKey.ToString()), Dropped, GearTierLoss::RANKS_LOST_ON_LOST_RUN);
    return Dropped;
}

TMap<FCrystalId, int32> UPoolSubsystem::CountHeldItems() const
{
    TMap<FCrystalId, int32> Held;
    for (const TMap<FCrystalId, int32> *Stacks : {&Crystals, &Stones})
    {
        for (const TPair<FCrystalId, int32> &Stack : *Stacks)
        {
            Held.FindOrAdd(Stack.Key) += Stack.Value;
        }
    }
    for (const TPair<FName, FPoolPouch> &Pouch : Pouches)
    {
        for (const TPair<FCrystalId, int32> &Stack : Pouch.Value.Stacks)
        {
            Held.FindOrAdd(Stack.Key) += Stack.Value;
        }
    }
    return Held;
}

int32 UPoolSubsystem::TakeRunFoundItems()
{
    if (!bRunLayerActive)
    {
        return 0;
    }
    // shortcut: counted for the whole party, so which pouch loses a found item is by pouch order, not by who found it; keep a count per pouch if that ever matters.
    TArray<FName> PouchKeys;
    Pouches.GetKeys(PouchKeys);
    int32 Taken = 0;
    bool bStorageChanged = false;
    for (const TPair<FCrystalId, int32> &Held : CountHeldItems())
    {
        int32 Found = Held.Value - RunStartItems.FindRef(Held.Key);
        for (int32 Index = 0; Index < PouchKeys.Num() && Found > 0; ++Index)
        {
            const int32 FromPouch = TakeCarried(PouchKeys[Index], Held.Key, Found);
            Found -= FromPouch;
            Taken += FromPouch;
        }
        if (Found > 0)
        {
            const int32 FromStorage = TakeStored(Held.Key, Found);
            Taken += FromStorage;
            bStorageChanged |= FromStorage > 0;
        }
    }
    if (bStorageChanged)
    {
        OnPoolItemsChanged.Broadcast();
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: the run was quit, %d item(s) found in it are taken back (D-176)"), Taken);
    return Taken;
}

void UPoolSubsystem::GiveRunSupply(FName CharacterKey, const FCrystalId &InId, int32 Count)
{
    const FCrystalId Id = StatStone::Normalize(InId);
    if (!bRunLayerActive || CharacterKey.IsNone() || Count <= 0 || Id.Type == ECrystalType::None)
    {
        return;
    }
    // S-38: a run-only member fights from the host's pouch, so its supply goes there, not into a pouch it can't use.
    const UPartySessionSubsystem *PartySession = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    const FName PouchKey = PartySession ? PartySession->GetPouchKey(CharacterKey) : CharacterKey;
    CarryOrStore(PouchKey, Id, Count);
    RunSupplyItems.FindOrAdd(Id) += Count;
    SetFightItem(PouchKey, Id, true);
    UE_LOG(LogTemp, Log, TEXT("[Pool] %s takes %d %s as run supply, into %s's pouch (Q-S6d)"), *FPaths::GetBaseFilename(CharacterKey.ToString()), Count,
           *ItemIdentity::GetDisplayName(Id), *FPaths::GetBaseFilename(PouchKey.ToString()));
}

void UPoolSubsystem::HoldHomeItems(FName CharacterKey, TConstArrayView<FCrystalId> Picks)
{
    const UGameInstance *GI = GetGameInstance();
    const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    if (!bRunLayerActive || CharacterKey.IsNone() || (PartySession && PartySession->GetPouchKey(CharacterKey) != CharacterKey))
    {
        return;
    }
    // D-297.1: each picked kind is capped by its tier, the Void Market's extra supply on top.
    const UVoidMarketSubsystem *Market = GI ? GI->GetSubsystem<UVoidMarketSubsystem>() : nullptr;
    const int32 ExtraSupply = Market ? Market->GetExtraItemSupply() : 0;
    TMap<FCrystalId, int32> Bring;
    for (const FCrystalId &Pick : Picks)
    {
        const FCrystalId Id = StatStone::Normalize(Pick);
        Bring.Add(Id, StartKitRules::GetStartItemCap(Id.Tier) + ExtraSupply);
    }
    // shortcut: a stack moved home whole loses its fight-item pick and is re-picked on return only while the pouch has a free slot; keep the picks if that matters.
    const TMap<FCrystalId, int32> Stacks = GetPouch(CharacterKey).Stacks;
    TMap<FCrystalId, int32> &Held = RunHomeHold.FindOrAdd(CharacterKey);
    int32 Brought = 0;
    int32 HeldCount = 0;
    for (const TPair<FCrystalId, int32> &Stack : Stacks)
    {
        const int32 Keep = FMath::Clamp(Bring.FindRef(Stack.Key), 0, Stack.Value);
        const int32 Home = Stack.Value - Keep;
        if (Home > 0 && MoveToStorage(CharacterKey, Stack.Key, Home))
        {
            Held.FindOrAdd(Stack.Key) += Home;
            HeldCount += Home;
        }
        if (Keep > 0)
        {
            SetFightItem(CharacterKey, Stack.Key, true);
            Brought += Keep;
        }
    }
    // S-71 (D-297.1): a pick the pouch can't fill comes from home storage, never from what another member holds home for this run
    for (const TPair<FCrystalId, int32> &Want : Bring)
    {
        const int32 Free = GetStoredCount(Want.Key) - GetRunHeldCount(Want.Key);
        const int32 Pull = FMath::Min(Want.Value - Stacks.FindRef(Want.Key), Free);
        if (Pull > 0 && MoveToCarried(CharacterKey, Want.Key, Pull))
        {
            SetFightItem(CharacterKey, Want.Key, true);
            RunStoragePull.FindOrAdd(CharacterKey).FindOrAdd(Want.Key) += Pull;  // S-73: back to storage at the run's end
            Brought += Pull;
        }
    }
    if (Held.IsEmpty())
    {
        RunHomeHold.Remove(CharacterKey);
    }
    OnPoolItemsChanged.Broadcast();
    UE_LOG(LogTemp, Log, TEXT("[Pool] %s brings %d starting item(s) from its inventory; %d wait at home (D-297)"),
           *FPaths::GetBaseFilename(CharacterKey.ToString()), Brought, HeldCount);
}

int32 UPoolSubsystem::GetRunHeldCount(const FCrystalId &Id) const
{
    int32 Held = 0;
    for (const TPair<FName, TMap<FCrystalId, int32>> &Hold : RunHomeHold)
    {
        Held += Hold.Value.FindRef(Id);
    }
    return Held;
}

namespace PoolRunLayerStorage
{
    TMap<FCrystalId, int32> LessRunHeld(const UPoolSubsystem &Pool, TMap<FCrystalId, int32> Free)
    {
        for (TMap<FCrystalId, int32>::TIterator It = Free.CreateIterator(); It; ++It)
        {
            It.Value() -= Pool.GetRunHeldCount(It.Key());
            if (It.Value() <= 0)
            {
                It.RemoveCurrent();
            }
        }
        return Free;
    }
}

TMap<FCrystalId, int32> UPoolSubsystem::GetFreeStoredCrystals() const
{
    return PoolRunLayerStorage::LessRunHeld(*this, GetCrystals());
}

TMap<FCrystalId, int32> UPoolSubsystem::GetFreeStoredStones() const
{
    return PoolRunLayerStorage::LessRunHeld(*this, Stones);
}

int32 UPoolSubsystem::ReturnHomeHold()
{
    // S-73 (Q-S73): first, what the run brought from home storage and didn't use goes back to storage (before the held items
    // refill the pouch, so they aren't counted as brought)
    int32 Stored = 0;
    for (const TPair<FName, TMap<FCrystalId, int32>> &Pouch : RunStoragePull)
    {
        for (const TPair<FCrystalId, int32> &Stack : Pouch.Value)
        {
            const int32 Back = FMath::Min(Stack.Value, GetCarriedCount(Pouch.Key, Stack.Key));
            Stored += Back > 0 && MoveToStorage(Pouch.Key, Stack.Key, Back) ? Back : 0;
        }
    }
    UE_CLOG(!RunStoragePull.IsEmpty(), LogTemp, Log, TEXT("[Pool] Run end: %d item(s) brought from home storage go back there (S-73)"), Stored);
    RunStoragePull.Reset();
    int32 Returned = 0;
    for (const TPair<FName, TMap<FCrystalId, int32>> &Pouch : RunHomeHold)
    {
        for (const TPair<FCrystalId, int32> &Stack : Pouch.Value)
        {
            const int32 Back = FMath::Min(Stack.Value, GetStoredCount(Stack.Key));
            if (Back > 0 && MoveToCarried(Pouch.Key, Stack.Key, Back))
            {
                Returned += Back;
            }
            else if (Back > 0)
            {
                UE_LOG(LogTemp, Warning, TEXT("[Pool] %s: %d held %s could not go back into the pouch; they stay in home storage"),
                       *FPaths::GetBaseFilename(Pouch.Key.ToString()), Back, *ItemIdentity::GetDisplayName(Stack.Key));
            }
            UE_CLOG(Back < Stack.Value, LogTemp, Warning, TEXT("[Pool] %s: %d of %d held %s were not in storage to give back"),
                    *FPaths::GetBaseFilename(Pouch.Key.ToString()), Stack.Value - Back, Stack.Value, *ItemIdentity::GetDisplayName(Stack.Key));
        }
    }
    UE_CLOG(!RunHomeHold.IsEmpty(), LogTemp, Log, TEXT("[Pool] Run end: %d held item(s) back in their pouches (D-297)"), Returned);
    RunHomeHold.Reset();
    return Returned;
}

void UPoolSubsystem::UseRunSupply(const FCrystalId &InId, int32 Count)
{
    int32 *Left = RunSupplyItems.Find(StatStone::Normalize(InId));
    if (Left && Count > 0)
    {
        *Left = FMath::Max(0, *Left - Count);
    }
}

int32 UPoolSubsystem::TakeBackRunSupply()
{
    if (!bRunLayerActive || RunSupplyItems.IsEmpty())
    {
        return 0;
    }
    TArray<FName> PouchKeys;
    Pouches.GetKeys(PouchKeys);
    const TMap<FCrystalId, int32> Held = CountHeldItems();
    int32 Taken = 0;
    bool bStorageChanged = false;
    for (const TPair<FCrystalId, int32> &Supply : RunSupplyItems)
    {
        // Never below the run's start count: a supply item that left some other way doesn't cost a home item.
        int32 Left = FMath::Min(Supply.Value, Held.FindRef(Supply.Key) - RunStartItems.FindRef(Supply.Key));
        for (int32 Index = 0; Index < PouchKeys.Num() && Left > 0; ++Index)
        {
            const int32 FromPouch = TakeCarried(PouchKeys[Index], Supply.Key, Left);
            Left -= FromPouch;
            Taken += FromPouch;
        }
        if (Left > 0)
        {
            const int32 FromStorage = TakeStored(Supply.Key, Left);
            Taken += FromStorage;
            bStorageChanged |= FromStorage > 0;
        }
    }
    RunSupplyItems.Reset();
    if (bStorageChanged)
    {
        OnPoolItemsChanged.Broadcast();
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: %d unused run supply item(s) taken back (Q-S6d)"), Taken);
    return Taken;
}

int32 UPoolSubsystem::StoreRunFoundItems()
{
    if (!bRunLayerActive)
    {
        return 0;
    }
    // shortcut: counted for the whole party, as TakeRunFoundItems; a find that already went to storage (a full pouch) still counts, so an item carried from before the run may go to storage in its place (never lost).
    TArray<FName> PouchKeys;
    Pouches.GetKeys(PouchKeys);
    int32 Moved = 0;
    for (const TPair<FCrystalId, int32> &Held : CountHeldItems())
    {
        int32 Found = Held.Value - RunStartItems.FindRef(Held.Key);
        for (int32 Index = 0; Index < PouchKeys.Num() && Found > 0; ++Index)
        {
            const int32 Carried = FMath::Min(Found, GetCarriedCount(PouchKeys[Index], Held.Key));
            if (Carried > 0 && MoveToStorage(PouchKeys[Index], Held.Key, Carried))
            {
                Found -= Carried;
                Moved += Carried;
            }
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: the run ended, %d item(s) found in it go to home storage (D-097)"), Moved);
    return Moved;
}

FName UPoolSubsystem::GetDefinitionKey(const UObject *Definition)
{
    return Definition ? FName(*Definition->GetPathName()) : NAME_None;
}

bool UPoolSubsystem::FindRememberedTier(const UObject *Definition, EItemTier &OutTier) const
{
    const EItemTier *Remembered = UpgradeMemory.Find(GetDefinitionKey(Definition));
    if (!Remembered)
    {
        return false;
    }
    OutTier = *Remembered;
    return true;
}

bool UPoolSubsystem::RememberTier(const UObject *Definition, EItemTier Tier)
{
    const FName Key = GetDefinitionKey(Definition);
    if (Key.IsNone())
    {
        return false;
    }
    EItemTier *Remembered = UpgradeMemory.Find(Key);
    if (Remembered && TierHelpers::GetTierValue(*Remembered) >= TierHelpers::GetTierValue(Tier))
    {
        return false;
    }
    UpgradeMemory.Add(Key, Tier);
    UE_LOG(LogTemp, Log, TEXT("[Pool] Run layer: %s remembered at %s for the next run (D-097)"), *GetNameSafe(Definition),
           *TierHelpers::GetTierName(Tier));
    return true;
}

bool UPoolSubsystem::RememberRunOnlyTier(const FGuid &GearID)
{
    if (const FWeaponInventoryEntry *Weapon = FindWeaponInPool(GearID))
    {
        return RememberTier(Weapon->Weapon, Weapon->Tier);
    }
    if (const FRingInventoryEntry *Adapter = FindRingInPool(GearID))
    {
        return RememberTier(Adapter->Ring, Adapter->Tier);
    }
    if (const FEvolutionInventoryEntry *Evolution = FindEvolutionInPool(GearID))
    {
        return RememberTier(Evolution->Item, Evolution->Tier);
    }
    return false;
}

void UPoolSubsystem::NoteRunGearRemoved(const FGuid &GearID)
{
    const FPoolRunMark *Mark = RunMarks.Find(GearID);
    if (!Mark)
    {
        return;
    }
    // Q-314c
    if (Mark->bRunOnly)
    {
        RememberRunOnlyTier(GearID);
    }
    RunMarks.Remove(GearID);
}

bool UPoolSubsystem::ApplyUpgradeMemory(FWeaponInventoryEntry &Entry) const
{
    return RaiseToRememberedTier(*this, Entry);
}

bool UPoolSubsystem::ApplyUpgradeMemory(FRingInventoryEntry &Entry) const
{
    return RaiseToRememberedTier(*this, Entry);
}

bool UPoolSubsystem::ApplyUpgradeMemory(FEvolutionInventoryEntry &Entry) const
{
    return RaiseToRememberedTier(*this, Entry);
}

FString UPoolSubsystem::GetRunLayerString() const
{
    int32 OnRun = 0;
    int32 RunOnly = 0;
    for (const TPair<FGuid, FPoolRunMark> &Pair : RunMarks)
    {
        OnRun += Pair.Value.bOnRun ? 1 : 0;
        RunOnly += Pair.Value.bRunOnly ? 1 : 0;
    }
    FString Out = FString::Printf(TEXT("[Pool] Run layer (B-314): %s; %d home piece(s) on the run, %d run-only piece(s); %d definition(s) remembered"),
                                  bRunLayerActive ? TEXT("open") : TEXT("closed"), OnRun, RunOnly, UpgradeMemory.Num());
    const auto NameOf = [this](const FGuid &ID) -> FString
    {
        if (const FWeaponInventoryEntry *Weapon = FindWeaponInPool(ID))
        {
            return FString::Printf(TEXT("weapon %s %s"), *GetNameSafe(Weapon->Weapon), *TierHelpers::GetTierName(Weapon->Tier));
        }
        if (const FRingInventoryEntry *Adapter = FindRingInPool(ID))
        {
            return FString::Printf(TEXT("adapter %s %s"), *GetNameSafe(Adapter->Ring), *TierHelpers::GetTierName(Adapter->Tier));
        }
        if (const FEvolutionInventoryEntry *Evolution = FindEvolutionInPool(ID))
        {
            return FString::Printf(TEXT("evolution %s %s"), *GetNameSafe(Evolution->Item), *TierHelpers::GetTierName(Evolution->Tier));
        }
        return TEXT("<no longer in the store>");
    };
    for (const TPair<FGuid, FPoolRunMark> &Pair : RunMarks)
    {
        if (Pair.Value.bRunOnly)
        {
            Out += FString::Printf(TEXT("\n  run-only: %s %s (%s)"), *NameOf(Pair.Key), *Pair.Key.ToString(),
                                   Pair.Value.bBought ? TEXT("bought: goes at run end, even worn") : TEXT("found: kept as hub gear only if worn at an extract or boss win"));
        }
    }
    for (const TPair<FCrystalId, int32> &Held : CountHeldItems())
    {
        const int32 Found = bRunLayerActive ? Held.Value - RunStartItems.FindRef(Held.Key) : 0;
        if (Found > 0)
        {
            Out += TEXT("\n") + FString::Printf(TEXT("  found in the run: %d %s (to storage at run end; taken back if the run is quit)"), Found, *ItemIdentity::GetDisplayName(Held.Key));
        }
    }
    for (const TPair<FName, EItemTier> &Remembered : UpgradeMemory)
    {
        Out += FString::Printf(TEXT("\n  remembered: %s at %s"), *FPaths::GetBaseFilename(Remembered.Key.ToString()),
                               *TierHelpers::GetTierName(Remembered.Value));
    }
    for (const TPair<FName, FWornGear> &Start : RunStartWornGear)
    {
        Out += FString::Printf(TEXT("\n  run start: %s wore %d piece(s) (put back if the run is quit)"),
                               *FPaths::GetBaseFilename(Start.Key.ToString()), Start.Value.GetPieceIDs().Num());
    }
    return Out;
}

#if !UE_BUILD_SHIPPING
namespace
{
    static FAutoConsoleCommandWithWorld GRunPrintKeptCmd(
        TEXT("wor.Run.PrintKept"),
        TEXT("B-314: the run layer (home pieces on the run, run-only gear dropped at run end) and the tiers remembered per gear definition (PIE debug)."),
        FConsoleCommandWithWorldDelegate::CreateLambda(
            [](UWorld *World)
            {
                const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
                const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
                if (!Pool)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[Pool] wor.Run.PrintKept: no pool subsystem (no PIE world?)."));
                    return;
                }
                UE_LOG(LogTemp, Log, TEXT("%s"), *Pool->GetRunLayerString());
            }));
}
#endif
