// D-225, Q-572

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Trial/TrialPoolLook.h"

class AActor;
class APlayerController;
class UCharacterData;
class UPoolSubsystem;
class UWorld;
struct FRolledEnemyKit;

namespace TrialKitSight
{
	// TODO: tune (Q-572).
	constexpr int32 FIELD_EP_COST = 10;
	constexpr float FIELD_RANGE = 1500.0f;
	constexpr float ALWAYS_ON_RANGE = 800.0f;

	WORLD_OF_REFRACTION_API EKitSight Strongest(EKitSight A, EKitSight B);

	WORLD_OF_REFRACTION_API EKitSight GetKnownSight(const UPoolSubsystem &Pool, FName CharacterKey);

	// D-187
	WORLD_OF_REFRACTION_API FEnemyKitCard MakeCard(const UCharacterData &Enemy, const FRolledEnemyKit &Kit, bool bFull);

	WORLD_OF_REFRACTION_API FText GetFieldRefusal(EKitSight Sight, int32 CurrentEP, float Distance);

	WORLD_OF_REFRACTION_API FText UseOnNearestEnemy(APlayerController *PC);

	WORLD_OF_REFRACTION_API FString GetKitSightString(const UWorld *World);
}
