// Q-042c, Q-042h

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ActiveGameplayEffectHandle.h"
#include "GAS/WoREffectContext.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "WoREffectMirrorComponent.generated.h"

class UAbilitySystemComponent;
class UWoRTurnEffectTracker;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHeldSnapshotChanged, AActor *, Holder);
struct FActiveSkillEffect;

struct FWoRMirroredEffect
{
	FWoREffectIdentity Identity;
	float Magnitude = 0.0f;
	FActiveGameplayEffectHandle Handle;
	bool bTracked = false;
	FGameplayEffectSpecHandle TickSpec;

	bool Matches(const FWoRMirroredEffect &Other) const;
};

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UWoREffectMirrorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWoREffectMirrorComponent();

	/** Bring the owner's mirrored GEs in line with its stored enum-path effects. */
	UFUNCTION(BlueprintCallable, Category = "GAS")
	void SyncMirror();

	int32 NumMirrored() const { return Mirrored.Num(); }

	uint32 GetSyncFingerprint() const;
	int32 GetSyncCount() const { return SyncCount; }

	static bool OwnsLifetime(const AActor *Actor);

	int32 GetTrackedTurnsLeft(const FActiveSkillEffect &Effect) const;

	// Q-042x, Q-318
	TArray<FActiveSkillEffect> ReadHeldEffects(const TArray<FActiveSkillEffect> &Stored);

	const TArray<FActiveSkillEffect> &GetHeldSnapshot() const { return HeldSnapshot; }

	/** Fired on a client when a new snapshot arrives (the effect manager's events don't fire there for the server's
	 *  effects). */
	UPROPERTY(BlueprintAssignable, Category = "GAS")
	FOnHeldSnapshotChanged OnHeldSnapshotChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;

	int32 PreviewDotTick(const FActiveSkillEffect &Effect);

	void ReleaseEndedCopies();

	void ForgetEnded(const FActiveSkillEffect &Effect);

	bool PayTick(const FActiveSkillEffect &Effect);

	static TArray<FWoRMirroredEffect> ReadEnumEffects(const AActor *Actor);

	static bool ReadsFromGAS();
	static void SetReadsFromGAS(bool bEnabled);

	static const UAbilitySystemComponent *GetGASReadSource(const AActor *Actor, ESkillEffectType Type);

	static bool HasEffectOfType(const UAbilitySystemComponent &ASC, ESkillEffectType Type);

	// D-015
	static bool HasCleansableEffectOfType(const UAbilitySystemComponent &ASC, ESkillEffectType Type);

	FString GetDebugString() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleEffectChanged(AActor *Target, const FActiveSkillEffect &Effect);
	UFUNCTION()
	void HandleEffectCountChanged(AActor *Target, const FActiveSkillEffect &Effect, int32 NewCount);

	void BindSources();
	void UnbindSources();

	UWoRTurnEffectTracker *GetTracker() const;

	TArray<FWoRMirroredEffect> Mirrored;
	TArray<FWoREffectIdentity> EndedByGAS;

	TArray<FActiveSkillEffect> BuildHeld(const TArray<FActiveSkillEffect> &Stored);

	UPROPERTY(ReplicatedUsing = OnRep_HeldSnapshot)
	TArray<FActiveSkillEffect> HeldSnapshot;

	/** The server read effects from GAS when it filled HeldSnapshot. The client follows the server's switch, not its
	 *  own (wor.Effects.UseGAS is per process). */
	UPROPERTY(Replicated)
	bool bServerReadsFromGAS = false;

	UFUNCTION()
	void OnRep_HeldSnapshot();
	bool bSyncing = false;
	bool bResyncRequested = false;
	TOptional<uint32> SyncedFingerprint;
	int32 SyncCount = 0;
};
