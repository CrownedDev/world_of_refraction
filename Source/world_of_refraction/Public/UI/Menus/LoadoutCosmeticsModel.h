// LoadoutCosmeticsModel.h
// B-626c (Q-626c), B-638 (D-279): the loadout screen's Cosmetics tab, without widgets so the specs read it. The
// ‹ Weapon  Adapter  Evolution › selector picks the place (the weapon crystal's look on the weapon, the adapter's on
// the hand, Innate's and Evolution's on the body); each place lists one row per look key (an element, Water's Ice its
// own) its source can give the character now, showing the look worn there. A lists Default and the owned looks for
// that place, A again wears the lit one (UPoolSubsystem::PickInfusionLook).

#pragma once

#include "CoreMinimal.h"
#include "Infusion/InfusionLook.h"

class UInfusionLookData;
class UPoolSubsystem;
class UWorld;
struct FLoadoutScreenMember;

struct FLoadoutCosmeticRow
{
	FName LookKey;
	/** The element's name ("Fire", "Ice"). */
	FText Name;
	/** The look worn for it in the place: its name, or Default. */
	FText Shown;
	/** How many looks of this key the party owns for the place (Default aside). */
	int32 OwnedCount = 0;
};

struct FLoadoutCosmeticChoice
{
	/** Null: the default look. A path, not a pointer: the list may outlive a garbage collection. */
	FSoftObjectPath Look;
	FText Name;
	/** The one the character wears now. */
	bool bPicked = false;
};

namespace WoRLoadoutCosmetics
{
	/** The selector's places, in order: Weapon, Ring (the adapter, on the hand), Aura (Evolution and Innate). */
	WORLD_OF_REFRACTION_API const TArray<EInfusionLookKind> &GetPlaces();

	/** The selector's word: Weapon, Adapter, Evolution. */
	WORLD_OF_REFRACTION_API FText GetPlaceName(EInfusionLookKind Place);

	/** Every look key in the tab's order: Fire, Water, Wind, Lightning, Ice, Earth, Void, Reality, Light, Darkness. */
	WORLD_OF_REFRACTION_API const TArray<FName> &GetLookKeys();

	/** The look keys Elements give, in GetLookKeys' order: Water gives Ice too; None and Generic give none. */
	WORLD_OF_REFRACTION_API TArray<FName> GetKeysForElements(const TArray<ESpellElement> &Elements);

	/** The elements Member's gear gives Place now (the executor's source resolver): the weapon in hand's crystal; the
	 *  adapter in use's crystal when it is a ring (other forms get a place later, D-279); Innate and the evolution. */
	WORLD_OF_REFRACTION_API TArray<ESpellElement> GetSourceElements(UWorld *World, const FLoadoutScreenMember &Member, EInfusionLookKind Place);

	/** A look's name in the tab: its DisplayName, else the asset's; null is Default. */
	WORLD_OF_REFRACTION_API FText GetLookName(const UInfusionLookData *Look);

	WORLD_OF_REFRACTION_API TArray<FLoadoutCosmeticRow> BuildRows(const UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, const TArray<FName> &LookKeys);

	/** Default first, then each owned look of LookKey for Place; the worn one is bPicked. */
	WORLD_OF_REFRACTION_API TArray<FLoadoutCosmeticChoice> BuildChoices(const UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, FName LookKey);

	/** Wears Choice in Place for LookKey; false when the pool refuses it (not owned, another key or place). */
	WORLD_OF_REFRACTION_API bool PickChoice(UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, FName LookKey, const FLoadoutCosmeticChoice &Choice);

	WORLD_OF_REFRACTION_API UPoolSubsystem *FindPool(UWorld *World);

	/** Debug: each place's rows and what they show. */
	WORLD_OF_REFRACTION_API FString GetCosmeticsString(UWorld *World, const FLoadoutScreenMember &Member);
}
