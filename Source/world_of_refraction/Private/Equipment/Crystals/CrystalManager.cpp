#include "Equipment/Crystals/CrystalManager.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"

#include "Equipment/Crystals/EvolutionItemData.h"
#include "Loadout/LoadoutComponent.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Durability/BreakCalculator.h"
#include "Debug/Equipment/BreakCalculatorDebug.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Combat/CombatConstants.h"
#include "Combat/TurnManager.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Trial/TrialRunSubsystem.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/InventoryComponent.h"

void UCrystalManager::Initialize(FSubsystemCollectionBase &Collection)
{
    Super::Initialize(Collection);
    UE_LOG(LogTemp, Log, TEXT("[CrystalManager] Initialized"));
}

void UCrystalManager::Deinitialize()
{
    Super::Deinitialize();
}

void UCrystalManager::NotifyCrystalBroken(AActor *Actor, UObject *Holder, const FBrokenCrystalPayload &Payload)
{
    if (ULoadoutComponent *LC = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr)
    {
        LC->HandleCrystalBroken(Holder, Payload);
    }
    OnCrystalBroken.Broadcast(Actor, Holder, Payload);
}

int32 UCrystalManager::ComputeCastWear(const AActor *Actor, EItemTier WearTier, EItemTier ActionTier, int32 InfusionLevel,
                                      bool bIsSpell, TOptional<EItemTier> GapTier, float InfusionWearMultiplier)
{
    if (UTrialRunSubsystem::IsPracticeFight(Actor))
    {
        return 0;
    }
    const EItemTier GapAgainst = GapTier.Get(WearTier);
    const UCharacterDataComponent *CasterCharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
    if (!CasterCharComp || !CasterCharComp->CharacterData)
    {
        return UBreakCalculator::CalculateGapDurabilityWear(WearTier, GapAgainst, ActionTier, InfusionLevel, bIsSpell,
                                                            InfusionWearMultiplier);
    }
    const FEffectiveStats Stats = CasterCharComp->GetEffectiveStats();
    const float SpellDmgFrac = Stats.SpellDamage - 1.0f;
    const float StatusMultFrac = Stats.StatusMultiplier - 1.0f;
    const float EfficiencyFrac = 1.0f - Stats.EfficiencyMultiplier;
    const float ResistanceFrac = Stats.Resistance;
    return UBreakCalculator::CalculateGapWearWithSubstatsDetailed(WearTier, GapAgainst, ActionTier, InfusionLevel, bIsSpell,
                                                                  SpellDmgFrac, StatusMultFrac, EfficiencyFrac, ResistanceFrac,
                                                                  InfusionWearMultiplier)
        .FinalWear;
}

void UCrystalManager::ProcessPostCastWear(
    AActor *Actor,
    UObject *Holder,
    FRuntimeAttachedItem &Attachment,
    EItemTier ActionTier,
    int32 InfusionLevel,
    bool bIsSpell,
    TOptional<EItemTier> GapTier,
    float InfusionWearMultiplier)
{
    if (!Actor || Attachment.IsEmpty())
    {
        return;
    }

    // OBSOLETE (B-352, D-141; delete in the D-124 sweep): fusion wear; no fusion attaches any more.
    if (!Attachment.IsCrystal() &&
        !(Attachment.IsFusion() && Attachment.Fusion.HasGemHalf()))
    {
        return;
    }

    if (Attachment.IsBroken())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[CrystalManager] ProcessPostCastWear called on already-broken attachment for %s"),
               *Actor->GetName());
        return;
    }

    const EItemTier WearTier = Attachment.IsFusion()
                                   ? Attachment.Fusion.GemHalf().Tier
                                   : Attachment.Crystal.Id.Tier;

    const FString WearDisplayName =
        Attachment.IsFusion()
            ? FString::Printf(TEXT("FUSION %s+%s"),
                              *ItemIdentity::GetDisplayName(Attachment.Fusion.Id.HalfA),
                              *ItemIdentity::GetDisplayName(Attachment.Fusion.Id.HalfB))
            : ItemIdentity::GetDisplayName(Attachment.Crystal.Id);

    const int32 Wear = ComputeCastWear(Actor, WearTier, ActionTier, InfusionLevel, bIsSpell, GapTier, InfusionWearMultiplier);

    if (Wear <= 0)
    {
        return;
    }

    if (UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>())
    {
        const float SkipChance = CharComp->GetLuckModifiedChance(0.0f, CombatConstants::LUCK_BREAK_SKIP_MAX);
        if (UBattleRandomSubsystem::FRand(this) < SkipChance)
        {
            UE_LOG(LogTemp, Verbose,
                   TEXT("[CrystalManager] %s LUCKY break skip on crystal '%s' (would have applied %d wear, skip chance %.2f)"),
                   *Actor->GetName(),
                   *WearDisplayName,
                   Wear, SkipChance);
            return;
        }
    }

    const bool bBroke = Attachment.ApplyWear(Wear);
    const int32 NewDur = Attachment.GetCurrentDurability();
    const int32 MaxDur = Attachment.GetMaxDurability();

    UE_LOG(LogTemp, Verbose,
           TEXT("[CrystalManager] %s applies %d wear to crystal '%s' (%d/%d) [ActionTier=%d L%d bIsSpell=%d]"),
           *Actor->GetName(), Wear,
           *WearDisplayName,
           NewDur, MaxDur,
           static_cast<int32>(ActionTier), InfusionLevel, bIsSpell ? 1 : 0);

    OnCrystalDurabilityChanged.Broadcast(Actor, Holder, NewDur, MaxDur);

    if (bBroke)
    {
        UE_LOG(LogTemp, Log,
               TEXT("[CrystalManager] Crystal '%s' broke on %s (holder: %s)"),
               *WearDisplayName,
               *Actor->GetName(),
               Holder ? *Holder->GetName() : TEXT("Unknown"));

        FBrokenCrystalPayload Payload;
        if (Attachment.IsFusion())
        {
            Payload.Kind = EAttachedItemKind::Fusion;
            Payload.FusionId = Attachment.Fusion.Id;
            Payload.CrystalId = Attachment.Fusion.GemHalf();
        }
        else
        {
            Payload.Kind = EAttachedItemKind::Crystal;
            Payload.CrystalId = Attachment.Crystal.Id;
        }
        NotifyCrystalBroken(Actor, Holder, Payload);

        if (Attachment.IsFusion())
        {
            if (UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(this))
            {
                TurnMgr->OnActorSpeedChanged(Actor);
            }
            if (UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>())
            {
                CharComp->RecomputeMaxPools();
            }
        }
    }
}

void UCrystalManager::ProcessPostCastEvolutionWear(
    AActor *Actor,
    ULoadoutComponent *LC,
    EItemTier ActionTier,
    int32 InfusionLevel,
    bool bIsSpell,
    float InfusionWearMultiplier)
{
    if (!Actor || !LC)
    {
        return;
    }

    const FEvolutionAttachment Seat = LC->GetCharacterSlotEvolution();
    if (!Seat.Item)
    {
        return;
    }

    const EItemTier EvoTier = Seat.Tier;

    UCharacterDataComponent *CasterCharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    const int32 Wear = ComputeCastWear(Actor, EvoTier, ActionTier, InfusionLevel, bIsSpell, TOptional<EItemTier>(), InfusionWearMultiplier);

    if (Wear <= 0)
    {
        return;
    }

    const int32 BeforeDur = Seat.CurrentDurability;
    const int32 MaxDur = Seat.Item->MaxDurability;
    const FString EvoName = Seat.Item->GetFullItemName();

    if (CasterCharComp)
    {
        const float SkipChance = CasterCharComp->GetLuckModifiedChance(0.0f, CombatConstants::LUCK_BREAK_SKIP_MAX);
        if (UBattleRandomSubsystem::FRand(this) < SkipChance)
        {
            UE_LOG(LogTemp, Verbose,
                   TEXT("[CrystalManager] %s LUCKY break skip on evolution '%s' (would have applied %d wear, skip chance %.2f)"),
                   *Actor->GetName(),
                   *EvoName,
                   Wear, SkipChance);
            return;
        }
    }

    const bool bForceWear =
        CasterCharComp && (CasterCharComp->IsBrokenDarkness() ||
                           (CasterCharComp->CharacterData && CasterCharComp->CharacterData->IsRealityRefractor()));

    const bool bBroke = LC->ApplyWearToActivePrimaryEvolution(Wear, bForceWear);

    const int32 AfterDur = LC->GetCharacterSlotEvolution().CurrentDurability;

    UE_LOG(LogTemp, Verbose,
           TEXT("[CrystalManager] %s applies %d evolution wear to '%s' (%d -> %d / %d)%s [ActionTier=%d L%d bIsSpell=%d]"),
           *Actor->GetName(), Wear, *EvoName,
           BeforeDur, AfterDur, MaxDur,
           bBroke ? TEXT(" BROKE") : TEXT(""),
           static_cast<int32>(ActionTier), InfusionLevel, bIsSpell ? 1 : 0);

    if (bBroke)
    {
        UE_LOG(LogTemp, Log,
               TEXT("[CrystalManager] Evolution '%s' broke on %s (kept broken, Q-159)"),
               *EvoName, *Actor->GetName());
    }
}

void UCrystalManager::ProcessPostCastGearEvolutionWear(
    AActor *Actor,
    FRuntimeAttachedItem &Attachment,
    EItemTier ActionTier,
    int32 InfusionLevel,
    bool bIsSpell,
    float InfusionWearMultiplier)
{
    if (!Actor || !Attachment.IsEvolution() || !Attachment.Evolution.Item)
    {
        return;
    }
    if (Attachment.IsBroken())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[CrystalManager] ProcessPostCastGearEvolutionWear called on already-broken attachment for %s"),
               *Actor->GetName());
        return;
    }

    const EItemTier EvoTier = Attachment.Evolution.Tier;

    UCharacterDataComponent *CasterCharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    const int32 Wear = ComputeCastWear(Actor, EvoTier, ActionTier, InfusionLevel, bIsSpell, TOptional<EItemTier>(), InfusionWearMultiplier);

    if (Wear <= 0)
    {
        return;
    }

    const int32 BeforeDur = Attachment.Evolution.CurrentDurability;
    const int32 MaxDur = Attachment.Evolution.Item->MaxDurability;
    const FString EvoName = Attachment.Evolution.Item->GetFullItemName();

    if (CasterCharComp)
    {
        const float SkipChance = CasterCharComp->GetLuckModifiedChance(0.0f, CombatConstants::LUCK_BREAK_SKIP_MAX);
        if (UBattleRandomSubsystem::FRand(this) < SkipChance)
        {
            UE_LOG(LogTemp, Verbose,
                   TEXT("[CrystalManager] %s LUCKY break skip on gear evolution '%s' (would have applied %d wear, skip chance %.2f)"),
                   *Actor->GetName(), *EvoName, Wear, SkipChance);
            return;
        }
    }

    const bool bForceWear =
        CasterCharComp && (CasterCharComp->IsBrokenDarkness() ||
                           (CasterCharComp->CharacterData && CasterCharComp->CharacterData->IsRealityRefractor()));

    const bool bBroke = Attachment.Evolution.ApplyWear(Wear, bForceWear);

    UE_LOG(LogTemp, Verbose,
           TEXT("[CrystalManager] %s applies %d gear-evolution wear to '%s' (%d -> %d / %d)%s [ActionTier=%d L%d bIsSpell=%d]"),
           *Actor->GetName(), Wear, *EvoName,
           BeforeDur, Attachment.Evolution.CurrentDurability, MaxDur,
           bBroke ? TEXT(" BROKE") : TEXT(""),
           static_cast<int32>(ActionTier), InfusionLevel, bIsSpell ? 1 : 0);

    if (bBroke)
    {
        UE_LOG(LogTemp, Log,
               TEXT("[CrystalManager] Gear evolution '%s' broke on %s (kept broken, Q-159)"),
               *EvoName, *Actor->GetName());
    }
}

ULoadoutComponent *UCrystalManager::GetLoadoutComponent(AActor *Actor) const
{
    if (!Actor)
    {
        return nullptr;
    }
    return Actor->FindComponentByClass<ULoadoutComponent>();
}

namespace CrystalManagerDebug
{
    struct FDebugCrystalTarget
    {
        AActor *Actor = nullptr;
        ULoadoutComponent *LC = nullptr;
        UWeaponData *Weapon = nullptr;
        FRuntimeAttachedItem *Attachment = nullptr;
    };

    FDebugCrystalTarget FindDebugCrystal(const UCrystalManager &Manager, const TCHAR *Tag)
    {
        FDebugCrystalTarget Target;
        UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(&Manager);
        AActor *Actor = TurnMgr ? TurnMgr->GetCurrentActor() : nullptr;
        ULoadoutComponent *LC = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr;
        UWeaponData *Weapon = LC ? LC->GetPrimaryWeapon() : nullptr;
        FRuntimeAttachedItem *Attachment = Weapon ? LC->FindAttachedItemByHolder(Weapon) : nullptr;
        if (!TurnMgr)
        {
            UE_LOG(LogTemp, Warning, TEXT("%s No TurnManager subsystem."), Tag);
        }
        else if (!Actor)
        {
            UE_LOG(LogTemp, Warning, TEXT("%s No active character (combat not active?)."), Tag);
        }
        else if (!LC)
        {
            UE_LOG(LogTemp, Warning, TEXT("%s No LoadoutComponent on %s."), Tag, *Actor->GetName());
        }
        else if (!Weapon)
        {
            UE_LOG(LogTemp, Warning, TEXT("%s %s has no primary weapon equipped."), Tag, *Actor->GetName());
        }
        else if (!Attachment || Attachment->IsEmpty())
        {
            UE_LOG(LogTemp, Warning, TEXT("%s %s's primary weapon has no attached crystal."), Tag, *Actor->GetName());
        }
        else
        {
            Target = {Actor, LC, Weapon, Attachment};
        }
        return Target;
    }
}

void UCrystalManager::DebugBreakActiveCrystal()
{
    [[maybe_unused]] const auto [Actor, LC, Weapon, Attachment] = CrystalManagerDebug::FindDebugCrystal(*this, TEXT("[Debug.BreakActiveCrystal]"));
    if (!Attachment)
    {
        return;
    }

    const FString CrystalName =
        Attachment->IsCrystal()
            ? ItemIdentity::GetDisplayName(Attachment->Crystal.Id)
        : Attachment->IsFusion()
            ? FString::Printf(TEXT("FUSION %s+%s"),
                              *ItemIdentity::GetDisplayName(Attachment->Fusion.Id.HalfA),
                              *ItemIdentity::GetDisplayName(Attachment->Fusion.Id.HalfB))
            : (Attachment->Evolution.Item ? Attachment->Evolution.Item->GetFullItemName() : TEXT("(null)"));

    if (Attachment->IsBroken())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[Debug.BreakActiveCrystal] %s's primary weapon crystal '%s' is already broken."),
               *Actor->GetName(), *CrystalName);
        return;
    }
    const bool bWearable = Attachment->IsCrystal() ||
                           (Attachment->IsFusion() && Attachment->Fusion.HasGemHalf());
    if (!bWearable)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[Debug.BreakActiveCrystal] %s's primary weapon crystal '%s' does not wear/break (evolution / augment stone / augmented fusion)."),
               *Actor->GetName(), *CrystalName);
        return;
    }

    const int32 DrainAmount = Attachment->GetCurrentDurability() - 1;
    if (DrainAmount > 0)
    {
        Attachment->ApplyWear(DrainAmount);
    }

    static constexpr int32 MAX_ATTEMPTS = 8;
    for (int32 Attempt = 1; Attempt <= MAX_ATTEMPTS; ++Attempt)
    {
        ProcessPostCastWear(Actor, Weapon, *Attachment,
                            EItemTier::S_Tier, /*InfusionLevel*/ 2, /*bIsSpell*/ true);

        if (Attachment->IsBroken())
        {
            UE_LOG(LogTemp, Display,
                   TEXT("[Debug.BreakActiveCrystal] Broke %s's primary weapon crystal '%s' on attempt %d/%d."),
                   *Actor->GetName(), *CrystalName, Attempt, MAX_ATTEMPTS);
            return;
        }
    }

    float SkipChance = -1.0f;
    if (UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>())
    {
        SkipChance = CharComp->GetLuckModifiedChance(0.0f, CombatConstants::LUCK_BREAK_SKIP_MAX);
    }
    UE_LOG(LogTemp, Warning,
           TEXT("[Debug.BreakActiveCrystal] All %d attempts luck-skipped on %s's crystal '%s' (break-skip chance=%.2f). Try again, or raise MAX_ATTEMPTS if this recurs."),
           MAX_ATTEMPTS, *Actor->GetName(), *CrystalName, SkipChance);
}

void UCrystalManager::DebugForceWearActiveCrystal(int32 Amount)
{
    [[maybe_unused]] const auto [Actor, LC, Weapon, Attachment] = CrystalManagerDebug::FindDebugCrystal(*this, TEXT("[Debug.ForceWearActiveCrystal]"));
    if (!Attachment)
    {
        return;
    }

    const bool bIsEvolutionBranch = Attachment->IsEvolution();
    const bool bIsFusionBranch = Attachment->IsFusion();
    const TCHAR *BranchLabel = bIsEvolutionBranch ? TEXT("EVOLUTION")
                             : bIsFusionBranch    ? TEXT("FUSION")
                                                  : TEXT("CRYSTAL");
    const FString CrystalName =
        bIsEvolutionBranch
            ? (Attachment->Evolution.Item ? Attachment->Evolution.Item->GetFullItemName() : TEXT("(null)"))
        : bIsFusionBranch
            ? FString::Printf(TEXT("%s+%s"),
                              *ItemIdentity::GetDisplayName(Attachment->Fusion.Id.HalfA),
                              *ItemIdentity::GetDisplayName(Attachment->Fusion.Id.HalfB))
            : ItemIdentity::GetDisplayName(Attachment->Crystal.Id);

    const FString CanBreakStr = bIsEvolutionBranch
                                    ? (Attachment->Evolution.Item
                                           ? GetBreakabilityString(Attachment->Evolution.Item->Breakability)
                                           : TEXT("(null item)"))
                                : bIsFusionBranch
                                    ? (Attachment->Fusion.HasGemHalf() ? TEXT("elemental — wears") : TEXT("augmented — never wears"))
                                    : TEXT("n/a (refined — always wearable)");

    const int32 BeforeDur = Attachment->GetCurrentDurability();
    const int32 MaxDur = Attachment->GetMaxDurability();
    const bool bBeforeBroken = Attachment->IsBroken();

    UE_LOG(LogTemp, Display,
           TEXT("[Debug.ForceWearActiveCrystal] BEFORE — Actor=%s, Branch=%s, Crystal='%s', Breakability=%s, Durability=%d/%d, IsBroken=%d, Amount=%d"),
           *Actor->GetName(), BranchLabel, *CrystalName, *CanBreakStr,
           BeforeDur, MaxDur, bBeforeBroken ? 1 : 0, Amount);

    const bool bBrokeThisWear = Attachment->ApplyWear(Amount);
    const int32 AfterDur = Attachment->GetCurrentDurability();
    const bool bAfterBroken = Attachment->IsBroken();
    const bool bWearApplied = AfterDur != BeforeDur;

    UE_LOG(LogTemp, Display,
           TEXT("[Debug.ForceWearActiveCrystal] AFTER  — Durability=%d/%d, WearApplied=%d, BrokeThisCall=%d, IsBroken=%d"),
           AfterDur, MaxDur, bWearApplied ? 1 : 0, bBrokeThisWear ? 1 : 0, bAfterBroken ? 1 : 0);

    if (bIsEvolutionBranch && !bWearApplied && !bBeforeBroken)
    {
        UE_LOG(LogTemp, Display,
               TEXT("[Debug.ForceWearActiveCrystal] Evolution wear was a no-op — expected when Breakability blocks it (BDBreakable without force, or Unbreakable) on '%s'."),
               *CrystalName);
    }
}

#if !UE_BUILD_SHIPPING
namespace
{
    UCrystalManager *ResolveCrystalManagerFromWorld(UWorld *World)
    {
        UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
        return GI ? GI->GetSubsystem<UCrystalManager>() : nullptr;
    }

    static FAutoConsoleCommandWithWorld GBreakCrystalCmd(
        TEXT("wor.Crystal.Break"),
        TEXT("Force-break the active character's primary weapon crystal via the production wear pipeline (PIE debug)."),
        FConsoleCommandWithWorldDelegate::CreateLambda(
            [](UWorld *World)
            {
                if (UCrystalManager *Mgr = ResolveCrystalManagerFromWorld(World))
                {
                    Mgr->DebugBreakActiveCrystal();
                }
                else
                {
                    UE_LOG(LogTemp, Warning, TEXT("[CrystalManager] wor.Crystal.Break: no CrystalManager subsystem (no PIE world?)."));
                }
            }));

    static FAutoConsoleCommandWithWorldAndArgs GWearCrystalCmd(
        TEXT("wor.Crystal.Wear"),
        TEXT("Apply raw wear to a primary weapon crystal. Usage: wor.Crystal.Wear <amount> (default 10) [member name]. In a fight: the acting character's; "
             "out of one (S-58 5b PIE): the named member's (default the played character), on its owned weapon, so the loadout screens see it."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [](const TArray<FString> &Args, UWorld *World)
            {
                UCrystalManager *Mgr = ResolveCrystalManagerFromWorld(World);
                if (!Mgr)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[CrystalManager] wor.Crystal.Wear: no CrystalManager subsystem (no PIE world?)."));
                    return;
                }
                const int32 Amount = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 10;
                const UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(Mgr);
                if (TurnMgr && TurnMgr->GetCurrentActor())
                {
                    Mgr->DebugForceWearActiveCrystal(Amount);
                    return;
                }
                const FString Name = Args.Num() > 1 ? FString::Join(TArray<FString>(Args.GetData() + 1, Args.Num() - 1), TEXT(" ")) : FString();
                const APlayerController *PC = World->GetFirstPlayerController();
                AActor *Member = Name.IsEmpty() && PC ? PC->GetPawn() : nullptr;
                for (TActorIterator<AActor> It(World); It && !Member; ++It)
                {
                    const UCharacterDataComponent *Data = It->FindComponentByClass<UCharacterDataComponent>();
                    Member = Data && Data->CharacterData && Data->CharacterData->Name.Equals(Name, ESearchCase::IgnoreCase) ? *It : nullptr;
                }
                UInventoryComponent *Inventory = Member ? Member->FindComponentByClass<UInventoryComponent>() : nullptr;
                if (!Inventory)
                {
                    UE_LOG(LogTemp, Warning, TEXT("[CrystalManager] wor.Crystal.Wear: no fight on and no member '%s' with an inventory here."), *Name);
                    return;
                }
                Inventory->DebugWearPrimaryCrystal(Amount);
            }));
}
#endif

void UCrystalManager::WOR_WearTable()
{
    UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(this);
    if (!TurnMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("[WOR_WearTable] No TurnManager subsystem."));
        return;
    }

    AActor *Actor = TurnMgr->GetCurrentActor();
    if (!Actor)
    {
        UE_LOG(LogTemp, Warning, TEXT("[WOR_WearTable] No active character (combat not active?)."));
        return;
    }

    UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (!CharComp || !CharComp->CharacterData)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[WOR_WearTable] %s has no CharacterDataComponent / CharacterData — cannot read crystal-modified pillars."),
               *Actor->GetName());
        return;
    }

    const FEffectiveStats Stats = CharComp->GetEffectiveStats();
    const float SpellDmgFrac   = Stats.SpellDamage            - 1.0f;
    const float StatusMultFrac = Stats.StatusMultiplier       - 1.0f;
    const float EfficiencyFrac = 1.0f - Stats.EfficiencyMultiplier;
    const float ResistanceFrac = Stats.Resistance;

    UE_LOG(LogTemp, Display,
           TEXT("[WOR_WearTable] Actor=%s — substat-modified wear prediction (worst-case envelope: Action=S L2 Spell)"),
           *Actor->GetName());

    UBreakCalculatorDebug::PrintWearTableWithSubstats(
        SpellDmgFrac, StatusMultFrac, EfficiencyFrac, ResistanceFrac,
        EItemTier::S_Tier, /*InfusionLevel*/ 2, /*bIsSpell*/ true);
}

void UCrystalManager::WOR_SimCast(int32 ActionTier, int32 InfusionLevel)
{
    [[maybe_unused]] const auto [Actor, LC, Weapon, Attachment] = CrystalManagerDebug::FindDebugCrystal(*this, TEXT("[WOR_SimCast]"));
    if (!Attachment)
    {
        return;
    }
    if (!Attachment->IsCrystal())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[WOR_SimCast] %s's primary weapon crystal is not refined (evolution / immune — does not wear)."),
               *Actor->GetName());
        return;
    }
    if (Attachment->IsBroken())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[WOR_SimCast] %s's primary weapon crystal is already broken."),
               *Actor->GetName());
        return;
    }

    const int32 TierClamped = FMath::Clamp(ActionTier, 0, static_cast<int32>(EItemTier::S_Tier));
    const int32 InfClamped  = FMath::Clamp(InfusionLevel, 0, 2);
    const EItemTier ActionTierE = static_cast<EItemTier>(TierClamped);
    constexpr bool bIsSpell = true;

    UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    const FEffectiveStats Stats = CharComp ? CharComp->GetEffectiveStats() : FEffectiveStats();
    const float SpellDmgFrac   = Stats.SpellDamage - 1.0f;
    const float StatusMultFrac = Stats.StatusMultiplier - 1.0f;
    const float EfficiencyFrac = 1.0f - Stats.EfficiencyMultiplier;
    const float ResistanceFrac = Stats.Resistance;

    const FDurabilityWearWithSubstatsResult Predict =
        UBreakCalculator::CalculateDurabilityWearWithSubstatsDetailed(
            Attachment->Crystal.Id.Tier, ActionTierE, InfClamped, bIsSpell,
            SpellDmgFrac, StatusMultFrac, EfficiencyFrac, ResistanceFrac);

    const FString CrystalName = ItemIdentity::GetDisplayName(Attachment->Crystal.Id);
    const int32 BeforeDur = Attachment->GetCurrentDurability();
    const int32 MaxDur    = Attachment->GetMaxDurability();

    UE_LOG(LogTemp, Display,
           TEXT("[WOR_SimCast] BEFORE — Actor=%s, Crystal='%s' (Tier=%s), Action=%s L%d Spell, Dur=%d/%d"),
           *Actor->GetName(), *CrystalName,
           *TierHelpers::GetTierName(Attachment->Crystal.Id.Tier),
           *TierHelpers::GetTierName(ActionTierE),
           InfClamped, BeforeDur, MaxDur);

    UE_LOG(LogTemp, Display,
           TEXT("[WOR_SimCast] PREDICT — %.1f%% of max, Base=%d, PowerF=%.2f, CtrlF=%.2f, TierGap=%d, Final=%d%s (substats: SpellDmg=%+.2f StatusMult=%+.2f Efficiency=%+.2f Resistance=%+.2f)"),
           Predict.WearPercentOfMax * 100.0f,
           Predict.BaseWear, Predict.PowerFactor, Predict.ControlFactor,
           Predict.TierGap, Predict.FinalWear,
           Predict.bMinFloored ? TEXT(" [FLOORED]") : TEXT(""),
           SpellDmgFrac, StatusMultFrac, EfficiencyFrac, ResistanceFrac);

    ProcessPostCastWear(Actor, Weapon, *Attachment, ActionTierE, InfClamped, bIsSpell);

    const int32 AfterDur = Attachment->GetCurrentDurability();
    const int32 WearApplied = BeforeDur - AfterDur;

    UE_LOG(LogTemp, Display,
           TEXT("[WOR_SimCast] AFTER  — Dur=%d/%d, WearApplied=%d (%.1f%% of max), IsBroken=%d"),
           AfterDur, MaxDur, WearApplied,
           MaxDur > 0 ? (WearApplied * 100.0f / static_cast<float>(MaxDur)) : 0.0f,
           Attachment->IsBroken() ? 1 : 0);

    if (WearApplied == 0 && Predict.FinalWear > 0)
    {
        UE_LOG(LogTemp, Display,
               TEXT("[WOR_SimCast] Note — predicted %.1f%% (= %d wear) but live path applied 0 "
                    "(luck-skip inside ProcessPostCastWear; the predictor has no luck roll, by design)."),
               Predict.WearPercentOfMax * 100.0f, Predict.FinalWear);
    }
}

void UCrystalManager::WOR_CrystalState()
{
    [[maybe_unused]] const auto [Actor, LC, Weapon, Attachment] = CrystalManagerDebug::FindDebugCrystal(*this, TEXT("[WOR_CrystalState]"));
    if (!Attachment)
    {
        return;
    }

    const bool bEvolution = Attachment->IsEvolution();
    const TCHAR *TypeStr = bEvolution
                               ? TEXT("Evolution")
                               : (Attachment->IsCrystal() ? TEXT("Crystal") : TEXT("None"));
    const FString Name = bEvolution
                             ? (Attachment->Evolution.Item ? Attachment->Evolution.Item->GetFullItemName() : TEXT("(null)"))
                             : ItemIdentity::GetDisplayName(Attachment->Crystal.Id);
    const FString TierStr = bEvolution
                                ? FString(TEXT("n/a"))
                                : TierHelpers::GetTierName(Attachment->Crystal.Id.Tier);
    const FString CanBreakStr = bEvolution
                                    ? (Attachment->Evolution.Item
                                           ? GetBreakabilityString(Attachment->Evolution.Item->Breakability)
                                           : TEXT("(null item)"))
                                    : TEXT("refined — always wearable");

    UE_LOG(LogTemp, Display,
           TEXT("[WOR_CrystalState] Actor=%s, Type=%s, Name='%s', Tier=%s, Breakability=%s, Durability=%d/%d, IsBroken=%d"),
           *Actor->GetName(), TypeStr, *Name, *TierStr, *CanBreakStr,
           Attachment->GetCurrentDurability(), Attachment->GetMaxDurability(),
           Attachment->IsBroken() ? 1 : 0);
}
