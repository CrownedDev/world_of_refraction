// D-225
// shortcut: evolutions and apparel are not rolled or worn yet (always-has ones are skipped with a log); add them when a fight can wear an enemy's evolution or apparel without the pool.

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Trial/TrialPool.h"

class UAbilityData;
class UCharacterData;
class UEquipmentDataBase;
class USpellData;
class UTrialData;
struct FEncounterZoneInfo;

struct FRolledKitPiece
{
	TObjectPtr<UEquipmentDataBase> Piece = nullptr;
	EItemTier Tier = EItemTier::F_Tier;
	FCrystalId Crystal;
	bool bAlwaysHas = false;
	TArray<TObjectPtr<UAbilityData>> Abilities;
	TArray<TObjectPtr<USpellData>> Spells;
};

struct FRolledEnemyKit
{
	TArray<FRolledKitPiece> Pieces;
	TArray<TObjectPtr<UAbilityData>> Abilities;
	TArray<TObjectPtr<USpellData>> Spells;
	int32 MostInnate = 0;

	bool HasGear() const { return Pieces.Num() > 0; }
};

struct FEnemyKitRollInput
{
	TArray<UObject *> Pool;
	ESpellElement TrialElement = ESpellElement::Generic;
	FTrialTierRange ZoneRange;
	int32 Seed = 0;
};

namespace EnemyKitRoll
{
	WORLD_OF_REFRACTION_API FString MakeEncounterKey(TArray<FName> EncounterIds);
	WORLD_OF_REFRACTION_API int32 MakeSeed(int32 RunSeed, const FString &EncounterKey, const UCharacterData *Template, int32 Occurrence);

	WORLD_OF_REFRACTION_API FRolledEnemyKit Roll(const UCharacterData &Template, const FEnemyKitRollInput &Input);

	WORLD_OF_REFRACTION_API FEnemyKitRollInput MakeInput(const UTrialData *Trial, const FEncounterZoneInfo &Zone);
	WORLD_OF_REFRACTION_API TArray<FRolledEnemyKit> RollTeam(TConstArrayView<UCharacterData *> Team, FEnemyKitRollInput Input, int32 RunSeed,
															 const FString &EncounterKey);

	WORLD_OF_REFRACTION_API FRuntimeAttachedItem MakeSocket(const FRolledKitPiece &Piece);
	WORLD_OF_REFRACTION_API int32 GetPieceSlots(const FRolledKitPiece &Piece);
	WORLD_OF_REFRACTION_API int32 GetSlotCount(const FRolledEnemyKit &Kit);

	WORLD_OF_REFRACTION_API FString GetRolledKitString(const FRolledEnemyKit &Kit);
}
