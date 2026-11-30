// D-083

#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"

namespace SourceBreakRules
{
	constexpr EItemTier BROKEN_RING_SPELL_TIER = EItemTier::F_Tier;

	inline bool IsRingSpellUsableWhenBroken(EItemTier SpellTier)
	{
		return SpellTier == BROKEN_RING_SPELL_TIER;
	}

	inline FText BrokenWeaponCrystalReason()
	{
		return NSLOCTEXT("SourceBreak", "BrokenWeaponCrystal", "Crystal broken.");
	}

	inline FText BrokenEvolutionReason()
	{
		return NSLOCTEXT("SourceBreak", "BrokenEvolution", "Evolution broken.");
	}

	inline FText BrokenRingCrystalReason()
	{
		return NSLOCTEXT("SourceBreak", "BrokenAdapterCrystal", "Adapter broken: F-tier spells only.");
	}
}
