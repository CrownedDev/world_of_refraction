#include "Combat/Mechanics/HitReaction.h"
#include "Character/CharacterData.h"
#include "Animation/AnimMontage.h"

namespace
{
	/** cos 45°: within 45° of the facing is the front (or the back). */
	constexpr float HIT_REACT_FRONT_CONE_COS = 0.7071f;
}

EHitReaction HitReaction::PickSide(const FVector &DefenderForward, const FVector &DefenderLocation, const FVector &AttackerLocation)
{
	const FVector Forward = DefenderForward.GetSafeNormal2D();
	const FVector ToAttacker = (AttackerLocation - DefenderLocation).GetSafeNormal2D();
	if (Forward.IsNearlyZero() || ToAttacker.IsNearlyZero())
	{
		return EHitReaction::Front;
	}
	const float Ahead = FVector::DotProduct(Forward, ToAttacker);
	if (Ahead >= HIT_REACT_FRONT_CONE_COS)
	{
		return EHitReaction::Front;
	}
	if (Ahead <= -HIT_REACT_FRONT_CONE_COS)
	{
		return EHitReaction::Back;
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	return FVector::DotProduct(Right, ToAttacker) > 0.0f ? EHitReaction::Right : EHitReaction::Left;
}

EHitReaction HitReaction::Pick(EHitReaction Side, int32 Damage, int32 MaxHP, bool bCritical, bool bGuarded, bool bPerfectGuard, bool bDefenderDown)
{
	if (Damage <= 0 || bPerfectGuard || bDefenderDown)
	{
		return EHitReaction::None;
	}
	if (bGuarded)
	{
		return Side;
	}
	const bool bBig = MaxHP > 0 && Damage >= MaxHP * HEAVY_SHARE_OF_MAX_HP;
	return bCritical || bBig ? EHitReaction::Heavy : Side;
}

TSoftObjectPtr<UAnimMontage> HitReaction::GetMontage(const UCharacterData *Data, EHitReaction Reaction)
{
	if (!Data)
	{
		return nullptr;
	}
	const TSoftObjectPtr<UAnimMontage> *Picked = nullptr;
	switch (Reaction)
	{
	case EHitReaction::Back:  Picked = &Data->HitLightBackMontage; break;
	case EHitReaction::Left:  Picked = &Data->HitLightLeftMontage; break;
	case EHitReaction::Right: Picked = &Data->HitLightRightMontage; break;
	case EHitReaction::Heavy: Picked = &Data->HitHeavyMontage; break;
	case EHitReaction::Front: Picked = &Data->HitLightFrontMontage; break;
	case EHitReaction::None:  return nullptr;
	}
	return Picked && !Picked->IsNull() ? *Picked : Data->HitLightFrontMontage;
}

const TCHAR *HitReaction::ToString(EHitReaction Reaction)
{
	switch (Reaction)
	{
	case EHitReaction::Front: return TEXT("Front");
	case EHitReaction::Back:  return TEXT("Back");
	case EHitReaction::Left:  return TEXT("Left");
	case EHitReaction::Right: return TEXT("Right");
	case EHitReaction::Heavy: return TEXT("Heavy");
	case EHitReaction::None:  break;
	}
	return TEXT("None");
}
