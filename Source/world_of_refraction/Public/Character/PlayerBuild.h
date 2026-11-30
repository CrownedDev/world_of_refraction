// PlayerBuild.h
// B-554 (D-228, one-player stage 3): the player's character data is built, not authored. A copy of the shared player
// asset (UPartySessionSubsystem::PlayerCharacter, DA_Character_Player) takes the picks' name and class and the class
// table's numbers for that class and element (UClassDefaultLoadoutData::FindNumbers): world levels, action speed, the
// innate element and Broken Darkness, the portrait. Every reader of UCharacterData then works unchanged
// (OnePlayerCharacterPlan.md section 2). The copy has a fixed name (BUILT_NAME), so the pool's key for the player stays
// the same across loads; a save stores the picks and the load builds it again.
// B-556 (stage 4): its inventory is made from the picks and the class table (MakeInventory), not an old Lord's.
// Debug: wor.Player.PrintBuilt.

#pragma once

#include "CoreMinimal.h"

class UCharacterData;
class UGameInstance;
class UWorld;
class UInventoryData;
class UClassDefaultLoadoutData;
struct FClassElementNumbers;
struct FGuid;
struct FPartyMember;
struct FPlayerPicks;
enum class ECharacterClass : uint8;
enum class ESpellElement : uint8;

namespace WoRPlayerBuild
{
	WORLD_OF_REFRACTION_API extern const TCHAR *BUILT_NAME;

	WORLD_OF_REFRACTION_API UCharacterData *BuildFrom(const FPlayerPicks &Picks, const UCharacterData *Template,
													  const FClassElementNumbers *Numbers, int32 ActionSpeed,
													  UInventoryData *Inventory, FName ObjectName);

	WORLD_OF_REFRACTION_API UCharacterData *Build(const FPlayerPicks &Picks, const UGameInstance *GameInstance);

	// D-228
	WORLD_OF_REFRACTION_API UInventoryData *MakeInventory(const FPlayerPicks &Picks, const UClassDefaultLoadoutData &Table,
														  const FClassElementNumbers *Numbers);

	// D-238, D-228
	WORLD_OF_REFRACTION_API FName GetBuiltName(const FPlayerPicks &Picks);

	// D-238
	WORLD_OF_REFRACTION_API const FPlayerPicks *FindRecruitPicks(const UCharacterData &Character, const UGameInstance *GameInstance);

	WORLD_OF_REFRACTION_API bool IsBuilt(const UCharacterData *Character);

	// D-229
	WORLD_OF_REFRACTION_API bool IsPlayerCharacter(const UCharacterData *Character);

	// D-229
	WORLD_OF_REFRACTION_API FText MakeCardName(const UCharacterData &Character, bool bPlayerCharacter, bool bViewersOwn,
											   const FString &OwnerTag);

	// D-229
	WORLD_OF_REFRACTION_API FText GetCardName(const UCharacterData *Character, const FGuid &MemberId, const UWorld *World);

	// D-241
	WORLD_OF_REFRACTION_API FText GetSpiritName(ECharacterClass Class, ESpellElement Element, bool bBrokenDarkness);

	// D-241
	WORLD_OF_REFRACTION_API FText MakeIdentityLines(const FText &SpiritName, const FText &BodyName);

	// D-241
	WORLD_OF_REFRACTION_API FText GetLocalBodyName(const UGameInstance *GameInstance);

	// D-229, D-241
	WORLD_OF_REFRACTION_API FText GetDetailLine(const UCharacterData *Character, const FGuid &MemberId, const UWorld *World);

	// D-241
	WORLD_OF_REFRACTION_API FText GetMemberListName(const FPartyMember &Member, TConstArrayView<FPartyMember> Members, const UWorld *World);

	// OBSOLETE (D-229, replaced by GetCardName: each viewer reads You or the tag; no longer called, delete after PIE).
	WORLD_OF_REFRACTION_API bool RetagSameNames(TArrayView<FPartyMember> Members, const FString &HostTag);

	WORLD_OF_REFRACTION_API FString GetBuiltString(const UCharacterData *Character);
}
