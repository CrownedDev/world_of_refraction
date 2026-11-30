// InventoryScreenModel.h
// B-441 (D-181, D-177, D-195, UIScreens #4, mockups screen_mockups/menus/inventory/): what the inventory screen
// shows, with no widget in it, so the specs read it headless. UInventoryScreenWidget draws it.
//
// Three tabs over one member: Gear (its weapons and adapters), Pouch (its carried stacks and its slots) and Chest
// (the shared home chest: stored gear and stacks). One verb menu on a tile: Give and Store, and Take only on the
// Chest tab (D-195). A verb that can't run is listed with the reason (WoRInventoryVerbs::GetRefusal), never hidden.
// The rules and the moves are WoRInventoryVerbs' (Inventory/InventoryVerbs.h).
// B-461 (Q-461): the Gear tab also lists the member's evolutions and apparel (no verbs run on them yet, Q-323); a
// filter row over the Gear and Chest tabs (only the kinds the tab can hold); a sort (as found, by tier, by name).
// B-575c (D-250): the chest is off (Crown: "the chest since theres no limit to our items"). GetTabs is Gear and Pouch;
// the verb menu is Give only (WoRInventoryVerbs::GetShownVerbs). The Chest tab code stays, hidden and OBSOLETE, until
// Crown's PIE pass.
// Debug: wor.UI.PrintInventory logs GetInventoryScreenString (every party member's tabs).

#pragma once

#include "CoreMinimal.h"
#include "Inventory/InventoryVerbs.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/WoRIcon.h"

enum class EInventoryScreenTab : uint8
{
	Gear,
	Pouch,
	/** OBSOLETE (B-575c, D-250): not in GetTabs; deleted after Crown's PIE pass. */
	Chest,
	/** B-543: not a list: A (or a click on the tab) opens the Equipment screen for the same character. */
	Loadout
};

/** What a tile is: the filter row and the verbs read it. */
enum class EInventoryScreenKind : uint8
{
	Weapon,
	Adapter,
	/** A crystal or stone stack. */
	Stack,
	Evolution,
	Apparel
};

enum class EInventoryScreenFilter : uint8
{
	All,
	Weapons,
	Adapters,
	/** Crystal and stone stacks. */
	Crystals,
	Evolutions,
	Apparel
};

enum class EInventoryScreenSort : uint8
{
	/** As the tab lists them: by kind, in the order found. */
	Kind,
	/** Highest tier first. */
	Tier,
	Name
};

/** One tile of the grid: what the verbs act on (Row; empty for an evolution or apparel) and how it reads. */
struct FInventoryScreenTile
{
	WoRInventoryVerbs::FInventoryRow Row;
	EInventoryScreenKind Kind = EInventoryScreenKind::Weapon;
	EItemTier TierValue = EItemTier::F_Tier;
	FText Name;
	FText Tier;
	/** "Weapon · Sword", "Crystal · Fire", "Stone". */
	FText KindLine;
	/** The letter on the tile until there are icons: W, A, C, S, Ev, Ap. */
	FText Mark;
	ESpellElement Element = ESpellElement::None;
	/** Gear or apparel a loadout of this member wears, or an evolution in use (the tile's "E"). */
	bool bWorn = false;
	/** B-598c piece 4 (D-250): a Pouch stack picked as a fight item (the tile's F badge). */
	bool bFightItem = false;

	bool IsStack() const { return Kind == EInventoryScreenKind::Stack; }
	/** B-655 (Q-655): a set kept in the inventory is one tile, its main hand's (Row); this is its off hand. */
	FGuid SetOffHandID;
	bool IsSet() const { return SetOffHandID.IsValid(); }
	TArray<FLoadoutScreenDetail> Details;
	/** What the thing does, or a rule worth saying; may be empty. */
	FText Note;
	/** B-487: the tile's icon in place of its letter (a weapon's type, a crystal's or evolution's element diamond, a
	 *  stone), whether its tier shows as a badge (crystals, stones, evolutions), and the icon beside Note when Note is
	 *  an item's effect. The widget asks the icon table; with no icon the letter and the words stay. */
	FWoRIcon Icon;
	bool bTierBadge = false;
	FWoRIcon EffectIcon;
};

struct FInventoryScreenPage
{
	TArray<FInventoryScreenTile> Tiles;
	/** "Pouch  7 of 10 slots", "Home chest"; empty on the Gear tab. */
	FText Heading;
	/** Pouch tab: the slots the pouch has, and the ones the Jeweler still sells (drawn locked). */
	int32 Slots = 0;
	int32 LockedSlots = 0;
	/** Why the tab is empty; empty when it has tiles. */
	FText EmptyNote;
};

/** One line of the verb menu: greyed, with Refusal under it, when it can't run. */
struct FInventoryScreenVerb
{
	EInventoryVerb Verb = EInventoryVerb::Give;
	FText Name;
	FText Refusal;
};

/** One line of "Give to": a party member, how much room it has, and why it can't receive (empty when it can). */
struct FInventoryScreenReceiver
{
	FName Key;
	FText Name;
	/** "4 slots free", "full"; empty for gear. */
	FText Note;
	FText Refusal;
};

namespace WoRInventoryScreen
{
	WORLD_OF_REFRACTION_API const TArray<EInventoryScreenTab> &GetTabs();
	WORLD_OF_REFRACTION_API FText GetTabName(EInventoryScreenTab Tab);

	/** The filter row of a tab: All and the kinds the tab can hold. Empty for the Pouch (stacks only). */
	WORLD_OF_REFRACTION_API TArray<EInventoryScreenFilter> GetFilters(EInventoryScreenTab Tab);
	WORLD_OF_REFRACTION_API FText GetFilterName(EInventoryScreenFilter Filter);
	WORLD_OF_REFRACTION_API FText GetSortName(EInventoryScreenSort Sort);
	/** The sort Y steps to; wraps. */
	WORLD_OF_REFRACTION_API EInventoryScreenSort GetNextSort(EInventoryScreenSort Sort);

	/** The tab's tiles that pass Filter, in Sort's order. */
	WORLD_OF_REFRACTION_API FInventoryScreenPage BuildPage(UWorld *World, FName Member, EInventoryScreenTab Tab,
														   EInventoryScreenFilter Filter = EInventoryScreenFilter::All,
														   EInventoryScreenSort Sort = EInventoryScreenSort::Kind);

	/** A crystal or stone stack's tile (Row.Item, Row.Count), as the Pouch tab words it; a vendor's stock reads the same (B-456b). */
	WORLD_OF_REFRACTION_API FInventoryScreenTile BuildStackTile(const WoRInventoryVerbs::FInventoryRow &Row);

	/** Give only (B-575c: no Store / Take, the chest is off; Tab is unused until the OBSOLETE chest code goes). Give is refused only when no other
	 *  member can receive the tile (the reason is the first member's). An evolution or apparel tile lists them
	 *  refused: nothing moves those yet (Q-323). */
	WORLD_OF_REFRACTION_API TArray<FInventoryScreenVerb> BuildVerbs(UWorld *World, FName Member, EInventoryScreenTab Tab, const FInventoryScreenTile &Tile);

	/** B-598c (mockup menus/inventory/v4): the Details column's facts about Tile, as label / value lines: Worn in (the
	 *  active loadout, else "Not worn") and Also in (the other loadouts) for gear; Owned (copies of the same piece, a
	 *  stack's count); Durability (the tile's wear line, when it has one); Sells for (by tier; not for a potion).
	 *  Piece 4: a stack also has Fight item ("Picked (1 of 3)" / "Not picked"), Brings into a fight and Slots. */
	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenDetail> BuildFacts(UWorld *World, FName Member, const FInventoryScreenTile &Tile);

	/** B-598c piece 4 (D-250): why A can't pick or unpick the stack as a fight item (no use in a fight, every slot
	 *  taken); empty when it can. Unpicking is always open. */
	WORLD_OF_REFRACTION_API FText GetFightPickRefusal(UWorld *World, FName Member, const FInventoryScreenTile &Tile);
	/** Picks the stack, or unpicks it (it stays in the bag). False when nothing changed. */
	WORLD_OF_REFRACTION_API bool ToggleFightPick(UWorld *World, FName Member, const FInventoryScreenTile &Tile);

	/** The other party members, for Give. */
	WORLD_OF_REFRACTION_API TArray<FInventoryScreenReceiver> BuildReceivers(UWorld *World, FName Member, const FInventoryScreenTile &Tile);

	/** How many of a stack Verb moves: all of it with the whole-stack toggle on, else one; never more than fits the
	 *  pouch it goes to (Take: Member's; Give: Receiver's), so a big stack moves what fits. Gear: one. */
	WORLD_OF_REFRACTION_API int32 GetMoveCount(const UWorld *World, EInventoryVerb Verb, FName Member, FName Receiver, const FInventoryScreenTile &Tile,
											   bool bWholeStack);

	WORLD_OF_REFRACTION_API FString GetInventoryScreenString(UWorld *World);
}
