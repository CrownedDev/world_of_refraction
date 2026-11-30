// D-145, CL-20, D-175

#pragma once

#include "CoreMinimal.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Crystals/CrystalEffectTable.h"

namespace SkillSlotList
{
	template <typename TSkill>
	TArray<TSkill *> Resolve(const TArray<TSkill *> &BuiltIns, const TArray<TSkill *> &Picks, int32 Count)
	{
		TArray<TSkill *> Slots;
		Slots.Reserve(FMath::Max(0, Count));
		for (int32 Slot = 0; Slot < Count; ++Slot)
		{
			TSkill *Pick = Picks.IsValidIndex(Slot) ? Picks[Slot] : nullptr;
			Slots.Add(Pick ? Pick : (BuiltIns.IsValidIndex(Slot) ? BuiltIns[Slot] : nullptr));
		}
		return Slots;
	}

	template <typename TSkill>
	bool Replace(TArray<TSkill *> &Picks, int32 Slot, TSkill *Skill)
	{
		if (Slot < 0 || !Skill)
		{
			return false;
		}
		if (Picks.Num() <= Slot)
		{
			Picks.SetNumZeroed(Slot + 1);
		}
		Picks[Slot] = Skill;
		return true;
	}

	template <typename TSkill>
	bool Restore(TArray<TSkill *> &Picks, int32 Slot)
	{
		if (!Picks.IsValidIndex(Slot) || !Picks[Slot])
		{
			return false;
		}
		Picks[Slot] = nullptr;
		while (Picks.Num() > 0 && !Picks.Last())
		{
			Picks.Pop();
		}
		return true;
	}

	template <typename TSkill>
	bool IsReplaced(const TArray<TSkill *> &Picks, int32 Slot)
	{
		return Picks.IsValidIndex(Slot) && Picks[Slot] != nullptr;
	}
}
