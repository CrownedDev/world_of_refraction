// D-051, D-055, Q-044c, D-011, D-064

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayEffectTypes.h"
#include "GAS/WoRAbsorb.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Skills/Effects/TurnSpan.h"
#include "WoRTurnEffectTracker.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;
struct FActiveGameplayEffect;

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UWoRTurnEffectTracker : public UActorComponent
{
	GENERATED_BODY()

public:
	UWoRTurnEffectTracker();

	FActiveGameplayEffectHandle ApplyForHolderTurns(TSubclassOf<UGameplayEffect> EffectClass, int32 Turns, AActor *Instigator);

	FActiveGameplayEffectHandle ApplySpecForHolderTurns(const FGameplayEffectSpecHandle &Spec, int32 Turns,
														const FGameplayEffectSpecHandle &TickSpec = FGameplayEffectSpecHandle());

	FActiveGameplayEffectHandle ApplySpecForSpan(const FGameplayEffectSpecHandle &Spec, const FTurnSpan &Span,
												 const FGameplayEffectSpecHandle &TickSpec = FGameplayEffectSpecHandle());

	bool SetSpan(FActiveGameplayEffectHandle Handle, const FTurnSpan &Span);

	void OnHolderTurnStart();

	void OnHolderTurnEnd();

	bool RemoveTracked(FActiveGameplayEffectHandle Handle);

	int32 GetTurnsLeft(FActiveGameplayEffectHandle Handle) const;

	// D-092
	FActiveGameplayEffectHandle ApplyAbsorb(const FWoRAbsorbCharge &Charge, int32 Turns, AActor *Instigator);

	// Q-044e
	int32 AbsorbHit(int32 Damage, ESpellElement HitElement, EPhysicalDamageType HitPhysical,
					EWoRDamageType HitDealt = EWoRDamageType::None);

	TArray<FWoRAbsorbCharge> GetAbsorbs() const;

	int32 PreviewAbsorb(int32 Damage, ESpellElement HitElement, EPhysicalDamageType HitPhysical,
						EWoRDamageType HitDealt = EWoRDamageType::None) const;

	// Q-044
	int32 RemoveAbsorbsFrom(int32 EffectID, int32 SourceKey);

	// D-253
	int32 RemoveAbsorbsOnDeath();

	int32 NumTracked() const { return Tracked.Num(); }

	// D-011
	bool HasFiredOnce(int32 EffectID, int32 SourceKey) const { return FiredOnce.Contains(FIntPoint(EffectID, SourceKey)); }
	void RecordFiredOnce(int32 EffectID, int32 SourceKey);
	int32 NumFiredOnce() const { return FiredOnce.Num(); }

	void ArmConditionals(const TArray<FGatheredEffect> &Conditionals);
	const TArray<FGatheredEffect> *GetArmedConditionals() const { return bArmed ? &ArmedConditionals : nullptr; }
	void DisarmConditionals();

	void ResetFightRecords();

	FString GetDebugString() const;

	UFUNCTION(BlueprintCallable, Category = "GAS|Debug", meta = (DevelopmentOnly))
	void PrintState() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UAbilitySystemComponent *GetOwnerASC() const;
	void BindRemovedEvent();
	void HandleEffectRemoved(const FActiveGameplayEffect &Removed);

	struct FTrackedEffect
	{
		FTurnSpan Span;
		FGameplayEffectSpecHandle TickSpec;
		int32 Arrival = 0;
	};

	bool IsHolderDown() const;

	TMap<FActiveGameplayEffectHandle, FTrackedEffect> Tracked;
	int32 NextArrival = 0;

	// D-053
	TSet<FIntPoint> FiredOnce;
	UPROPERTY()
	TArray<FGatheredEffect> ArmedConditionals;
	bool bArmed = false;

	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	FDelegateHandle RemovedHandle;

	int32 RemoveAbsorbsWhere(TFunctionRef<bool(const FWoRAbsorbCharge &)> ShouldGo);

	TMap<FActiveGameplayEffectHandle, FWoRAbsorbCharge> Absorbs;
	int32 NextAbsorbArrival = 0;
};
