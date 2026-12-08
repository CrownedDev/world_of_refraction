// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/CharacterDataComponent.h"
#include "GAS/WoRAttributeSets.h"
#include "GAS/WoRAttributeSyncComponent.h"
#include "WoRAuthority.h"
#include "Combat/CombatConstants.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Equipment/Weapons/EWeaponSlotType.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Character/StanceData.h"
#include "Character/Outfit/OutfitComponent.h"
#include "GameFramework/Character.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/ItemConstants.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Party/PartySessionSubsystem.h"
#include "Party/Party.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialRunSubsystem.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Character/OverCapRules.h"
#include "Engine/GameInstance.h"
#include "WoRLog.h"

UCharacterDataComponent::UCharacterDataComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    // D-103
    SetIsReplicatedByDefault(true);

    CurrentHP = 100;
    CurrentEP = 100;
    MaxHP = 100;
    MaxEP = 100;
    bIsAlive = true;
}

namespace
{
    // D-218
    bool PutWeaponInHand(FCombatLoadout &Active, const FGuid &WeaponId)
    {
        const bool bPrimary = WeaponId.IsValid() && Active.PrimaryWeapon.WeaponEntry.PersistentID == WeaponId;
        if (!bPrimary && (!WeaponId.IsValid() || Active.SecondaryWeapon.WeaponEntry.PersistentID != WeaponId))
        {
            return false;
        }
        Active.bShowPrimary = bPrimary;
        return true;
    }
}

void UCharacterDataComponent::StampPartyMember(const FGuid &MemberId)
{
    if (PartyMemberId.IsValid() || !MemberId.IsValid())
    {
        return;
    }
    ULoadoutComponent *Loadout = GetOwner() ? GetOwner()->FindComponentByClass<ULoadoutComponent>() : nullptr;
    UInventoryComponent *Inventory = GetOwner() ? GetOwner()->FindComponentByClass<UInventoryComponent>() : nullptr;
    // D-221
    bool bWore = false;
    if (Loadout && Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
    {
        FText Refusal;
        bool bHasRecord = false;
        bWore = Loadout->TryChangeGear(Inventory->ActiveLoadoutIndex,
                                       [Inventory, &bHasRecord](FCombatLoadout &Changed) { bHasRecord = Inventory->WearWornGear(Changed); }, Refusal) &&
                bHasRecord;
        if (bHasRecord && !bWore)
        {
            UE_LOG(LogWoR, Warning, TEXT("[CharacterData] %s can't wear its record (%s); not stamped"), *GetNameSafe(GetOwner()), *Refusal.ToString());
            return;
        }
    }
    PartyMemberId = MemberId;
    const FPartyMember *Member = FindCarriedPartyMember();
    if (!Loadout || !Inventory || !Member)
    {
        return;
    }
    if (!bWore && Member->ActiveWeaponId.IsValid())
    {
        const FGuid WeaponId = Member->ActiveWeaponId;
        FText Refusal;
        bool bPutBack = false;
        Loadout->TryChangeGear(Inventory->ActiveLoadoutIndex, [&WeaponId, &bPutBack](FCombatLoadout &Changed) { bPutBack = PutWeaponInHand(Changed, WeaponId); }, Refusal);
        if (!bPutBack)
        {
            UE_LOG(LogWoR, Log, TEXT("[CharacterData] %s: the recorded weapon isn't in the loadout in use; keeping what it holds"), *GetNameSafe(GetOwner()));
        }
    }
    Loadout->RecordWeaponInHand();
    Inventory->WriteWornGear();  // D-221
    UE_LOG(LogWoR, Log, TEXT("[CharacterData] %s stamped as party member %s"), *GetNameSafe(GetOwner()), *MemberId.ToString());
}

const FPartyMember *UCharacterDataComponent::FindCarriedPartyMember() const
{
    const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    return PartySession && CharacterData ? PartySession->GetMemberCarriedState(PartySession->GetMemberSlotOf(this)) : nullptr;
}

UTrialRunSubsystem *UCharacterDataComponent::FindRunLevelStore(FName &OutKey) const
{
    UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    if (!GI || !FindCarriedPartyMember())
    {
        return nullptr;
    }
    // TODO: co-op (D-103): a client has no run state here, so its seed leaves out the run's levels.
    UTrialRunSubsystem *Run = GI->GetSubsystem<UTrialRunSubsystem>();
    if (!Run || !Run->IsRunActive())
    {
        return nullptr;
    }
    OutKey = UPoolSubsystem::GetCharacterKey(this);
    return Run;
}

void UCharacterDataComponent::BeginPlay()
{
    Super::BeginPlay();

    if (CharacterData)
    {
        AActor *Owner = GetOwner();
        if (Owner)
        {
            UInventoryComponent *Inventory = Owner->FindComponentByClass<UInventoryComponent>();
            ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>();

            if (Inventory)
            {
                // D-218
                const FPartyMember *Recorded = PartyMemberId.IsValid() ? FindCarriedPartyMember() : nullptr;
                const FGuid WeaponInHand = Recorded ? Recorded->ActiveWeaponId : FGuid();
                Inventory->InitializeFromCharacterData(CharacterData);
                // D-020
                Inventory->DrawSharedGear();
                if (!Inventory->WoreRecordAtDraw() && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex) &&
                    PutWeaponInHand(Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex], WeaponInHand))
                {
                    UE_LOG(LogWoR, Log, TEXT("[CharacterData] %s: the weapon last in hand is back in hand (D-218)"), *GetNameSafe(Owner));
                }
            }
            if (Loadout && Inventory)
            {
                Loadout->InitializeFromCharacterData(CharacterData, Inventory);
                if (const FPartyMember *Carried = FindCarriedPartyMember())
                {
                    Loadout->ApplyCarriedGear(Carried->CarriedGear);
                }
            }
        }

        SeedWorldStats();

        // TODO: B-230 - the inventory / loadout init above still runs on a client from local data.
        const bool bSeedsPools = HasServerAuthority();

        if (bSeedsPools)
        {
            RecomputeMaxPools();
        }

        constexpr int32 MIN_POOL_VALUE = 0;
        bool bAppliedCarriedVitals = false;

        if (const UGameInstance *GI = bSeedsPools && GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
        {
            if (const UPartySessionSubsystem *PartySession = GI->GetSubsystem<UPartySessionSubsystem>())
            {
                const int32 SlotIndex = PartySession->GetMemberSlotOf(this);
                int32 CarriedHP = 0;
                int32 CarriedEP = 0;
                if (SlotIndex != INDEX_NONE && PartySession->GetMemberVitals(SlotIndex, CarriedHP, CarriedEP))
                {
                    CurrentHP = FMath::Clamp(CarriedHP, MIN_POOL_VALUE, MaxHP);
                    CurrentEP = FMath::Clamp(CarriedEP, MIN_POOL_VALUE, MaxEP);
                    bAppliedCarriedVitals = true;
                }
            }
        }

        if (bSeedsPools && !bAppliedCarriedVitals)
        {
            CurrentHP = MaxHP;
            CurrentEP = MaxEP;
        }

        // Q-348b
        const FPartyMember *CarriedMember = FindCarriedPartyMember();
        if (HasServerAuthority() && CharacterData &&
            (CharacterData->bBrokenDarknessInnate || (CarriedMember && CarriedMember->bBrokenDarkness)))
        {
            bIsBrokenDarkness = true;

            if (!bAppliedCarriedVitals)
            {
                // S-100 (Q-S99): EP kept through a rest (only HP refills); else the run's start: 0, or the Void Market's share.
                const bool bRestKeptEP = CarriedMember && CarriedMember->CurrentEP != PartyConstants::NO_CARRIED_VITALS;
                const UGameInstance *RunGI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
                const UTrialRunSubsystem *Run = RunGI ? RunGI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
                const UVoidMarketSubsystem *Market = Run && Run->IsRunActive() ? UVoidMarketSubsystem::Get(this) : nullptr;
                // Q-S99 (Crown): run-start EP has no absorbed source, so it is Darkness EP: the born seed below sets the pool to Darkness (SeedBaseElement).
                CurrentEP = bRestKeptEP ? FMath::Clamp(CarriedMember->CurrentEP, MIN_POOL_VALUE, MaxEP)
                                        : (Market ? FMath::RoundToInt(MaxEP * Market->GetBrokenDarknessStartEPShare()) : 0);
                UE_LOG(LogTemp, Log, TEXT("[CharacterDataComponent] %s (Broken Darkness) starts at %d/%d EP (%s)"), *GetNameSafe(Owner), CurrentEP, MaxEP,
                       bRestKeptEP ? TEXT("kept through a rest") : TEXT("run start"));
            }
        }

        if (Owner)
        {
            if (UBrokenDarknessManager *BDManager = Owner->FindComponentByClass<UBrokenDarknessManager>())
            {
                BDManager->InitializeBornBrokenDarkness();
                // Q-115
                if (const FPartyMember *Carried = FindCarriedPartyMember())
                {
                    BDManager->ApplyCarriedAbsorption(Carried->CarriedAbsorption);
                    BDManager->ApplyCarriedStrain(Carried->RunStrain);
                }
            }

            // D-081
            // TODO: server-only once loadouts replicate for co-op (D-065).
            if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
            {
                Loadout->DropInvalidPartsFromAllLoadouts();
            }

            // S-5: cosmetic, so on every machine; player-origin characters are dressed by their form instead (WoRSpiritLook re-sets their body mesh).
            const ACharacter *Body = Cast<ACharacter>(Owner);
            if (Body && CharacterData->WearsOutfitAtSpawn())
            {
                UOutfitComponent::WearOutfit(*Owner, CharacterData->Outfit, Body->GetMesh());
            }
        }
    }

    if (USkillEffectManager *SEM = GetSkillEffectManager())
    {
        SEM->OnEffectApplied.AddDynamic(this, &UCharacterDataComponent::HandlePoolEffectChanged);
        SEM->OnEffectRemoved.AddDynamic(this, &UCharacterDataComponent::HandlePoolEffectChanged);
    }
}

void UCharacterDataComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (USkillEffectManager *SEM = GetSkillEffectManager())
    {
        SEM->OnEffectApplied.RemoveDynamic(this, &UCharacterDataComponent::HandlePoolEffectChanged);
        SEM->OnEffectRemoved.RemoveDynamic(this, &UCharacterDataComponent::HandlePoolEffectChanged);
    }
    Super::EndPlay(EndPlayReason);
}

namespace
{
    bool IsPoolEffect(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::MaxHPBuff || Type == ESkillEffectType::MaxHPDebuff ||
               Type == ESkillEffectType::MaxEnergyBuff || Type == ESkillEffectType::MaxEnergyDebuff;
    }
}

void UCharacterDataComponent::HandlePoolEffectChanged(AActor *Target, const FActiveSkillEffect &Effect)
{
    if (Target == GetOwner() && IsPoolEffect(Effect.EffectType) && HasServerAuthority())
    {
        RecomputeMaxPools();
    }
}

void UCharacterDataComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(UCharacterDataComponent, CurrentHP);
    DOREPLIFETIME(UCharacterDataComponent, CurrentEP);
    DOREPLIFETIME(UCharacterDataComponent, MaxHP);
    DOREPLIFETIME(UCharacterDataComponent, MaxEP);
    DOREPLIFETIME(UCharacterDataComponent, bHasFightElement);  // S-79
    DOREPLIFETIME(UCharacterDataComponent, FightElement);
    DOREPLIFETIME(UCharacterDataComponent, CurrentActions);
    DOREPLIFETIME(UCharacterDataComponent, SkillsUsedThisTurn);  // Q-170j
    // D-282
    DOREPLIFETIME(UCharacterDataComponent, UtilityUsedThisTurn);
    DOREPLIFETIME(UCharacterDataComponent, bDefendedThisTurn);
    DOREPLIFETIME(UCharacterDataComponent, bMovedThisTurn);
    DOREPLIFETIME(UCharacterDataComponent, ActionStoneTurnsCounted);
    DOREPLIFETIME(UCharacterDataComponent, SecondWindTurnsLeft);
    DOREPLIFETIME(UCharacterDataComponent, CharacterData);
    DOREPLIFETIME(UCharacterDataComponent, PartyMemberId);
    DOREPLIFETIME(UCharacterDataComponent, bIsAlive);
    DOREPLIFETIME(UCharacterDataComponent, bIsBrokenDarkness);
}

void UCharacterDataComponent::InitializeFromTemplate()
{
    if (!CharacterData)
    {
        UE_LOG(LogTemp, Error, TEXT("[CharacterDataComponent] %s: Cannot initialize - no CharacterData!"),
               *GetOwner()->GetName());
        return;
    }

    MaxHP = CalculateMaxHealth();
    MaxEP = CalculateMaxEnergy();
    CurrentHP = MaxHP;
    CurrentEP = MaxEP;
    bIsAlive = true;
    HealingBoostAtDeath = 0.0f;

    UE_LOG(LogTemp, Log, TEXT("[CharacterDataComponent] %s: Initialized (%s) - HP: %d, EP: %d"),
           *GetOwner()->GetName(),
           *CharacterData->Name,
           MaxHP,
           MaxEP);
}

int32 *UCharacterDataComponent::LiveFieldFor(EWorldPillar Pillar)
{
    switch (Pillar)
    {
    case EWorldPillar::Mind:   return &LiveWorldMind;
    case EWorldPillar::Body:   return &LiveWorldBody;
    case EWorldPillar::Spirit: return &LiveWorldSpirit;
    default:                   return nullptr;
    }
}

int32 UCharacterDataComponent::GetWorldStat(EWorldPillar Pillar) const
{
    switch (Pillar)
    {
    case EWorldPillar::Mind:   return LiveWorldMind;
    case EWorldPillar::Body:   return LiveWorldBody;
    case EWorldPillar::Spirit: return LiveWorldSpirit;
    default:                   return 0;
    }
}

void UCharacterDataComponent::SeedWorldStats()
{
    FName RunKey;
    const UTrialRunSubsystem *Run = FindRunLevelStore(RunKey);
    // D-289: in a run a party member starts at 1 / 1 / 1 (plus the portal shop's points), whatever its asset says
    const int32 BaseMind   = Run ? Run->GetRunStartLevel(RunKey, EWorldPillar::Mind)   : CharacterData ? CharacterData->WorldMindLevel   : 0;
    const int32 BaseBody   = Run ? Run->GetRunStartLevel(RunKey, EWorldPillar::Body)   : CharacterData ? CharacterData->WorldBodyLevel   : 0;
    const int32 BaseSpirit = Run ? Run->GetRunStartLevel(RunKey, EWorldPillar::Spirit) : CharacterData ? CharacterData->WorldSpiritLevel : 0;

    const FPartyMember *Member = PartyMemberId.IsValid() ? FindCarriedPartyMember() : nullptr;
    if (Member)
    {
        HeadStartMind = Member->HeadStartMind;
        HeadStartBody = Member->HeadStartBody;
        HeadStartSpirit = Member->HeadStartSpirit;
    }

    const int32 RunMind   = Run ? Run->GetRunEarnedLevels(RunKey, EWorldPillar::Mind)   : 0;
    const int32 RunBody   = Run ? Run->GetRunEarnedLevels(RunKey, EWorldPillar::Body)   : 0;
    const int32 RunSpirit = Run ? Run->GetRunEarnedLevels(RunKey, EWorldPillar::Spirit) : 0;

    // D-237
    const bool bKept = Member && !Run;
    const int32 KeptMind   = bKept ? Member->KeptMind   : 0;
    const int32 KeptBody   = bKept ? Member->KeptBody   : 0;
    const int32 KeptSpirit = bKept ? Member->KeptSpirit : 0;

    LiveWorldMind   = FMath::Clamp(BaseMind   + HeadStartMind   + RunMind   + KeptMind,   0, WorldStatConstants::LIVE_MAX);
    LiveWorldBody   = FMath::Clamp(BaseBody   + HeadStartBody   + RunBody   + KeptBody,   0, WorldStatConstants::LIVE_MAX);
    LiveWorldSpirit = FMath::Clamp(BaseSpirit + HeadStartSpirit + RunSpirit + KeptSpirit, 0, WorldStatConstants::LIVE_MAX);
    WorldStatPurchaseCount = Run ? Run->GetRunLevelPurchases(RunKey) : WorldStatPurchaseCount;
}

int32 UCharacterDataComponent::GetOverCapPoints(EWorldPillar Pillar) const
{
    FName RunKey;
    const UTrialRunSubsystem *Run = FindRunLevelStore(RunKey);
    return Run ? Run->GetRunOverCap(RunKey, Pillar) : 0;
}

void UCharacterDataComponent::ResetRunWorldStats()
{
    FName RunKey;
    if (UTrialRunSubsystem *Run = FindRunLevelStore(RunKey))
    {
        Run->ForgetRunLevels(RunKey);
    }
    SeedWorldStats();
    WorldStatPurchaseCount = 0;
}

bool UCharacterDataComponent::AddEarnedWorldStat(EWorldPillar Pillar, int32 N)
{
    if (N <= 0)
    {
        return false;
    }
    int32 *Live = LiveFieldFor(Pillar);
    if (!Live || *Live >= WorldStatConstants::LIVE_MAX)
    {
        return false;
    }
    const int32 Granted = FMath::Min(*Live + N, WorldStatConstants::LIVE_MAX) - *Live;
    *Live += Granted;
    FName RunKey;
    if (UTrialRunSubsystem *Run = FindRunLevelStore(RunKey))
    {
        Run->AddRunEarnedLevels(RunKey, Pillar, Granted);
    }
    return true;
}

bool UCharacterDataComponent::SetHeadStartAllocation(int32 M, int32 B, int32 S)
{
    if (M < 0 || B < 0 || S < 0)
    {
        return false;
    }
    if (M + B + S > WorldStatConstants::HEAD_START_BUDGET)
    {
        return false;
    }
    HeadStartMind = M;
    HeadStartBody = B;
    HeadStartSpirit = S;
    const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    UPartySessionSubsystem *PartySession = GI && PartyMemberId.IsValid() ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
    if (PartySession)
    {
        const int32 Slot = PartySession->GetMemberSlotOf(this);
        if (Slot != INDEX_NONE)
        {
            PartySession->SetMemberHeadStart(Slot, M, B, S);
        }
    }
    SeedWorldStats();
    return true;
}

void UCharacterDataComponent::IncrementPurchaseCount()
{
    ++WorldStatPurchaseCount;
    FName RunKey;
    if (UTrialRunSubsystem *Run = FindRunLevelStore(RunKey))
    {
        Run->AddRunLevelPurchase(RunKey);
    }
}

void UCharacterDataComponent::ResetToMax()
{
    if (HasServerAuthority())
    {
        CurrentHP = MaxHP;

        CurrentEP = IsBrokenDarkness() ? 0 : MaxEP;

        bIsAlive = true;
        HealingBoostAtDeath = 0.0f;
        OnHPChanged.Broadcast(CurrentHP, MaxHP);
        OnEPChanged.Broadcast(CurrentEP, MaxEP);
    }
}

void UCharacterDataComponent::ServerTakeDamage(int32 Damage)
{
    if (!HasServerAuthority() || Damage <= 0 || !bIsAlive)
        return;

    CurrentHP = FMath::Max(0, CurrentHP - Damage);
    OnHPChanged.Broadcast(CurrentHP, MaxHP);
    CheckDeath();
}

int32 UCharacterDataComponent::ServerHeal(int32 Amount)
{
    if (!HasServerAuthority() || Amount <= 0 || !bIsAlive)
        return 0;

    if (FightHealCapShare > 0.0f)
    {
        const int32 Cap = FMath::Max(1, FMath::FloorToInt(MaxHP * FightHealCapShare));
        if (Amount > Cap)
        {
            UE_LOG(LogTemp, Log, TEXT("[CharacterDataComponent] %s's heal of %d held to %d (%.0f%% of max HP, S-79)"), *GetNameSafe(GetOwner()), Amount, Cap,
                   FightHealCapShare * 100.0f);
            Amount = Cap;
        }
    }
    const int32 HPBefore = CurrentHP;
    CurrentHP = FMath::Min(MaxHP, CurrentHP + Amount);
    OnHPChanged.Broadcast(CurrentHP, MaxHP);
    return CurrentHP - HPBefore;  // S-137: the HP really gained (an overheal shows only what was missing)
}

void UCharacterDataComponent::ServerSetHP(int32 NewHP)
{
    if (!HasServerAuthority())
        return;

    CurrentHP = FMath::Clamp(NewHP, 0, MaxHP);
    OnHPChanged.Broadcast(CurrentHP, MaxHP);
    CheckDeath();
}

void UCharacterDataComponent::ServerSpendEnergy(int32 Amount)
{
    if (!HasServerAuthority() || Amount <= 0)
        return;

    CurrentEP = FMath::Max(0, CurrentEP - Amount);
    OnEPChanged.Broadcast(CurrentEP, MaxEP);
}

void UCharacterDataComponent::ServerGainEnergy(int32 Amount)
{
    if (!HasServerAuthority() || Amount <= 0)
        return;

    // S-100 (Q-S99): Broken Darkness takes items' and effects' EP too; its turn-start refill stays shut (TurnStartEnergy::Apply).
    if (CharacterData &&
        CharacterData->CharacterClass == ECharacterClass::Resonator &&
        !HasUsableEPTarget())
    {
        return;
    }

    // An overloaded Broken Darkness (above MaxEP, ET-30) is never pulled back down by a gain.
    CurrentEP = FMath::Max(CurrentEP, FMath::Min(MaxEP, CurrentEP + Amount));
    OnEPChanged.Broadcast(CurrentEP, MaxEP);
}

void UCharacterDataComponent::ServerSetEP(int32 NewEP)
{
    if (!HasServerAuthority())
        return;

    if (bIsBrokenDarkness && NewEP > 0)
        return;

    if (CharacterData &&
        CharacterData->CharacterClass == ECharacterClass::Resonator &&
        !HasUsableEPTarget() &&
        NewEP > 0)
    {
        return;
    }

    CurrentEP = FMath::Clamp(NewEP, 0, MaxEP);
    OnEPChanged.Broadcast(CurrentEP, MaxEP);
}

void UCharacterDataComponent::ServerGainBrokenDarknessEnergy(int32 Amount, int32 AbsoluteMax)
{
    if (!HasServerAuthority() || Amount <= 0)
        return;

    CurrentEP = FMath::Min(CurrentEP + Amount, AbsoluteMax);
    OnEPChanged.Broadcast(CurrentEP, MaxEP);
}

void UCharacterDataComponent::CheckDeath()
{
    if (CurrentHP <= 0 && bIsAlive && bCannotFall)
    {
        CurrentHP = MaxHP;
        OnHPChanged.Broadcast(CurrentHP, MaxHP);
        UE_LOG(LogTemp, Log, TEXT("[CharacterDataComponent] %s reached 0 HP in a practice fight: refilled to %d (B-611)"),
               *GetNameSafe(GetOwner()), MaxHP);
        return;
    }
    if (CurrentHP <= 0 && bIsAlive)
    {
        if (USkillEffectManager *SEM = GetSkillEffectManager())
        {
            if (AActor *Owner = GetOwner())
            {
                // D-253
                const bool bSaveTakesEffects = SEM->DoesNextLastStandTakeEffects(Owner);
                const float SaveBoostPercent = bSaveTakesEffects ? SEM->GetTotalStatModifier(Owner, ESkillEffectType::HealingReceivedBuff) : 0.0f;

                const float LastStandPercent = SEM->ConsumeLastStandCharge(Owner);
                if (LastStandPercent >= 0.0f)
                {
                    const float HPFraction = (LastStandPercent > 0.0f)
                                                 ? (LastStandPercent / 100.0f)
                                                 : ItemConstants::REVIVE_HP_PERCENT;
                    CurrentHP = FMath::Max(1, FMath::RoundToInt(MaxHP * HPFraction));
                    if (bSaveTakesEffects)
                    {
                        CurrentHP = GetBoostedRevivalHP(HPFraction, SaveBoostPercent);
                        SEM->RemoveEffectsOnDeath(Owner);
                        CurrentHP = GetBoostedRevivalHP(HPFraction, SaveBoostPercent);
                    }
                    OnHPChanged.Broadcast(CurrentHP, MaxHP);
                    UE_LOG(LogTemp, Log, TEXT("[CharacterDataComponent] %s last stand at %d HP (%.0f%% of MaxHP, +%.0f%% Healing Boost)"),
                           *Owner->GetName(), CurrentHP, HPFraction * 100.0f, SaveBoostPercent);
                    return;
                }
            }
        }

        // D-253, D-064
        USkillEffectManager *Effects = GetSkillEffectManager();
        AActor *Fallen = GetOwner();
        HealingBoostAtDeath = (Effects && Fallen) ? Effects->GetTotalStatModifier(Fallen, ESkillEffectType::HealingReceivedBuff) : 0.0f;
        bIsAlive = false;
        if (Effects && Fallen)
        {
            Effects->RemoveEffectsOnDeath(Fallen);
        }
        OnDied.Broadcast(GetOwner());
    }
}

bool UCharacterDataComponent::HasServerAuthority() const
{
    return WoRAuthority::HasAuthority(GetOwner());
}

int32 UCharacterDataComponent::GetBoostedRevivalHP(float MaxHPFraction, float HealingBoostPercent) const
{
    const float Boosted = MaxHP * MaxHPFraction * (1.0f + FMath::Max(0.0f, HealingBoostPercent) / CombatConstants::STAT_PERCENT_DIVISOR);
    return FMath::Clamp(FMath::RoundToInt(Boosted), 1, FMath::Max(1, MaxHP));
}

void UCharacterDataComponent::ServerResurrect(int32 HPToRestore)
{
    if (!HasServerAuthority() || bIsAlive)
        return;

    bIsAlive = true;
    HealingBoostAtDeath = 0.0f;
    CurrentHP = FMath::Clamp(HPToRestore, 1, MaxHP);
    OnResurrected.Broadcast(GetOwner());
    OnHPChanged.Broadcast(CurrentHP, MaxHP);
}

void UCharacterDataComponent::OnRep_CurrentHP()
{
    OnHPChanged.Broadcast(CurrentHP, MaxHP);
}

void UCharacterDataComponent::OnRep_CurrentEP()
{
    OnEPChanged.Broadcast(CurrentEP, MaxEP);
}

void UCharacterDataComponent::OnRep_CurrentActions()
{
    OnActionsChanged.Broadcast(CurrentActions, GetMaxActions());
}

void UCharacterDataComponent::OnRep_SkillsUsedThisTurn()
{
    OnActionsChanged.Broadcast(CurrentActions, GetMaxActions());
}

void UCharacterDataComponent::OnRep_bIsAlive()
{
    if (bIsAlive)
        OnResurrected.Broadcast(GetOwner());
    else
        OnDied.Broadcast(GetOwner());
}

bool UCharacterDataComponent::IsBrokenDarkness() const
{
    return bIsBrokenDarkness;
}

ESpellElement UCharacterDataComponent::GetDisplayElement() const
{
    return CharacterData && CharacterData->IsCaster() ? GetFightInnateElement() : ESpellElement::Generic;
}

void UCharacterDataComponent::SetFightElement(ESpellElement Element)
{
    bHasFightElement = true;
    FightElement = Element;
}

ESpellElement UCharacterDataComponent::GetFightInnateElement() const
{
    if (bHasFightElement)
    {
        return FightElement;
    }
    return CharacterData ? CharacterData->InnateElement : ESpellElement::Generic;
}

void UCharacterDataComponent::ServerSetBrokenDarkness(bool bNewState)
{
    if (!HasServerAuthority())
        return;

    if (bIsBrokenDarkness == bNewState)
        return;

    bIsBrokenDarkness = bNewState;

    if (bIsBrokenDarkness)
    {
        OnEPChanged.Broadcast(CurrentEP, MaxEP);
    }
    else
    {
        CurrentEP = MaxEP;
        OnEPChanged.Broadcast(CurrentEP, MaxEP);
    }
}

void UCharacterDataComponent::OnRep_bIsBrokenDarkness()
{
    if (bIsBrokenDarkness)
    {
        OnEPChanged.Broadcast(CurrentEP, MaxEP);
    }
}

int32 UCharacterDataComponent::CalculateMaxHealth() const
{
    if (!CharacterData)
        return 100;
    return CharacterData->CalculateMaxHealth();
}

int32 UCharacterDataComponent::CalculateMaxEnergy() const
{
    if (!CharacterData)
        return 100;
    return CharacterData->CalculateMaxEnergy();
}

UWeaponData *UCharacterDataComponent::GetActiveWeapon() const
{
    ULoadoutComponent *Loadout = GetOwner() ? GetOwner()->FindComponentByClass<ULoadoutComponent>() : nullptr;
    if (Loadout)
    {
        return Loadout->GetActiveWeapon();
    }
    return nullptr;
}

bool UCharacterDataComponent::HasUsableEPTarget() const
{
    ULoadoutComponent *Loadout = GetOwner() ? GetOwner()->FindComponentByClass<ULoadoutComponent>() : nullptr;
    if (!Loadout)
    {
        return false;
    }

    if (Loadout->GetActiveWeapon() != nullptr)
    {
        return true;
    }

    if (Loadout->GetPrimarySlotType() == EPrimarySlotType::Evolution)
    {
        return true;
    }

    return false;
}

namespace
{
    using ECrystalPillar = EWorldPillar;

    FWoRStatLayers BuildPillarLayers(AActor *Owner, float BaseValue, ECrystalPillar Pillar)
    {
        FWoRStatLayers Layers = FWoRStatLayers::ForPillar(BaseValue);
        if (!Owner)
        {
            return Layers;
        }
        ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>();
        if (!Loadout)
        {
            return Layers;
        }

        // D-147
        float CrystalPercent = 0.0f;
        for (const FAttachedEvolution &Evolution : Loadout->GatherAttachedEvolutions())
        {
            if (!WoREvolutionPlacement::GivesStats(Evolution.Place))
            {
                continue;
            }
            const FEquipmentStatBonus &Base = Evolution.Attachment.Item->BaseStatBonus;
            const FEquipmentStatBonus &Rolled = Evolution.Attachment.GeneratedStatBonus;
            switch (Pillar)
            {
            case ECrystalPillar::Mind:   CrystalPercent += Base.BonusMindModifierPercent   + Rolled.BonusMindModifierPercent;   break;
            case ECrystalPillar::Body:   CrystalPercent += Base.BonusBodyModifierPercent   + Rolled.BonusBodyModifierPercent;   break;
            case ECrystalPillar::Spirit: CrystalPercent += Base.BonusSpiritModifierPercent + Rolled.BonusSpiritModifierPercent; break;
            }
        }
        Layers.StoneFactor = 1.0f + CrystalPercent / CombatConstants::STAT_PERCENT_DIVISOR;

        const FEquipmentStatBonus Bonus = Loadout->GetActiveStatBonus(Owner);
        float EquipmentPercent = 0.0f;
        switch (Pillar)
        {
        case ECrystalPillar::Mind:   EquipmentPercent = Bonus.BonusMindModifierPercent;   break;
        case ECrystalPillar::Body:   EquipmentPercent = Bonus.BonusBodyModifierPercent;   break;
        case ECrystalPillar::Spirit: EquipmentPercent = Bonus.BonusSpiritModifierPercent; break;
        }
        Layers.GearFactor = 1.0f + EquipmentPercent / CombatConstants::STAT_PERCENT_DIVISOR;

        if (UWorld *World = Owner->GetWorld())
        {
            if (UGameInstance *GI = World->GetGameInstance())
            {
                if (USkillEffectManager *SEM = WoRFight::Get<USkillEffectManager>(GI))
                {
                    ESkillEffectType BuffType = ESkillEffectType::MindBuff;
                    ESkillEffectType DebuffType = ESkillEffectType::MindDebuff;
                    switch (Pillar)
                    {
                    case ECrystalPillar::Mind:   BuffType = ESkillEffectType::MindBuff;   DebuffType = ESkillEffectType::MindDebuff;   break;
                    case ECrystalPillar::Body:   BuffType = ESkillEffectType::BodyBuff;   DebuffType = ESkillEffectType::BodyDebuff;   break;
                    case ECrystalPillar::Spirit: BuffType = ESkillEffectType::SpiritBuff; DebuffType = ESkillEffectType::SpiritDebuff; break;
                    }
                    const float PillarBuff = SEM->GetTotalStatModifier(Owner, BuffType);
                    const float PillarDebuff = SEM->GetTotalStatModifier(Owner, DebuffType);
                    Layers.TransientFactor = FMath::Max(0.0f, 1.0f + (PillarBuff - PillarDebuff) / CombatConstants::STAT_PERCENT_DIVISOR);
                }
            }
        }

        return Layers;
    }

    float ApplyEvolutionPillarModifier(AActor *Owner, float BaseValue, ECrystalPillar Pillar)
    {
        const FWoRStatLayers Layers = BuildPillarLayers(Owner, BaseValue, Pillar);
        const float Modifier = FMath::Clamp(Layers.StoneFactor * Layers.GearFactor * Layers.TransientFactor,
                                            CombatConstants::STAT_MODIFIER_MIN, CombatConstants::STAT_MODIFIER_MAX);
        return BaseValue * Modifier;
    }
}

float UCharacterDataComponent::GetEvolutionModifiedMind() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }
    float OnGAS = 0.0f;
    // TODO: GAS (wor.Effects.UseGAS 1): the scale isn't a pillar layer (BuildPillarLayers), so GAS-derived sub-stats read the unscaled pillar; make it a layer then (desktop review; the same for Body and Spirit).
    const float OverCapScale = OverCapRules::ScaleFor(GetOverCapPoints(EWorldPillar::Mind));
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetMindAttribute(), OnGAS))
    {
        return OnGAS * OverCapScale;
    }
    return ApplyEvolutionPillarModifier(GetOwner(), CharacterData->GetEffectiveMindForLevel(GetWorldMind()), ECrystalPillar::Mind) * OverCapScale;
}

float UCharacterDataComponent::GetEvolutionModifiedBody() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }
    float OnGAS = 0.0f;
    const float OverCapScale = OverCapRules::ScaleFor(GetOverCapPoints(EWorldPillar::Body));
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetBodyAttribute(), OnGAS))
    {
        return OnGAS * OverCapScale;
    }
    return ApplyEvolutionPillarModifier(GetOwner(), CharacterData->GetEffectiveBodyForLevel(GetWorldBody()), ECrystalPillar::Body) * OverCapScale;
}

float UCharacterDataComponent::GetEvolutionModifiedSpirit() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }
    float OnGAS = 0.0f;
    const float OverCapScale = OverCapRules::ScaleFor(GetOverCapPoints(EWorldPillar::Spirit));
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetSpiritAttribute(), OnGAS))
    {
        return OnGAS * OverCapScale;
    }
    return ApplyEvolutionPillarModifier(GetOwner(), CharacterData->GetEffectiveSpiritForLevel(GetWorldSpirit()), ECrystalPillar::Spirit) * OverCapScale;
}

bool UCharacterDataComponent::GetPillarLayers(EWorldPillar Pillar, FWoRStatLayers &OutLayers) const
{
    if (!CharacterData)
    {
        return false;
    }
    float WorldBase = 0.0f;
    switch (Pillar)
    {
    case EWorldPillar::Mind:   WorldBase = CharacterData->GetEffectiveMindForLevel(GetWorldMind());     break;
    case EWorldPillar::Body:   WorldBase = CharacterData->GetEffectiveBodyForLevel(GetWorldBody());     break;
    case EWorldPillar::Spirit: WorldBase = CharacterData->GetEffectiveSpiritForLevel(GetWorldSpirit()); break;
    }
    OutLayers = BuildPillarLayers(GetOwner(), WorldBase, Pillar);
    return true;
}

void UCharacterDataComponent::RecomputeMaxPools()
{
    if (!HasServerAuthority() || !CharacterData)
    {
        return;
    }

    int32 BonusMaxHP = 0;
    int32 BonusMaxEnergy = 0;
    float HPPct = 0.0f;
    float EPPct = 0.0f;
    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            const FEquipmentStatBonus Bonus = Loadout->GetActiveStatBonus(Owner);
            BonusMaxHP = Bonus.BonusMaxHP;
            BonusMaxEnergy = Bonus.BonusMaxEnergy;

            HPPct = Loadout->GetAttachedStonePercentForType(ECrystalType::MaxHPStone);
            EPPct = Loadout->GetAttachedStonePercentForType(ECrystalType::MaxEPStone);
        }

        if (USkillEffectManager *SEM = GetSkillEffectManager())
        {
            HPPct += SEM->GetTotalStatModifier(Owner, ESkillEffectType::MaxHPBuff) -
                     SEM->GetTotalStatModifier(Owner, ESkillEffectType::MaxHPDebuff);
            EPPct += SEM->GetTotalStatModifier(Owner, ESkillEffectType::MaxEnergyBuff) -
                     SEM->GetTotalStatModifier(Owner, ESkillEffectType::MaxEnergyDebuff);
        }
    }

    const float ModifiedBody = GetEvolutionModifiedBody();
    const float HPStatPortion = FMath::Min(
        CombatConstants::MAX_HEALTH_BASE +
            (ModifiedBody * CharacterData->GetTotalMaxHealth() * CombatConstants::MAX_HEALTH_PER_POINT),
        CombatConstants::MAX_HEALTH_CAP);
    MaxHPLayers.StatPortion = HPStatPortion;
    MaxHPLayers.GearAmount = BonusMaxHP * CombatConstants::GEAR_MAX_HEALTH_PER_POINT;
    MaxHPLayers.PercentFactor = 1.0f + HPPct / CombatConstants::STAT_PERCENT_DIVISOR;
    MaxHP = MaxHPLayers.Compose();

    const float ModifiedSpirit = GetEvolutionModifiedSpirit();
    const float EPStatPortion = FMath::Min(
        CombatConstants::MAX_ENERGY_BASE +
            (ModifiedSpirit * CharacterData->GetTotalMaxEnergy() * CombatConstants::MAX_ENERGY_PER_POINT),
        CombatConstants::MAX_ENERGY_CAP);
    MaxEPLayers.StatPortion = EPStatPortion;
    MaxEPLayers.GearAmount = BonusMaxEnergy * CombatConstants::GEAR_MAX_ENERGY_PER_POINT;
    MaxEPLayers.PercentFactor = 1.0f + EPPct / CombatConstants::STAT_PERCENT_DIVISOR;
    MaxEP = MaxEPLayers.Compose();
}

bool UCharacterDataComponent::GetMaxHPLayers(FWoRPoolLayers &OutLayers) const
{
    if (!CharacterData || MaxHPLayers.Compose() != MaxHP)
    {
        return false;
    }
    OutLayers = MaxHPLayers;
    return true;
}

bool UCharacterDataComponent::GetMaxEPLayers(FWoRPoolLayers &OutLayers) const
{
    if (!CharacterData || MaxEPLayers.Compose() != MaxEP)
    {
        return false;
    }
    OutLayers = MaxEPLayers;
    return true;
}

float UCharacterDataComponent::GetEquipmentModifiedLuck() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }

    float OnGAS = 0.0f;
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetLuckAttribute(), OnGAS))
    {
        return OnGAS;
    }
    FWoRStatLayers Layers;
    GetStatLayers(ESubStat::Luck, Layers);
    return Layers.Compose();
}

float UCharacterDataComponent::GetLuckModifiedChance(float BaseChance, float LuckMaxBonus) const
{
    return BaseChance + GetEquipmentModifiedLuck() * LuckMaxBonus;
}

bool UCharacterDataComponent::RollLuckChance(float BaseChance, float LuckMaxBonus) const
{
    return UBattleRandomSubsystem::FRand(this) < GetLuckModifiedChance(BaseChance, LuckMaxBonus);
}

float UCharacterDataComponent::GetEvolutionModifiedSpellDamage() const
{
    if (!CharacterData)
    {
        return 1.0f;
    }
    const float ModifiedMind = GetEvolutionModifiedMind();
    const int32 TotalPoints = CharacterData->GetTotalSpellDamage();
    return 1.0f + (ModifiedMind * TotalPoints * CombatConstants::SPELL_DAMAGE_PER_POINT);
}

float UCharacterDataComponent::GetEvolutionModifiedRawDamage() const
{
    if (!CharacterData)
    {
        return 1.0f;
    }
    const float ModifiedBody = GetEvolutionModifiedBody();
    const int32 TotalPoints = CharacterData->GetTotalRawDamage();
    return 1.0f + (ModifiedBody * TotalPoints * CombatConstants::RAW_DAMAGE_PER_POINT);
}

float UCharacterDataComponent::GetEvolutionModifiedCritChance() const
{
    if (!CharacterData)
    {
        return CombatConstants::CRIT_CHANCE_BASE;
    }
    return GetLuckModifiedChance(CombatConstants::CRIT_CHANCE_BASE, CombatConstants::CRIT_CHANCE_LUCK_BONUS);
}

float UCharacterDataComponent::GetEvolutionModifiedFlatDefense() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }
    // TODO rename to GetEvolutionModifiedDefenseReduction.
    const float ModifiedBody = GetEvolutionModifiedBody();
    const int32 TotalPoints = CharacterData->GetTotalDefense();
    return FMath::Min(ModifiedBody * TotalPoints * CombatConstants::DEFENSE_PER_POINT, CombatConstants::UNIVERSAL_STAT_CAP);
}

float UCharacterDataComponent::GetEquipmentSpellDamageTerm() const
{
    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            return Loadout->GetActiveStatBonus(Owner).BonusSpellDamage * CombatConstants::SPELL_DAMAGE_PER_POINT;
        }
    }
    return 0.0f;
}

float UCharacterDataComponent::GetStoneSpellDamageFactor() const
{
    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            return 1.0f + Loadout->GetAttachedStonePercent(ESubStat::SpellDamage) / CombatConstants::STAT_PERCENT_DIVISOR;
        }
    }
    return 1.0f;
}

float UCharacterDataComponent::GetTransientSpellDamageFactor() const
{
    if (AActor *Owner = GetOwner())
    {
        if (USkillEffectManager *SEM = GetSkillEffectManager())
        {
            return 1.0f + SEM->GetNetStatModifier(Owner, ESubStat::SpellDamage) / CombatConstants::STAT_PERCENT_DIVISOR;
        }
    }
    return 1.0f;
}

float UCharacterDataComponent::GetEffectiveSpellDamage() const
{
    float OnGAS = 0.0f;
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetSpellDamageAttribute(), OnGAS))
    {
        return OnGAS;
    }
    FWoRStatLayers Layers;
    GetStatLayers(ESubStat::SpellDamage, Layers);
    return Layers.Compose();
}

float UCharacterDataComponent::GetEquipmentRawDamageTerm() const
{
    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            return Loadout->GetActiveStatBonus(Owner).BonusRawDamage * CombatConstants::RAW_DAMAGE_PER_POINT;
        }
    }
    return 0.0f;
}

float UCharacterDataComponent::GetStoneRawDamageFactor() const
{
    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            return 1.0f + Loadout->GetAttachedStonePercent(ESubStat::RawDamage) / CombatConstants::STAT_PERCENT_DIVISOR;
        }
    }
    return 1.0f;
}

float UCharacterDataComponent::GetTransientRawDamageFactor() const
{
    if (AActor *Owner = GetOwner())
    {
        if (USkillEffectManager *SEM = GetSkillEffectManager())
        {
            return 1.0f + SEM->GetNetStatModifier(Owner, ESubStat::RawDamage) / CombatConstants::STAT_PERCENT_DIVISOR;
        }
    }
    return 1.0f;
}

float UCharacterDataComponent::GetEffectiveRawDamage() const
{
    float OnGAS = 0.0f;
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetRawDamageAttribute(), OnGAS))
    {
        return OnGAS;
    }
    FWoRStatLayers Layers;
    GetStatLayers(ESubStat::RawDamage, Layers);
    return Layers.Compose();
}

float UCharacterDataComponent::GetEffectiveActionSpeed() const
{
    if (!CharacterData)
    {
        return 1.0f;
    }
    float OnGAS = 0.0f;
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetActionSpeedAttribute(), OnGAS))
    {
        return OnGAS;
    }
    FWoRStatLayers Layers;
    GetStatLayers(ESubStat::ActionSpeed, Layers);
    return Layers.Compose();
}

float UCharacterDataComponent::GetEffectiveSpellSpeed() const
{
    if (!CharacterData)
    {
        return 1.0f;
    }
    float OnGAS = 0.0f;
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetSpellSpeedAttribute(), OnGAS))
    {
        return OnGAS;
    }
    FWoRStatLayers Layers;
    GetStatLayers(ESubStat::SpellSpeed, Layers);
    return Layers.Compose();
}

bool UCharacterDataComponent::GetStatLayers(ESubStat Stat, FWoRStatLayers &OutLayers) const
{
    OutLayers = FWoRStatLayers::ForStat(Stat);
    AActor *Owner = GetOwner();
    ULoadoutComponent *Loadout = Owner ? Owner->FindComponentByClass<ULoadoutComponent>() : nullptr;
    const USkillEffectManager *SEM = Owner ? GetSkillEffectManager() : nullptr;
    auto ReadStoneAndTransient = [&]()
    {
        if (Loadout)
        {
            OutLayers.StoneFactor = 1.0f + Loadout->GetAttachedStonePercent(Stat) / CombatConstants::STAT_PERCENT_DIVISOR;
        }
        if (SEM)
        {
            OutLayers.TransientFactor = 1.0f + SEM->GetNetStatModifier(Owner, Stat) / CombatConstants::STAT_PERCENT_DIVISOR;
        }
    };
    auto FloorTransient = [&OutLayers]() { OutLayers.TransientFactor = FMath::Max(0.0f, OutLayers.TransientFactor); };

    switch (Stat)
    {
    case ESubStat::SpellDamage:
        OutLayers.StatBase = FMath::Min(GetEvolutionModifiedSpellDamage(), CombatConstants::STAT_MULT_CAP);
        OutLayers.GearFactor = 1.0f + GetEquipmentSpellDamageTerm();
        OutLayers.StoneFactor = GetStoneSpellDamageFactor();
        OutLayers.TransientFactor = GetTransientSpellDamageFactor();
        return true;
    case ESubStat::RawDamage:
        OutLayers.StatBase = FMath::Min(GetEvolutionModifiedRawDamage(), CombatConstants::STAT_MULT_CAP);
        OutLayers.GearFactor = 1.0f + GetEquipmentRawDamageTerm();
        OutLayers.StoneFactor = GetStoneRawDamageFactor();
        OutLayers.TransientFactor = GetTransientRawDamageFactor();
        return true;
    case ESubStat::ActionSpeed:
        if (CharacterData)
        {
            OutLayers.StatBase = FMath::Min(CharacterData->CalculateAnimationSpeed(), CombatConstants::STAT_MULT_CAP);
            if (Loadout)
            {
                OutLayers.GearFactor = 1.0f + Loadout->GetActiveStatBonus(Owner).BonusActionSpeed * CombatConstants::ANIMATION_SPEED_PER_POINT;
            }
            ReadStoneAndTransient();
        }
        return true;
    case ESubStat::SpellSpeed:
        if (CharacterData)
        {
            OutLayers.StatBase = FMath::Min(CharacterData->CalculateSpellSpeed(), CombatConstants::STAT_MULT_CAP);
            if (Loadout)
            {
                OutLayers.GearFactor = 1.0f + Loadout->GetActiveStatBonus(Owner).BonusSpellSpeed * CombatConstants::SPELL_SPEED_PER_POINT;
            }
            ReadStoneAndTransient();
        }
        return true;
    case ESubStat::StatusMultiplier:
        OutLayers.StatBase = FMath::Min(GetEvolutionModifiedStatusMultiplier(), CombatConstants::STAT_MULT_CAP);
        if (Loadout)
        {
            OutLayers.GearFactor =
                1.0f + Loadout->GetActiveStatBonus(Owner).BonusStatusMultiplier * CombatConstants::STATUS_MULTIPLIER_PER_POINT;
        }
        ReadStoneAndTransient();
        FloorTransient();
        return true;
    case ESubStat::Defense:
        if (!CharacterData)
        {
            return false;
        }
        OutLayers.StatBase = FMath::Min(GetEvolutionModifiedFlatDefense(), CombatConstants::UNIVERSAL_STAT_CAP);
        if (Loadout)
        {
            OutLayers.GearFactor = 1.0f + Loadout->GetActiveStatBonus(Owner).BonusDefense * CombatConstants::DEFENSE_PER_POINT;
        }
        ReadStoneAndTransient();
        FloorTransient();
        return true;
    case ESubStat::CritDamage:
        OutLayers.StatBase = CombatConstants::CRIT_DMG_BASE;
        if (CharacterData)
        {
            OutLayers.StatBase = FMath::Min(CombatConstants::CRIT_DMG_BASE + GetEvolutionModifiedMind() * CharacterData->GetTotalCritDamage() *
                                                                               CombatConstants::CRIT_DAMAGE_PER_POINT,
                                            CombatConstants::CRIT_DAMAGE_STAT_CAP);
        }
        if (Loadout)
        {
            OutLayers.GearFactor = 1.0f + Loadout->GetActiveStatBonus(Owner).BonusCritDamage * CombatConstants::CRIT_DAMAGE_PER_POINT;
        }
        ReadStoneAndTransient();
        return true;
    case ESubStat::Efficiency:
        if (!CharacterData)
        {
            return false;
        }
        OutLayers.StatBase = FMath::Min(GetEvolutionModifiedMind() * CharacterData->GetTotalEfficiency() * CombatConstants::EFFICIENCY_PER_POINT,
                                        CombatConstants::EFFICIENCY_MAX);
        if (Loadout)
        {
            OutLayers.GearFactor = 1.0f + Loadout->GetActiveStatBonus(Owner).BonusEfficiency * CombatConstants::EFFICIENCY_PER_POINT;
        }
        ReadStoneAndTransient();
        return true;
    case ESubStat::Luck:
        if (!CharacterData)
        {
            return false;
        }
        OutLayers.StatBase = FMath::Min(GetEvolutionModifiedSpirit() * CharacterData->GetTotalLuck() * CombatConstants::LUCK_PER_POINT /
                                            CombatConstants::LUCK_RAW_MAX,
                                        1.0f);
        if (Loadout)
        {
            OutLayers.GearFactor = 1.0f + Loadout->GetActiveStatBonus(Owner).BonusLuck * CombatConstants::LUCK_PER_POINT;
        }
        ReadStoneAndTransient();
        return true;
    case ESubStat::Reflex:
        if (!CharacterData)
        {
            return false;
        }
        {
            const float RawPillar = CharacterData->GetEffectiveBodyForLevel(GetWorldBody());
            OutLayers.StatBase = RawPillar > KINDA_SMALL_NUMBER ? GetEvolutionModifiedBody() / RawPillar : 1.0f;
        }
        if (Loadout)
        {
            OutLayers.GearFactor =
                1.0f + static_cast<float>(Loadout->GetActiveStatBonus(Owner).BonusReflex) * CombatConstants::STAT_MULT_PER_POINT;
        }
        ReadStoneAndTransient();
        return true;
    default:
        return false;
    }
}

float UCharacterDataComponent::SpeedWindowGearFactor(EActionType AttackType) const
{
    if (!CharacterData)
    {
        return 1.0f;
    }
    const bool bSpell = (AttackType == EActionType::Spell);

    const float RawPillar = bSpell ? CharacterData->GetEffectiveMindForLevel(GetWorldMind())
                                   : CharacterData->GetEffectiveBodyForLevel(GetWorldBody());
    const float ModPillar = bSpell ? GetEvolutionModifiedMind() : GetEvolutionModifiedBody();
    float Factor = (RawPillar > KINDA_SMALL_NUMBER) ? (ModPillar / RawPillar) : 1.0f;

    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            const FEquipmentStatBonus Bonus = Loadout->GetActiveStatBonus(Owner);
            const float BonusPts = bSpell ? static_cast<float>(Bonus.BonusSpellSpeed) : static_cast<float>(Bonus.BonusActionSpeed);
            const float PerPoint = bSpell ? CombatConstants::SPELL_SPEED_PER_POINT : CombatConstants::ANIMATION_SPEED_PER_POINT;
            Factor *= (1.0f + BonusPts * PerPoint);

            const ESubStat StoneStat = bSpell ? ESubStat::SpellSpeed : ESubStat::ActionSpeed;
            Factor *= (1.0f + Loadout->GetAttachedStonePercent(StoneStat) / CombatConstants::STAT_PERCENT_DIVISOR);
        }

        if (USkillEffectManager *SEM = GetSkillEffectManager())
        {
            const ESubStat SpeedStat = bSpell ? ESubStat::SpellSpeed : ESubStat::ActionSpeed;
            Factor *= (1.0f + SEM->GetNetStatModifier(Owner, SpeedStat) / CombatConstants::STAT_PERCENT_DIVISOR);
        }
    }

    return Factor;
}

float UCharacterDataComponent::ReflexWindowGearFactor() const
{
    if (!CharacterData)
    {
        return 1.0f;
    }

    float OnGAS = 0.0f;
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetReflexAttribute(), OnGAS))
    {
        return OnGAS;
    }
    FWoRStatLayers Layers;
    GetStatLayers(ESubStat::Reflex, Layers);
    return Layers.Compose();
}

FWoRActionPointLayers UCharacterDataComponent::GetActionPointLayers() const
{
    FWoRActionPointLayers Layers;
    // TODO: B-170 follow-up (Q-170a): read the gear's and evolutions' action points once a data field carries them; MaxActionsBuff / MaxActionsDebuff (B-170d) change Max Actions (GetMaxActionsChange), not these points.
    Layers.Debug = DebugActionPoints;
    return Layers;
}

int32 UCharacterDataComponent::GetActionPoints() const
{
    return GetActionPointLayers().Compose();
}

int32 UCharacterDataComponent::GetMaxActions() const
{
    return ActionPipsRules::MaxActionsWithChange(GetMaxActionsBase(), GetMaxActionsChange());
}

int32 UCharacterDataComponent::GetMaxActionsBase() const
{
    // D-282
    // OBSOLETE).
    return ActionPipsRules::MaxActionsForBodyAndReflex(GetWorldBody(), GetReflexPointsForActions());
}

int32 UCharacterDataComponent::GetMaxActionsCapacity() const
{
    return ActionPipsRules::MaxActionsCapacityForBody(GetWorldBody());
}

int32 UCharacterDataComponent::GetReflexPointsForActions() const
{
    if (!CharacterData)
    {
        return 0;
    }
    int32 GearReflex = 0;
    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            GearReflex = Loadout->GetActiveStatBonus(Owner).BonusReflex;
        }
    }
    return FMath::Max(0, CharacterData->GetTotalReflex() + GearReflex);
}

int32 UCharacterDataComponent::GetMaxActionsChange() const
{
    USkillEffectManager *Effects = GetSkillEffectManager();
    AActor *Owner = GetOwner();
    if (!Effects || !Owner)
    {
        return 0;
    }
    const float Net = Effects->GetTotalStatModifier(Owner, ESkillEffectType::MaxActionsBuff) -
                      Effects->GetTotalStatModifier(Owner, ESkillEffectType::MaxActionsDebuff);
    return FMath::RoundToInt(Net);
}

void UCharacterDataComponent::AddWaitingActionChange(int32 Change, int32 TurnsLeft, bool bMayPassMax)
{
    if (!HasServerAuthority() || Change == 0 || TurnsLeft < ActionPipsConstants::ACTION_CHANGE_NEXT_TURN)
    {
        return;
    }
    FWoRWaitingActionChange Waiting;
    Waiting.Change = Change;
    Waiting.TurnsLeft = TurnsLeft;
    Waiting.bMayPassMax = bMayPassMax;
    WaitingActionChanges.Add(Waiting);
    UE_LOG(LogWoRCombat, Verbose, TEXT("[CharacterData] %s: waiting action change %s"), *GetNameSafe(GetOwner()), *Waiting.ToString());
}

void UCharacterDataComponent::ClearWaitingActionChanges()
{
    WaitingActionChanges.Reset();
}

void UCharacterDataComponent::ApplyWaitingActionChanges()
{
    if (!HasServerAuthority() || WaitingActionChanges.Num() == 0)
    {
        return;
    }
    TArray<FWoRWaitingActionChange> Landing;
    for (int32 Index = WaitingActionChanges.Num() - 1; Index >= 0; --Index)
    {
        FWoRWaitingActionChange &Waiting = WaitingActionChanges[Index];
        if (--Waiting.TurnsLeft <= 0)
        {
            Landing.Insert(Waiting, 0);
            WaitingActionChanges.RemoveAt(Index);
        }
    }
    for (const FWoRWaitingActionChange &Gain : Landing)
    {
        if (Gain.Change > 0)
        {
            GainActions(Gain.Change, Gain.bMayPassMax);
        }
    }
    for (const FWoRWaitingActionChange &Loss : Landing)
    {
        if (Loss.Change < 0)
        {
            LoseActions(-Loss.Change);
        }
    }
    if (Landing.Num() > 0)
    {
        UE_LOG(LogWoRCombat, Verbose, TEXT("[CharacterData] %s: %d waiting action change(s) landed, %d actions"), *GetNameSafe(GetOwner()),
               Landing.Num(), CurrentActions);
    }
}

FString UCharacterDataComponent::GetWaitingActionChangesString() const
{
    if (WaitingActionChanges.Num() == 0)
    {
        return TEXT("none");
    }
    TArray<FString> Parts;
    for (const FWoRWaitingActionChange &Waiting : WaitingActionChanges)
    {
        Parts.Add(Waiting.ToString());
    }
    return FString::Join(Parts, TEXT(", "));
}

int32 UCharacterDataComponent::GetActionPointProgress() const
{
    return ActionPipsRules::ActionPointProgress(GetActionPoints());
}

float UCharacterDataComponent::GetReflexRegainShare() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }
    const float ReflexTerm = CharacterData->CalculateReflexWindowBonus() * ReflexWindowGearFactor();
    return FMath::Clamp(ReflexTerm / CombatConstants::WINDOW_CAP_SECONDS, 0.0f, 1.0f);
}

float UCharacterDataComponent::GetRegainReflexValue() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }
    int32 GearReflex = 0;
    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            GearReflex = Loadout->GetActiveStatBonus(Owner).BonusReflex;
        }
    }
    const float ReflexPoints = static_cast<float>(CharacterData->GetTotalReflex() + GearReflex);
    return FMath::Max(0.0f, ReflexPoints * GetEvolutionModifiedBody()); // OBSOLETE for Max since B-645 final (D-282)
}

float UCharacterDataComponent::GetRegainReflexStep() const
{
    const float NaturalBody = CharacterData ? CharacterData->GetEffectiveBodyForLevel(GetWorldBody()) : 1.0f;
    return ActionPipsConstants::REGAIN_STEP * NaturalBody;
}

int32 UCharacterDataComponent::GetActionRegain() const
{
    return ActionPipsConstants::ACTIONS_REGAIN_PER_TURN; // B-645 (D-282): +1; RegainForReflexValue is OBSOLETE
}

FString UCharacterDataComponent::GetActionRegainString() const
{
    return ActionPipsRules::RegainString(GetRegainReflexValue(), GetRegainReflexStep());
}

void UCharacterDataComponent::ResetActionsForFight()
{
    if (!HasServerAuthority())
    {
        return;
    }
    ClearWaitingActionChanges();
    ResetSkillsUsedThisTurn();
    ActionStoneTurnsCounted = 0;
    SecondWindTurnsLeft = 0;
    SetCurrentActions(ActionPipsRules::ActionsAtFightStart(GetMaxActions()));  // D-282
}

bool UCharacterDataComponent::GetActionStoneInHand(FCrystalId &OutStone) const
{
    const ULoadoutComponent *Loadout = GetOwner() ? GetOwner()->FindComponentByClass<ULoadoutComponent>() : nullptr;
    const FRuntimeAttachedItem *Socket = Loadout ? Loadout->GetActiveWeaponStoneSocket() : nullptr;
    if (!Socket || !Socket->IsAugmentStone() || Socket->Crystal.Id.Type != ECrystalType::ActionStone)
    {
        return false;
    }
    OutStone = Socket->Crystal.Id;
    return true;
}

void UCharacterDataComponent::StartSecondWind(int32 Turns)
{
    if (!HasServerAuthority() || Turns <= 0)
    {
        return;
    }
    SecondWindTurnsLeft = Turns;  // D-282
    OnActionsChanged.Broadcast(CurrentActions, GetMaxActions());
}

void UCharacterDataComponent::ApplyTurnStartActionGains()
{
    if (!HasServerAuthority())
    {
        return;
    }
    int32 Gain = 0;
    FCrystalId Stone;
    if (GetActionStoneInHand(Stone))
    {
        const CrystalEffectTable::FActionStoneGain StoneGain = CrystalEffectTable::GetActionStoneGain(Stone.Tier);
        if (StoneGain.EveryTurns > 0)
        {
            ActionStoneTurnsCounted = ActionStoneTurnsCounted >= StoneGain.EveryTurns ? 1 : ActionStoneTurnsCounted + 1;
            Gain += ActionStoneTurnsCounted >= StoneGain.EveryTurns ? StoneGain.Actions : 0;
        }
    }
    else
    {
        ActionStoneTurnsCounted = 0;
    }
    if (SecondWindTurnsLeft > 0)
    {
        --SecondWindTurnsLeft;
        Gain += CrystalEffectTable::SECOND_WIND_ACTIONS;
    }
    if (Gain > 0)
    {
        GainActions(Gain, /*bMayPassMax=*/true);
        UE_LOG(LogWoRCombat, Verbose, TEXT("[CharacterData] %s: +%d turn-start action(s) (Action Stone %d, Second Wind %d left)"),
               *GetNameSafe(GetOwner()), Gain, ActionStoneTurnsCounted, SecondWindTurnsLeft);
    }
    OnActionsChanged.Broadcast(CurrentActions, GetMaxActions());
}

void UCharacterDataComponent::RegainActions()
{
    if (!HasServerAuthority())
    {
        return;
    }
    SetCurrentActions(ActionPipsRules::BankAfterRegain(CurrentActions, GetActionRegain(), GetMaxActions()));
}

void UCharacterDataComponent::GainActions(int32 Amount, bool bMayPassMax)
{
    if (!HasServerAuthority() || Amount <= 0)
    {
        return;
    }
    SetCurrentActions(ActionPipsRules::BankAfterGain(CurrentActions, Amount, GetMaxActions(), bMayPassMax));
}

void UCharacterDataComponent::NoteSkillUsed()
{
    if (!HasServerAuthority())
    {
        return;
    }
    ++SkillsUsedThisTurn;
    OnActionsChanged.Broadcast(CurrentActions, GetMaxActions());
}

void UCharacterDataComponent::NoteActionUsed(EWoRActionCategory Category)
{
    if (!HasServerAuthority())
    {
        return;
    }
    switch (Category)
    {
    case EWoRActionCategory::Skill:
        NoteSkillUsed();
        return;
    case EWoRActionCategory::Utility:
        ++UtilityUsedThisTurn;
        break;
    case EWoRActionCategory::Defend:
        bDefendedThisTurn = true;
        break;
    default:
        return;
    }
    OnActionsChanged.Broadcast(CurrentActions, GetMaxActions());
}

void UCharacterDataComponent::NotePositionUsed()
{
    if (!HasServerAuthority())
    {
        return;
    }
    bMovedThisTurn = true;
    NoteActionUsed(EWoRActionCategory::Utility);
}

FWoRTurnActionUse UCharacterDataComponent::GetTurnActionUse() const
{
    FWoRTurnActionUse Use;
    Use.Skills = SkillsUsedThisTurn;
    Use.Utility = UtilityUsedThisTurn;
    Use.bDefended = bDefendedThisTurn;
    Use.bMoved = bMovedThisTurn;
    return Use;
}

void UCharacterDataComponent::ResetSkillsUsedThisTurn()
{
    if (!HasServerAuthority() || (SkillsUsedThisTurn == 0 && UtilityUsedThisTurn == 0 && !bDefendedThisTurn && !bMovedThisTurn))
    {
        return;
    }
    SkillsUsedThisTurn = 0;
    UtilityUsedThisTurn = 0;
    bDefendedThisTurn = bMovedThisTurn = false;
    OnActionsChanged.Broadcast(CurrentActions, GetMaxActions());
}

bool UCharacterDataComponent::SpendActions(int32 Amount)
{
    if (!HasServerAuthority() || Amount <= 0 || Amount > CurrentActions)
    {
        return false;
    }
    SetCurrentActions(CurrentActions - Amount);
    return true;
}

void UCharacterDataComponent::LoseActions(int32 Amount)
{
    if (!HasServerAuthority() || Amount <= 0)
    {
        return;
    }
    SetCurrentActions(FMath::Max(0, CurrentActions - Amount));
}

void UCharacterDataComponent::ExpireActionsAboveMax()
{
    if (!HasServerAuthority())
    {
        return;
    }
    const int32 MaxActions = GetMaxActions();
    const int32 Kept = ActionPipsRules::BankAtTurnEnd(CurrentActions, MaxActions);
    if (Kept < CurrentActions)
    {
        UE_LOG(LogWoRCombat, Verbose, TEXT("[CharacterData] %s: %d bonus action(s) above Max %d lost at turn end"),
               *GetNameSafe(GetOwner()), CurrentActions - Kept, MaxActions);
    }
    SetCurrentActions(Kept);
}

void UCharacterDataComponent::SetCurrentActions(int32 NewActions)
{
    if (NewActions == CurrentActions)
    {
        return;
    }
    CurrentActions = NewActions;
    OnActionsChanged.Broadcast(CurrentActions, GetMaxActions());
}

FEffectiveStats UCharacterDataComponent::GetEffectiveStats() const
{
    FEffectiveStats Stats;
    Stats.SpellDamage          = GetEffectiveSpellDamage();
    Stats.StatusMultiplier     = GetEffectiveStatusMultiplier();
    Stats.EfficiencyMultiplier = GetEffectiveEfficiencyMultiplier();
    Stats.Resistance           = GetEffectiveResistance();
    return Stats;
}

USkillEffectManager *UCharacterDataComponent::GetSkillEffectManager() const
{
    if (!CachedSkillEffectManager)
    {
        if (UWorld *World = GetWorld())
        {
            if (UGameInstance *GI = World->GetGameInstance())
            {
                CachedSkillEffectManager = WoRFight::Get<USkillEffectManager>(GI);
            }
        }
    }
    return CachedSkillEffectManager;
}

float UCharacterDataComponent::GetEffectiveEfficiencyReduction() const
{
    float OnGAS = 0.0f;
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetEfficiencyReductionAttribute(), OnGAS))
    {
        return OnGAS;
    }
    FWoRStatLayers Layers;
    return GetStatLayers(ESubStat::Efficiency, Layers) ? Layers.Compose() : 0.0f;
}

float UCharacterDataComponent::GetEffectiveEfficiencyMultiplier() const
{
    return 1.0f - GetEffectiveEfficiencyReduction();
}

float UCharacterDataComponent::GetEvolutionModifiedStatusMultiplier() const
{
    if (!CharacterData)
    {
        return 1.0f;
    }
    const float ModifiedSpirit = GetEvolutionModifiedSpirit();
    const int32 TotalPoints = CharacterData->GetTotalStatusMultiplier();
    return 1.0f + (ModifiedSpirit * TotalPoints * CombatConstants::STATUS_MULTIPLIER_PER_POINT);
}

float UCharacterDataComponent::GetCrystalResistanceStatCapped() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }
    const float ModifiedSpirit = GetEvolutionModifiedSpirit();
    const int32 TotalPoints = CharacterData->GetTotalResistance();
    return FMath::Min(
        ModifiedSpirit * TotalPoints * CombatConstants::RESISTANCE_PER_POINT,
        CombatConstants::UNIVERSAL_STAT_CAP);
}

float UCharacterDataComponent::GetEffectiveStatusMultiplier() const
{
    float OnGAS = 0.0f;
    if (UWoRAttributeSyncComponent::ReadComposedOnGAS(GetOwner(), UWoRAttributeSet_Stats::GetStatusMultiplierAttribute(), OnGAS))
    {
        return OnGAS;
    }
    FWoRStatLayers Layers;
    GetStatLayers(ESubStat::StatusMultiplier, Layers);
    return Layers.Compose();
}

float UCharacterDataComponent::GetEffectiveResistance() const
{
    if (!CharacterData)
    {
        return 0.0f;
    }

    const float ModifiedSpirit = GetEvolutionModifiedSpirit();
    const int32 TotalPoints = CharacterData->GetTotalResistance();
    float Resistance = ModifiedSpirit * TotalPoints * CombatConstants::RESISTANCE_PER_POINT;

    if (AActor *Owner = GetOwner())
    {
        if (ULoadoutComponent *Loadout = Owner->FindComponentByClass<ULoadoutComponent>())
        {
            Resistance += Loadout->GetActiveStatBonus(Owner).BonusResistance * CombatConstants::RESISTANCE_PER_POINT;

            Resistance += Loadout->GetAttachedStonePercent(ESubStat::Resistance) / CombatConstants::STAT_PERCENT_DIVISOR;
        }

        if (USkillEffectManager *SEM = GetSkillEffectManager())
        {
            Resistance += SEM->GetNetStatModifier(Owner, ESubStat::Resistance) / CombatConstants::STAT_PERCENT_DIVISOR;
        }
    }

    return Resistance;
}

void UCharacterDataComponent::DebugToggleWeapon()
{
    ULoadoutComponent *Loadout = GetOwner() ? GetOwner()->FindComponentByClass<ULoadoutComponent>() : nullptr;
    if (Loadout)
    {
        Loadout->ToggleEquipment();
        UE_LOG(LogTemp, Log, TEXT("[CharacterDataComponent] Toggled weapon via LoadoutComponent"));
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("[CharacterDataComponent] No LoadoutComponent found"));
    }
}