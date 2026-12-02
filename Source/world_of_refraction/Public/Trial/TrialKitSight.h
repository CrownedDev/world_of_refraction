// D-225, Q-572

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Trial/TrialPoolLook.h"
#include "Inventory/ItemTier.h"
#include "UI/WoRIcon.h"

class AActor;
class APawn;
class APlayerController;
class UCharacterData;
class UPoolSubsystem;
class UWorld;
struct FRolledEnemyKit;
struct FEnemyKitRollInput;

/** S-48: one thing the appraised enemy can drop with the higher chance (D-225 point 4). */
struct FAppraiseTile
{
	FText Name;
	FText Line;
	FWoRIcon Icon;
	EItemTier Tier = EItemTier::F_Tier;
};

/** S-48: the Appraise tag over the targeted enemy (run/enemy_sight/v1). */
struct FAppraiseTag
{
	FText Name;
	FText ClassName;
	FText PillarLine;
	TArray<FAppraiseTile> Tiles;
};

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

	/** S-48: the tiles are exactly what TrialDrops::Pick weights up for this encounter (TrialDrops::GatherUsed over the team's kits), kept only if the pool can drop it. */
	WORLD_OF_REFRACTION_API FAppraiseTag MakeAppraiseTag(const UCharacterData &Enemy, TConstArrayView<FRolledEnemyKit> TeamKits, const FEnemyKitRollInput &Input);
	WORLD_OF_REFRACTION_API FString GetAppraiseTagString(const FAppraiseTag &Tag);

	WORLD_OF_REFRACTION_API FText GetFieldRefusal(EKitSight Sight, int32 CurrentEP, float Distance);

	/** S-49: the field hint shows for a character with Appraise near an unbeaten enemy; EP is checked when it is used. */
	WORLD_OF_REFRACTION_API bool ShouldHintAppraise(EKitSight Sight, float Distance);
	/** S-49: the enemy the Appraise hint shows over (the nearest unbeaten one in range), else null. */
	WORLD_OF_REFRACTION_API const AActor *FindAppraiseHintTarget(const APawn *Pawn);
	WORLD_OF_REFRACTION_API FText UseOnNearestEnemy(APlayerController *PC);

	WORLD_OF_REFRACTION_API FString GetKitSightString(const UWorld *World);
}
