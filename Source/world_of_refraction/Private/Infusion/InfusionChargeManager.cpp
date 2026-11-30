// InfusionChargeManager.cpp
// Updated for EChargeInfusionType + HP Cost system

#include "Infusion/InfusionChargeManager.h"
#include "Combat/Actions/ActionStructs.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	constexpr float INFUSION_CHARGE_UPDATE_INTERVAL = 1.0f / 60.0f;
}

UInfusionChargeManager::UInfusionChargeManager()
{
}

void UInfusionChargeManager::Initialize(FSubsystemCollectionBase &Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogTemp, Log, TEXT("[InfusionChargeManager] Initialized"));
}

void UInfusionChargeManager::Deinitialize()
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}

	ResetState();
	Super::Deinitialize();
}

bool UInfusionChargeManager::BeginCharge(AActor *Actor, EChargeInfusionType ChargeType, EInfusionSourceOption SelectedSource)
{
	if (!Actor)
	{
		UE_LOG(LogTemp, Warning, TEXT("[InfusionChargeManager] BeginCharge failed - null actor"));
		return false;
	}

	if (ChargeType == EChargeInfusionType::None)
	{
		UE_LOG(LogTemp, Warning, TEXT("[InfusionChargeManager] BeginCharge failed - cannot charge None type"));
		return false;
	}

	if (CurrentState == EChargeState::Charging)
	{
		CancelCharge();
	}

	ChargingActor = Actor;
	ChargingType = ChargeType;
	ChargingSource = SelectedSource;
	ChargeTime = 0.0f;
	CurrentLevel = 0;
	CurrentState = EChargeState::Charging;

	if (bAutoUpdate)
	{
		if (UWorld *World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				UpdateTimerHandle,
				this,
				&UInfusionChargeManager::OnUpdateTimer,
				INFUSION_CHARGE_UPDATE_INTERVAL,
				true);
		}
	}

	OnChargeStarted.Broadcast(Actor, ChargeType, SelectedSource, 0);

	UE_LOG(LogTemp, Log, TEXT("[InfusionChargeManager] Charge started - Actor: %s, Type: %s, Source: %d (state-only, costs applied at commit)"),
		   *Actor->GetName(),
		   *ChargeInfusionTypeHelpers::GetTypeName(ChargeType),
		   static_cast<int32>(SelectedSource));

	return true;
}

int32 UInfusionChargeManager::CompleteCharge()
{
	if (CurrentState != EChargeState::Charging)
	{
		UE_LOG(LogTemp, Warning, TEXT("[InfusionChargeManager] CompleteCharge called but not charging"));
		return 0;
	}

	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}

	int32 FinalLevel = CurrentLevel;
	AActor *Actor = ChargingActor.Get();
	EChargeInfusionType Type = ChargingType;
	EInfusionSourceOption Source = ChargingSource;

	CurrentState = EChargeState::Ready;

	if (Actor)
	{
		OnChargeComplete.Broadcast(Actor, Type, Source, FinalLevel);
	}

	UE_LOG(LogTemp, Log, TEXT("[InfusionChargeManager] Charge complete - Level: %d, Time: %.2fs"),
		   FinalLevel, ChargeTime);

	ResetState();

	return FinalLevel;
}

void UInfusionChargeManager::ResetForCombat()
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}
	ResetState();
}

void UInfusionChargeManager::CancelCharge()
{
	if (CurrentState != EChargeState::Charging)
	{
		return;
	}

	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}

	AActor *Actor = ChargingActor.Get();
	int32 LevelAtCancel = CurrentLevel;

	CurrentState = EChargeState::Cancelled;

	if (Actor)
	{
		OnChargeCancelled.Broadcast(Actor, LevelAtCancel);
	}

	UE_LOG(LogTemp, Log, TEXT("[InfusionChargeManager] Charge cancelled at Level %d"),
		   LevelAtCancel);

	ResetState();
}

void UInfusionChargeManager::UpdateCharge(float DeltaTime)
{
	if (CurrentState != EChargeState::Charging)
	{
		return;
	}

	ChargeTime += DeltaTime;

	int32 NewLevel = CalculateLevelFromTime(ChargeTime);

	if (NewLevel != CurrentLevel)
	{
		int32 OldLevel = CurrentLevel;
		CurrentLevel = NewLevel;

		if (ChargingActor.IsValid())
		{
			OnChargeLevelChanged.Broadcast(ChargingActor.Get(), OldLevel, NewLevel);
		}

		UE_LOG(LogTemp, Log, TEXT("[InfusionChargeManager] Charge level changed: %d -> %d (Time: %.2fs)"),
			   OldLevel, NewLevel, ChargeTime);
	}
}

FChargeStatus UInfusionChargeManager::GetChargeStatus() const
{
	FChargeStatus Status;
	Status.State = CurrentState;
	Status.ChargeType = ChargingType;
	Status.SelectedSource = ChargingSource;
	Status.ChargeLevel = CurrentLevel;
	Status.ChargeTime = ChargeTime;
	Status.ChargingActor = ChargingActor.Get();
	Status.ProgressToNextLevel = CalculateProgressToNextLevel();

	if (CurrentLevel == 0)
	{
		Status.TimeToNextLevel = Level1Time - ChargeTime;
	}
	else if (CurrentLevel == 1)
	{
		Status.TimeToNextLevel = Level2Time - ChargeTime;
	}
	else
	{
		Status.TimeToNextLevel = -1.0f;
	}

	return Status;
}

bool UInfusionChargeManager::IsCharging() const
{
	return CurrentState == EChargeState::Charging;
}

int32 UInfusionChargeManager::GetCurrentChargeLevel() const
{
	return CurrentLevel;
}

EChargeInfusionType UInfusionChargeManager::GetChargingType() const
{
	return ChargingType;
}

EInfusionSourceOption UInfusionChargeManager::GetSelectedSource() const
{
	return ChargingSource;
}

AActor *UInfusionChargeManager::GetChargingActor() const
{
	return ChargingActor.Get();
}

void UInfusionChargeManager::SetChargeLevel(AActor *Actor, EChargeInfusionType ChargeType, EInfusionSourceOption Source, int32 Level)
{
	Level = FMath::Clamp(Level, 0, 2);

	ChargingActor = Actor;
	ChargingType = ChargeType;
	ChargingSource = Source;
	CurrentLevel = Level;
	CurrentState = EChargeState::Ready;

	if (Level == 0)
	{
		ChargeTime = 0.0f;
	}
	else if (Level == 1)
	{
		ChargeTime = Level1Time;
	}
	else
	{
		ChargeTime = Level2Time;
	}

	UE_LOG(LogTemp, Log, TEXT("[InfusionChargeManager] Direct set - Actor: %s, Type: %s, Source: %d, Level: %d (state-only, costs applied at commit)"),
		   Actor ? *Actor->GetName() : TEXT("null"),
		   *ChargeInfusionTypeHelpers::GetTypeName(ChargeType),
		   static_cast<int32>(Source),
		   Level);
}

void UInfusionChargeManager::ApplyChargeToAction(FAction &Action, EChargeInfusionType ChargeType, EInfusionSourceOption Source, int32 Level)
{
	Level = FMath::Clamp(Level, 0, 2);

	if (ChargeType == EChargeInfusionType::Spell)
	{
		Action.SpellInfusionLevel = Level;
	}
	else if (ChargeType == EChargeInfusionType::Ability)
	{
		Action.AbilityInfusionLevel = Level;
		Action.SelectedSource = Source;
	}

	UE_LOG(LogTemp, Verbose, TEXT("[InfusionChargeManager] Applied charge to action - Type: %s, Source: %d, Level: %d"),
		   *ChargeInfusionTypeHelpers::GetTypeName(ChargeType),
		   static_cast<int32>(Source),
		   Level);
}

void UInfusionChargeManager::DebugPrintStatus() const
{
	FChargeStatus Status = GetChargeStatus();

	FString StateStr;
	switch (Status.State)
	{
	case EChargeState::Idle:
		StateStr = TEXT("Idle");
		break;
	case EChargeState::Charging:
		StateStr = TEXT("Charging");
		break;
	case EChargeState::Ready:
		StateStr = TEXT("Ready");
		break;
	case EChargeState::Cancelled:
		StateStr = TEXT("Cancelled");
		break;
	}

	UE_LOG(LogTemp, Warning, TEXT("=== InfusionChargeManager Status ==="));
	UE_LOG(LogTemp, Warning, TEXT("State: %s"), *StateStr);
	UE_LOG(LogTemp, Warning, TEXT("Type: %s"), *ChargeInfusionTypeHelpers::GetTypeName(Status.ChargeType));
	UE_LOG(LogTemp, Warning, TEXT("Source: %d"), static_cast<int32>(Status.SelectedSource));
	UE_LOG(LogTemp, Warning, TEXT("Level: %d"), Status.ChargeLevel);
	UE_LOG(LogTemp, Warning, TEXT("Time: %.2fs"), Status.ChargeTime);
	UE_LOG(LogTemp, Warning, TEXT("Progress: %.1f%%"), Status.ProgressToNextLevel * 100.0f);
	UE_LOG(LogTemp, Warning, TEXT("Time to next: %.2fs"), Status.TimeToNextLevel);
	UE_LOG(LogTemp, Warning, TEXT("Actor: %s"), Status.ChargingActor ? *Status.ChargingActor->GetName() : TEXT("None"));
	UE_LOG(LogTemp, Warning, TEXT("================================"));
}

int32 UInfusionChargeManager::CalculateLevelFromTime(float Time) const
{
	if (Time >= Level2Time)
	{
		return 2;
	}
	else if (Time >= Level1Time)
	{
		return 1;
	}
	return 0;
}

float UInfusionChargeManager::CalculateProgressToNextLevel() const
{
	if (CurrentLevel >= 2)
	{
		return 1.0f;
	}

	float TargetTime = (CurrentLevel == 0) ? Level1Time : Level2Time;
	float StartTime = (CurrentLevel == 0) ? 0.0f : Level1Time;

	float Progress = (ChargeTime - StartTime) / (TargetTime - StartTime);
	return FMath::Clamp(Progress, 0.0f, 1.0f);
}

void UInfusionChargeManager::ResetState()
{
	CurrentState = EChargeState::Idle;
	ChargingActor.Reset();
	ChargingType = EChargeInfusionType::None;
	ChargingSource = EInfusionSourceOption::None;
	CurrentLevel = 0;
	ChargeTime = 0.0f;
}

void UInfusionChargeManager::OnUpdateTimer()
{
	UpdateCharge(INFUSION_CHARGE_UPDATE_INTERVAL);
}
