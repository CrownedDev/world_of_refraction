// D-228

#pragma once

#include "CoreMinimal.h"
#include "Character/PlayerPicks.h"

class APlayerController;
class UCharacterData;
class UGameInstance;
class UClassDefaultLoadoutData;

using FNewGamePick = FPlayerPicks;

struct FNewGameRefractorChoice
{
	ESpellElement Element = ESpellElement::Darkness;
	bool bBrokenDarkness = false;
};

namespace WoRNewGame
{
	// D-228
	constexpr int32 MULTI_PICK_COUNT = 2;
	// D-228
	constexpr int32 STARTING_CRYSTALS_PER_TYPE = 3;
	constexpr int32 MAX_NAME_LENGTH = 16;

	WORLD_OF_REFRACTION_API const TArray<ECharacterClass> &GetClasses();
	WORLD_OF_REFRACTION_API const TArray<ESpellElement> &GetElements();
	WORLD_OF_REFRACTION_API const TArray<FNewGameRefractorChoice> &GetRefractorChoices();
	WORLD_OF_REFRACTION_API TArray<EWeaponType> GetWeaponChoicesFor(const UClassDefaultLoadoutData *Table);
	WORLD_OF_REFRACTION_API TArray<EWeaponType> GetWeaponChoices();
	WORLD_OF_REFRACTION_API const TArray<ECrystalType> &GetCrystalChoices();
	// D-229
	WORLD_OF_REFRACTION_API int32 GetClassChoiceCount();

	WORLD_OF_REFRACTION_API int32 GetPickChoiceCount(ECharacterClass Class);
	WORLD_OF_REFRACTION_API FText GetPickChoiceName(ECharacterClass Class, int32 Index);
	WORLD_OF_REFRACTION_API bool GetPickChoiceElement(ECharacterClass Class, int32 Index, ESpellElement &OutElement);
	WORLD_OF_REFRACTION_API int32 GetPickCount(ECharacterClass Class);
	WORLD_OF_REFRACTION_API bool IsPicked(const FNewGamePick &Pick, int32 Index);
	WORLD_OF_REFRACTION_API void TogglePick(FNewGamePick &Pick, int32 Index);
	WORLD_OF_REFRACTION_API FText GetPicksLabel(ECharacterClass Class);
	WORLD_OF_REFRACTION_API FText GetPicksLine(const FNewGamePick &Pick);
	// D-095
	WORLD_OF_REFRACTION_API FText GetRefractorChoiceName(const FNewGameRefractorChoice &Choice);

	WORLD_OF_REFRACTION_API FText GetClassKind(ECharacterClass Class);
	WORLD_OF_REFRACTION_API FText GetClassLine(ECharacterClass Class);
	WORLD_OF_REFRACTION_API FText GetPanelTitle(const FNewGamePick &Pick);
	// D-228
	WORLD_OF_REFRACTION_API FText GetCharacterName(const FPlayerPicks &Picks);
	WORLD_OF_REFRACTION_API FText GetAbout(const FNewGamePick &Pick);
	// SB-19, SB-28
	WORLD_OF_REFRACTION_API FText GetElementLine(ESpellElement Element);
	WORLD_OF_REFRACTION_API FText GetPanelFootnote(const FNewGamePick &Pick);
	WORLD_OF_REFRACTION_API FText GetBeginLabel(const FNewGamePick &Pick);
	WORLD_OF_REFRACTION_API FText GetBeginRefusal(const FNewGamePick &Pick);

	WORLD_OF_REFRACTION_API UCharacterData *FindStartCharacter(const TArray<TSoftObjectPtr<UCharacterData>> &Choices,
															  const FNewGamePick &Pick);

	WORLD_OF_REFRACTION_API FText Begin(APlayerController *PC, const FNewGamePick &Pick);
}
