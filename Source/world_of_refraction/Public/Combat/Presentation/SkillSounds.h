// TODO: send them to co-op clients like FCosmeticVFX (B-231c).

#pragma once

#include "CoreMinimal.h"

class UObject;
class USceneComponent;
class USkillDataBase;
struct FSkillSFXEntry;
enum class EImpactOutcome : uint8;

namespace SkillSounds
{
	WORLD_OF_REFRACTION_API TArray<const FSkillSFXEntry *> ChooseImpactSounds(EImpactOutcome Outcome, const USkillDataBase *Skill);

	WORLD_OF_REFRACTION_API bool PlayAtLocation(const UObject *WorldContext, const FSkillSFXEntry &Entry, const FVector &Location);

	WORLD_OF_REFRACTION_API bool PlayAttached(const FSkillSFXEntry &Entry, USceneComponent *Parent, FName Socket);

	WORLD_OF_REFRACTION_API FString GetSoundsString(const USkillDataBase *Skill);
}
