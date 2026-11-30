// Q-405

#pragma once

#include "CoreMinimal.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "BossFraming.generated.h"

struct FCombatCameraFrame;
enum class ETurnViewStyle : uint8;

/** How high the turn-view camera sits against an enemy. Append-only: authored on character data. */
UENUM(BlueprintType)
enum class EEnemyCameraHeight : uint8
{
	/** The enemy's encounter rank decides: Boss and Mini-boss Low, Normal and Elite EyeLevel. */
	ByRank UMETA(DisplayName = "By rank"),
	EyeLevel UMETA(DisplayName = "Eye level"),
	/** Low and looking up, so the enemy towers in the frame. */
	Low UMETA(DisplayName = "Low, looking up")
};

/** The shot on the last enemy's death. */
UENUM(BlueprintType)
enum class EKillShotKind : uint8
{
	/** Wide and still, a short darkened hold. */
	Normal UMETA(DisplayName = "Normal"),
	/** Close on the final blow, then the enemy breaks apart. */
	Boss UMETA(DisplayName = "Boss")
};

struct WORLD_OF_REFRACTION_API FBossFramingRules
{
	// TODO: tune in PIE (study §12: a normal kill ~1.5-2.5 s to the victory, a boss kill ~5-7 s).
	static constexpr float NormalKillShotSeconds = 1.5f;
	static constexpr float BossKillShotSeconds = 5.0f;
	// TODO: tune in PIE.
	static constexpr float BreakApartDelaySeconds = 2.0f;
	// TODO: tune in PIE.
	static constexpr float KillShotBlendSeconds = 0.3f;
	// TODO: tune in PIE.
	static constexpr float DarkenedSaturation = 0.35f;
	static constexpr float DarkenedVignette = 0.8f;

	// Never returns ByRank.
	static EEnemyCameraHeight ResolveHeight(EEnemyCameraHeight Authored, EEncounterRank Rank);

	static EEnemyCameraHeight FightHeight(const TArray<EEnemyCameraHeight> &LivingEnemyHeights);

	static FTransform ApplyHeight(const FTransform &View, EEnemyCameraHeight Height, ETurnViewStyle Style, const FCombatCameraFrame &Frame);

	static EKillShotKind KillShotFor(EEncounterRank Rank);

	static float KillShotSeconds(EKillShotKind Kind);

	static bool DarkensView(EKillShotKind Kind);

	static bool BreaksApart(EKillShotKind Kind) { return Kind == EKillShotKind::Boss; }

	static FTransform ComputeKillShot(EKillShotKind Kind, const FCombatCameraFrame &Frame, const FVector &Victim);
};
