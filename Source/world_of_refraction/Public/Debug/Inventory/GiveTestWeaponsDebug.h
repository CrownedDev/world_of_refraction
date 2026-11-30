// D-242

#pragma once

#include "CoreMinimal.h"

class UInventoryComponent;
class UWeaponData;
class UWorld;

namespace WoRGiveTestWeapons
{
	struct FTestWeapon
	{
		const TCHAR *Path;
		int32 Count;
	};

	inline const FTestWeapon TEST_WEAPONS[] = {
		{TEXT("/Game/Data/Pool/Generic/Weapons/Sword/DA_Weapon_SimpleSword.DA_Weapon_SimpleSword"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Sword/DA_Weapon_ShortSword.DA_Weapon_ShortSword"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Greatsword/DA_Weapon_Claymore.DA_Weapon_Claymore"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Greatsword/DA_Weapon_Longsword.DA_Weapon_Longsword"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Axe/DA_Weapon_KnightAxe.DA_Weapon_KnightAxe"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Axe/DA_Weapon_WarAxe.DA_Weapon_WarAxe"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Shield/DA_Weapon_PlainShield.DA_Weapon_PlainShield"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Shield/DA_Weapon_GuardShield.DA_Weapon_GuardShield"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Bow/DA_Weapon_FalconerBow.DA_Weapon_FalconerBow"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Bow/DA_Weapon_MechanicalBow.DA_Weapon_MechanicalBow"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Gun/DA_Weapon_HunterGun.DA_Weapon_HunterGun"), 1},
		{TEXT("/Game/Data/Pool/Generic/Weapons/Gun/DA_Weapon_HunterGun2.DA_Weapon_HunterGun2"), 1},
	};

	WORLD_OF_REFRACTION_API int32 GiveWeapons(UInventoryComponent &Inventory, const TArray<UWeaponData *> &Weapons, int32 Count, TArray<FString> &OutLines);

	WORLD_OF_REFRACTION_API FString GiveTestWeapons(UWorld *World);
}
