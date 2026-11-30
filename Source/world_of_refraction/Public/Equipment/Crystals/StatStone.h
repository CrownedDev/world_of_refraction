// D-142

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/StoneRowTable.h"

namespace StatStone
{
	inline bool IsRetiredKind(ECrystalType Type)
	{
		const FStoneRow *Row = StoneRowTable::Find(Type);
		return Row && Row->Stat != ESubStat::None && Type != ECrystalType::DamageStone;
	}

	inline FCrystalId Make(ESubStat Stat, EItemTier Tier)
	{
		return FCrystalId(ECrystalType::StatStone, Tier, Stat);
	}

	inline FCrystalId Normalize(const FCrystalId &Id)
	{
		if (CrystalTypeHelpers::IsPotionType(Id.Type))
		{
			return FCrystalId(Id.Type, EItemTier::F_Tier);
		}
		if (IsRetiredKind(Id.Type))
		{
			return Make(StoneRowTable::Find(Id.Type)->Stat, Id.Tier);
		}
		if (Id.Type != ECrystalType::StatStone && Id.StoneStat != ESubStat::None)
		{
			return FCrystalId(Id.Type, Id.Tier);
		}
		return Id;
	}

	inline ECrystalType RowType(const FCrystalId &Id)
	{
		if (Id.Type != ECrystalType::StatStone)
		{
			return Id.Type;
		}
		for (const FStoneRow &Row : StoneRowTable::ROWS)
		{
			if (Row.Stat == Id.StoneStat && Row.Stat != ESubStat::None)
			{
				return Row.Type;
			}
		}
		return ECrystalType::StatStone;
	}

	inline FCrystalId AsRowId(const FCrystalId &Id)
	{
		return Id.Type == ECrystalType::StatStone ? FCrystalId(RowType(Id), Id.Tier) : Id;
	}
}
