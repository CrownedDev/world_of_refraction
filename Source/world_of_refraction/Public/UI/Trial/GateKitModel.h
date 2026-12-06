// D-288: the Gate's starting kit page (placeholder until the CommonUI screen, D-024).

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Loadout/ClassDefaultLoadoutData.h"

class UGameInstance;
class UPoolSubsystem;
class UWorld;

struct FGateKitMember
{
	FName Key;
	FText Name;
	ECharacterClass Class = ECharacterClass::Generic;
	// S-33: the Innate entry's name ("Innate: Fire"), as UCharacterData::GetElement
	ESpellElement InnateElement = ESpellElement::None;
};

namespace WoRGateKit
{
	/** The party members a starting kit can be set for (run-only joiners have none). */
	WORLD_OF_REFRACTION_API TArray<FGateKitMember> GatherMembers(UWorld *World);

	/** The starter list from the trial run's class table with the Void Market's unlocks added (D-288), or unset when none is set up. */
	WORLD_OF_REFRACTION_API TOptional<FClassStarterList> FindStarterList(const UGameInstance *GameInstance);

	/** S-33f (D-293.1): the Void Market's extra cells for starting gear (0 without the market), for FStartKitPick::ExtraCells. */
	WORLD_OF_REFRACTION_API int32 GetExtraCells(const UGameInstance *GameInstance);

	/** S-76 (D-297.1): the Void Market's extra items per kind (0 without the market), for FStartKitPick::ExtraItems. */
	WORLD_OF_REFRACTION_API int32 GetExtraItems(const UGameInstance *GameInstance);

	/** D-297.1: the item kinds a member can bring: the fight-usable stacks in its own pouch. */
	WORLD_OF_REFRACTION_API TArray<FCrystalId> GetItemChoices(const UGameInstance *GameInstance, FName MemberKey);

	/** S-76 (D-297.1): what a member owns of each kind for its starting items: its pouch, and what home storage has left once the
	 *  other members' picks take theirs, filled in party order as the run start does (UPoolSubsystem::HoldHomeItems).
	 *  PartyPicks: each member's item picks, in party order. ExtraSupply: the Void Market's extra per kind. */
	WORLD_OF_REFRACTION_API TMap<FCrystalId, int32> GetOwnedItems(const UPoolSubsystem &Pool, TConstArrayView<TPair<FName, TArray<FCrystalId>>> PartyPicks,
																 FName MemberKey, int32 ExtraSupply);

	/** S-76: as above for the Gate's party (GatherMembers, their saved kits or default picks), MemberPick standing for MemberKey's (the screen's live pick). */
	WORLD_OF_REFRACTION_API TMap<FCrystalId, int32> GetOwnedItems(UWorld *World, FName MemberKey, const FStartKitPick &MemberPick);

	/** Generic: weapon + its skills; Resonator: its rings; Refractor: its spells. Every class then lists its items and one "+ Add item" row, up to the item slots (Q-S6b, D-297.6). */
	WORLD_OF_REFRACTION_API int32 GetRowCount(ECharacterClass Class, const FStartKitPick &Pick);
	WORLD_OF_REFRACTION_API TArray<FText> GetRowLines(ECharacterClass Class, const FStartKitPick &Pick);

	/** The abilities a weapon of this type can slot. */
	WORLD_OF_REFRACTION_API TArray<UAbilityData *> GetSkillChoices(const FClassStarterList &List, const UWeaponData *Weapon);

	/** The first choices of each row, for a member with no kit set yet. */
	WORLD_OF_REFRACTION_API FStartKitPick MakeDefaultPick(ECharacterClass Class, const FClassStarterList &List);

	/** OBSOLETE (D-297.3): no caller since the free run crystals went. D-289: a Broken Darkness member's extra crystals, StartKitRules::BROKEN_DARKNESS_CRYSTALS of them, taken in turn from the list's absorbable element crystals (empty when it has none). */
	WORLD_OF_REFRACTION_API TArray<FCrystalId> PickBrokenDarknessCrystals(const FClassStarterList &List);

	/** The picks back out of a saved starting kit. */
	WORLD_OF_REFRACTION_API FStartKitPick PickFromKit(const FClassDefaultLoadout &Kit);

	/** Steps one row to the next / previous choice; skills and spells skip what another row already holds. A new weapon keeps only the skills it can slot. */
	WORLD_OF_REFRACTION_API void StepRow(FStartKitPick &Pick, ECharacterClass Class, const FClassStarterList &List, int32 Row, int32 Delta);

	/** S-33 step 3: puts a Generic's weapon in; it keeps only the skills it can slot and fills its free slots, as stepping the weapon row does. */
	WORLD_OF_REFRACTION_API void SetWeapon(FStartKitPick &Pick, const FClassStarterList &List, UWeaponData *Weapon);

	/** Saves the member's starting kit; every run starts on it until it is changed. */
	WORLD_OF_REFRACTION_API void Save(UGameInstance *GameInstance, const FGateKitMember &Member, const FStartKitPick &Pick);

	WORLD_OF_REFRACTION_API FString GetGateKitString(UWorld *World);
}
