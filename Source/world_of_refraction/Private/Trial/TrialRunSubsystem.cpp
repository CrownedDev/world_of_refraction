
#include "Trial/TrialRunSubsystem.h"
#include "Trial/TrialMapLook.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Combat/TurnManager.h"
#include "Combat/WoRFightSubsystem.h"
#include "Combat/Mechanics/AreaWeatherData.h"
#include "Player/RunStateComponent.h"
#include "Character/OverCapRules.h"
#include "Memory/HiddenQuestSubsystem.h"
#include "Memory/CurseSubsystem.h"
#include "Memory/MemoryData.h"
#include "Trial/DefeatRules.h"
#include "WoRLog.h"

#include "Character/CharacterData.h"
#include "Debug/Inventory/TestSetDebug.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Inventory/InventoryData.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Loadout/Entries/FAbilityCollection.h"
#include "Loadout/Entries/FSpellCollection.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/FSavedLoadout.h"
#include "Loadout/LoadoutComponent.h"
#include "Misc/Paths.h"
#include "Merchant/MerchantInteractable.h"
#include "Merchant/MerchantStockRoll.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "UI/Menus/LoadingScreenSubsystem.h"
#include "UI/Trial/GateKitModel.h"
#include "UI/Trial/GateKitV5Model.h"
#include "Save/SaveSubsystem.h"
#include "Shop/MerchantShopSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "TimerManager.h"
#include "Combat/Presentation/FightEffectPreload.h"
#include "Combat/Presentation/ImpactVisualDefaults.h"
#include "Engine/StreamableManager.h"
#include "GAS/Abilities/WoRSkillAbilities.h"
#include "Trial/TrialData.h"
#include "Trial/TrialLoot.h"
#include "Trial/TrialPool.h"
#include "Trial/PrismDropPickup.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Currency/MentorTokens.h"
#include "Currency/CurrencyComponent.h"
#include "Player/WoRPlayerState.h"
#include "WoRGameNames.h"

namespace
{
    TAutoConsoleVariable<int32> CVarTrialSeed(
        TEXT("wor.Trial.Seed"),
        0,
        TEXT("Seed for every following trial run (0 = a fresh seed each run). Trial vendors roll their stock from it. ")
        TEXT("Copy the seed from the [TrialRun] log line to see the same stock again."));

    constexpr int32 TRIAL_NONZERO_SEED_FALLBACK = 1;

    TMap<FName, ECharacterClass> GetLocalPartyClasses(UGameInstance *GI)
    {
        TMap<FName, ECharacterClass> Members;
        const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
        if (const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr)
        {
            for (const FPartyMember &Member : Party->Members)
            {
                Members.Add(UPoolSubsystem::GetCharacterKey(Member),
                            Member.CharacterData ? Member.CharacterData->CharacterClass : ECharacterClass::Generic);
            }
        }
        Members.Remove(NAME_None);
        return Members;
    }

    // D-224, Q-523
    void BeginKitRunSkills(UPoolSubsystem &Pool, FName Key, const FClassDefaultLoadout &Kit)
    {
        TArray<const UObject *> Keep;
        if (const FWornGear *Worn = Pool.GetWornGear(Key))
        {
            Keep.Append(Worn->InnateSpells);
            Keep.Append(Worn->EvolutionSpells);
            for (const FBDElementSpellPool &BDPool : Worn->BDSpellPools)
            {
                Keep.Append(BDPool.Spells);
            }
        }
        for (const FClassDefaultPiece &Piece : Kit.Pieces)
        {
            Keep.Append(Piece.SkillPicks);
        }
        Pool.BeginRunSkills(Key, Keep, UTrialRunSubsystem::GetKitRunSkills(Kit));
    }

    // D-288: a member not yet spawned (a QA or in-run recruit) is banked from its asset, so its run skill list starts from what it knows.
    void BankAuthoredSkills(UPoolSubsystem &Pool, FName Key, const UInventoryData &Start)
    {
        FSpellCollection Spells;
        for (USpellData *Spell : Start.Spells)
        {
            if (Spell)
            {
                Spells.LearnSpell(Spell);
            }
        }
        FAbilityCollection Abilities;
        for (UAbilityData *Ability : Start.Abilities)
        {
            if (Ability)
            {
                Abilities.LearnAbility(Ability);
            }
        }
        Pool.BankSkills(Key, Spells.LearnedSpells, Abilities.LearnedAbilities);
    }

    bool HasKitContent(const FClassDefaultLoadout &Kit)
    {
        return !Kit.InnateSpellPicks.IsEmpty() || Kit.Pieces.ContainsByPredicate([](const FClassDefaultPiece &Piece) { return Piece.Piece != nullptr; });
    }

    // D-137, D-221
    void OpenRunLayerWithWornLoadouts(UGameInstance *GI, UPoolSubsystem &Pool,
                                      const TMap<FName, const FClassDefaultLoadout *> &Kits = {})
    {
        TSet<FName> MemberKeys;
        GetLocalPartyClasses(GI).GetKeys(MemberKeys);
        Pool.BeginRunLayer();
        Pool.SnapshotRunStartGear(MemberKeys);  // D-219
        TSet<FName> HomeWearers = MemberKeys;
        for (const TPair<FName, const FClassDefaultLoadout *> &Kit : Kits)
        {
            for (const FGuid &ID : Pool.WearClassDefaultKit(Kit.Key, *Kit.Value))
            {
                Pool.TakeOnRun(ID);
            }
            HomeWearers.Remove(Kit.Key);
            BeginKitRunSkills(Pool, Kit.Key, *Kit.Value);
            Pool.HoldHomeItems(Kit.Key, Kit.Value->ItemPicks);  // D-297.1, D-297.2
        }
        Pool.TakeHomeGearOnRun(HomeWearers);
    }

    int32 MakeFreshRunSeed()
    {
        const int32 NewSeed = static_cast<int32>(FGuid::NewGuid().A & static_cast<uint32>(MAX_int32));
        return NewSeed != 0 ? NewSeed : TRIAL_NONZERO_SEED_FALLBACK;
    }
}

void UTrialRunSubsystem::EnterTrial(UTrialData *Trial)
{
    if (!Trial)
    {
        UE_LOG(LogTemp, Warning, TEXT("[TrialRun] EnterTrial: null Trial — ignored."));
        return;
    }
    if (Trial->Level.IsNull())
    {
        UE_LOG(LogTemp, Warning, TEXT("[TrialRun] EnterTrial: '%s' has no Level authored — ignored."),
               *Trial->GetName());
        return;
    }

    if (UMerchantShopSubsystem *Shop = GetGameInstance()->GetSubsystem<UMerchantShopSubsystem>())
    {
        Shop->Close();
    }

    if (UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>())
    {
        PartySession->SetAllMembersFull();
    }
    StartRunGearAndGold();

    ActiveTrial = Trial;
    GatherTrialVendorPool();
    BeatenEncounters.Reset();
    FledEncounters.Reset();
    BeatenMiniBosses.Reset();
    FreePointSpots.Reset();  // D-289
    RunStartSpotBuys.Reset();
    EncounterRevivals.Reset();
    bHasRestStand = false;
    EndAbandonedPractice();
    bHasPendingReturnStand = false;
    bRunBossBeaten = false;
    RunWipes = 0;
    RunMainBossLosses = 0;
    LastRestSpot = NAME_None;
    DroppedPrisms = 0;
    RunTally = FRunPayout();
    bAtRestSpot = false;
    bLeavingEarly = false;
    bAbandoned = false;
    PayoutMultiplier = RunRewards::BASE_PAYOUT_MULTIPLIER;
    OtherPlayerDrops.Reset();
    PendingDuplicates.Reset();
    SeenKitTypes.Reset();
    LearnedIntel.Reset();
    DropEncounters.Reset();
    DropSpot = FVector::ZeroVector;
    bDropHasSpot = false;
    RunLevels.Reset();  // D-102
    UnspentLevels.Reset();
    FoundFeatures.Reset();
    RestoreRunStats(0, 0.0);
    ReturnSummary = FText::GetEmpty();  // S-98
    RunMemories.Reset();
    NotifyRunProgressChanged();
    PendingEncounterSources.Reset();
    PendingEnemyRanks.Reset();
    PendingFirstStrike = EFirstStrike::None;
    PendingFieldStrike = FFieldStrike();
    PendingZone = FEncounterZoneInfo();
    PendingTierSteps = 0;
    PendingEnemyTierSteps.Reset();
    PendingMiniBossSources.Reset();
    const int32 ForcedSeed = CVarTrialSeed.GetValueOnGameThread();
    RunSeed = ForcedSeed != 0 ? ForcedSeed : MakeFreshRunSeed();
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Entering trial '%s' -> %s (run seed %d; replay with: wor.Trial.Seed %d)"),
           *Trial->Name.ToString(), *Trial->Level.ToString(), RunSeed, RunSeed);
    ShowLoadingScreen();
    TravelTo(Trial->Level);
}

void UTrialRunSubsystem::StartRunGearAndGold()
{
    if (USaveSubsystem *Save = GetGameInstance()->GetSubsystem<USaveSubsystem>())
    {
        Save->ClearRunGold(GetGameInstance()->GetWorld());
    }
    // S-32 (Q-S31.1): the Starting Prisms upgrade; the wallet carries it through the travel as any run Gold (BankWallet)
    if (const UVoidMarketSubsystem *Market = GetGameInstance()->GetSubsystem<UVoidMarketSubsystem>())
    {
        RunRewards::PayRunStartToPlayers(GetGameInstance()->GetWorld(), Market->GetStartingRunPrisms());
    }
    // D-111, Q-314, D-137
    if (UPoolSubsystem *Pool = GetGameInstance()->GetSubsystem<UPoolSubsystem>())
    {
        Pool->EndRunLayer();
        Pool->ClearEvolutionBonds();  // D-285
        // D-221
        const UPartySessionSubsystem *Session = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
        if (const UParty *Party = Session ? Session->GetLocalParty() : nullptr)
        {
            for (const FPartyMember &Member : Party->Members)
            {
                const UInventoryData *Start = Member.CharacterData ? Member.CharacterData->Inventory : nullptr;
                if (Member.bRunOnly || !Start)
                {
                    continue;
                }
                FWornGear Innate;
                if (!Start->SavedLoadouts.IsEmpty())
                {
                    const FSavedLoadout &Authored = Start->SavedLoadouts[FMath::Clamp(Start->DefaultActiveLoadoutIndex, 0, Start->SavedLoadouts.Num() - 1)];
                    Innate = FCombatLoadout::CreateFromSavedLoadout(Authored).ToWornGear(Member.CharacterData->CharacterClass);
                }
                Innate.WheelPick.FieldSkill = Member.FieldSkill;
                Innate.WheelPick.FieldAttackIndex = Member.FieldAttackIndex;
                Innate.WheelPick.bPicked = Member.bFieldAttackPicked;
                BankAuthoredSkills(*Pool, UPoolSubsystem::GetCharacterKey(Member), *Start);
                if (Pool->SeedStartingGear(UPoolSubsystem::GetCharacterKey(Member), Start, Innate))
                {
                    UE_LOG(LogWoRLoadout, Warning, TEXT("[TrialRun] %s entered a trial with no worn record: its starting gear was seeded first"),
                           *Member.CharacterData->GetName());
                }
            }
        }
        // D-221, D-228
        TMap<FName, FClassDefaultLoadout> PickedKits;
        TSet<FName> RunOnlyKeys;
        const UClassDefaultLoadoutData *Table = ClassDefaultLoadouts.IsNull() ? nullptr : ClassDefaultLoadouts.LoadSynchronous();
        const UParty *KitParty = Session ? Session->GetLocalParty() : nullptr;
        for (const FPartyMember &Member : Table && KitParty ? KitParty->Members : TArray<FPartyMember>())
        {
            if (Member.bRunOnly)
            {
                RunOnlyKeys.Add(UPoolSubsystem::GetCharacterKey(Member));
            }
            const FClassDefaultLoadout *ClassKit = Table->Defaults.Find(Member.Picks.Class);
            if (ClassKit && Member.Picks.IsSet() && !Member.bRunOnly)
            {
                PickedKits.Add(UPoolSubsystem::GetCharacterKey(Member), Table->MakePickedGear(Member.Picks, ClassKit));
            }
        }
        const TMap<FName, ECharacterClass> PartyClasses = GetLocalPartyClasses(GetGameInstance());
        // D-288: filled before the pointers below are taken, so none moves.
        TMap<FName, FClassDefaultLoadout> GateKits;
        for (const TPair<FName, ECharacterClass> &Member : PartyClasses)
        {
            const FClassDefaultLoadout *Base = PickedKits.Find(Member.Key);
            if (const FClassDefaultLoadout *Start = StartKits.Find(Member.Key))
            {
                // S-33h-fix (D-306): a kit saved under the old budget starts on what its cells buy, as the Gate shows it
                const FClassDefaultLoadout Fitted = WoRGateKitV5::FitKitToCells(Member.Value, *Start, WoRGateKit::GetExtraCells(GetGameInstance()));
                GateKits.Add(Member.Key, UClassDefaultLoadoutData::ApplyStartKit(Base ? Base : FindClassDefaults(Member.Value), Fitted));
            }
            else if (Table && !RunOnlyKeys.Contains(Member.Key))
            {
                // D-288: no kit set, so the starter list's first picks over the picked or class kit: every run starts ready (a run-only recruit gets the same from MakeRecruitKit when it joins, S-83b).
                FStartKitPick DefaultPick = WoRGateKit::MakeDefaultPick(Member.Value, Table->StarterList);
                DefaultPick.ExtraCells = WoRGateKit::GetExtraCells(GetGameInstance());  // S-33f
                // D-297.1: its items are its inventory's first kinds.
                const TArray<FCrystalId> Owned = WoRGateKit::GetItemChoices(GetGameInstance(), Member.Key);
                DefaultPick.Items.Append(Owned.GetData(), FMath::Min(Owned.Num(), StartKitRules::DEFAULT_ITEM_KINDS));
                const FClassDefaultLoadout Default = UClassDefaultLoadoutData::MakeStartKit(Member.Value, DefaultPick);
                if (HasKitContent(Default))
                {
                    GateKits.Add(Member.Key, UClassDefaultLoadoutData::ApplyStartKit(Base ? Base : FindClassDefaults(Member.Value), Default));
                    UE_LOG(LogWoRLoadout, Log, TEXT("[TrialRun] %s has no Gate kit: it starts on the starter list's first picks (D-288)"), *Member.Key.ToString());
                }
            }
        }
        // OBSOLETE (D-297.3): D-292's free Refractor Energy Potions were added to every Caster's Gate kit here; gone, remove after PIE.
        TMap<FName, const FClassDefaultLoadout *> Kits;
        for (const TPair<FName, ECharacterClass> &Member : PartyClasses)
        {
            const FClassDefaultLoadout *Kit = GateKits.Find(Member.Key);
            Kit = Kit ? Kit : PickedKits.Find(Member.Key);
            if (Kit || (Kit = FindClassDefaults(Member.Value)) != nullptr)
            {
                Pool->ResetClassDefaultKit(Member.Key, *Kit);
                Kits.Add(Member.Key, Kit);
            }
        }
        OpenRunLayerWithWornLoadouts(GetGameInstance(), *Pool, Kits);
        // OBSOLETE (D-297.3): D-289 point 5's free Broken Darkness run crystals (WoRGateKit::PickBrokenDarknessCrystals + GiveRunSupply) were given here; gone, remove after PIE. ED-40b stays.
        GivePortalGear(*Pool);
        UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
        if (PartySession && !Kits.IsEmpty())
        {
            PartySession->PullWheelPicksFromPool();
        }
    }
}

void UTrialRunSubsystem::GivePortalGear(UPoolSubsystem &Pool)
{
    const UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
    const UParty *RunParty = PartySession ? PartySession->GetLocalParty() : nullptr;
    for (TPair<FName, FPortalBuys> &Buys : PortalBuys)
    {
        const bool bRuns = RunParty && RunParty->Members.ContainsByPredicate([&Buys](const FPartyMember &Member)
        {
            return UPoolSubsystem::GetCharacterKey(Member) == Buys.Key;
        });
        if (!bRuns)
        {
            continue;  // S-23: a benched companion's gear waits for the run it joins
        }
        for (UEquipmentDataBase *Piece : Buys.Value.Gear)
        {
            FGuid ID;
            if (UWeaponData *Weapon = Cast<UWeaponData>(Piece))
            {
                FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(Weapon);
                Entry.PersistentID = ID = FGuid::NewGuid();
                Pool.SetGearOwner(ID, Buys.Key);
                Pool.UpdateWeapon(Entry);
            }
            else if (URingData *Ring = Cast<URingData>(Piece))
            {
                FRingInventoryEntry Entry = FRingInventoryEntry::CreateFromRing(Ring);
                Entry.PersistentID = ID = FGuid::NewGuid();
                Pool.SetGearOwner(ID, Buys.Key);
                Pool.UpdateRing(Entry);
            }
            if (ID.IsValid() && Pool.MarkRunOnly(ID) && Pool.MarkRunBought(ID))
            {
                UE_LOG(LogWoRLoadout, Log, TEXT("[TrialRun] %s takes %s from the portal shop, run-only (D-289)"), *Buys.Key.ToString(), *GetNameSafe(Piece));
            }
        }
        Buys.Value.Gear.Reset();
    }
}

bool UTrialRunSubsystem::StartRecruitOnKit(const UCharacterData *Data, FName CharacterKey)
{
    UPoolSubsystem *Pool = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPoolSubsystem>() : nullptr;
    if (!Data || CharacterKey.IsNone() || !Pool || !Pool->IsRunLayerActive())
    {
        return false;
    }
    FClassDefaultLoadout RecruitKit;
    if (!MakeRecruitKit(Data->CharacterClass, RecruitKit))
    {
        return false;
    }
    const FClassDefaultLoadout *Kit = &RecruitKit;
    const UInventoryData *Start = Data->Inventory;
    if (!Pool->GetWornGear(CharacterKey) && Start && !Start->SavedLoadouts.IsEmpty())
    {
        const FSavedLoadout &Authored = Start->SavedLoadouts[FMath::Clamp(Start->DefaultActiveLoadoutIndex, 0, Start->SavedLoadouts.Num() - 1)];
        Pool->SetWornGear(CharacterKey, FCombatLoadout::CreateFromSavedLoadout(Authored).ToWornGear(Data->CharacterClass));
    }
    Pool->ResetClassDefaultKit(CharacterKey, *Kit);
    for (const FGuid &ID : Pool->WearClassDefaultKit(CharacterKey, *Kit))
    {
        Pool->TakeOnRun(ID);
    }
    // Q-S83: the kit's skills are known for the run, so its slotted skills stay (LoadoutRules drops unknown ones); run-only, never handed to the host
    if (!Pool->HasBankedSkills(CharacterKey))
    {
        if (Start)
        {
            BankAuthoredSkills(*Pool, CharacterKey, *Start);
        }
        else
        {
            Pool->BankSkills(CharacterKey, {}, {});
        }
    }
    BeginKitRunSkills(*Pool, CharacterKey, *Kit);
    UE_LOG(LogWoRLoadout, Log, TEXT("[TrialRun] %s joins the run from scratch on its class kit and its skills (D-239, Q-S83)"), *Data->GetName());
    return true;
}

TArray<const UObject *> UTrialRunSubsystem::GetKitRunSkills(const FClassDefaultLoadout &Kit)
{
    TArray<const UObject *> Starting;
    Starting.Append(Kit.StartingSkills);
    // D-288: the kit's slotted skills and a Gate kit's innate spells come from the fixed list, so they are known for the run.
    for (const FClassDefaultPiece &Piece : Kit.Pieces)
    {
        Starting.Append(Piece.SkillPicks);
    }
    Starting.Append(Kit.InnateSpellPicks);
    return Starting;
}

TArray<const UObject *> UTrialRunSubsystem::GetRecruitKitSkills(const UCharacterData *Data) const
{
    FClassDefaultLoadout Kit;
    return Data && MakeRecruitKit(Data->CharacterClass, Kit) ? GetKitRunSkills(Kit) : TArray<const UObject *>();
}

bool UTrialRunSubsystem::MakeRecruitKit(ECharacterClass Class, FClassDefaultLoadout &OutKit) const
{
    const FClassDefaultLoadout *ClassKit = FindClassDefaults(Class);
    if (!ClassKit)
    {
        return false;
    }
    OutKit = *ClassKit;
    // S-83b: the class kit alone can hold no weapon (a Generic's comes from the Gate pick), so the recruit got a stock weapon whose skills it didn't know
    const UClassDefaultLoadoutData *Table = ClassDefaultLoadouts.LoadSynchronous();
    const FClassDefaultLoadout Default = Table ? UClassDefaultLoadoutData::MakeStartKit(Class, WoRGateKit::MakeDefaultPick(Class, Table->StarterList))
                                               : FClassDefaultLoadout();
    if (HasKitContent(Default))
    {
        OutKit = UClassDefaultLoadoutData::ApplyStartKit(ClassKit, Default);
    }
    return true;
}

void UTrialRunSubsystem::SetGateChoice(int32 InVariationIndex, ETrialDifficulty InDifficulty)
{
    VariationIndex = InVariationIndex;
    TrialDifficulty = InDifficulty;
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Gate choice: variation %d, difficulty %s (enemy strength x%.2f, payout x%.2f)"),
           VariationIndex, *TrialGate::GetDifficultyName(TrialDifficulty).ToString(), GetEnemyStrengthMultiplier(),
           GetPayoutMultiplier());
}

const FTrialVariation *UTrialRunSubsystem::GetChosenVariation() const
{
    return ActiveTrial && ActiveTrial->Variations.IsValidIndex(VariationIndex) ? &ActiveTrial->Variations[VariationIndex] : nullptr;
}

void UTrialRunSubsystem::ExitTrial()
{
    if (HubLevel.IsNull())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[TrialRun] ExitTrial: HubLevel not configured (DefaultGame.ini) — ignored."));
        return;
    }
    FinishRun();
    ShowLoadingScreen();
    TravelTo(HubLevel);
}

void UTrialRunSubsystem::SettleRunAsQuit(bool bTravelIfAway)
{
    if (!IsRunActive())
    {
        return;
    }
    UE_LOG(LogWoR, Warning, TEXT("[TrialRun] The game closed during the run of '%s': settled as a quit (D-172, Q-408); the end would have paid %s, forfeited"),
           ActiveTrial ? *ActiveTrial->Name.ToString() : TEXT("<none>"), *RunRewards::GetPayoutString(GetRunEndPayout()));
    bAbandoned = true;
    FinishRun();
    const UWorld *World = GetGameInstance()->GetWorld();
    if (bTravelIfAway && !IsHubWorld(World) && !HubLevel.IsNull())
    {
        TravelTo(HubLevel);
    }
}

void UTrialRunSubsystem::FinishRun()
{
    if (IsRunActive())
    {
        // S-102: a quit mid-fight ends the run before the fight's world closes
        if (UTurnManager *Turns = WoRFight::Get<UTurnManager>(GetGameInstance()->GetWorld()))
        {
            Turns->RecordUnfinishedFightTime();
        }
        const TCHAR *Ending = bAbandoned ? TEXT("quit") : bRunBossBeaten ? TEXT("boss beaten") : IsRunLost() ? TEXT("out of wipes") : TEXT("left");
        UE_LOG(LogWoR, Log, TEXT("%s"), *GetRunTimeString(ActiveTrial ? ActiveTrial->Name.ToString() : FString(TEXT("<none>")), Ending, GetRunSeconds(),
                                                          RunFightsTimed, RunFightSeconds, GetBeatenEncounterCount(), RunItemsFound));
        const FText EndingName = bAbandoned       ? NSLOCTEXT("TrialRunReturn", "EndQuit", "quit")
                                 : bRunBossBeaten ? NSLOCTEXT("TrialRunReturn", "EndBoss", "boss beaten")
                                 : IsRunLost()    ? NSLOCTEXT("TrialRunReturn", "EndLost", "out of wipes")
                                                  : NSLOCTEXT("TrialRunReturn", "EndLeft", "left early");
        ReturnSummary = MakeReturnSummary(ActiveTrial ? ActiveTrial->Name : FText::GetEmpty(), EndingName, bAbandoned, RunFindLines, GetRunEndPayout());
    }
    // D-111, D-097, D-219
    if (UPoolSubsystem *Pool = GetGameInstance()->GetSubsystem<UPoolSubsystem>())
    {
        const EPoolRunEnding Ending = bAbandoned ? EPoolRunEnding::Quit : IsRunLost() ? EPoolRunEnding::Lost : EPoolRunEnding::Kept;
        // S-83b (D-152, Q-361c): a recruit's learned or found skills reach the host before CloseRun puts the hub lists back (Q-523),
        // by the host's own rule for found skills (S-85b, ER-65h): slotted only, none on a quit, 3 tiers off out of wipes
        const UPartySessionSubsystem *Session = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
        if (const UParty *Party = Session ? Session->GetLocalParty() : nullptr)
        {
            for (const FPartyMember &Member : Party->Members)
            {
                if (Member.bRunOnly)
                {
                    const FName RecruitKey = UPoolSubsystem::GetCharacterKey(Member);
                    Pool->HandOverRunLearnedSkills(RecruitKey, Session->GetHostKey(), GetRecruitKitSkills(Member.CharacterData), Ending);
                    Pool->PutBackRunStartSkillsFor(RecruitKey);  // S-92: its slotted kit skills stay behind (PA-15)
                }
            }
        }
        Pool->CloseRun(Ending);
    }
    if (UHiddenQuestSubsystem *Quests = GetGameInstance()->GetSubsystem<UHiddenQuestSubsystem>())
    {
        Quests->EndRun();
    }
    if (UCurseSubsystem *Curses = IsRunActive() ? GetGameInstance()->GetSubsystem<UCurseSubsystem>() : nullptr)
    {
        Curses->OnRunEnded();  // D-296.1
    }

    // S-23: the portal shop's buys are spent by the characters who ran; a companion left on the bench keeps its buys for its next run.
    TSet<FName> RanThisRun;
    if (UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>())
    {
        if (const UParty *RunParty = PartySession->GetLocalParty())
        {
            for (const FPartyMember &Member : RunParty->Members)
            {
                RanThisRun.Add(UPoolSubsystem::GetCharacterKey(Member));
            }
        }
        // D-237
        if (!bAbandoned)
        {
            KeepRunLevels();
        }
        // D-026
        PartySession->DismissRunMembers();
        PartySession->ClearAllMemberVitals();
        if (bAbandoned)
        {
            PartySession->PullWheelPicksFromPool();
        }
        PartySession->EmptyToLeader();  // D-291
    }
    if (USaveSubsystem *Save = GetGameInstance()->GetSubsystem<USaveSubsystem>())
    {
        Save->ClearRunGold(GetGameInstance()->GetWorld());
    }

    // D-006, D-103, D-189
    PayRunEnd(GetGameInstance()->GetWorld());

    // D-154, Q-361b
    if (bRunBossBeaten && !bAbandoned)  // D-176
    {
        WoRMentorTokens::PayPlayersTogether(GetGameInstance()->GetWorld(), MentorTokenRules::PER_COOP_RUN, TEXT("a co-op run finished"));
    }
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Exiting trial '%s' -> hub %s"),
           ActiveTrial ? *ActiveTrial->Name.ToString() : TEXT("<none>"),
           *HubLevel.ToString());
    ReleaseBattlePreload();
    ActiveTrial = nullptr;
    for (const FName &Ran : RanThisRun)
    {
        PortalBuys.Remove(Ran);  // D-289
    }
    TrialVendorPool.Reset();
    RunSeed = 0;
    VariationIndex = INDEX_NONE;
    TrialDifficulty = TrialGate::DEFAULT_DIFFICULTY;
    BeatenEncounters.Reset();
    FledEncounters.Reset();
    BeatenMiniBosses.Reset();
    FreePointSpots.Reset();  // D-289
    RunStartSpotBuys.Reset();
    EncounterRevivals.Reset();
    bHasRestStand = false;
    bHasPendingReturnStand = false;
    bRunBossBeaten = false;
    RunWipes = 0;
    RunMainBossLosses = 0;
    LastRestSpot = NAME_None;
    DroppedPrisms = 0;
    RunTally = FRunPayout();
    bAtRestSpot = false;
    bLeavingEarly = false;
    bAbandoned = false;
    PayoutMultiplier = RunRewards::BASE_PAYOUT_MULTIPLIER;
    OtherPlayerDrops.Reset();
    PendingDuplicates.Reset();
    SeenKitTypes.Reset();
    LearnedIntel.Reset();
    DropEncounters.Reset();
    DropSpot = FVector::ZeroVector;
    bDropHasSpot = false;
    RunLevels.Reset();  // D-102
    UnspentLevels.Reset();
    FoundFeatures.Reset();
    RestoreRunStats(0, 0.0);
    RunMemories.Reset();
    RunKeptLoads.Reset();  // S-103
    NotifyRunProgressChanged();
    PendingEncounterSources.Reset();
    PendingEnemyRanks.Reset();
    PendingFirstStrike = EFirstStrike::None;
    PendingFieldStrike = FFieldStrike();
    PendingZone = FEncounterZoneInfo();
    PendingTierSteps = 0;
    PendingEnemyTierSteps.Reset();
    PendingMiniBossSources.Reset();
    PendingBattleParty.Reset();
    PendingOpposingParty.Reset();
    EncounterReturnLevel = nullptr;
    USaveSubsystem *ExitSave = GetGameInstance()->GetSubsystem<USaveSubsystem>();
    WoRHitchLog::Note(TEXT("run end: hand-over and save"));
    ExitSave->SaveNow(GetGameInstance()->GetWorld(), true);
    // Q-234d
    ExitSave->EndHandedOverRun();
}

void UTrialRunSubsystem::ExitTrialNextTick()
{
    UWorld *World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (HubLevel.IsNull() || !World)
    {
        UE_LOG(LogTemp, Error, TEXT("[TrialRun] ExitTrialNextTick: no HubLevel (DefaultGame.ini) or world - the run cannot end; returning to the trial instead."));
        ExitEncounter();
        return;
    }
    World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        if (IsRunActive())
        {
            ExitTrial();
        }
    }));
}

void UTrialRunSubsystem::EnterEncounter(UTrialData *Trial, const TArray<UCharacterData *> &BattleParty,
                                        const TArray<UCharacterData *> &OpposingParty, EAIDifficulty Difficulty,
                                        EEncounterRank Rank)
{
    bAtRestSpot = false;
    if (!Trial || Trial->EncounterLevel.IsNull())
    {
        UE_LOG(LogTemp, Warning, TEXT("[TrialRun] EnterEncounter: %s — ignored."),
               Trial ? TEXT("trial has no EncounterLevel authored") : TEXT("null Trial"));
        return;
    }
    if (BattleParty.Num() == 0 || OpposingParty.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("[TrialRun] EnterEncounter: empty roster (BattleParty %d, OpposingParty %d) — ignored."),
               BattleParty.Num(), OpposingParty.Num());
        return;
    }

    if (UMerchantShopSubsystem *Shop = GetGameInstance()->GetSubsystem<UMerchantShopSubsystem>())
    {
        Shop->Close();
    }

    PendingBattleParty = TArray<TObjectPtr<UCharacterData>>(BattleParty);
    PendingOpposingParty = TArray<TObjectPtr<UCharacterData>>(OpposingParty);
    PendingDifficulty = Difficulty;
    PendingRank = Rank;
    EncounterReturnLevel = Trial->Level;
    EndAbandonedPractice();
    // D-160
    UWorld *MapWorld = GetGameInstance()->GetWorld();
    const APlayerController *Leader = MapWorld && IsActiveTrialWorld(MapWorld) ? MapWorld->GetFirstPlayerController() : nullptr;
    const APawn *LeaderPawn = Leader ? Leader->GetPawn() : nullptr;
    if (LeaderPawn)
    {
        SetPendingFightSpot(LeaderPawn->GetActorLocation());
        // S-81, D-002: a won fight goes on where it began (a wipe moves it to the last rest spot, D-155)
        SetPendingReturnStand(LeaderPawn->GetActorTransform());
    }

    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Entering encounter %d v %d -> %s (return %s)"),
           BattleParty.Num(), OpposingParty.Num(), *Trial->EncounterLevel.ToString(), *EncounterReturnLevel.ToString());
    WoRFightEntryTiming::Begin();
    TravelTo(Trial->EncounterLevel);
}

void UTrialRunSubsystem::ExitEncounter()
{
    const TSoftObjectPtr<UWorld> ReturnLevel = !EncounterReturnLevel.IsNull() ? EncounterReturnLevel : HubLevel;
    if (ReturnLevel.IsNull())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[TrialRun] ExitEncounter: no return level (EncounterReturnLevel AND HubLevel unset) — ignored."));
        return;
    }

    PendingBattleParty.Reset();
    PendingOpposingParty.Reset();
    PendingEncounterSources.Reset();
    PendingEnemyRanks.Reset();
    PendingFirstStrike = EFirstStrike::None;
    PendingFieldStrike = FFieldStrike();
    PendingZone = FEncounterZoneInfo();
    PendingTierSteps = 0;
    PendingEnemyTierSteps.Reset();
    PendingMiniBossSources.Reset();
    PendingFightSpot = FVector::ZeroVector;
    bHasPendingFightSpot = false;
    EncounterReturnLevel = nullptr;

    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Exiting encounter -> %s (deferred one tick)%s"), *ReturnLevel.ToString(),
           bPracticeFight ? TEXT(", a practice fight: no save") : TEXT(""));

    UWorld *World = GetGameInstance()->GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Error, TEXT("[TrialRun] ExitEncounter: no world to defer through — ignored."));
        bPracticeFight = false;
        return;
    }
    World->GetTimerManager().SetTimerForNextTick(
        FTimerDelegate::CreateWeakLambda(this, [this, ReturnLevel]()
                                         {
                                             if (!bPracticeFight)
                                             {
                                                 WoRHitchLog::Note(TEXT("encounter exit: save"));  // S-105
                                                 GetGameInstance()->GetSubsystem<USaveSubsystem>()->SaveNow(GetGameInstance()->GetWorld(), true);
                                             }
                                             bPracticeFight = false;
                                             TravelTo(ReturnLevel);
                                         }));
}

bool UTrialRunSubsystem::IsPracticeFight(const UObject *WorldContext)
{
    const UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
    const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
    const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
    return Run && Run->IsPracticeFight();
}

void UTrialRunSubsystem::EndAbandonedPractice()
{
    if (bPracticeFight)
    {
        UE_LOG(LogWoR, Log, TEXT("[TrialRun] A practice fight left without End practice: cleared"));
        bPracticeFight = false;
        bHasPendingReturnStand = false;
    }
}

bool UTrialRunSubsystem::EnterPracticeEncounter()
{
    const UWorld *HereWorld = GetGameInstance()->GetWorld();
    if (HereWorld && HereWorld->GetNetMode() == NM_Client)
    {
        // shortcut: co-op guests can't start one (the host's travel takes the party); a guest's request RPC comes later.
        UE_LOG(LogWoR, Warning, TEXT("[TrialRun] Practice fight refused: only the host starts it"));
        return false;
    }
    if (IsRunActive())
    {
        UE_LOG(LogWoR, Warning, TEXT("[TrialRun] Practice fight refused: a trial run is active (the dummy is a hub thing)"));
        return false;
    }
    const UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
    const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
    const TArray<UCharacterData *> BattleParty = Party ? Party->GetLivingMemberCharacterData() : TArray<UCharacterData *>();
    if (BattleParty.Num() == 0)
    {
        UE_LOG(LogWoR, Warning, TEXT("[TrialRun] Practice fight refused: no living party member"));
        return false;
    }
    UCharacterData *Dummy = PracticeDummy.LoadSynchronous();
    if (PracticeLevel.IsNull() || !Dummy)
    {
        UE_LOG(LogWoR, Error, TEXT("[TrialRun] Practice fight refused: PracticeLevel (%s) or PracticeDummy (%s) unset or not loaded (DefaultGame.ini)"),
               *PracticeLevel.ToString(), *PracticeDummy.ToString());
        return false;
    }
    if (UMerchantShopSubsystem *Shop = GetGameInstance()->GetSubsystem<UMerchantShopSubsystem>())
    {
        Shop->Close();
    }

    PendingBattleParty = TArray<TObjectPtr<UCharacterData>>(BattleParty);
    PendingOpposingParty = {Dummy};
    PendingDifficulty = EAIDifficulty::Easy;
    PendingRank = EEncounterRank::Normal;  // D-091
    EncounterReturnLevel = nullptr;
    bPracticeFight = true;
    UWorld *HubWorld = GetGameInstance()->GetWorld();
    const APlayerController *Leader = HubWorld ? HubWorld->GetFirstPlayerController() : nullptr;
    if (const APawn *LeaderPawn = Leader ? Leader->GetPawn() : nullptr)
    {
        SetPendingReturnStand(LeaderPawn->GetActorTransform());
    }
    UE_LOG(LogWoR, Log, TEXT("[TrialRun] Practice fight: %d member(s) v %s -> %s"), BattleParty.Num(), *Dummy->GetName(),
           *PracticeLevel.ToString());
    TravelTo(PracticeLevel);
    return true;
}

int32 UTrialRunSubsystem::GetRunEarnedLevels(FName CharacterKey, EWorldPillar Pillar) const
{
    const FRunLevels *Levels = RunLevels.Find(CharacterKey);
    return Levels ? Levels->Get(Pillar) : 0;
}

void UTrialRunSubsystem::AddRunEarnedLevels(FName CharacterKey, EWorldPillar Pillar, int32 Count)
{
    if (!CharacterKey.IsNone() && Count > 0)
    {
        RunLevels.FindOrAdd(CharacterKey).For(Pillar) += Count;
    }
}

int32 UTrialRunSubsystem::GetRunLevelPurchases(FName CharacterKey) const
{
    const FRunLevels *Levels = RunLevels.Find(CharacterKey);
    return Levels ? Levels->Purchases : 0;
}

int32 UTrialRunSubsystem::GetRunOverCap(FName CharacterKey, EWorldPillar Pillar) const
{
    const FRunLevels *Levels = RunLevels.Find(CharacterKey);
    return Levels ? Levels->GetOver(Pillar) : 0;
}

bool UTrialRunSubsystem::AddRunOverCap(FName CharacterKey, EWorldPillar Pillar)
{
    if (CharacterKey.IsNone() || GetRunOverCap(CharacterKey, Pillar) >= OverCapRules::MAX_PER_PILLAR)
    {
        return false;
    }
    ++RunLevels.FindOrAdd(CharacterKey).OverFor(Pillar);
    return true;
}

void UTrialRunSubsystem::AddRunLevelPurchase(FName CharacterKey)
{
    if (!CharacterKey.IsNone())
    {
        ++RunLevels.FindOrAdd(CharacterKey).Purchases;
    }
}

void UTrialRunSubsystem::ForgetRunLevels(FName CharacterKey)
{
    RunLevels.Remove(CharacterKey);
    UnspentLevels.Remove(CharacterKey);
    NotifyRunProgressChanged();
}

int32 UTrialRunSubsystem::GetUnspentLevels(FName CharacterKey) const
{
    return UnspentLevels.FindRef(CharacterKey);
}

int32 UTrialRunSubsystem::GetTotalUnspentLevels() const
{
    int32 Total = 0;
    for (const TPair<FName, int32> &Pair : UnspentLevels)
    {
        Total += Pair.Value;
    }
    return Total;
}

void UTrialRunSubsystem::AddUnspentLevels(FName CharacterKey, int32 Count)
{
    if (Count > 0 && !CharacterKey.IsNone())
    {
        const int32 Waiting = UnspentLevels.FindOrAdd(CharacterKey) += Count;
        UE_LOG(LogTemp, Log, TEXT("[TrialRun] %s: +%d pillar level(s) to place at a rest spot (%d waiting): wor.Trial.Rest, Level up"),
               *FPaths::GetBaseFilename(CharacterKey.ToString()), Count, Waiting);
        NotifyRunProgressChanged();
    }
}

bool UTrialRunSubsystem::TakeUnspentLevel(FName CharacterKey)
{
    int32 *Waiting = UnspentLevels.Find(CharacterKey);
    if (!Waiting || *Waiting <= 0)
    {
        return false;
    }
    if (--*Waiting <= 0)
    {
        UnspentLevels.Remove(CharacterKey);
    }
    NotifyRunProgressChanged();
    return true;
}

bool UTrialRunSubsystem::RecordWipe(EEncounterRank Rank)
{
    ++RunWipes;
    if (DefeatRules::IsMainBoss(Rank))
    {
        ++RunMainBossLosses;
    }
    const bool bRunOver = DefeatRules::RunEnds(RunWipes, RunMainBossLosses);
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Wipe %d of %d (main-boss losses %d of %d)%s"), RunWipes, DefeatRules::MAX_WIPES_PER_RUN,
           RunMainBossLosses, DefeatRules::MAX_MAIN_BOSS_LOSSES_PER_RUN, bRunOver ? TEXT(": the run is over") : TEXT(""));
    return bRunOver;
}

int32 UTrialRunSubsystem::LoseRunPoints(FName CharacterKey, int32 MaxPoints)
{
    FRunLevels *Levels = RunLevels.Find(CharacterKey);
    int32 Taken = 0;
    EWorldPillar Pillar = EWorldPillar::Mind;
    while (Levels && Taken < MaxPoints && DefeatRules::PickPillarToLose(Levels->Mind, Levels->Body, Levels->Spirit, Pillar))
    {
        --Levels->For(Pillar);
        ++Taken;
    }
    return Taken;
}

void UTrialRunSubsystem::KeepRunLevels()
{
    UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
    // TODO(D-103 co-op): only this machine's party keeps its levels; a guest's members keep theirs in stage 5.
    UParty *Party = IsRunActive() && PartySession ? PartySession->GetLocalParty() : nullptr;
    if (!Party)
    {
        return;
    }
    for (FPartyMember &Member : Party->Members)
    {
        if (Member.bRunOnly || !Member.CharacterData)
        {
            continue;
        }
        const FRunLevels *Levels = RunLevels.Find(UPoolSubsystem::GetCharacterKey(Member));
        Member.KeptMind = Levels ? Levels->Mind : 0;
        Member.KeptBody = Levels ? Levels->Body : 0;
        Member.KeptSpirit = Levels ? Levels->Spirit : 0;
        Member.bHasKeptLevels = true;
        UE_LOG(LogTemp, Log, TEXT("[TrialRun] %s keeps Mind / Body / Spirit +%d / +%d / +%d (D-237)"), *Member.CharacterData->GetName(),
               Member.KeptMind, Member.KeptBody, Member.KeptSpirit);
    }
}

int32 UTrialRunSubsystem::TakeWipePoints(FName CharacterKey, int32 Points, FRandomStream &Stream)
{
    FRunLevels *Levels = RunLevels.Find(CharacterKey);
    int32 Taken = 0;
    while (Levels && Taken < Points)
    {
        TArray<EWorldPillar, TInlineAllocator<3>> Losable;
        for (const EWorldPillar Pillar : {EWorldPillar::Mind, EWorldPillar::Body, EWorldPillar::Spirit})
        {
            if (Levels->Get(Pillar) > 0 || Levels->GetOver(Pillar) > 0)
            {
                Losable.Add(Pillar);
            }
        }
        if (Losable.IsEmpty())
        {
            break;
        }
        const EWorldPillar Pillar = Losable[Stream.RandHelper(Losable.Num())];
        int32 &Over = Levels->OverFor(Pillar);
        if (Over > 0)
        {
            --Over;  // D-237
        }
        else
        {
            --Levels->For(Pillar);
        }
        ++Taken;
    }
    UE_CLOG(Taken > 0, LogTemp, Log, TEXT("[TrialRun] Wipe: %s lost %d run point(s)"), *CharacterKey.ToString(), Taken);
    return Taken;
}

int32 UTrialRunSubsystem::DropPrisms(int32 Amount)
{
    const int32 LostForGood = DroppedPrisms;
    DroppedPrisms = FMath::Max(Amount, 0);
    DropEncounters = PendingEncounterSources;
    bDropHasSpot = GetPendingFightSpot(DropSpot);
    if (!bDropHasSpot)
    {
        DropSpot = FVector::ZeroVector;
    }
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] %d Prism(s) dropped at %s%s"), DroppedPrisms,
           bDropHasSpot ? *DropSpot.ToCompactString() : TEXT("the trial's start (the fight had no map spot)"),
           LostForGood > 0 ? *FString::Printf(TEXT("; the earlier drop of %d is lost for good"), LostForGood) : TEXT(""));
    return LostForGood;
}

int32 UTrialRunSubsystem::DropPrismsForPlayer(const FString &PlayerKey, int32 Amount)
{
    int32 &Drop = OtherPlayerDrops.FindOrAdd(PlayerKey);
    const int32 LostForGood = Drop;
    Drop = FMath::Max(Amount, 0);
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Player %s dropped %d Prism(s)%s"), *PlayerKey, Drop,
           LostForGood > 0 ? *FString::Printf(TEXT("; their earlier drop of %d is lost for good"), LostForGood) : TEXT(""));
    return LostForGood;
}

int32 UTrialRunSubsystem::TakeDropForPlayer(const FString &PlayerKey)
{
    int32 Taken = 0;
    OtherPlayerDrops.RemoveAndCopyValue(PlayerKey, Taken);
    if (GetTotalDroppedPrisms() <= 0)
    {
        DropEncounters.Reset();
        DropSpot = FVector::ZeroVector;
        bDropHasSpot = false;
    }
    if (Taken > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[TrialRun] Player %s picked up their %d dropped Prism(s)"), *PlayerKey, Taken);
    }
    return Taken;
}

int32 UTrialRunSubsystem::GetDroppedPrismsForPlayer(const FString &PlayerKey) const
{
    const int32 *Drop = OtherPlayerDrops.Find(PlayerKey);
    return Drop ? *Drop : 0;
}

int32 UTrialRunSubsystem::GetTotalDroppedPrisms() const
{
    int32 Total = DroppedPrisms;
    for (const TPair<FString, int32> &Pair : OtherPlayerDrops)
    {
        Total += Pair.Value;
    }
    return Total;
}

int32 UTrialRunSubsystem::TakeDrop()
{
    const int32 Taken = DroppedPrisms;
    DroppedPrisms = 0;
    DropEncounters.Reset();
    if (GetTotalDroppedPrisms() <= 0)
    {
        DropSpot = FVector::ZeroVector;
        bDropHasSpot = false;
    }
    if (Taken > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[TrialRun] %d dropped Prism(s) picked up"), Taken);
    }
    return Taken;
}

bool UTrialRunSubsystem::GetDropSpot(FVector &OutSpot) const
{
    OutSpot = DropSpot;
    return bDropHasSpot;
}

bool UTrialRunSubsystem::GetPendingFightSpot(FVector &OutSpot) const
{
    OutSpot = PendingFightSpot;
    return bHasPendingFightSpot;
}

void UTrialRunSubsystem::SetPendingFightSpot(const FVector &Spot)
{
    PendingFightSpot = Spot;
    bHasPendingFightSpot = true;
}

namespace PlaceWeather
{
    bool IsLevel(const UWorld *World, const TSoftObjectPtr<UWorld> &Level)
    {
        return World && !Level.IsNull() && UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == Level.GetLongPackageName();
    }

    void Apply(UWorld *World, const TSoftObjectPtr<UAreaWeatherData> &Weather, const TCHAR *Owner)
    {
        if (const UAreaWeatherData *Loaded = Weather.LoadSynchronous())
        {
            AreaWeather::ApplyBeforeBeginPlay(World, Loaded);
            return;
        }
        UE_LOG(LogWoR, Warning, TEXT("[AreaWeather] %s's weather %s didn't load (is the asset made yet?); the level keeps its sky"), Owner,
               *Weather.ToString());
    }
}

bool UTrialRunSubsystem::IsActiveTrialWorld(const UWorld *World) const
{
    if (!World || !ActiveTrial || ActiveTrial->Level.IsNull())
    {
        return false;
    }
    return UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == ActiveTrial->Level.GetLongPackageName();
}

void UTrialRunSubsystem::Initialize(FSubsystemCollectionBase &Collection)
{
    Super::Initialize(Collection);
    WorldActorsInitializedHandle =
        FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &UTrialRunSubsystem::HandleWorldActorsInitialized);
}

void UTrialRunSubsystem::Deinitialize()
{
    ReleaseBattlePreload();
    FWorldDelegates::OnWorldInitializedActors.Remove(WorldActorsInitializedHandle);
    WorldActorsInitializedHandle.Reset();
    Super::Deinitialize();
}

void UTrialRunSubsystem::HandleWorldActorsInitialized(const FActorsInitializedParams &Params)
{
    UWorld *World = Params.World;
    if (!World || !World->IsGameWorld() || World->GetGameInstance() != GetGameInstance())
    {
        return;
    }
    // Q-S3: actors are initialised, none has begun play, so the sky starts in the place's own weather
    const bool bTrialMap = IsRunActive() && ActiveTrial && IsActiveTrialWorld(World);
    const bool bTrialBattle = IsRunActive() && ActiveTrial && PlaceWeather::IsLevel(World, ActiveTrial->EncounterLevel);
    if (bTrialMap && ActiveTrial->Weather.IsNull())
    {
        TrialMapLook::ApplyTo(World, ActiveTrial->Element);
    }
    if (bTrialMap && !BattlePreload.IsValid())
    {
        // next tick: the party's pawns have begun play and hold their loadouts
        World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, WeakWorld = TWeakObjectPtr<UWorld>(World)]()
        {
            if (UWorld *TrialWorld = WeakWorld.Get(); TrialWorld && IsRunActive() && !BattlePreload.IsValid())
            {
                PreloadBattle(*TrialWorld);
            }
        }));
    }
    if ((bTrialMap || bTrialBattle) && !ActiveTrial->Weather.IsNull())
    {
        PlaceWeather::Apply(World, ActiveTrial->Weather, *ActiveTrial->GetName());
    }
    if (IsHubWorld(World) && !HubWeather.IsNull())
    {
        PlaceWeather::Apply(World, HubWeather, TEXT("HubWeather"));
    }
    if (World->GetNetMode() == NM_Client)
    {
        return;
    }
    if (IsRunActive() && GetTotalDroppedPrisms() > 0 && IsActiveTrialWorld(World))
    {
        APrismDropPickup::PlaceForRun(World, *this);
    }
}

int32 UTrialRunSubsystem::TakeDropIfPendingFight()
{
    const bool bFromDropFight = PendingEncounterSources.ContainsByPredicate([this](FName Id) { return DropEncounters.Contains(Id); });
    if (!bFromDropFight || DroppedPrisms <= 0)
    {
        return 0;
    }
    const int32 Recovered = DroppedPrisms;
    DroppedPrisms = 0;
    DropEncounters.Reset();
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] %d dropped Prism(s) recovered"), Recovered);
    return Recovered;
}

void UTrialRunSubsystem::PreloadBattle(UWorld &TrialWorld)
{
    if (!ActiveTrial || ActiveTrial->EncounterLevel.IsNull())
    {
        return;
    }
    TArray<USkillDataBase *> Skills;
    for (TActorIterator<APawn> It(&TrialWorld); It; ++It)
    {
        Skills.Append(WoRSkillAbilities::GetLoadoutSkills(*It));
    }
    TArray<FSoftObjectPath> Paths = WoRFightEffects::GatherLevelAssets(ActiveTrial->EncounterLevel);
    const int32 LevelAssets = Paths.Num();
    for (const FSoftObjectPath &Path : WoRFightEffects::GatherPaths(Skills, UImpactVisualDefaults::Get()))
    {
        Paths.AddUnique(Path);
    }
    // S-7c: the warm-up hitches; hold the arrival's loading screen over it
    ULoadingScreenSubsystem *Loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>();
    const bool bHold = Loading && Loading->IsShown();
    if (bHold)
    {
        Loading->Hold();
    }
    else
    {
        UE_LOG(LogWoR, Warning, TEXT("[TrialRun] The loading screen was already gone; the battle preload warms in view"));
    }
    BattlePreload = WoRFightEffects::PreloadBattle(Paths, [WeakLoading = TWeakObjectPtr<ULoadingScreenSubsystem>(Loading), bHold]()
    {
        if (ULoadingScreenSubsystem *Held = WeakLoading.Get(); Held && bHold)
        {
            Held->Release();
        }
    });
    if (bHold && !BattlePreload.IsValid())
    {
        Loading->Release();
    }
    UE_LOG(LogWoR, Log, TEXT("[TrialRun] Preloading the battle map's %d asset(s) and %d fight effect(s) from %d skill(s) for this run (S-7b)"),
           LevelAssets, Paths.Num() - LevelAssets, Skills.Num());
}

void UTrialRunSubsystem::ReleaseBattlePreload()
{
    if (!BattlePreload.IsValid())
    {
        return;
    }
    if (BattlePreload->IsLoadingInProgress())
    {
        BattlePreload->CancelHandle();
    }
    else
    {
        BattlePreload->ReleaseHandle();
    }
    BattlePreload.Reset();
    UE_LOG(LogWoR, Log, TEXT("[TrialRun] Battle preload released"));
}

void UTrialRunSubsystem::RestoreDrop(int32 Amount, bool bHasSpot, const FVector &Spot)
{
    DroppedPrisms = FMath::Max(Amount, 0);
    DropEncounters.Reset();
    bDropHasSpot = bHasSpot && DroppedPrisms > 0;
    DropSpot = bDropHasSpot ? Spot : FVector::ZeroVector;
}

void UTrialRunSubsystem::RestoreRunLosses(int32 Wipes, int32 MainBossLosses, FName RestSpotId)
{
    RunWipes = FMath::Max(Wipes, 0);
    RunMainBossLosses = FMath::Max(MainBossLosses, 0);
    LastRestSpot = RestSpotId;
}

FString UTrialRunSubsystem::GetRunLevelsString() const
{
    FString Out = FString::Printf(TEXT("[TrialRun] Run pillar levels (B-223b, per character): %d unspent in all"), GetTotalUnspentLevels());
    for (const TPair<FName, FRunLevels> &Pair : RunLevels)
    {
        Out += FString::Printf(TEXT("\n  %s: Mind +%d, Body +%d, Spirit +%d; over-cap %d/%d/%d; bought %d; %d to place"),
                               *FPaths::GetBaseFilename(Pair.Key.ToString()), Pair.Value.Mind, Pair.Value.Body, Pair.Value.Spirit,
                               Pair.Value.OverMind, Pair.Value.OverBody, Pair.Value.OverSpirit, Pair.Value.Purchases, GetUnspentLevels(Pair.Key));
    }
    for (const TPair<FName, int32> &Pair : UnspentLevels)
    {
        if (!RunLevels.Contains(Pair.Key))
        {
            Out += FString::Printf(TEXT("\n  %s: %d to place"), *FPaths::GetBaseFilename(Pair.Key.ToString()), Pair.Value);
        }
    }
    // D-237
    const UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>();
    if (const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr)
    {
        for (const FPartyMember &Member : Party->Members)
        {
            Out += FString::Printf(TEXT("\n  kept by %s: Mind +%d, Body +%d, Spirit +%d%s"), *GetNameSafe(Member.CharacterData.Get()),
                                   Member.KeptMind, Member.KeptBody, Member.KeptSpirit, Member.bHasKeptLevels ? TEXT("") : TEXT(" (no run ended yet)"));
        }
    }
    return Out;
}

void UTrialRunSubsystem::MarkPendingEncounterBeaten()
{
    for (const FName EncounterId : PendingEncounterSources)
    {
        MarkEncounterBeaten(EncounterId, PendingMiniBossSources.Contains(EncounterId) ? EEncounterRank::MiniBoss : EEncounterRank::Normal);
    }
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] %d map encounter(s) beaten; %d beaten this run"),
           PendingEncounterSources.Num(), BeatenEncounters.Num());
}

void UTrialRunSubsystem::MarkPendingEncountersFled()
{
    FledEncounters.Append(PendingEncounterSources);
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] fled %d map encounter(s): each holds its walk-in until the player steps out of its reach (S-83c)"),
           PendingEncounterSources.Num());
}

void UTrialRunSubsystem::ReleaseWalkIn(FName EncounterId)
{
    if (FledEncounters.Remove(EncounterId) > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("[TrialRun] %s: the player stepped out, its walk-in starts a fight again (S-83c)"), *EncounterId.ToString());
    }
}

bool UTrialRunSubsystem::CollectMemory(UMemoryData *Memory)
{
    if (!Memory || RunMemories.Contains(Memory))
    {
        return false;
    }
    RunMemories.Add(Memory);
    UE_LOG(LogWoR, Log, TEXT("[TrialRun] Memory %s collected (%d this run)"), *Memory->GetMemoryId().ToString(),
           RunMemories.Num());
    NotifyRunProgressChanged();
    return true;
}

void UTrialRunSubsystem::RecordFound(FName FeatureId, const FText &What)
{
    FoundFeatures.Add(FeatureId, What);
    UE_LOG(LogWoR, Log, TEXT("[TrialRun] Found %s: %s (%d found this run)"), *FeatureId.ToString(),
           *What.ToString(), FoundFeatures.Num());
    NotifyRunProgressChanged();
}

void UTrialRunSubsystem::KeepForRun(UObject *Loaded)
{
    if (Loaded && IsRunActive())
    {
        RunKeptLoads.AddUnique(Loaded);
    }
}

void UTrialRunSubsystem::RecordItemFound(const FText &Line)
{
    if (!IsRunActive())
    {
        return;
    }
    ++RunItemsFound;
    if (!Line.IsEmpty())
    {
        RunFindLines.Add(Line);
    }
    UE_LOG(LogWoR, Verbose, TEXT("[TrialRun] Item found (%d this run)"), RunItemsFound);
}

double UTrialRunSubsystem::GetRunSeconds() const
{
    return IsRunActive() ? RunSecondsBefore + (FPlatformTime::Seconds() - RunClockStart) : 0.0;
}

void UTrialRunSubsystem::RestoreRunStats(int32 ItemsFound, double Seconds)
{
    RunItemsFound = FMath::Max(ItemsFound, 0);
    RunSecondsBefore = FMath::Max(Seconds, 0.0);
    RunClockStart = FPlatformTime::Seconds();
    RunFightsTimed = 0;
    RunFightSeconds = 0.0;
    RunFindLines.Reset();
}

#define LOCTEXT_NAMESPACE "TrialRunReturn"

namespace
{
    // S-98: TODO: tune in PIE (the placeholder panel's length)
    constexpr int32 MAX_RETURN_FIND_LINES = 10;
}

FText UTrialRunSubsystem::MakeReturnSummary(const FText &TrialName, const FText &Ending, bool bQuit, const TArray<FText> &Finds, const FRunPayout &Payout)
{
    TArray<FText> Lines;
    Lines.Add(FText::Format(LOCTEXT("Header", "Back from {0} ({1})"), TrialName, Ending));
    if (bQuit)
    {
        Lines.Add(LOCTEXT("QuitFinds", "Quit: the run's finds stay behind."));
    }
    else if (Finds.IsEmpty())
    {
        Lines.Add(LOCTEXT("NoFinds", "No finds this run."));
    }
    else
    {
        Lines.Add(FText::Format(LOCTEXT("FindCount", "{0} {0}|plural(one=find,other=finds):"), Finds.Num()));
        for (int32 Index = 0; Index < Finds.Num() && Index < MAX_RETURN_FIND_LINES; ++Index)
        {
            Lines.Add(Finds[Index]);
        }
        if (Finds.Num() > MAX_RETURN_FIND_LINES)
        {
            Lines.Add(FText::Format(LOCTEXT("MoreFinds", "and {0} more (see the inventory)"), Finds.Num() - MAX_RETURN_FIND_LINES));
        }
    }
    if (!Payout.IsEmpty())
    {
        Lines.Add(FText::Format(LOCTEXT("Paid", "Paid: {0} {1}, {2} {3}"), Payout.HubGold, WoRGameNames::GetCurrencyName(ECurrencyType::Prisms),
                                Payout.GetDormantEssence(), WoRGameNames::GetCurrencyName(ECurrencyType::GearEssence)));
    }
    return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

#undef LOCTEXT_NAMESPACE

namespace
{
    constexpr int32 SECONDS_PER_MINUTE = 60;

    FString FormatMinutes(double Seconds)
    {
        const int32 Total = FMath::Max(FMath::RoundToInt32(Seconds), 0);
        return FString::Printf(TEXT("%d:%02d"), Total / SECONDS_PER_MINUTE, Total % SECONDS_PER_MINUTE);
    }
}

void UTrialRunSubsystem::RecordFightTime(double Seconds, int32 Turns, bool bFinished)
{
    if (!IsRunActive())
    {
        return;
    }
    ++RunFightsTimed;
    RunFightSeconds += FMath::Max(Seconds, 0.0);
    UE_LOG(LogWoR, Log, TEXT("%s%s"), *GetFightTimeString(RunFightsTimed, Seconds, Turns, PendingRank),
           bFinished ? TEXT("") : TEXT(" (unfinished: left before its end)"));
}

FString UTrialRunSubsystem::GetFightTimeString(int32 FightNumber, double Seconds, int32 Turns, EEncounterRank Rank)
{
    return FString::Printf(TEXT("[RunTime] Fight %d (%s): %s over %d turn(s)"), FightNumber,
                           *StaticEnum<EEncounterRank>()->GetNameStringByValue(static_cast<int64>(Rank)), *FormatMinutes(Seconds), Turns);
}

FString UTrialRunSubsystem::GetRunTimeString(const FString &TrialName, const TCHAR *Ending, double RunSeconds, int32 FightsTimed, double FightSeconds,
                                             int32 FightsWon, int32 ItemsFound)
{
    const FString Average = FightsTimed > 0 ? FString::Printf(TEXT(" (%s a fight)"), *FormatMinutes(FightSeconds / FightsTimed)) : FString();
    return FString::Printf(TEXT("[RunTime] Run of '%s' ended (%s): %s in all; %d fight(s) took %s%s, %s outside fights (walking, menus, loads); ")
                           TEXT("%d fight(s) won, %d item(s) found"),
                           *TrialName, Ending, *FormatMinutes(RunSeconds), FightsTimed, *FormatMinutes(FightSeconds), *Average,
                           *FormatMinutes(FMath::Max(RunSeconds - FightSeconds, 0.0)), FightsWon, ItemsFound);
}

void UTrialRunSubsystem::NotifyRunProgressChanged() const
{
    if (URunStateComponent *RunState = URunStateComponent::Find(GetGameInstance()))
    {
        RunState->PullRunProgress();
    }
}

TArray<FMerchantStockEntry> UTrialRunSubsystem::GetMerchantStock(const UMerchantData *Merchant) const
{
    if (!Merchant || RunSeed == 0)
    {
#if !UE_BUILD_SHIPPING
        if (Merchant && Merchant->IsAsset())
        {
            TArray<FMerchantStockEntry> TestStock = WoRTestSet::GetStock(*GetDefault<UWoRTestSet>(), Merchant->MerchantType);
            if (!TestStock.IsEmpty())
            {
                return TestStock;
            }
        }
#endif
        return Merchant ? Merchant->Stock : TArray<FMerchantStockEntry>();
    }
    // D-225
    TArray<FMerchantStockEntry> PoolLines;
    for (UPrimaryDataAsset *Asset : TrialVendorPool)
    {
        FMerchantStockEntry &Line = PoolLines.AddDefaulted_GetRef();
        Line.Asset = Asset;
    }
    return MerchantStockRoll::RollWithPool(Merchant->Stock, PoolLines, MerchantStockRoll::SeedFor(RunSeed, *Merchant));
}

void UTrialRunSubsystem::GatherTrialVendorPool()
{
    TrialVendorPool.Reset();
    // Q-571
    for (UObject *Item : TrialLoot::GatherPool(TrialPool::GetPoolTag(ActiveTrial.Get(), FEncounterZoneInfo())))
    {
        if (UPrimaryDataAsset *Asset = TrialLoot::CanGrant(Item) ? Cast<UPrimaryDataAsset>(Item) : nullptr)
        {
            TrialVendorPool.Add(Asset);
        }
    }
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Trial vendors draw on %d pool thing(s) (B-571)"), TrialVendorPool.Num());
}

FString UTrialRunSubsystem::GetMerchantStockString(const UMerchantData *Merchant) const
{
    if (!Merchant)
    {
        return TEXT("[TrialRun] Merchant=<null>");
    }
    const TArray<FMerchantStockEntry> Stock = GetMerchantStock(Merchant);
    FString Out = FString::Printf(TEXT("[TrialRun] %s: %d of %d line(s) (%s, run seed %d)"), *Merchant->GetName(),
                                  Stock.Num(), Merchant->Stock.Num(), RunSeed != 0 ? TEXT("rolled") : TEXT("home"), RunSeed);
    for (const FMerchantStockEntry &Entry : Stock)
    {
        Out += FString::Printf(TEXT("\n  %s x%d"),
                               Entry.Asset ? *Entry.Asset->GetName() : *ItemIdentity::GetDisplayName(Entry.Crystal), Entry.Count);
    }
    return Out;
}

#if !UE_BUILD_SHIPPING
namespace
{
    FAutoConsoleCommandWithWorld GPrintTrialRunCmd(
        TEXT("wor.Trial.Print"),
        TEXT("Print the trial run: active trial, the gate's variation and difficulty with its multipliers, pending encounter (B-183)."),
        FConsoleCommandWithWorldDelegate::CreateLambda(
            [](UWorld *World)
            {
                UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
                if (const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr)
                {
                    UE_LOG(LogTemp, Display, TEXT("%s"), *TrialRun->GetTrialRunString());
                }
            }));

    FAutoConsoleCommandWithWorld GPrintMerchantStockCmd(
        TEXT("wor.Trial.PrintMerchantStock"),
        TEXT("Print what every merchant in this level shows now: its rolled stock in a trial, its full list at home (B-179)."),
        FConsoleCommandWithWorldDelegate::CreateLambda(
            [](UWorld *World)
            {
                UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
                const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
                if (!TrialRun)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[TrialRun] wor.Trial.PrintMerchantStock: no subsystem (no PIE world?)."));
                    return;
                }
                int32 Merchants = 0;
                for (TActorIterator<AMerchantInteractable> It(World); It; ++It)
                {
                    UE_LOG(LogTemp, Display, TEXT("%s"), *TrialRun->GetMerchantStockString(It->Merchant));
                    ++Merchants;
                }
                if (Merchants == 0)
                {
                    UE_LOG(LogTemp, Display, TEXT("[TrialRun] wor.Trial.PrintMerchantStock: no merchants in this level."));
                }
            }));
}
#endif

void UTrialRunSubsystem::RestoreRun(UTrialData *Trial, int32 InRunSeed, int32 InVariationIndex, ETrialDifficulty InDifficulty,
                                    const TArray<FName> &Beaten, const TMap<FName, FText> &Found,
                                    const TArray<UMemoryData *> &Memories)
{
    ActiveTrial = Trial;
    GatherTrialVendorPool();
    RunSeed = InRunSeed;
    VariationIndex = InVariationIndex;
    TrialDifficulty = InDifficulty;
    BeatenEncounters = TSet<FName>(Beaten);
    BeatenMiniBosses.Reset();
    FreePointSpots.Reset();  // D-289
    RunStartSpotBuys.Reset();
    EncounterRevivals.Reset();
    bHasRestStand = false;
    bHasPendingReturnStand = false;
    FoundFeatures = Found;
    RestoreRunStats(0, 0.0);
    ReturnSummary = FText::GetEmpty();  // S-98
    RunMemories = TArray<TObjectPtr<UMemoryData>>(Memories);
    NotifyRunProgressChanged();
    PendingEncounterSources.Reset();
    PendingEnemyRanks.Reset();
    PendingFirstStrike = EFirstStrike::None;
    PendingFieldStrike = FFieldStrike();
    PendingZone = FEncounterZoneInfo();
    PendingTierSteps = 0;
    PendingEnemyTierSteps.Reset();
    PendingMiniBossSources.Reset();
    bAtRestSpot = false;
    bRunBossBeaten = false;
    RunTally = FRunPayout();
    PayoutMultiplier = RunRewards::BASE_PAYOUT_MULTIPLIER;
    UPoolSubsystem *Pool = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPoolSubsystem>() : nullptr;
    if (Pool && IsRunActive())
    {
        UE_LOG(LogTemp, Log, TEXT("[TrialRun] Resumed run: a fresh run layer (the save's own layer replaces it when it has one, B-314b)"));
        Pool->DiscardRunLayer();
        OpenRunLayerWithWornLoadouts(GetGameInstance(), *Pool);
    }
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Restored saved run of '%s' (seed %d, %d beaten, %d found, %d memories)"),
           Trial ? *Trial->Name.ToString() : TEXT("<none>"), RunSeed, BeatenEncounters.Num(), FoundFeatures.Num(),
           RunMemories.Num());
}

bool UTrialRunSubsystem::ResumeRun()
{
    if (!IsRunActive() || ActiveTrial->Level.IsNull())
    {
        UE_LOG(LogTemp, Warning, TEXT("[TrialRun] ResumeRun: no run with a level to resume — ignored."));
        return false;
    }
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Resuming trial '%s' -> %s"), *ActiveTrial->Name.ToString(),
           *ActiveTrial->Level.ToString());
    TravelTo(ActiveTrial->Level);
    return true;
}

bool UTrialRunSubsystem::IsHubWorld(const UWorld *World) const
{
    if (!World || HubLevel.IsNull())
    {
        return false;
    }
    const FString WorldPackage = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
    return WorldPackage == HubLevel.GetLongPackageName();
}

FString UTrialRunSubsystem::GetTrialRunString() const
{
    const FTrialVariation *Variation = GetChosenVariation();
    TArray<FString> Found;
    for (const TPair<FName, FText> &Entry : FoundFeatures)
    {
        Found.Add(Entry.Value.ToString());
    }
    const FString EnemyRanks = FString::JoinBy(PendingEnemyRanks, TEXT(","), [](EEncounterRank Rank) { return UEnum::GetValueAsString(Rank); });
    return FString::Printf(TEXT("TrialRun: active=%s (seed %d) | variation=%s | difficulty=%s (enemy x%.2f, payout x%.2f) | beaten=%d | fled, walk-in held=%d | map features found %d [%s] | items found %d (Pause's count) | memories %d | first strike=%s | zone tier %d (%s) | hub=%s | pending %d v %d (%s; per enemy [%s]) | return=%s"),
                           ActiveTrial ? *ActiveTrial->Name.ToString() : TEXT("<none>"), RunSeed,
                           Variation ? *Variation->Name.ToString() : TEXT("<none>"),
                           *TrialGate::GetDifficultyName(TrialDifficulty).ToString(), GetEnemyStrengthMultiplier(),
                           GetPayoutMultiplier(), BeatenEncounters.Num(), FledEncounters.Num(), Found.Num(),
                           *FString::Join(Found, TEXT("; ")), RunItemsFound, RunMemories.Num(), *UEnum::GetValueAsString(PendingFirstStrike), PendingZone.Tier,
                           PendingZone.LootPool.IsValid() ? *PendingZone.LootPool.ToString()
                                                          : *FString::Printf(TEXT("the trial's pool %s"), *TrialPool::GetPoolTag(ActiveTrial, PendingZone).ToString()),
                           HubLevel.IsNull() ? TEXT("<UNSET>") : *HubLevel.ToString(),
                           PendingBattleParty.Num(), PendingOpposingParty.Num(),
                           *UEnum::GetValueAsString(PendingRank), *EnemyRanks,
                           EncounterReturnLevel.IsNull() ? TEXT("<none>") : *EncounterReturnLevel.ToString());
}

void UTrialRunSubsystem::MarkEncounterBeaten(FName EncounterId, EEncounterRank Rank)
{
    if (EncounterId.IsNone())
    {
        return;
    }
    BeatenEncounters.Add(EncounterId);
    if (Rank == EEncounterRank::MiniBoss)
    {
        BeatenMiniBosses.Add(EncounterId);
    }
}

void UTrialRunSubsystem::SetPendingEnemyTierSteps(const TArray<int32> &Steps)
{
    PendingEnemyTierSteps = Steps;
    PendingTierSteps = 0;
    for (const int32 Step : Steps)
    {
        PendingTierSteps = FMath::Max(PendingTierSteps, Step);
    }
}

bool UTrialRunSubsystem::CanReviveEncounter(FName EncounterId) const
{
    return IsRunActive() && IsEncounterBeaten(EncounterId) && IsBeatenMiniBoss(EncounterId) &&
           GetEncounterRevivals(EncounterId) < MiniBossRevival::MAX_REVIVALS;
}

bool UTrialRunSubsystem::ReviveEncounter(FName EncounterId)
{
    if (!CanReviveEncounter(EncounterId))
    {
        return false;
    }
    BeatenEncounters.Remove(EncounterId);
    BeatenMiniBosses.Remove(EncounterId);
    ++EncounterRevivals.FindOrAdd(EncounterId);
    UE_LOG(LogTemp, Log, TEXT("[TrialRun] Revived mini-boss %s (revival %d of %d)"), *EncounterId.ToString(),
           GetEncounterRevivals(EncounterId), MiniBossRevival::MAX_REVIVALS);
    return true;
}

void UTrialRunSubsystem::RestoreMiniBossRevivals(const TArray<FName> &MiniBosses, const TMap<FName, int32> &Revivals)
{
    BeatenMiniBosses.Reset();
    for (const FName Id : MiniBosses)
    {
        if (IsEncounterBeaten(Id))
        {
            BeatenMiniBosses.Add(Id);
        }
    }
    EncounterRevivals = Revivals;
}

bool UTrialRunSubsystem::ConsumePendingReturnStand(FTransform &OutStand)
{
    if (!bHasPendingReturnStand)
    {
        return false;
    }
    OutStand = PendingReturnStand;
    bHasPendingReturnStand = false;
    return true;
}

void UTrialRunSubsystem::ReloadTrialLevel()
{
    if (ActiveTrial && !ActiveTrial->Level.IsNull())
    {
        TravelTo(ActiveTrial->Level);
    }
}

FString UTrialRunSubsystem::GetRevivalsString() const
{
    FString Out = FString::Printf(TEXT("[TrialRun] Mini-boss rest spots (B-187b): %d beaten, max %d revivals each"), BeatenMiniBosses.Num(),
                                  MiniBossRevival::MAX_REVIVALS);
    for (const FName Id : BeatenMiniBosses)
    {
        Out += FString::Printf(TEXT("\n  %s: beaten, %d revival(s)%s"), *FPaths::GetBaseFilename(Id.ToString()), GetEncounterRevivals(Id),
                               CanReviveEncounter(Id) ? TEXT(", can be revived") : TEXT(""));
    }
    for (const TPair<FName, int32> &Pair : EncounterRevivals)
    {
        if (!BeatenMiniBosses.Contains(Pair.Key))
        {
            Out += FString::Printf(TEXT("\n  %s: revived %d time(s), waiting on the map"), *FPaths::GetBaseFilename(Pair.Key.ToString()), Pair.Value);
        }
    }
    Out += bHasRestStand ? FString::Printf(TEXT("\n  rest stand %s"), *RestStand.GetLocation().ToCompactString()) : FString(TEXT("\n  no rest stand yet"));
    Out += bHasPendingReturnStand ? FString::Printf(TEXT("; pending return %s"), *PendingReturnStand.GetLocation().ToCompactString())
                                  : FString(TEXT("; no pending return"));
    return Out;
}

void UTrialRunSubsystem::ShowLoadingScreen()
{
    // D-203
    if (ULoadingScreenSubsystem *Loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>())
    {
        Loading->Show();
    }
}

void UTrialRunSubsystem::TravelTo(const TSoftObjectPtr<UWorld> &Level)
{
    if (WoRHitchLog::IsOn())
    {
        WoRHitchLog::Note(FString::Printf(TEXT("travel to %s"), *Level.GetAssetName()));
    }
    UWorld *World = GetGameInstance()->GetWorld();
    const ENetMode NetMode = World ? World->GetNetMode() : NM_Standalone;
    if (NetMode == NM_Client)
    {
        UE_LOG(LogTemp, Warning, TEXT("[TrialRun] A client can't change level (%s); the server travels for everyone"),
               *Level.ToString());
        return;
    }
    if (NetMode == NM_ListenServer || NetMode == NM_DedicatedServer)
    {
        UE_LOG(LogTemp, Log, TEXT("[TrialRun] Server travel -> %s (clients follow)"), *Level.ToString());
        // TODO: B-232 - a controller that survives seamless travel (the hub's) doesn't run BeginPlay again; rebuild its UI / input in NotifyLoadedWorld when hub <-> trial goes seamless (the hub's BP game mode).
        if (!World->ServerTravel(Level.GetLongPackageName()))
        {
            UE_LOG(LogTemp, Error, TEXT("[TrialRun] Server travel to %s refused (in PIE: net.AllowPIESeamlessTravel 1)"),
                   *Level.ToString());
            if (USaveSubsystem *Save = GetGameInstance()->GetSubsystem<USaveSubsystem>())
            {
                Save->CancelHandedOverRunEnd();
            }
        }
        return;
    }
    UGameplayStatics::OpenLevelBySoftObjectPtr(GetGameInstance(), Level);
}

void UTrialRunSubsystem::RecordFightReward(UWorld *World, EEncounterRank Rank)
{
    if (!IsRunActive())
    {
        return;
    }
    RunRewards::PayWinToPlayers(World, RunRewards::WinRunPrisms(Rank, TrialDifficulty));
    FRunPayout Fight = RunRewards::FightTally(Rank);
    // shortcut: the host's Void Market applies to the shared tally; per-player when co-op payouts split (D-103)
    if (const UVoidMarketSubsystem *Market = GetGameInstance()->GetSubsystem<UVoidMarketSubsystem>())
    {
        Fight.HubGold = Market->ApplyFightGold(Fight.HubGold);  // D-288
    }
    RunTally += Fight;
    UE_LOG(LogWoR, Log, TEXT("[TrialRun] Run tally now %s"), *RunRewards::GetPayoutString(RunTally));
    if (UCurseSubsystem *Curses = GetGameInstance()->GetSubsystem<UCurseSubsystem>())
    {
        Curses->OnBattleWon(Rank == EEncounterRank::Boss);  // D-296.1
    }
}

void UTrialRunSubsystem::RecordChestReward()
{
    if (IsRunActive())
    {
        RunTally += RunRewards::ChestTally();
    }
}

void UTrialRunSubsystem::LeaveRunEarly()
{
    if (!IsRunActive() || bLeavingEarly)
    {
        return;
    }
    if (HubLevel.IsNull())
    {
        UE_LOG(LogWoR, Warning, TEXT("[TrialRun] Can't leave the run: no HubLevel (DefaultGame.ini)"));
        return;
    }
    bLeavingEarly = true;
    UE_LOG(LogWoR, Log, TEXT("[TrialRun] Leaving the run at a rest spot: the end pays %s"), *RunRewards::GetPayoutString(GetRunEndPayout()));
    ExitTrialNextTick();
}

void UTrialRunSubsystem::AbandonRun()
{
    if (!IsRunActive() || bAbandoned)
    {
        return;
    }
    const UWorld *World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (World && World->GetNetMode() == NM_Client)
    {
        UE_LOG(LogWoR, Warning, TEXT("[TrialRun] Only the host can quit the run (a guest leaves from the rest menu)"));
        return;
    }
    if (HubLevel.IsNull())
    {
        UE_LOG(LogWoR, Warning, TEXT("[TrialRun] Can't quit the run: no HubLevel (DefaultGame.ini)"));
        return;
    }
    // S-32 PIE: the tally is the run end's payout (hub Gold, D-159), not the wallet; the player's run Prisms are its Gold, cleared on the way home
    const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
    const AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
    const UCurrencyComponent *Wallet = Player ? Player->GetWallet() : nullptr;
    UE_LOG(LogWoR, Log, TEXT("[TrialRun] The run is quit: the end's payout (%s) is lost, and the %d run Prism(s) in your wallet go (D-176)"),
           *RunRewards::GetPayoutString(GetRunEndPayout()), Wallet ? Wallet->GetBalance(ECurrencyType::Gold) : 0);
    bAbandoned = true;
    ExitTrialNextTick();
}

int32 UTrialRunSubsystem::PayRunEnd(UWorld *World)
{
    const int32 Paid = RunRewards::PayRunEndToPlayers(World, GetRunEndPayout());
    RunTally = FRunPayout();
    return Paid;
}

float UTrialRunSubsystem::RefreshPayoutMultiplier(const TArray<AActor *> &Fighters)
{
    if (!IsRunActive())
    {
        return PayoutMultiplier;
    }
    float BonusPercent = 0.0f;
    for (const AActor *Fighter : Fighters)
    {
        if (const ULoadoutComponent *Loadout = Fighter ? Fighter->FindComponentByClass<ULoadoutComponent>() : nullptr)
        {
            BonusPercent += RunRewards::SumPayoutBonusPercent(Loadout->GatherAttachedEvolutions());
        }
    }
    const float Previous = PayoutMultiplier;
    SetPayoutMultiplier(RunRewards::PayoutMultiplierForBonus(BonusPercent));
    if (!FMath::IsNearlyEqual(Previous, PayoutMultiplier))
    {
        UE_LOG(LogWoR, Log, TEXT("[TrialRun] Payout passives: +%.0f%% -> run-end multiplier x%.2f"), BonusPercent, PayoutMultiplier);
    }
    return PayoutMultiplier;
}

bool UTrialRunSubsystem::IsRunWipedOut() const
{
    return DefeatRules::RunEnds(RunWipes, RunMainBossLosses);
}

FRunPayout UTrialRunSubsystem::GetRunEndPayoutIf(bool bLeaving) const
{
    if (bAbandoned)
    {
        return FRunPayout();  // D-176
    }
    const UVoidMarketSubsystem *Market = GetGameInstance()->GetSubsystem<UVoidMarketSubsystem>();
    const float Payout = Market ? Market->ApplyRunPayout(PayoutMultiplier) : PayoutMultiplier;  // D-288
    if (IsRunLost())
    {
        // D-189
        return RunRewards::ScalePayout(RunTally, TrialDifficulty, false, Payout * RunRewards::WIPED_OUT_SHARE);
    }
    // Q-187
    const float Multiplier = bLeaving ? Payout * RunRewards::LEAVE_EARLY_SHARE : Payout;
    return RunRewards::ScalePayout(RunTally, TrialDifficulty, bRunBossBeaten && !bLeaving, Multiplier);
}

void UTrialRunSubsystem::SetStartKit(FName CharacterKey, const FClassDefaultLoadout &Kit)
{
    if (CharacterKey.IsNone())
    {
        return;
    }
    StartKits.Add(CharacterKey, Kit);
    UE_LOG(LogWoRLoadout, Log, TEXT("[TrialRun] %s's starting loadout set at the Gate: %d piece(s) (D-288)"), *CharacterKey.ToString(), Kit.Pieces.Num());
}

const FClassDefaultLoadout *UTrialRunSubsystem::FindClassDefaults(ECharacterClass Class) const
{
    const UClassDefaultLoadoutData *Data = ClassDefaultLoadouts.IsNull() ? nullptr : ClassDefaultLoadouts.LoadSynchronous();
    if (!Data)
    {
        UE_LOG(LogWoRLoadout, Warning, TEXT("[TrialRun] No class default kits (ClassDefaultLoadouts '%s' in DefaultGame.ini): the trial keeps what is worn"),
               *ClassDefaultLoadouts.ToString());
        return nullptr;
    }
    const FClassDefaultLoadout *Kit = Data->Defaults.Find(Class);
    if (!Kit)
    {
        UE_LOG(LogWoRLoadout, Warning, TEXT("[TrialRun] %s has no %s kit: the trial keeps what is worn"), *Data->GetName(),
               *UEnum::GetDisplayValueAsText(Class).ToString());
    }
    return Kit;
}

FString UTrialRunSubsystem::GetClassDefaultsString() const
{
    const UClassDefaultLoadoutData *Data = ClassDefaultLoadouts.IsNull() ? nullptr : ClassDefaultLoadouts.LoadSynchronous();
    const UPoolSubsystem *Pool = GetGameInstance()->GetSubsystem<UPoolSubsystem>();
    return FString::Printf(TEXT("%s\n%s"), Data ? *Data->GetDefaultsString() : *FString::Printf(TEXT("[ClassDefaults] no asset at '%s'"), *ClassDefaultLoadouts.ToString()),
                           Pool ? *Pool->GetClassDefaultKitsString() : TEXT("[ClassDefaults] no pool"));
}

static FAutoConsoleCommandWithWorld GTrialPrintClassDefaultsCommand(
    TEXT("wor.Trial.PrintClassDefaults"),
    TEXT("B-511 (D-221): the class default kits (DA_Loadout_ClassDefaults) and every character's minted kit pieces."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
    {
        const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
        const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
        UE_LOG(LogWoRLoadout, Display, TEXT("%s"), Run ? *Run->GetClassDefaultsString() : TEXT("[ClassDefaults] no run subsystem"));
    }));

static FAutoConsoleCommandWithWorld GTrialPrintRevivalsCommand(
    TEXT("wor.Trial.PrintRevivals"),
    TEXT("B-187b: the beaten mini-bosses (each a rest spot), their revivals and whether they can be revived."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
    {
        const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
        const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
        UE_LOG(LogWoR, Display, TEXT("%s"), Run ? *Run->GetRevivalsString() : TEXT("[TrialRun] no run subsystem"));
    }));

static FAutoConsoleCommandWithWorld GTrialPrintRewardsCommand(
    TEXT("wor.Trial.PrintRewards"),
    TEXT("B-073: the run's tally, what its end would pay now, and the payout multiplier."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
    {
        const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
        const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
        if (!Run)
        {
            return;
        }
        UE_LOG(LogWoR, Display, TEXT("[RunRewards] run %s; tally %s; the end would pay %s (x%.2f)"), Run->IsRunActive() ? TEXT("on") : TEXT("off"),
               *RunRewards::GetPayoutString(Run->GetRunTally()), *RunRewards::GetPayoutString(Run->GetRunEndPayout()),
               Run->GetRunPayoutMultiplier());
    }));
