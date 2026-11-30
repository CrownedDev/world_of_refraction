
#include "Combat/CombatAnimInstance.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Character/StanceData.h"
#include "Loadout/LoadoutComponent.h"
#include "Combat/TurnManager.h"
#include "GameFramework/Character.h"
#include "WoRLog.h"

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
        return;
    }

    if (!CharacterDataComponent || !CharacterDataComponent->CharacterData)
    {
        bIsArmed = false;
        return;
    }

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

void UCombatAnimInstance::ResumeStanceMontage()
{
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

        FOnMontageEnded EndDelegate;
        EndDelegate.BindUObject(this, &UCombatAnimInstance::OnActionMontageEndedInternal);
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

void UCombatAnimInstance::OnActionMontageEndedInternal(UAnimMontage *Montage, bool bInterrupted)
{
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