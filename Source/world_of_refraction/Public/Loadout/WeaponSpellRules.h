// D-027, Q-098

#pragma once

#include "CoreMinimal.h"

namespace WeaponSpellRules
{
	// D-027
	WORLD_OF_REFRACTION_API bool WeaponsGiveSpells();

	struct WORLD_OF_REFRACTION_API FScopedWeaponSpells
	{
		explicit FScopedWeaponSpells(bool bWeaponsGiveSpells);
		~FScopedWeaponSpells();
		FScopedWeaponSpells(const FScopedWeaponSpells &) = delete;
		FScopedWeaponSpells &operator=(const FScopedWeaponSpells &) = delete;

	private:
		int32 Previous = 0;
	};
}
