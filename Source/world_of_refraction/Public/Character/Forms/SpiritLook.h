// D-238

#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UCharacterData;
class UCharacterFormData;
class UCharacterFormSubsystem;
class USkeletalMeshComponent;
class UWorld;
enum class EPlayerBaseForm : uint8;
struct FPartyMember;

namespace WoRSpiritLook
{
	WORLD_OF_REFRACTION_API const TCHAR *GetBodyMeshPath(EPlayerBaseForm Body);

	WORLD_OF_REFRACTION_API extern const FName TINT_PARAMETER;

	// D-238
	WORLD_OF_REFRACTION_API extern const TArray<FName> CHEST_LIGHT_PARAMETERS;

	// D-238
	WORLD_OF_REFRACTION_API FLinearColor GetBodyColour(const UCharacterData *Character);

	WORLD_OF_REFRACTION_API bool Dress(USkeletalMeshComponent &Mesh, const UCharacterFormData *Form, EPlayerBaseForm Body,
									   const FLinearColor *Tint);

	WORLD_OF_REFRACTION_API bool DressMember(ACharacter &Pawn, const FPartyMember &Member, const UCharacterFormSubsystem *Forms);

	WORLD_OF_REFRACTION_API void DressMemberBodies(UWorld *World, const FPartyMember &Member);

	WORLD_OF_REFRACTION_API FString GetMemberSpiritString(const FPartyMember &Member);
}
