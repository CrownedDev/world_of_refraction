// D-117, D-116, D-115, Q-323, Q-316, Q-316b, D-152, D-153

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"

class UInventoryComponent;
class UPoolSubsystem;
class UWorld;

namespace WoRGive
{
	/** The member's own body (a party member id) first, then a look-alike of the same character (S-63); bMemberBodyOnly skips look-alikes. */
	WORLD_OF_REFRACTION_API UInventoryComponent *FindMemberInventory(UWorld *World, FName FromKey, bool bMemberBodyOnly = false);

	// D-116
	WORLD_OF_REFRACTION_API FText TryGiveGear(UWorld *World, FName FromKey, FName ToKey, const FGuid &GearID);

	// D-152
	WORLD_OF_REFRACTION_API FName GetPouchKey(const UWorld *World, FName MemberKey);

	WORLD_OF_REFRACTION_API FText TryGiveCarried(UWorld *World, FName FromKey, FName ToKey, const FCrystalId &Id, int32 Count);

	// Q-321

	WORLD_OF_REFRACTION_API FText TryPutInChest(UWorld *World, FName FromKey, const FGuid &GearID);

	// D-115
	WORLD_OF_REFRACTION_API FText TryTakeFromChest(UWorld *World, FName ToKey, const FGuid &GearID);

	// Q-316, Q-316b, D-111, D-153, D-152
	WORLD_OF_REFRACTION_API FText TryGiveSkill(UWorld *World, FName FromKey, FName ToKey, const UObject *Skill);
	// D-153
	WORLD_OF_REFRACTION_API FText TryRequestSkill(UWorld *World, FName RequesterKey, FName HolderKey, const UObject *Skill);
	// D-154, Q-361b
	WORLD_OF_REFRACTION_API FText TryTeachSkill(UWorld *World, FName TeacherKey, FName LearnerKey, const UObject *Skill);
	WORLD_OF_REFRACTION_API TArray<const UObject *> GetGiveableSkills(const UWorld *World, FName FromKey);

	WORLD_OF_REFRACTION_API FString GetGiveableString(const UWorld *World, FName FromKey);
}
