
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "WeaponTrail.generated.h"

class UAnimMontage;
class UMeshComponent;
class UNiagaraComponent;
struct FApproachBurst;

namespace WeaponTrail
{
	inline const FName START_SOCKET = TEXT("TrailStart");
	inline const FName END_SOCKET = TEXT("TrailEnd");

	inline const FName START_PARAM = TEXT("TrailStart");
	inline const FName END_PARAM = TEXT("TrailEnd");
	inline const FName COLOR_PARAM = TEXT("ElementColor");

	inline const FName COMPONENT_TAG = TEXT("WoRWeaponTrail");

	bool HasTrail(EWeaponType Type);

	FLinearColor ColorFor(ESpellElement Element, const FLinearColor &Plain);

	bool FindFallbackWindow(const TArray<float> &ImpactTimes, float WindUp, float &OutStart, float &OutEnd);

	TArray<float> GetImpactTimes(const UAnimMontage &Montage);

	bool HasTrailWindow(const UAnimMontage &Montage);

	void LongAxisPoints(const FBox &Box, FVector &OutStart, FVector &OutEnd);

	ESpellElement GetInfusedElement(AActor *Owner);

	int32 GetInfusedLevel(AActor *Owner);

	FLinearColor TintFor(ESpellElement Element, int32 Level, const FLinearColor &Plain);

	UNiagaraComponent *Start(AActor *Owner, ESpellElement Element, int32 Level = 0);
	UNiagaraComponent *Start(AActor *Owner);

	void Stop(AActor *Owner);

	// shortcut: runs where the executor runs (the server); a co-op client sees a trail only from an authored window.
	// S-17b: Burst, when the hop is slowed to it, moves the impact times to when they really come.
	void ScheduleFallback(AActor *Owner, const UAnimMontage *Montage, float PlayRate, TArray<FTimerHandle> &OutHandles,
						  const FApproachBurst *Burst = nullptr);

	FString GetTrailString(AActor *Owner);
}

/** The window a weapon's trail plays in, placed on an attack or weapon-skill montage. */
UCLASS(meta = (DisplayName = "Weapon Trail"))
class WORLD_OF_REFRACTION_API UWeaponTrailWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent *MeshComp, UAnimSequenceBase *Animation, float TotalDuration,
							 const FAnimNotifyEventReference &EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent *MeshComp, UAnimSequenceBase *Animation,
						   const FAnimNotifyEventReference &EventReference) override;
	virtual FString GetNotifyName_Implementation() const override { return TEXT("WeaponTrail"); }
};
