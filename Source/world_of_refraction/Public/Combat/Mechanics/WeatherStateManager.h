#pragma once

#include "CoreMinimal.h"
#include "Combat/WoRFightSubsystem.h"
#include "Skills/Definitions/ESpellElement.h"
#include "WeatherStateManager.generated.h"

USTRUCT(BlueprintType)
struct FLeadershipEntry
{
    GENERATED_BODY()

    /** WEAK: a raw UPROPERTY pointer is GC-tracked but is NOT nulled when the actor is destroyed, so a hierarchy outliving its combatants (level swap, PIE teardown) left dangling pointers that passed a !Actor check and then crashed on dereference. */
    UPROPERTY()
    TWeakObjectPtr<AActor> Actor;

    UPROPERTY()
    int32 TotalWorldStats = 0;

    UPROPERTY()
    ESpellElement Element = ESpellElement::None;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnWeatherChanged,
                                               UPrimaryDataAsset *, LocalPartyWeatherDA,
                                               UPrimaryDataAsset *, OpposingPartyWeatherDA,
                                               float, BlendValue);

// D-149, D-098
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBattleWeatherChanged, ESpellElement, Element, float, Intensity);

UCLASS()
class WORLD_OF_REFRACTION_API UWeatherStateManager : public UWoRFightSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase &Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Weather")
    void InitialiseLeaders(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty);

    UFUNCTION(BlueprintCallable, Category = "Weather")
    void EndCombat();

    void RefreshWeather();

    /** Still broadcast for its Blueprint listeners: the leaders' weather assets and a blend that only a boss's
     *  phases move now (B-359; the leader-HP tug-of-war is OBSOLETE). */
    UPROPERTY(BlueprintAssignable, Category = "Weather")
    FOnWeatherChanged OnWeatherChanged;

    /** The one weather baseline changed: at a fight's start, and at each boss phase. (D-149) */
    UPROPERTY(BlueprintAssignable, Category = "Weather")
    FOnBattleWeatherChanged OnBattleWeatherChanged;

    // D-149

    /** The weather baseline on the map and in battle: the active trial's element (B-189); Generic outside a trial. */
    UFUNCTION(BlueprintPure, Category = "Weather")
    ESpellElement GetBaselineElement() const;

    /** This fight's weather: the baseline, or a phased boss's element (D-098). */
    UFUNCTION(BlueprintPure, Category = "Weather")
    ESpellElement GetBattleWeatherElement() const { return BattleElement; }

    /** 0 at a fight's start; a phased boss's weather intensity after (BossPhaseComponent::GetWeatherIntensity). */
    UFUNCTION(BlueprintPure, Category = "Weather")
    float GetBattleWeatherIntensity() const { return BattleIntensity; }

    float GetLastBlendValue() const { return LastBroadcastBlendValue; }

    /** Snapshot of weather state — logs both teams' leaders, classes, HP %, resolved DA, current BlendValue, last-broadcast BlendValue, and the listener count on OnWeatherChanged. */
    UFUNCTION(BlueprintCallable, Category = "Weather|Debug")
    void PrintWeatherState() const;

    /** Same content as PrintWeatherState, returned as FString for UI / inspection
     *  use. PrintWeatherState delegates to this then UE_LOGs. */
    UFUNCTION(BlueprintPure, Category = "Weather|Debug")
    FString GetWeatherStateString() const;

private:
    TArray<FLeadershipEntry> LocalPartyHierarchy;
    TArray<FLeadershipEntry> OpposingPartyHierarchy;

    float LastBroadcastBlendValue = 0.0f;

    bool bCombatActive = false;

    ESpellElement BattleElement = ESpellElement::Generic;
    float BattleIntensity = 0.0f;

    TArray<FLeadershipEntry> BuildHierarchy(const TArray<AActor *> &Team);

    void BindToTeam(const TArray<FLeadershipEntry> &Hierarchy, bool bIsLocalParty); // OBSOLETE (B-359): no longer called

    void RecalculateWeather();

    float ComputeTeamHPPercent(const TArray<FLeadershipEntry> &Hierarchy) const;

    float ComputeBlendValue(float LocalPartyPercent, float OpposingPartyPercent) const; // OBSOLETE (B-359, D-149)

    // OBSOLETE (B-359, D-149): the leader-HP tug-of-war's handlers; nothing binds them now. Delete after Crown's PIE.
    UFUNCTION()
    void OnLocalPartyMemberDied(AActor *DeadActor);

    UFUNCTION()
    void OnOpposingPartyMemberDied(AActor *DeadActor);

    UFUNCTION()
    void OnTeamMemberHPChanged(int32 NewHP, int32 MaxHP);

    UPrimaryDataAsset *ResolveWeatherDA(const TArray<FLeadershipEntry> &Hierarchy) const;
    UPrimaryDataAsset *ResolveWeatherDAFor(AActor *Actor) const;

    AActor *FindPhasedBoss(float &OutIntensity) const;

    int32 GetTotalWorldStats(AActor *Actor) const;

    AActor *GetCurrentLeader(const TArray<FLeadershipEntry> &Hierarchy) const;
};