// WoREffectMirrorComponent.h
// GAS stage 3 (B-042c): the facade's first half. Keeps one GameplayEffect on the owner's ASC for
// every effect the enum path (USkillEffectManager) stores on the owner whose type has a family GE
// (FWoREffectSpecBuilder::GetEffectClass): same identity, element and stacked value. The enum path
// still owns lifetime, stacking and ticks, so the mirrored GEs are Infinite, untracked and never
// tick; they come and go with the stored effects (OnEffectApplied / Removed / StacksChanged /
// DurationChanged on the owner). Q-042c: with `wor.Effects.UseGAS 1` the effect manager's type
// and total reads (HasEffectOfType, IsStunned, IsSilenced, GetTotalStatModifier[ForElement]) read
// these GEs for ported types; 0 (the default) keeps every read on the enum path. A GAS read first
// resyncs the actor's mirror, so a read between a change and its event (turn order re-reading
// speed, the HP/EP pool on its own OnEffectApplied) sees the change too.
// The GAS reads count every GE with a WoR context on the ASC and the owner's tags: once anything
// else puts such GEs on it (B-042d), they count too, so the mirror must give way by then (B-042h).
// B-042h (Q-042h): at UseGAS 1 on an owner with a UWoRTurnEffectTracker, GAS owns the lifetime. A
// timed effect's GE is turn-counted by the tracker from the stored effect's span. A refresh in
// ApplyEffect pushes its new span to the tracker. The stored enum effect becomes a read-only copy:
// its turns follow the tracker (GetTrackedTurnsLeft), and when the tracker ends a GE at the holder's
// turn start, ReleaseEndedCopies removes the copy through the effect manager. Removing a stored
// effect (cleanse, death, combat end) still ends its GE through the sync. Payouts stay on the enum
// path until B-042y routes the tick's Health write through the real HP path (Q-042hb).
// B-042ye: the per-effect reads (the AI's tick and turns, the debuff count, the character panel's list)
// go through ReadHeldEffects / PreviewDotTick at UseGAS 1.
// Debug: UWoREffectDebug (wor.Effects.Compare).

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
