// D-181, D-177, D-195, Q-461, Q-323, D-250
// OBSOLETE, until Crown's PIE pass.

#pragma once

#include "CoreMinimal.h"
#include "Inventory/InventoryVerbs.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/WoRIcon.h"

struct FApparelEntry;
class UInventoryComponent;

enum class EInventoryScreenTab : uint8
{
	Gear,
	Pouch,
	// OBSOLETE (B-575c, D-250): not in GetTabs; deleted after Crown's PIE pass.
	Chest,
	Loadout
};

enum class EInventoryScreenKind : uint8
{
	Weapon,
	Adapter,
	Stack,
	Evolution,
	Apparel
};

enum class EInventoryScreenFilter : uint8
{
	All,
	Weapons,
	Adapters,
	Crystals,
	Evolutions,
	Apparel
};

enum class EInventoryScreenSort : uint8
{
	Kind,
	Tier,
	Name
};

struct FInventoryScreenTile
{
	WoRInventoryVerbs::FInventoryRow Row;
	EInventoryScreenKind Kind = EInventoryScreenKind::Weapon;
	EItemTier TierValue = EItemTier::F_Tier;
	FText Name;
	FText Tier;
	FText KindLine;
	FText Mark;
	ESpellElement Element = ESpellElement::None;
	bool bWorn = false;
	// D-250
	bool bFightItem = false;

	bool IsStack() const { return Kind == EInventoryScreenKind::Stack; }
	// Q-655
	FGuid SetOffHandID;
	bool IsSet() const { return SetOffHandID.IsValid(); }
	TArray<FLoadoutScreenDetail> Details;
	FText Note;
	FWoRIcon Icon;
	bool bTierBadge = false;
	FWoRIcon EffectIcon;
};

struct FInventoryScreenPage
{
	TArray<FInventoryScreenTile> Tiles;
	FText Heading;
	int32 Slots = 0;
	int32 LockedSlots = 0;
	FText EmptyNote;
};

struct FInventoryScreenVerb
{
	EInventoryVerb Verb = EInventoryVerb::Give;
	FText Name;
	FText Refusal;
};

struct FInventoryScreenReceiver
{
	FName Key;
	FText Name;
	FText Note;
	FText Refusal;
};

namespace WoRInventoryScreen
{
	WORLD_OF_REFRACTION_API const TArray<EInventoryScreenTab> &GetTabs();
	WORLD_OF_REFRACTION_API FText GetTabName(EInventoryScreenTab Tab);

	WORLD_OF_REFRACTION_API TArray<EInventoryScreenFilter> GetFilters(EInventoryScreenTab Tab);
	WORLD_OF_REFRACTION_API FText GetFilterName(EInventoryScreenFilter Filter);
	WORLD_OF_REFRACTION_API FText GetSortName(EInventoryScreenSort Sort);
	WORLD_OF_REFRACTION_API EInventoryScreenSort GetNextSort(EInventoryScreenSort Sort);

	WORLD_OF_REFRACTION_API FInventoryScreenPage BuildPage(UWorld *World, FName Member, EInventoryScreenTab Tab,
														   EInventoryScreenFilter Filter = EInventoryScreenFilter::All,
														   EInventoryScreenSort Sort = EInventoryScreenSort::Kind);

	WORLD_OF_REFRACTION_API FInventoryScreenTile BuildStackTile(const WoRInventoryVerbs::FInventoryRow &Row);

	/** S-33i-b: an owned apparel piece's tile (name, kind line, its HP and Defence, its bonus line), for the vendor's Upgrade page too. */
	WORLD_OF_REFRACTION_API FInventoryScreenTile BuildApparelTile(const FApparelEntry &Entry, const UInventoryComponent &Inventory);

	// Q-323
	// OBSOLETE chest code goes).
	WORLD_OF_REFRACTION_API TArray<FInventoryScreenVerb> BuildVerbs(UWorld *World, FName Member, EInventoryScreenTab Tab, const FInventoryScreenTile &Tile);

	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenDetail> BuildFacts(UWorld *World, FName Member, const FInventoryScreenTile &Tile);

	// D-250
	WORLD_OF_REFRACTION_API FText GetFightPickRefusal(UWorld *World, FName Member, const FInventoryScreenTile &Tile);
	WORLD_OF_REFRACTION_API bool ToggleFightPick(UWorld *World, FName Member, const FInventoryScreenTile &Tile);

	WORLD_OF_REFRACTION_API TArray<FInventoryScreenReceiver> BuildReceivers(UWorld *World, FName Member, const FInventoryScreenTile &Tile);

	WORLD_OF_REFRACTION_API int32 GetMoveCount(const UWorld *World, EInventoryVerb Verb, FName Member, FName Receiver, const FInventoryScreenTile &Tile,
											   bool bWholeStack);

	WORLD_OF_REFRACTION_API FString GetInventoryScreenString(UWorld *World);
}
