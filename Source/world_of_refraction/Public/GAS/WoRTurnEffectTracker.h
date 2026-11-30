// WoRTurnEffectTracker.h
// GAS stage 3 (B-042): counts the holder's turns for the lasting GameplayEffects on its ability
// system component. GAS counts seconds, so each lasting GE is Infinite and this component keeps its
// FTurnSpan (the one counting rule, D-051 / D-055): at the holder's turn start a finished span's GE
// is removed by handle, before that turn's payouts; at the holder's turn end the span counts the turn.
// USkillEffectManager calls both hooks from its own turn start/end, so bonus and Execution turns
// count the same way. A GE removed some other way (a cleanse, death) leaves the map through the
// ASC's removed event. A tracked GE may carry a tick spec (a DOT or HOT payout, B-042b): it is
// applied at each holder turn start the GE survives, after the finished spans end (Q-044c), in the
// order the effects arrived, and no more once the holder's Health reaches 0.
// B-042z: it also holds the holder's fires-once uses (D-011) and its armed gear conditionals (C3a); the
// effect manager writes them here and in its own sets, and reads them here at wor.Effects.UseGAS 1.
// Per-fight state on the battle actor (D-064).
// Debug: GetDebugString, PrintState, `wor.Effects.PrintTurns` (every combatant, with its GEs).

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
