
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Combat/CombatNotify.h"
#include "CombatAnimInstance.generated.h"

class UCharacterDataComponent;
class UCharacterData;
class ULoadoutComponent;
class UAnimMontage;
class UStanceData;

UCLASS()
class WORLD_OF_REFRACTION_API UCombatAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    UCombatAnimInstance();

    UPROPERTY(BlueprintReadOnly, Category = "Combat")
    bool bIsArmed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Combat")
    UCharacterDataComponent *CharacterDataComponent = nullptr;

    /** Play the current stance idle montage (looping) */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void PlayStanceMontage();

    /** Stop the current stance montage */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void StopStanceMontage();

    /** Called after an action montage finishes to resume stance */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ResumeStanceMontage();

    /** Play any action montage (attack, ability, spell), auto-resumes stance when done */
    UFUNCTION(BlueprintCallable, Category = "Combat Animation")
    void PlayActionMontage(UAnimMontage *Montage, float PlayRate = 1.0f);

    /** Stop the current action montage (blend out) and resume the idle stance — the visible halt for an
     *  interrupted action with no authored ReturnMontage. No-op if no action montage is playing. */
    UFUNCTION(BlueprintCallable, Category = "Combat Animation")
    void StopActionMontage();

    /** S-27: plays a hit reaction unless an action, a move or the downed pose is playing (or it is dead);
     *  the stance idle resumes after. Returns whether it played. */
    UFUNCTION(BlueprintCallable, Category = "Combat Animation")
    bool PlayHitReaction(UAnimMontage *Montage);

    /** S-122: seconds left of the hit reaction playing now (0 when none), so the next turn's menu waits for it. */
    float GetHitReactionSecondsLeft() const;
    /** S-123: seconds left of the action montage playing now (0 when none), so a fighter's next turn waits for its own move home. */
    float GetActionMontageSecondsLeft() const;

    /** Check if currently playing any action */
    UFUNCTION(BlueprintPure, Category = "Combat")
    bool IsPlayingAction() const { return bIsPlayingAction; }

    /** S-40: while on, a fall waits: the downed pose plays only once the action executor has the actor back at its slot. */
    void SetHoldDowned(bool bHold) { bHoldDowned = bHold; }

    DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActionMontageEnded, UAnimMontage *, Montage, bool, bInterrupted);

    UPROPERTY(BlueprintAssignable, Category = "Combat")
    FOnActionMontageEnded OnActionMontageEnded;

    DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnActionNotify, FName, NotifyName);

    UPROPERTY(BlueprintAssignable, Category = "Combat")
    FOnActionNotify OnActionNotify;

    DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCombatNotify, ECombatNotifyFamily, Family, int32, Index);

    UPROPERTY(BlueprintAssignable, Category = "Combat")
    FOnCombatNotify OnCombatNotify;

    /** Play a movement montage (approach/return), blocks stance updates */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void PlayMovementMontage(UAnimMontage *MovementMontage);

    /** Stop current movement montage */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void StopMovementMontage();

    /** Check if playing movement */
    UFUNCTION(BlueprintPure, Category = "Combat")
    bool IsPlayingMovement() const { return bIsPlayingMovement; }

protected:
    virtual void NativeInitializeAnimation() override;
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
    friend class FCombatAnimInitSpec;

    /** Found once with CharacterDataComponent (B-139); never looked up per frame. */
    UPROPERTY(Transient)
    TObjectPtr<ULoadoutComponent> LoadoutComponent;

    bool bReferencesCached = false;

    void CacheReferences();
    void UpdateCombatState();
    UStanceData *GetDesiredStance() const;

    /** S-22: a fallen character plays its downed montages (UCharacterData) instead of the stance idle; a revive stops them. */
    void UpdateDowned(bool bDown);
    void StopDownedMontage();

    bool bShowingDowned = false;

    /** S-40: set by the action executor for the acting character's own action (BeginMontageChain to back at its slot). */
    bool bHoldDowned = false;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> CurrentDownedMontage;

    /** S-27: the hit reaction playing; the stance idle waits until it ends. */
    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> CurrentHitMontage;

    /** Currently playing stance montage */
    UPROPERTY()
    UAnimMontage *CurrentStanceMontage = nullptr;

    /** Last stance we applied (to detect changes) */
    UPROPERTY()
    UStanceData *LastAppliedStance = nullptr;

    /** Called when an action montage ends; InstanceId tells a stopped copy of the same clip from the current one (S-145). */
    void OnActionMontageEndedInternal(UAnimMontage *Montage, bool bInterrupted, int32 InstanceId);

    bool bIsPlayingAction = false;

    UPROPERTY()
    UAnimMontage *CurrentActionMontage = nullptr;

    int32 CurrentActionInstanceId = INDEX_NONE;

    bool bIsPlayingMovement = false;

    UPROPERTY()
    UAnimMontage *CurrentMovementMontage = nullptr;

    /** Handle montage notify events */
    UFUNCTION()
    void HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload &BranchingPointPayload);
};