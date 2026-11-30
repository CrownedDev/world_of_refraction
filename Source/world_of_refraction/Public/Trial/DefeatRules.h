// D-155, Q-155, D-160, D-159

#pragma once

class APawn;
class APlayerState;

#include "CoreMinimal.h"
#include "Character/EWorldPillar.h"
#include "Combat/Encounter/EEncounterRank.h"

class UCurrencyComponent;
class UTrialRunSubsystem;
class UWorld;

namespace DefeatRules
{
	// OBSOLETE (B-362b, D-160): a wipe takes no pillar points; these and GetPointsLost / PickPillarToLose have no game caller; delete after PIE.
	inline constexpr int32 POINTS_LOST_NORMAL = 1;
	inline constexpr int32 POINTS_LOST_MINI_BOSS = 2;
	inline constexpr int32 POINTS_LOST_MAIN_BOSS = 0;
	// D-237
	inline constexpr int32 WIPE_POINTS_LOST = 2;
	// Q-155
	inline constexpr int32 MAX_WIPES_PER_RUN = 5;
	inline constexpr int32 MAX_MAIN_BOSS_LOSSES_PER_RUN = 3;

	inline bool IsMainBoss(EEncounterRank Rank) { return Rank == EEncounterRank::Boss; }

	inline int32 GetPointsLost(EEncounterRank Rank)
	{
		switch (Rank)
		{
		case EEncounterRank::MiniBoss: return POINTS_LOST_MINI_BOSS;
		case EEncounterRank::Boss:     return POINTS_LOST_MAIN_BOSS;
		case EEncounterRank::Normal:
		case EEncounterRank::Elite:
		default:                       return POINTS_LOST_NORMAL;
		}
	}

	inline bool RunEnds(int32 Wipes, int32 MainBossLosses)
	{
		return Wipes >= MAX_WIPES_PER_RUN || MainBossLosses >= MAX_MAIN_BOSS_LOSSES_PER_RUN;
	}

	// Q-155
	// TODO: B-364 (D-157): over-cap points are taken first once they exist.
	inline bool PickPillarToLose(int32 MindPoints, int32 BodyPoints, int32 SpiritPoints, EWorldPillar &OutPillar)
	{
		if (MindPoints <= 0 && BodyPoints <= 0 && SpiritPoints <= 0)
		{
			return false;
		}
		OutPillar = EWorldPillar::Mind;
		int32 Most = MindPoints;
		if (BodyPoints > Most)
		{
			OutPillar = EWorldPillar::Body;
			Most = BodyPoints;
		}
		if (SpiritPoints > Most)
		{
			OutPillar = EWorldPillar::Spirit;
		}
		return true;
	}
}

namespace WoRDefeat
{
	struct WORLD_OF_REFRACTION_API FWipeResult
	{
		// D-237
		int32 PointsTaken = 0;
		int32 PrismsDropped = 0;
		int32 PrismsLostForGood = 0;
		int32 Wipes = 0;
		int32 MainBossLosses = 0;
		int32 Revived = 0;
		bool bRunEnds = false;
		// D-187
		FText LastBlowBy;
	};

	// D-043, D-160
	WORLD_OF_REFRACTION_API FWipeResult ApplyWipe(UWorld *World, EEncounterRank Rank, const TArray<FName> &MemberKeys,
												  const FText &LastBlowBy = FText::GetEmpty());

	WORLD_OF_REFRACTION_API int32 DropPrisms(UTrialRunSubsystem &Run, UCurrencyComponent *Wallet, int32 &OutLostForGood);

	// OBSOLETE (B-362c, D-160 changed: the pickup is the one path; no game caller; delete after PIE).
	WORLD_OF_REFRACTION_API int32 RecoverPrisms(UTrialRunSubsystem &Run, UCurrencyComponent *Wallet);

	// OBSOLETE (B-362c): RecoverPrisms into the local player's wallet (the battle's victory).
	WORLD_OF_REFRACTION_API int32 RecoverPrisms(UWorld *World);

	WORLD_OF_REFRACTION_API int32 PickUpDrop(UTrialRunSubsystem &Run, UCurrencyComponent *Wallet);

	WORLD_OF_REFRACTION_API int32 PickUpDrop(UWorld *World);

	// D-160
	WORLD_OF_REFRACTION_API int32 PickUpDropFor(UWorld *World, const APawn *Pawn);

	WORLD_OF_REFRACTION_API FString PlayerDropKey(const APlayerState *Player);

	// Q-428
	WORLD_OF_REFRACTION_API int32 LeaverDropShare(int32 Amount, int32 Players, bool bHost);

	// Q-428, PA-37i
	WORLD_OF_REFRACTION_API int32 SplitLeaverDrop(UWorld *World, const APlayerState *Leaver);

	WORLD_OF_REFRACTION_API int32 GetPresentDroppedPrisms(const UWorld *World);

	WORLD_OF_REFRACTION_API FString GetDefeatString(const UWorld *World);
}
