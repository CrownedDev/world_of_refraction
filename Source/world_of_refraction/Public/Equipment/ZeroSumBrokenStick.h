
#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

namespace ZeroSumRoll
{
	inline int32 Distribute(int32 SlotCount, int32 PerSlotCap, int32 Share, FRandomStream &RNG, int32 *OutDeltas)
	{
		for (int32 i = 0; i < SlotCount; ++i)
		{
			OutDeltas[i] = 0;
		}
		if (Share <= 0 || SlotCount <= 0)
		{
			return 0;
		}

		const int32 MaxNeg = Share / 2;
		const int32 NegPool = (MaxNeg > 0) ? RNG.RandRange(0, MaxNeg) : 0;
		int32 RemainingPos = Share + NegPool;
		int32 RemainingNeg = NegPool;

		auto PickSlot = [&](int32 SignWanted) -> int32
		{
			for (int32 Retry = 0; Retry < 20; ++Retry)
			{
				const int32 Cand = RNG.RandRange(0, SlotCount - 1);
				const bool bFits = (SignWanted > 0)
					? (OutDeltas[Cand] < PerSlotCap)
					: (OutDeltas[Cand] > -PerSlotCap);
				if (bFits)
				{
					return Cand;
				}
			}
			for (int32 i = 0; i < SlotCount; ++i)
			{
				const bool bFits = (SignWanted > 0)
					? (OutDeltas[i] < PerSlotCap)
					: (OutDeltas[i] > -PerSlotCap);
				if (bFits)
				{
					return i;
				}
			}
			return -1;
		};

		while (RemainingPos > 0)
		{
			const int32 Slot = PickSlot(+1);
			if (Slot < 0) { break; }
			OutDeltas[Slot] += 1;
			--RemainingPos;
		}
		while (RemainingNeg > 0)
		{
			const int32 Slot = PickSlot(-1);
			if (Slot < 0) { break; }
			OutDeltas[Slot] -= 1;
			--RemainingNeg;
		}

		int32 Net = 0;
		for (int32 i = 0; i < SlotCount; ++i)
		{
			Net += OutDeltas[i];
		}
		return Net;
	}
}
