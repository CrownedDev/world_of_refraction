#include "Combat/Mechanics/WeatherStateManager.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Character/CosmeticsData.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
    static constexpr float WEATHER_DEADZONE_GAP = 0.05f;

    static constexpr float WEATHER_RAMP_END_GAP = 0.20f;
}

void UWeatherStateManager::Initialize(FSubsystemCollectionBase &Collection)
{
    Super::Initialize(Collection);
    LocalPartyHierarchy.Empty();
    OpposingPartyHierarchy.Empty();
    UE_LOG(LogTemp, Log, TEXT("[WeatherStateManager] Initialized"));
}

void UWeatherStateManager::Deinitialize()
{
    EndCombat();
    Super::Deinitialize();
}

void UWeatherStateManager::InitialiseLeaders(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty)
{
    EndCombat();

    LocalPartyHierarchy = BuildHierarchy(LocalParty);
    OpposingPartyHierarchy = BuildHierarchy(OpposingParty);

    // D-149
    // OBSOLETE).

    RecalculateWeather();

    bCombatActive = true;

    AActor *Local = LocalPartyHierarchy.Num() > 0 ? LocalPartyHierarchy[0].Actor.Get() : nullptr;
    AActor *Opposing = OpposingPartyHierarchy.Num() > 0 ? OpposingPartyHierarchy[0].Actor.Get() : nullptr;
    if (Local && Opposing)
    {
        UE_LOG(LogTemp, Log, TEXT("[WeatherStateManager] Leaders initialised - LocalParty: %s, OpposingParty: %s"),
               *Local->GetName(), *Opposing->GetName());
    }
}

void UWeatherStateManager::EndCombat()
{
    if (!bCombatActive)
    {
        return;
    }
    bCombatActive = false;
    LastBroadcastBlendValue = 0.0f;
    BattleIntensity = 0.0f;
    BattleElement = ESpellElement::Generic;

    for (const FLeadershipEntry &Entry : LocalPartyHierarchy)
    {
        if (AActor *Actor = Entry.Actor.Get())
        {
            if (UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>())
            {
                Comp->OnHPChanged.RemoveDynamic(this, &UWeatherStateManager::OnTeamMemberHPChanged);
                Comp->OnDied.RemoveDynamic(this, &UWeatherStateManager::OnLocalPartyMemberDied);
            }
        }
    }

    for (const FLeadershipEntry &Entry : OpposingPartyHierarchy)
    {
        if (AActor *Actor = Entry.Actor.Get())
        {
            if (UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>())
            {
                Comp->OnHPChanged.RemoveDynamic(this, &UWeatherStateManager::OnTeamMemberHPChanged);
                Comp->OnDied.RemoveDynamic(this, &UWeatherStateManager::OnOpposingPartyMemberDied);
            }
        }
    }

    LocalPartyHierarchy.Empty();
    OpposingPartyHierarchy.Empty();

    UE_LOG(LogTemp, Log, TEXT("[WeatherStateManager] Combat ended - hierarchies cleared"));
}

TArray<FLeadershipEntry> UWeatherStateManager::BuildHierarchy(const TArray<AActor *> &Team)
{
    TArray<FLeadershipEntry> Hierarchy;

    for (AActor *Actor : Team)
    {
        if (!Actor)
            continue;

        FLeadershipEntry Entry;
        Entry.Actor = Actor;
        Entry.TotalWorldStats = GetTotalWorldStats(Actor);
        Entry.Element = ESpellElement::None;

        if (UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>())
        {
            if (Comp->CharacterData)
            {
                Entry.Element = Comp->GetDisplayElement();  // S-79: a boss phase's element change counts
            }
        }

        Hierarchy.Add(Entry);
    }

    Hierarchy.Sort([](const FLeadershipEntry &A, const FLeadershipEntry &B)
                   { return A.TotalWorldStats > B.TotalWorldStats; });

    return Hierarchy;
}

void UWeatherStateManager::BindToTeam(const TArray<FLeadershipEntry> &Hierarchy, bool bIsLocalParty)
{
    int32 BoundCount = 0;
    for (const FLeadershipEntry &Entry : Hierarchy)
    {
        AActor *Actor = Entry.Actor.Get();
        if (!Actor)
            continue;
        UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>();
        if (!Comp)
            continue;

        Comp->OnHPChanged.AddDynamic(this, &UWeatherStateManager::OnTeamMemberHPChanged);
        if (bIsLocalParty)
            Comp->OnDied.AddDynamic(this, &UWeatherStateManager::OnLocalPartyMemberDied);
        else
            Comp->OnDied.AddDynamic(this, &UWeatherStateManager::OnOpposingPartyMemberDied);
        ++BoundCount;
    }

    UE_LOG(LogTemp, Log, TEXT("[WeatherStateManager] Bound to %s (%d/%d members)"),
           bIsLocalParty ? TEXT("LocalParty") : TEXT("OpposingParty"),
           BoundCount,
           Hierarchy.Num());
}

void UWeatherStateManager::RecalculateWeather()
{
    // D-149
    ESpellElement Element = GetBaselineElement();
    UPrimaryDataAsset *LocalPartyDA = ResolveWeatherDA(LocalPartyHierarchy);
    UPrimaryDataAsset *OpposingPartyDA = ResolveWeatherDA(OpposingPartyHierarchy);

    // D-098
    float BossIntensity = 0.0f;
    if (AActor *Boss = FindPhasedBoss(BossIntensity))
    {
        const UCharacterDataComponent *BossData = Boss->FindComponentByClass<UCharacterDataComponent>();
        // Q-359
        const ESpellElement BossElement = BossData ? BossData->GetDisplayElement() : ESpellElement::Generic;  // S-79
        if (BossElement != ESpellElement::Generic && BossElement != ESpellElement::None)
        {
            Element = BossElement;
        }
        if (UPrimaryDataAsset *BossDA = ResolveWeatherDAFor(Boss))
        {
            OpposingPartyDA = BossDA;
        }
    }
    BattleElement = Element;
    BattleIntensity = BossIntensity;

    const float BlendValue = -BossIntensity;
    LastBroadcastBlendValue = BlendValue;
    OnWeatherChanged.Broadcast(LocalPartyDA, OpposingPartyDA, BlendValue);
    OnBattleWeatherChanged.Broadcast(BattleElement, BattleIntensity);

    UE_LOG(LogTemp, Log, TEXT("[WeatherStateManager] Weather: %s, intensity %.2f (T0 %s, T1 %s, blend %.2f)"),
           *UEnum::GetValueAsString(BattleElement), BattleIntensity, LocalPartyDA ? *LocalPartyDA->GetName() : TEXT("None"),
           OpposingPartyDA ? *OpposingPartyDA->GetName() : TEXT("None"), BlendValue);
}

ESpellElement UWeatherStateManager::GetBaselineElement() const
{
    const UGameInstance *GI = GetGameInstance();
    const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
    const UTrialData *Trial = TrialRun ? TrialRun->GetActiveTrial() : nullptr;
    return Trial ? Trial->Element : ESpellElement::Generic;
}

void UWeatherStateManager::OnTeamMemberHPChanged(int32 NewHP, int32 MaxHP)
{
    RecalculateWeather();
}

void UWeatherStateManager::OnLocalPartyMemberDied(AActor *DeadActor)
{
    UE_LOG(LogTemp, Log, TEXT("[WeatherStateManager] LocalParty member died: %s"),
           DeadActor ? *DeadActor->GetName() : TEXT("(null)"));
    RecalculateWeather();
}

void UWeatherStateManager::OnOpposingPartyMemberDied(AActor *DeadActor)
{
    UE_LOG(LogTemp, Log, TEXT("[WeatherStateManager] OpposingParty member died: %s"),
           DeadActor ? *DeadActor->GetName() : TEXT("(null)"));
    RecalculateWeather();
}

int32 UWeatherStateManager::GetTotalWorldStats(AActor *Actor) const
{
    if (!Actor)
        return 0;

    UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (!Comp || !Comp->CharacterData)
        return 0;

    return Comp->GetWorldMind() + Comp->GetWorldBody() + Comp->GetWorldSpirit();
}

AActor *UWeatherStateManager::GetCurrentLeader(const TArray<FLeadershipEntry> &Hierarchy) const
{
    for (const FLeadershipEntry &Entry : Hierarchy)
    {
        AActor *Actor = Entry.Actor.Get();
        if (!Actor)
            continue;
        UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>();
        if (Comp && Comp->bIsAlive)
        {
            return Actor;
        }
    }
    return nullptr;
}

float UWeatherStateManager::ComputeTeamHPPercent(const TArray<FLeadershipEntry> &Hierarchy) const
{
    int32 SumCurrentHP = 0;
    int32 SumMaxHP = 0;
    for (const FLeadershipEntry &Entry : Hierarchy)
    {
        AActor *Actor = Entry.Actor.Get();
        if (!Actor)
            continue;
        UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>();
        if (!Comp)
            continue;
        if (Comp->bIsAlive)
            SumCurrentHP += Comp->CurrentHP;
        SumMaxHP += Comp->MaxHP;
    }
    return SumMaxHP > 0 ? static_cast<float>(SumCurrentHP) / static_cast<float>(SumMaxHP) : 0.0f;
}

float UWeatherStateManager::ComputeBlendValue(float LocalPartyPercent, float OpposingPartyPercent) const
{
    const float SignedGap = LocalPartyPercent - OpposingPartyPercent;
    const float AbsGap = FMath::Abs(SignedGap);

    if (AbsGap < WEATHER_DEADZONE_GAP)
    {
        return 0.0f;
    }

    const float Intensity = FMath::Clamp(
        (AbsGap - WEATHER_DEADZONE_GAP) / (WEATHER_RAMP_END_GAP - WEATHER_DEADZONE_GAP),
        0.0f,
        1.0f);

    return FMath::Sign(SignedGap) * Intensity;
}

void UWeatherStateManager::RefreshWeather()
{
    if (bCombatActive)
    {
        RecalculateWeather();
    }
}

AActor *UWeatherStateManager::FindPhasedBoss(float &OutIntensity) const
{
    AActor *Strongest = nullptr;
    OutIntensity = 0.0f;
    for (const FLeadershipEntry &Entry : OpposingPartyHierarchy)
    {
        AActor *Actor = Entry.Actor.Get();
        const UCharacterDataComponent *Comp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
        const UBossPhaseComponent *Boss = Actor ? Actor->FindComponentByClass<UBossPhaseComponent>() : nullptr;
        if (Comp && Comp->bIsAlive && Boss && Boss->GetWeatherIntensity() > OutIntensity)
        {
            OutIntensity = Boss->GetWeatherIntensity();
            Strongest = Actor;
        }
    }
    return Strongest;
}

UPrimaryDataAsset *UWeatherStateManager::ResolveWeatherDA(const TArray<FLeadershipEntry> &Hierarchy) const
{
    return ResolveWeatherDAFor(GetCurrentLeader(Hierarchy));
}

UPrimaryDataAsset *UWeatherStateManager::ResolveWeatherDAFor(AActor *Leader) const
{
    if (!Leader)
        return nullptr;

    UCharacterDataComponent *Comp = Leader->FindComponentByClass<UCharacterDataComponent>();
    if (!Comp || !Comp->CharacterData)
        return nullptr;

    UCharacterData *Data = Comp->CharacterData;

    if (Data->CharacterClass == ECharacterClass::Generic ||
        Data->CharacterClass == ECharacterClass::Resonator)
        return nullptr;

    if (Data->Cosmetics && Data->Cosmetics->EquippedWeatherVariant)
        return Data->Cosmetics->EquippedWeatherVariant;

    return nullptr;
}

FString UWeatherStateManager::GetWeatherStateString() const
{
    const int32 ListenerCount = OnWeatherChanged.GetAllObjects().Num();

    FString Output;
    Output += TEXT("=== [WeatherStateManager] STATE SNAPSHOT ===\n");
    Output += FString::Printf(TEXT("Baseline (B-359): %s; battle weather %s, intensity %.2f\n"),
                              *UEnum::GetValueAsString(GetBaselineElement()), *UEnum::GetValueAsString(BattleElement), BattleIntensity);
    Output += FString::Printf(TEXT("Combat active: %s\n"), bCombatActive ? TEXT("yes") : TEXT("no"));

    if (ListenerCount == 0)
    {
        Output += FString::Printf(
            TEXT("Listener count on OnWeatherChanged: 0  *** NO SUBSCRIBERS - broadcasts go nowhere ***\n"));
    }
    else
    {
        Output += FString::Printf(TEXT("Listener count on OnWeatherChanged: %d\n"), ListenerCount);
    }

    auto DescribeTeam = [this, &Output](const TCHAR *Label, const TArray<FLeadershipEntry> &Hierarchy)
    {
        AActor *Leader = GetCurrentLeader(Hierarchy);
        if (!Leader)
        {
            Output += FString::Printf(TEXT("%s leader: (none alive)\n"), Label);
        }
        else
        {
            UCharacterDataComponent *Comp = Leader->FindComponentByClass<UCharacterDataComponent>();
            if (!Comp || !Comp->CharacterData)
            {
                Output += FString::Printf(TEXT("%s leader: %s (no CharacterDataComponent / CharacterData)\n"),
                                          Label, *Leader->GetName());
            }
            else
            {
                const float LeaderHPPercent = Comp->MaxHP > 0
                                                  ? 100.0f * static_cast<float>(Comp->CurrentHP) / static_cast<float>(Comp->MaxHP)
                                                  : 0.0f;
                const FString ClassName = UEnum::GetValueAsString(Comp->CharacterData->CharacterClass);
                UPrimaryDataAsset *DA = ResolveWeatherDA(Hierarchy);
                const FString DAName = DA ? DA->GetName() : FString(TEXT("nullptr - no weather contribution"));

                Output += FString::Printf(TEXT("%s leader: %s (%s) HP %d/%d (%.1f%%) -> %s\n"),
                                          Label,
                                          *Leader->GetName(),
                                          *ClassName,
                                          Comp->CurrentHP,
                                          Comp->MaxHP,
                                          LeaderHPPercent,
                                          *DAName);
            }
        }

        int32 AliveCount = 0;
        int32 SumCur = 0;
        int32 SumMax = 0;
        for (const FLeadershipEntry &Entry : Hierarchy)
        {
            AActor *Actor = Entry.Actor.Get();
            if (!Actor)
                continue;
            UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>();
            if (!Comp || !Comp->bIsAlive)
                continue;
            ++AliveCount;
            SumCur += Comp->CurrentHP;
            SumMax += Comp->MaxHP;
        }
        const float SumPercent = SumMax > 0
                                     ? 100.0f * static_cast<float>(SumCur) / static_cast<float>(SumMax)
                                     : 0.0f;
        Output += FString::Printf(TEXT("%s totals: %d/%d alive, HP %d/%d (%.1f%%)\n"),
                                  Label, AliveCount, Hierarchy.Num(), SumCur, SumMax, SumPercent);
    };

    DescribeTeam(TEXT("LocalParty"), LocalPartyHierarchy);
    DescribeTeam(TEXT("OpposingParty"), OpposingPartyHierarchy);

    // OBSOLETE (B-359, D-149): the leader-HP blend, shown for comparison only; it is no longer broadcast.
    const float LocalPartyPercent = ComputeTeamHPPercent(LocalPartyHierarchy);
    const float OpposingPartyPercent = ComputeTeamHPPercent(OpposingPartyHierarchy);
    const float CurrentBlend = ComputeBlendValue(LocalPartyPercent, OpposingPartyPercent);
    const float SignedGap = LocalPartyPercent - OpposingPartyPercent;

    Output += FString::Printf(TEXT("OBSOLETE leader-HP blend (B-359, not broadcast): gap %+.2f -> %+.2f\n"),
                              SignedGap, CurrentBlend);
    Output += FString::Printf(TEXT("Last broadcast BlendValue:                 %+.2f\n"),
                              LastBroadcastBlendValue);
    Output += TEXT("=============================================");

    return Output;
}

#if !UE_BUILD_SHIPPING
namespace
{
    static FAutoConsoleCommandWithWorld GPrintWeatherCmd(
        TEXT("wor.Weather.Print"),
        TEXT("Snapshot weather state: leaders, HP %, resolved DA, blend values, listener count (PIE debug)."),
        FConsoleCommandWithWorldDelegate::CreateLambda(
            [](UWorld *World)
            {
                UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
                UWeatherStateManager *Mgr = WoRFight::Get<UWeatherStateManager>(GI);
                if (Mgr)
                {
                    Mgr->PrintWeatherState();
                }
                else
                {
                    UE_LOG(LogTemp, Warning, TEXT("[Weather] wor.Weather.Print: no subsystem (no PIE world?)."));
                }
            }));
}
#endif

void UWeatherStateManager::PrintWeatherState() const
{
    UE_LOG(LogTemp, Display, TEXT("\n%s"), *GetWeatherStateString());

    if (bCombatActive && OnWeatherChanged.GetAllObjects().Num() == 0)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[WeatherStateManager] OnWeatherChanged has NO subscribers while combat is active - BP_WeatherController binding may be missing"));
    }
}
