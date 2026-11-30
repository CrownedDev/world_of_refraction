// Q-041, Q-042p, Q-042u, Q-042w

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
