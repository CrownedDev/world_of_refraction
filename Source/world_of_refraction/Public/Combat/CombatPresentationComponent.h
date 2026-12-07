// D-129

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/Projectile/SkillProjectile.h"
#include "Combat/Resistance/EWoRDamageType.h"
#include "Combat/Mechanics/HitReaction.h"
#include "CombatPresentationComponent.generated.h"

class UAnimMontage;
class UNiagaraSystem;

/** One skill VFX the server spawned, for the clients to spawn the same. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FCosmeticVFX
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UNiagaraSystem> System = nullptr;

	/** Attached to the owner's mesh at Socket; else at Location. */
	UPROPERTY()
	bool bAttached = false;

	UPROPERTY()
	FName Socket;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	float Scale = 1.0f;

	UPROPERTY()
	bool bTinted = false;

	UPROPERTY()
	FLinearColor CoreColor = FLinearColor::White;

	UPROPERTY()
	FLinearColor EdgeColor = FLinearColor::White;

	/** Also the SoftTofu packs' Color_ (CoreColor), set only for a real element (EffectTint). */
	UPROPERTY()
	bool bSoftTofuColour = false;
};

/** One hit or heal the server resolved on the owner, as every machine shows it (damage numbers). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FCombatHitShown
{
	GENERATED_BODY()

	/** HP the hit took, or the heal restored. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat|Presentation")
	int32 Amount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Presentation")
	bool bCritical = false;

	/** FDamageCalculationResult::ElementMultiplier: above 1 the target is weak to the hit, below 1 it resists. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat|Presentation")
	float ElementMultiplier = 1.0f;

	/** What the hit dealt (its colour); None for a heal or a typeless hit. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat|Presentation")
	EWoRDamageType DamageType = EWoRDamageType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Presentation")
	bool bHeal = false;

	/** S-89: the hit missed (a projectile the target moved out of); shown as a word, not a 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat|Presentation")
	bool bDodged = false;

	/** S-27: picked by the server (it knows the attacker and the guard); every machine plays it on the target. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat|Presentation")
	EHitReaction Reaction = EHitReaction::None;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCombatHitShown, AActor *, Target, int32, Damage, bool, bCritical);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCombatHitDetailShown, AActor *, Target, const FCombatHitShown &, Hit);

namespace CombatPresentation
{
	WORLD_OF_REFRACTION_API bool SendsFromHere(ENetMode NetMode);

	WORLD_OF_REFRACTION_API bool PlaysReceivedMontage(bool bHasAuthority);
}

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UCombatPresentationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatPresentationComponent();

	void SendMontage(UAnimMontage *Montage, float PlayRate);

	void SendHit(int32 Damage, bool bCritical, float ElementMultiplier, EWoRDamageType DamageType, EHitReaction Reaction = EHitReaction::None);

	void SendHeal(int32 Amount);

	// S-89
	void SendDodge();

	void SendProjectile(const ASkillProjectile &Projectile);

	void SendVFX(const FCosmeticVFX &VFX);

	class UNiagaraComponent *SpawnLocally(const FCosmeticVFX &VFX) const;

	/** Fired on every machine for each hit the server resolves on the owner (damage numbers, hit flashes). */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Presentation")
	FOnCombatHitShown OnHitShown;

	/** Every hit and heal in full (element multiplier, damage type, heal), on every machine. */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Presentation")
	FOnCombatHitDetailShown OnHitDetailShown;

	static UCombatPresentationComponent *Find(const AActor *Actor);

	FString GetDebugString() const;

private:
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayMontage(UAnimMontage *Montage, float PlayRate);

	/** Reliable (review): a dropped hit would leave a damage number missing on one screen; it is low volume. */
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_ShowHit(const FCombatHitShown &Hit);

	void SendShown(const FCombatHitShown &Hit);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_LaunchProjectile(const FCosmeticProjectileLaunch &Launch);

	/** Reliable (desktop review): the same path carries the telegraph tell, the client's defence cue, so it must not
	 *  drop; turn-based actions send few. */
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SpawnVFX(const FCosmeticVFX &VFX);

	void PlayLocally(UAnimMontage *Montage, float PlayRate);

	void PlayHitReaction(EHitReaction Reaction);

	FString LastMontage;
	EHitReaction LastHitReaction = EHitReaction::None;
	int32 HitReactionsPlayed = 0;
	int32 LastHitDamage = 0;
	bool bLastHitCritical = false;
	float LastHitElementMultiplier = 1.0f;
	int32 HealsShown = 0;
	int32 DodgesShown = 0;
	int32 MontagesSent = 0;
	int32 MontagesReceived = 0;
	int32 HitsShown = 0;
	int32 ProjectilesSent = 0;
	int32 ProjectilesFlown = 0;
	int32 VFXSent = 0;
	int32 VFXSpawned = 0;
};
