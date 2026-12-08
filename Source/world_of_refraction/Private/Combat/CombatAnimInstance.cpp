
#include "Combat/CombatAnimInstance.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Character/StanceData.h"
#include "Loadout/LoadoutComponent.h"
#include "Combat/TurnManager.h"
#include "GameFramework/Character.h"
#include "Animation/AnimMontage.h"
#include "WoRLog.h"

namespace
{
    /** S-22: how early before the enter montage's auto blend-out it is paused, so a frame step never misses it. */
    constexpr float DOWNED_HOLD_MARGIN_SECONDS = 0.1f;
}

UCombatAnimInstance::UCombatAnimInstance()
{
}

void UCombatAnimInstance::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    CacheReferences();

    OnPlayMontageNotifyBegin.AddUniqueDynamic(this, &UCombatAnimInstance::HandleMontageNotify);
    UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatAnimInstance] NativeInit ran, notify bound for %s"), *GetName());
}

void UCombatAnimInstance::HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload &BranchingPointPayload)
{
    UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatAnimInstance] Notify: %s"), *NotifyName.ToString());
    OnActionNotify.Broadcast(NotifyName);
}

void UCombatAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);

    if (!bReferencesCached)
    {
        CacheReferences();
    }

    UpdateCombatState();
}

void UCombatAnimInstance::CacheReferences()
{
    APawn *Owner = TryGetPawnOwner();
    if (!Owner)
    {
        return;
    }

    CharacterDataComponent = Owner->FindComponentByClass<UCharacterDataComponent>();
    LoadoutComponent = Owner->FindComponentByClass<ULoadoutComponent>();
    bReferencesCached = true;
}

UStanceData *UCombatAnimInstance::GetDesiredStance() const
{
    if (!CharacterDataComponent || !CharacterDataComponent->CharacterData)
    {
        return nullptr;
    }

    return LoadoutComponent ? LoadoutComponent->GetCurrentStance() : nullptr;
}

void UCombatAnimInstance::UpdateCombatState()
{
    // Don't interrupt actions
    if (bIsPlayingAction || bIsPlayingMovement)
    {
        return;
    }

    UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(GI);
    if (!TurnMgr || !TurnMgr->IsCombatActive())
    {
        StopStanceMontage();
        UpdateDowned(false);
        bHoldDowned = false;
        return;
    }

    if (!CharacterDataComponent || !CharacterDataComponent->CharacterData)
    {
        bIsArmed = false;
        return;
    }

    if (bHoldDowned && !CharacterDataComponent->bIsAlive && !bShowingDowned)
    {
        StopStanceMontage(); // S-40: fell on its own action - it falls once it is back at its slot
        LastAppliedStance = nullptr;
        return;
    }
    UpdateDowned(!CharacterDataComponent->bIsAlive);
    if (bShowingDowned)
    {
        return;
    }
    if (CurrentHitMontage && !Montage_GetIsStopped(CurrentHitMontage))
    {
        return; // S-27: the stance idle resumes as the hit reaction starts blending out (no bare frame)
    }
    CurrentHitMontage = nullptr;

    bIsArmed = LoadoutComponent ? LoadoutComponent->IsArmed() : false;

    UStanceData *DesiredStance = GetDesiredStance();

    bool bStanceChanged = (DesiredStance != LastAppliedStance);
    bool bMontageNotPlaying = (CurrentStanceMontage && !Montage_IsPlaying(CurrentStanceMontage));
    bool bNoMontageButShouldHave = (!CurrentStanceMontage && DesiredStance && DesiredStance->IdleAnimMontage);

    if (bStanceChanged || bMontageNotPlaying || bNoMontageButShouldHave)
    {
        PlayStanceMontage();
        LastAppliedStance = DesiredStance;
    }
}

void UCombatAnimInstance::UpdateDowned(bool bDown)
{
    if (!bDown)
    {
        if (bShowingDowned)
        {
            StopDownedMontage();
            bShowingDowned = false;
            UE_LOG(LogWoRCombat, Log, TEXT("[CombatAnimInstance] %s is up again - downed pose stopped"), *GetNameSafe(GetOwningActor()));
        }
        return;
    }
    const UCharacterData *Data = CharacterDataComponent ? CharacterDataComponent->CharacterData : nullptr;
    if (!bShowingDowned)
    {
        bShowingDowned = true;
        StopStanceMontage();
        if (CurrentHitMontage)
        {
            Montage_Stop(0.1f, CurrentHitMontage); // S-27: the downed pose takes over, whatever slot the hit used
            CurrentHitMontage = nullptr;
        }
        LastAppliedStance = nullptr;
        CurrentDownedMontage = Data ? Data->DownedEnterMontage.LoadSynchronous() : nullptr;
        if (CurrentDownedMontage)
        {
            Montage_Play(CurrentDownedMontage, 1.0f);
        }
        UE_LOG(LogWoRCombat, Log, TEXT("[CombatAnimInstance] %s is down - %s"), *GetNameSafe(GetOwningActor()),
               CurrentDownedMontage ? *CurrentDownedMontage->GetName() : TEXT("no DownedEnterMontage set (stance idle stopped)"));
        return;
    }
    if (CurrentDownedMontage && Montage_IsActive(CurrentDownedMontage))
    {
        // No downed idle set (e.g. an enemy's death clip): hold the enter's last pose instead of blending back to standing.
        const UAnimMontage *Enter = CurrentDownedMontage;
        const float BlendOutLead = Enter->BlendOutTriggerTime >= 0.0f ? Enter->BlendOutTriggerTime : Enter->BlendOut.GetBlendTime();
        const float HoldAt = FMath::Max(0.0f, Enter->GetPlayLength() - BlendOutLead - DOWNED_HOLD_MARGIN_SECONDS);
        if (Enter->bEnableAutoBlendOut && Data && Data->DownedIdleMontage.IsNull() && Montage_IsPlaying(CurrentDownedMontage) &&
            Montage_GetPosition(CurrentDownedMontage) >= HoldAt)
        {
            Montage_Pause(CurrentDownedMontage);
        }
        return;
    }
    // The enter montage ended (or none is set): the downed idle, replayed each time it ends.
    CurrentDownedMontage = Data && !Data->DownedIdleMontage.IsNull() ? Data->DownedIdleMontage.LoadSynchronous() : nullptr;
    if (CurrentDownedMontage)
    {
        Montage_Play(CurrentDownedMontage, 1.0f);
    }
}

void UCombatAnimInstance::StopDownedMontage()
{
    if (CurrentDownedMontage)
    {
        Montage_Resume(CurrentDownedMontage); // a held (paused) enter pose must run again to blend out
        Montage_Stop(0.2f, CurrentDownedMontage);
        CurrentDownedMontage = nullptr;
    }
}

void UCombatAnimInstance::PlayStanceMontage()
{
    UStanceData *Stance = GetDesiredStance();

    if (!Stance || !Stance->IdleAnimMontage)
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatAnimInstance] No stance montage available"));
        StopStanceMontage();
        return;
    }

    if (CurrentStanceMontage && CurrentStanceMontage != Stance->IdleAnimMontage)
    {
        Montage_Stop(0.2f, CurrentStanceMontage);
    }

    CurrentStanceMontage = Stance->IdleAnimMontage;
    Montage_Play(CurrentStanceMontage, 1.0f);

    UE_LOG(LogTemp, Verbose, TEXT("[CombatAnimInstance] Playing stance montage: %s"),
           *CurrentStanceMontage->GetName());
}

void UCombatAnimInstance::StopStanceMontage()
{
    if (CurrentStanceMontage)
    {
        Montage_Stop(0.2f, CurrentStanceMontage);
        UE_LOG(LogTemp, Verbose, TEXT("[CombatAnimInstance] Stopped stance montage: %s"),
               *CurrentStanceMontage->GetName());
        CurrentStanceMontage = nullptr;
    }
}

void UCombatAnimInstance::StopActionMontage()
{
    if (CurrentActionMontage)
    {
        Montage_Stop(0.2f, CurrentActionMontage);
        UE_LOG(LogTemp, Verbose, TEXT("[CombatAnimInstance] Stopped action montage: %s"),
               *CurrentActionMontage->GetName());
        CurrentActionMontage = nullptr;
        bIsPlayingAction = false;
    }
    ResumeStanceMontage();
}

bool UCombatAnimInstance::PlayHitReaction(UAnimMontage *Montage)
{
    const bool bDead = CharacterDataComponent && !CharacterDataComponent->bIsAlive;
    if (!Montage || bIsPlayingAction || bIsPlayingMovement || bShowingDowned || bDead)
    {
        UE_LOG(LogWoRCombat, Verbose, TEXT("[HitReact] %s skips %s (action %d, move %d, downed %d, dead %d)"), *GetNameSafe(GetOwningActor()),
               *GetNameSafe(Montage), bIsPlayingAction, bIsPlayingMovement, bShowingDowned, bDead);
        return false;
    }
    if (CurrentStanceMontage && Montage_IsPlaying(CurrentStanceMontage))
    {
        Montage_Stop(0.1f, CurrentStanceMontage);
    }
    CurrentHitMontage = Montage;
    Montage_Play(Montage, 1.0f);
    UE_LOG(LogWoRCombat, Verbose, TEXT("[HitReact] %s plays %s"), *GetNameSafe(GetOwningActor()), *Montage->GetName());
    return true;
}

float UCombatAnimInstance::GetHitReactionSecondsLeft() const
{
    if (!CurrentHitMontage || !Montage_IsPlaying(CurrentHitMontage))
    {
        return 0.0f;
    }
    const float Rate = FMath::Max(Montage_GetPlayRate(CurrentHitMontage), UE_KINDA_SMALL_NUMBER);
    return FMath::Max(0.0f, (CurrentHitMontage->GetPlayLength() - Montage_GetPosition(CurrentHitMontage)) / Rate);
}

float UCombatAnimInstance::GetActionMontageSecondsLeft() const
{
    if (!CurrentActionMontage || !Montage_IsPlaying(CurrentActionMontage))
    {
        return 0.0f;
    }
    const float Rate = FMath::Max(FMath::Abs(Montage_GetPlayRate(CurrentActionMontage)), UE_KINDA_SMALL_NUMBER);
    return FMath::Max(0.0f, (CurrentActionMontage->GetPlayLength() - Montage_GetPosition(CurrentActionMontage)) / Rate);
}

void UCombatAnimInstance::ResumeStanceMontage()
{
    if (CharacterDataComponent && !CharacterDataComponent->bIsAlive)
    {
        return; // S-22: a fallen character goes to its downed pose (UpdateDowned), never back to the stance idle
    }
    PlayStanceMontage();
}

void UCombatAnimInstance::PlayActionMontage(UAnimMontage *Montage, float PlayRate)
{
    if (!Montage)
    {
        return;
    }

    if (CurrentActionMontage)
    {
        Montage_Stop(0.2f, CurrentActionMontage);
    }

    CurrentActionMontage = Montage;
    bIsPlayingAction = true;

    float Duration = Montage->GetPlayLength() / FMath::Abs(PlayRate);

    float StartPosition = (PlayRate < 0.0f) ? Montage->GetPlayLength() : 0.0f;

    float PlayedDuration = Montage_Play(Montage, PlayRate, EMontagePlayReturnType::MontageLength, StartPosition);

    if (PlayedDuration > 0.f)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[CombatAnimInstance] Playing action montage: %s (%.2fs at %.2fx)"),
               *Montage->GetName(), Duration, PlayRate);

        const FAnimMontageInstance *Instance = GetActiveInstanceForMontage(Montage);
        CurrentActionInstanceId = Instance ? Instance->GetInstanceID() : INDEX_NONE;
        FOnMontageEnded EndDelegate;
        EndDelegate.BindUObject(this, &UCombatAnimInstance::OnActionMontageEndedInternal, CurrentActionInstanceId);
        Montage_SetEndDelegate(EndDelegate, Montage);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("[CombatAnimInstance] Failed to play action montage: %s"),
               *Montage->GetName());
        bIsPlayingAction = false;
        CurrentActionMontage = nullptr;
    }
}

void UCombatAnimInstance::OnActionMontageEndedInternal(UAnimMontage *Montage, bool bInterrupted, int32 InstanceId)
{
    // S-145: a stopped copy of the same clip (the cast cut 0.5 s after its last hit) ends during the next cast of it; that end is not the new one's
    if (Montage == CurrentActionMontage && InstanceId != CurrentActionInstanceId)
    {
        UE_LOG(LogWoRCombat, Log, TEXT("[CombatAnimInstance] %s: an earlier %s ended under the current one; ignored"), *GetNameSafe(GetOwningActor()),
               *Montage->GetName());
        return;
    }
    if (Montage == CurrentActionMontage)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[CombatAnimInstance] Action montage ended: %s (Interrupted: %s)"),
               *Montage->GetName(), bInterrupted ? TEXT("Yes") : TEXT("No"));

        bIsPlayingAction = false;
        CurrentActionMontage = nullptr;

        OnActionMontageEnded.Broadcast(Montage, bInterrupted);

        if (!bIsPlayingMovement)
        {
            ResumeStanceMontage();
        }
    }
}

void UCombatAnimInstance::PlayMovementMontage(UAnimMontage *MovementMontage)
{
    if (!MovementMontage)
    {
        return;
    }

    if (CurrentStanceMontage && Montage_IsPlaying(CurrentStanceMontage))
    {
        Montage_Stop(0.1f, CurrentStanceMontage);
    }

    bIsPlayingMovement = true;
    CurrentMovementMontage = MovementMontage;

    float Duration = Montage_Play(MovementMontage, 1.0f);
    UE_LOG(LogTemp, Verbose, TEXT("[CombatAnimInstance] Playing movement montage: %s (%.2fs)"),
           *MovementMontage->GetName(), Duration);
}

void UCombatAnimInstance::StopMovementMontage()
{
    if (bIsPlayingMovement && CurrentMovementMontage)
    {
        Montage_Stop(0.2f, CurrentMovementMontage);
        UE_LOG(LogTemp, Verbose, TEXT("[CombatAnimInstance] Stopped movement montage: %s"),
               *CurrentMovementMontage->GetName());
    }
    bIsPlayingMovement = false;
    CurrentMovementMontage = nullptr;
}