// Q-312

#pragma once

#include "CoreMinimal.h"

namespace WoRGearFind
{
	template <class TEntry>
	int32 IndexOf(const TArray<TEntry> &Gear, const FGuid &ID)
	{
		return Gear.IndexOfByPredicate([&ID](const TEntry &Entry) { return Entry.PersistentID == ID; });
	}

	template <class TArrayType>
	auto Find(TArrayType &Gear, const FGuid &ID)
	{
		const int32 Index = IndexOf(Gear, ID);
		return Index != INDEX_NONE ? &Gear[Index] : nullptr;
	}
}
