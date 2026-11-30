// D-158, D-161

#pragma once

#include "CoreMinimal.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/GuardRules.h"

namespace FlawlessParry
{
	inline bool IsPerfectHit(EDefenseType DefenseType, bool bSuccess, bool bPerfect)
	{
		return bSuccess && GuardRules::IsPerfectGuard(DefenseType, bPerfect);
	}

	struct FTally
	{
		int32 Judged = 0;
		int32 Perfect = 0;
		bool bReported = false;

		bool AddHit(bool bPerfectHit, int32 HitCount)
		{
			++Judged;
			Perfect += bPerfectHit ? 1 : 0;
			const bool bFlawless = !bReported && Judged == FMath::Max(1, HitCount) && Perfect == Judged;
			bReported |= bFlawless;
			return bFlawless;
		}

		// D-161
		bool EndAtInterrupt()
		{
			const bool bFlawless = IsFlawlessSoFar();
			bReported |= bFlawless;
			return bFlawless;
		}

		bool IsFlawlessSoFar() const
		{
			return !bReported && Judged > 0 && Perfect == Judged;
		}
	};

	inline FString GetTallyString(const FTally &Tally, int32 HitCount)
	{
		return FString::Printf(TEXT("%d of %d hit(s) judged, %d perfect"), Tally.Judged, FMath::Max(1, HitCount), Tally.Perfect);
	}
}
