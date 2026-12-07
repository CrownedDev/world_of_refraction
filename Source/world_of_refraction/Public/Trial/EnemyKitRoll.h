// D-225
// shortcut: evolutions and apparel are not rolled or worn yet (always-has ones are skipped with a log); add them when a fight can wear an enemy's evolution or apparel without the pool.

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Trial/TrialPool.h"

enum class ECharacterClass : uint8;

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
	/** S-116: the skill slots the roll filled against: a pair's set counts once (D-211), a piece its class doesn't wear none. */
	int32 SlotCount = 0;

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
	/** S-111b: the piece index of the off hand when the kit is held as a pair (exactly two weapons that pair, on a Generic: the first
	 *  is the main hand, D-209), else INDEX_NONE. The roll and ApplyRolledKit both ask this, so they agree. */
	WORLD_OF_REFRACTION_API int32 FindPairedOffHand(const FRolledEnemyKit &Kit, ECharacterClass Class);

	WORLD_OF_REFRACTION_API FString GetRolledKitString(const FRolledEnemyKit &Kit);
}
