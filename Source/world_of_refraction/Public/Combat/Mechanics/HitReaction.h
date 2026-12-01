// S-27 (Crown, 2026-12-01): a hit taken plays a hit reaction.

#pragma once

#include "CoreMinimal.h"
#include "HitReaction.generated.h"

class UAnimMontage;
class UCharacterData;

/** Which hit reaction a hit plays: a light one by the side it came from, or a heavy one (knockback). */
UENUM(BlueprintType)
enum class EHitReaction : uint8
{
	None,
	Front,
	Back,
	Left,
	Right,
	Heavy
};

namespace HitReaction
{
	/** A hit at or above this share of the defender's Max HP is heavy (S-37: 0.25 made nearly every hit heavy). TODO: tune. */
	constexpr float HEAVY_SHARE_OF_MAX_HP = 0.40f;

	/** The side the attacker stands on, against the defender's facing (ground plane); Front when they overlap. */
	WORLD_OF_REFRACTION_API EHitReaction PickSide(const FVector &DefenderForward, const FVector &DefenderLocation, const FVector &AttackerLocation);

	/** None on no damage, a Perfect Guard or a fallen defender; light (by side) on a normal Guard; heavy on a crit or a big hit. */
	WORLD_OF_REFRACTION_API EHitReaction Pick(EHitReaction Side, int32 Damage, int32 MaxHP, bool bCritical, bool bGuarded, bool bPerfectGuard, bool bDefenderDown);

	/** The character's montage for the reaction; a missing side or heavy one falls back to the light Front. */
	WORLD_OF_REFRACTION_API TSoftObjectPtr<UAnimMontage> GetMontage(const UCharacterData *Data, EHitReaction Reaction);

	WORLD_OF_REFRACTION_API const TCHAR *ToString(EHitReaction Reaction);
}
