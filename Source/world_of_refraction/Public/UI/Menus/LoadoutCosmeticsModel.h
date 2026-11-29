// LoadoutCosmeticsModel.h
// B-626c (Q-626c): the loadout screen's Cosmetics tab, without widgets so the specs read it. One row per infusion look
// key (each element, Water's Ice its own), showing the look the character wears for it; A lists Default and every look
// of that key the party owns, A again picks the lit one (UPoolSubsystem::PickInfusionLook). One look covers the weapon,
// the body and the hand, so a row picks all three.

#pragma once

#include "CoreMinimal.h"

class UInfusionLookData;
class UPoolSubsystem;
class UWorld;

struct FLoadoutCosmeticRow
{
	FName LookKey;
	/** The element's name ("Fire", "Ice"). */
	FText Name;
	/** The look worn for it: its name, or Default. */
	FText Shown;
	/** How many looks of this key the party owns (Default aside). */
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
	/** The look keys in the tab's order: Fire, Water, Wind, Lightning, Ice, Earth, Void, Reality, Light, Darkness. */
	WORLD_OF_REFRACTION_API const TArray<FName> &GetLookKeys();

	/** A look's name in the tab: its DisplayName, else the asset's; null is Default. */
	WORLD_OF_REFRACTION_API FText GetLookName(const UInfusionLookData *Look);

	WORLD_OF_REFRACTION_API TArray<FLoadoutCosmeticRow> BuildRows(const UPoolSubsystem &Pool, FName CharacterKey);

	/** Default first, then each owned look of LookKey; the worn one is bPicked. */
	WORLD_OF_REFRACTION_API TArray<FLoadoutCosmeticChoice> BuildChoices(const UPoolSubsystem &Pool, FName CharacterKey, FName LookKey);

	/** Wears Choice for LookKey; false when the pool refuses it (not owned, another key). */
	WORLD_OF_REFRACTION_API bool PickChoice(UPoolSubsystem &Pool, FName CharacterKey, FName LookKey, const FLoadoutCosmeticChoice &Choice);

	WORLD_OF_REFRACTION_API UPoolSubsystem *FindPool(UWorld *World);

	/** Debug: each row and what it shows. */
	WORLD_OF_REFRACTION_API FString GetCosmeticsString(const UPoolSubsystem &Pool, FName CharacterKey);
}
