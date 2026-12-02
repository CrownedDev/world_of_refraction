// D-225, Q-565, D-177, Q-570

#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialPoolLook.h"

class AActor;
class APlayerController;
class UInventoryComponent;
class UPoolSubsystem;
class USkillDataBase;
class UTrialRunSubsystem;
class UWeaponData;
class UWorld;

struct WORLD_OF_REFRACTION_API FTrialDuplicate
{
	FName CharacterKey;
	FGuid NewID;
	FGuid HeldID;

	bool IsSet() const { return !CharacterKey.IsNone() && NewID.IsValid() && HeldID.IsValid(); }
};

namespace TrialDuplicates
{
	WORLD_OF_REFRACTION_API FGuid FindHeldWeapon(const UInventoryComponent &Inventory, const UWeaponData *Weapon, const FGuid &ExceptID);

	WORLD_OF_REFRACTION_API bool MakeView(const UPoolSubsystem &Pool, const FTrialDuplicate &Duplicate, FDuplicateDropView &OutView);

	WORLD_OF_REFRACTION_API FText Resolve(UWorld *World, const FTrialDuplicate &Duplicate, EDuplicateChoice Choice);

	WORLD_OF_REFRACTION_API int32 ConvertKnownSkill(AActor *Receiver, const USkillDataBase *Skill);
	WORLD_OF_REFRACTION_API FText GetConvertedLine(const FTrialDropView &Drop, int32 Essence);

	// OBSOLETE (S-35, D-293.7): nothing queues a duplicate now (every drop goes to the inventory); deleted after Crown's PIE pass.
	WORLD_OF_REFRACTION_API bool OpenNextPrompt(APlayerController *PC);

	WORLD_OF_REFRACTION_API FString GetDuplicatesString(const UTrialRunSubsystem &TrialRun, const UPoolSubsystem *Pool);
}
