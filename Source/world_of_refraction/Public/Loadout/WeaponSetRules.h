// D-209, D-210, D-211

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Weapons/EWeaponWieldMode.h"

struct FWeaponInventoryEntry;
struct FWeaponLoadoutEntry;
class UStanceData;
class UAbilityData;
enum class EItemTier : uint8;

namespace WeaponSetRules
{
	// D-209
	enum class EPairRefusal : uint8
	{
		None,
		MissingWeapon,
		SamePiece,
		NotPairable,
		DifferentTypes,
		ShieldInMainHand  // D-223
	};

	// D-209
	WORLD_OF_REFRACTION_API EPairRefusal CheckPair(const FWeaponInventoryEntry &Main, const FWeaponInventoryEntry &OffHand);

	WORLD_OF_REFRACTION_API FText GetPairRefusalText(EPairRefusal Refusal);

	// D-209
	WORLD_OF_REFRACTION_API bool IsValidPair(const FWeaponLoadoutEntry &Set);

	// D-223
	WORLD_OF_REFRACTION_API bool IsShieldPair(const FWeaponLoadoutEntry &Set);

	// D-209
	WORLD_OF_REFRACTION_API bool CanStandAlone(const FWeaponLoadoutEntry &Set);

	// D-211, CL-20
	WORLD_OF_REFRACTION_API int32 GetPairTierSlots(EItemTier MainTier, EItemTier OffHandTier);

	// D-305: a Gate starting set (its weapon's bGateStarter) has at least this many skill places, its gem's on top
	constexpr int32 STARTER_SET_MIN_SKILL_SLOTS = 2;

	// CL-20, D-211; D-305's floor for a Gate starting set
	WORLD_OF_REFRACTION_API int32 GetSetTierSlots(const FWeaponLoadoutEntry &Set);

	// OBSOLETE (B-518, D-224: no skills on gear): always empty; deleted in stage 6.
	WORLD_OF_REFRACTION_API TArray<UAbilityData *> GetSetBuiltIns(const FWeaponLoadoutEntry &Set);

	// D-210
	WORLD_OF_REFRACTION_API EWeaponWieldMode GetSetWieldMode(const FWeaponLoadoutEntry &Set);

	// D-209
	WORLD_OF_REFRACTION_API UStanceData *GetSetStance(const FWeaponLoadoutEntry &Set);
}
