// D-164, CL-50

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/LoadoutScreenModel.h"

struct FApparelEntry;

namespace WoRLoadoutApparel
{
	WORLD_OF_REFRACTION_API bool IsApparelRow(const FLoadoutScreenRow &Row);

	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenChoice> BuildApparelChoices(const FCombatLoadout &Loadout, const FLoadoutScreenRow &Row,
																			   const TArray<FApparelEntry> &Owned);

	WORLD_OF_REFRACTION_API bool PutApparel(FCombatLoadout &Loadout, const FLoadoutScreenRow &Row, const FApparelEntry &Piece);

	WORLD_OF_REFRACTION_API bool TakeOffApparel(FCombatLoadout &Loadout, const FLoadoutScreenRow &Row);

	WORLD_OF_REFRACTION_API TArray<FApparelEntry> GetMemberApparel(UWorld *World, const FLoadoutScreenMember &Member);

	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenChoice> BuildApparelChoices(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row);

	WORLD_OF_REFRACTION_API FText ApplyApparelChoice(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row,
													  const FLoadoutScreenChoice &Choice);

	WORLD_OF_REFRACTION_API FText TakeOffRow(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row);

	WORLD_OF_REFRACTION_API FString GetMemberApparelString(UWorld *World, const FLoadoutScreenMember &Member);
}
