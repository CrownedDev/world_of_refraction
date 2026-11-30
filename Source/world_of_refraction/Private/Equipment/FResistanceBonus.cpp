
#include "Equipment/FResistanceBonus.h"
#include "Combat/CombatConstants.h"
#include "Combat/Resistance/ResistanceColumns.h"
#include "Equipment/ZeroSumBrokenStick.h"
#include "Math/RandomStream.h"

namespace
{
	// D-148, Q-064c
	constexpr int32 RESISTANCE_SLOT_COUNT = ResistanceColumns::ROLLED_COLUMN_COUNT;

	void WipeResistance(FResistanceBonus &B)
	{
		for (int32 Slot = 0; Slot < RESISTANCE_SLOT_COUNT; ++Slot)
		{
			ResistanceColumns::Set(B, ResistanceColumns::Types()[Slot], 0.0f);
		}
	}

	void ApplyResistanceDelta(FResistanceBonus &B, int32 Slot, int32 Delta)
	{
		if (Delta == 0)
		{
			return;
		}
		const float Lo = CombatConstants::RESISTANCE_BONUS_MIN;
		const float Hi = CombatConstants::RESISTANCE_BONUS_MAX;
		if (!ResistanceColumns::Types().IsValidIndex(Slot))
		{
			return;
		}
		const EWoRDamageType Type = ResistanceColumns::Types()[Slot];
		ResistanceColumns::Set(B, Type, FMath::Clamp(ResistanceColumns::Get(B, Type) + static_cast<float>(Delta), Lo, Hi));
	}
}

int32 FResistanceBonus::GetResistanceBudget(EItemTier Tier)
{
	switch (Tier)
	{
	case EItemTier::F_Tier: return CombatConstants::RESISTANCE_BUDGET_F;
	case EItemTier::E_Tier: return CombatConstants::RESISTANCE_BUDGET_E;
	case EItemTier::D_Tier: return CombatConstants::RESISTANCE_BUDGET_D;
	case EItemTier::C_Tier: return CombatConstants::RESISTANCE_BUDGET_C;
	case EItemTier::B_Tier: return CombatConstants::RESISTANCE_BUDGET_B;
	case EItemTier::A_Tier: return CombatConstants::RESISTANCE_BUDGET_A;
	case EItemTier::S_Tier: return CombatConstants::RESISTANCE_BUDGET_S;
	default:                return 0;
	}
}

int32 FResistanceBonus::RerollResistance(EItemTier Tier)
{
	return RerollResistance(GetResistanceBudget(Tier));
}

int32 FResistanceBonus::RerollResistance(int32 Budget)
{
	if (Budget <= 0)
	{
		return 0;
	}

	WipeResistance(*this);
	ensureMsgf(ResistanceColumns::Types().Last() == EWoRDamageType::Ice &&
				   ResistanceColumns::Types().Find(EWoRDamageType::Ice) == RESISTANCE_SLOT_COUNT,
			   TEXT("RESISTANCE_SLOT_COUNT is out of step with ResistanceColumns::Types(): a new column isn't rolled"));

	FRandomStream RNG(FMath::Rand());
	int32 Deltas[RESISTANCE_SLOT_COUNT] = {0};
	ZeroSumRoll::Distribute(RESISTANCE_SLOT_COUNT, CombatConstants::RESISTANCE_CATEGORY_CAP, Budget, RNG, Deltas);

	for (int32 i = 0; i < RESISTANCE_SLOT_COUNT; ++i)
	{
		ApplyResistanceDelta(*this, i, Deltas[i]);
	}

	return Budget;
}

void FResistanceBonus::Accumulate(const FResistanceBonus &Other)
{
	ResistanceColumns::Add(*this, Other);
	PhysicalDamage += Other.PhysicalDamage;
	SpellDamage += Other.SpellDamage;
}
