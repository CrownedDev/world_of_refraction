// WoRAttributeSyncComponent.h
// GAS stage 2 (B-041): keeps the owner's GAS attributes (WoRAttributeSets.h) equal to the composed
// values the existing getters return. Q-041: the getters stay the source of truth until stage 3
// moves effects onto GameplayEffects; this component is the bridge until then.
// Syncs on: BeginPlay, HP/EP change, effect applied/removed/restacked on the owner, status buildup
// change, loadout change, the owner's turn speed re-cached (B-042v), and the owner's own turn start
// (a safety net for changes with no event).
// Only the authority writes; clients get the values by replication.
// B-042p: SpellDamage, RawDamage, ActionSpeed and SpellSpeed are composed on GAS instead: the base
// holds the capped stat (FWoRStatLayers::StatBase) and a UWoRGE_StatSources effect multiplies in the
// gear, stone and buff layers, so their current value still equals the getter (Q-042p). B-042t: the
// pillars the same way, over their world base. B-042u: MaxHealth / MaxEnergy from the layers the last
// RecomputeMaxPools used (a UWoRGE_PoolSources effect over the stat portion, Q-042u). B-042w: the
// resistances from one UWoRGE_ResistanceSources effect per source over a 0 base, and general status
// resistance on the stat-sources shape (Q-042w).
// Debug: UWoRAttributeDebug (wor.Attributes.Compare).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AttributeSet.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayTagContainer.h"
#include "Character/StatLayers.h"
#include "Skills/Definitions/ESpellElement.h"
#include "WoRAttributeSyncComponent.generated.h"

class UAbilitySystemComponent;
class UCharacterDataComponent;
class UGameplayEffect;
struct FActiveSkillEffect;
enum class ESubStat : uint8;

struct FWoRAppliedStatSources
{
	FActiveGameplayEffectHandle Handle;
	FWoRStatLayers Layers;
};

struct FWoRAppliedPoolSources
{
	FActiveGameplayEffectHandle Handle;
	FWoRPoolLayers Layers;
};

struct FWoRAppliedResistanceSources
{
	FActiveGameplayEffectHandle Handle;
	TMap<FGameplayTag, float> Magnitudes;
};

struct FWoRAppliedDerivedStat
{
	FActiveGameplayEffectHandle Handle;
	float Transient = 1.0f;
};

struct FWoRAttributeSourceValue
{
	FGameplayAttribute Attribute;
	float Value = 0.0f;
};

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UWoRAttributeSyncComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static TArray<TPair<TSubclassOf<UGameplayEffect>, TMap<FGameplayTag, float>>> GetResistanceSourceMagnitudes(AActor *Owner);

	UWoRAttributeSyncComponent();

	/** Push every source value into the owner's ability system component. */
	UFUNCTION(BlueprintCallable, Category = "GAS")
	void SyncAttributes();

	static TArray<FWoRAttributeSourceValue> ReadSourceValues(const AActor *Actor);

	FString GetStoneMismatchString() const;

	static bool ReadSyncedAttribute(const UAbilitySystemComponent *ASC, const FGameplayAttribute &Attribute, float &Out);

	static bool ReadComposedOnGAS(const AActor *Owner, const FGameplayAttribute &Attribute, float &Out);

	static UAbilitySystemComponent *PrepareAbilitySystem(AActor *Owner);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class FWoRAttributeSpec;

	void SyncVitals();

	void QueueFullSync();

	bool bFullSyncQueued = false;

	bool bLastSyncedBD = false;

	int32 FullSyncCount = 0;

	UFUNCTION()
	void HandleVitalChanged(int32 Current, int32 Max);
	UFUNCTION()
	void HandleEffectChanged(AActor *Target, const FActiveSkillEffect &Effect);
	UFUNCTION()
	void HandleEffectStacksChanged(AActor *Target, const FActiveSkillEffect &Effect, int32 NewStacks);
	UFUNCTION()
	void HandleBuildupChanged(AActor *Target, float CurrentBuildup, float MaxBuildup, ESpellElement PendingElement, AActor *Source);
	UFUNCTION()
	void HandleLoadoutChanged(int32 NewLoadoutIndex);
	UFUNCTION()
	void HandleTurnStarted(AActor *Actor, int32 TurnNumber);
	UFUNCTION()
	void HandleSpeedChanged(AActor *Actor);

	void BindSources();
	void UnbindSources();

	void SyncComposedStat(UAbilitySystemComponent &ASC, const FGameplayAttribute &Attribute, const FWoRStatLayers &Layers,
						  TSubclassOf<UGameplayEffect> SourcesClass);
	bool RefreshComposed(UAbilitySystemComponent &ASC, const UCharacterDataComponent &Char, const FGameplayAttribute &Attribute);

	void RemoveStatSources(UAbilitySystemComponent &ASC, const FGameplayAttribute &Attribute);

	void SyncResistanceSources(UAbilitySystemComponent &ASC);
	void SyncResistanceSource(UAbilitySystemComponent &ASC, TSubclassOf<UGameplayEffect> SourceClass,
							  const TMap<FGameplayTag, float> &Magnitudes);

	void SyncPoolStat(UAbilitySystemComponent &ASC, const FGameplayAttribute &Attribute, const FWoRPoolLayers &Layers,
					  TSubclassOf<UGameplayEffect> PoolClass);

	void SyncDerivedStat(UAbilitySystemComponent &ASC, const FGameplayAttribute &Attribute, TSubclassOf<UGameplayEffect> DerivedClass);

	TMap<FGameplayAttribute, FWoRAppliedStatSources> AppliedStatSources;
	TMap<FGameplayAttribute, FWoRAppliedPoolSources> AppliedPoolSources;
	TMap<const UClass *, FWoRAppliedResistanceSources> AppliedResistanceSources;
	TMap<FGameplayAttribute, FWoRAppliedDerivedStat> AppliedDerivedStats;
};
