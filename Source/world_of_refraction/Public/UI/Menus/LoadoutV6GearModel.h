// S-58 step 3: Loadout v6's gear view (BUILD.md §2, 2_gear.png): an entry's slot tabs, the owned pieces for the lit slot, the compare panel.
// Built on the v2 entry rules (DraftFromEntry, CheckEntryEdit, ReplaceEntry) and the screen model's socket choices; no rules of its own.

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/CharacterSheetModel.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/Menus/LoadoutV2Model.h"

class ULoadoutComponent;
class UPoolSubsystem;

enum class ELoadoutV6GearSlot : uint8
{
	MainHand,
	OffHand,
	Adapter,
	Augment1,
	Augment2,
	// S-58 step 5b: the evolution line's one slot
	Evolution
};

struct FLoadoutV6GearTab
{
	ELoadoutV6GearSlot Slot = ELoadoutV6GearSlot::MainHand;
	FText Label;
	// nothing in this slot: the tab shows dim
	bool bEmpty = true;
};

// One piece of the grid
struct FLoadoutV6GearTile
{
	FText Name;
	// "Cells after: 7 of 9"
	FText Line;
	// not empty: locked, with the reason on the right
	FText Refusal;
	FWoRIcon Icon;
	// a socket piece: its effect's icon, shown when the table has no picture for Icon
	FWoRIcon FallbackIcon;
	bool bHasTier = false;
	EItemTier Tier = EItemTier::F_Tier;
	// in this slot now: ticked, first
	bool bEquipped = false;
	// D-230: identical pieces share a tile
	int32 Count = 1;
	// Q-655: a set's main hand with its off hand, one tile
	bool bSet = false;
	// main hand, off hand, adapter: the entry with this piece in
	FLoadoutV2Draft Draft;
	// augments: the screen model's socket choice
	FLoadoutScreenChoice Socket;
	// D-231: the crystal socket's Restore tile; A spends crystals to restore the socketed one's wear
	bool bRestore = false;

	bool IsLocked() const { return !Refusal.IsEmpty(); }
};

namespace WoRLoadoutV6Gear
{
	// Weapon entry: Main hand, Off hand, Augment, Augment; adapter entry: Adapter, Augment, Augment; the evolution line: Evolution
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6GearTab> BuildTabs(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry);

	// The evolution line: the owned evolutions, as v2's entry window lists them (the worn one ticked first; one in use elsewhere locked).
	// InUse: the instances worn anywhere (UInventoryComponent::IsEvolutionInUse). Rules may be null, as in BuildPieceTiles.
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6GearTile> BuildEvolutionTiles(const FCombatLoadout &Active, ECharacterClass Class, const FLoadoutV2Entry &Entry,
																		  const TArray<FEvolutionInventoryEntry> &Evolutions, const TSet<FGuid> &InUse,
																		  const ULoadoutComponent *Rules);

	// Main hand, off hand or adapter: the owned pieces, as v2's entry window lists them (Q-655 sets, D-248 worn elsewhere, D-230 stacks).
	// Rules may be null (no loadout findings checked, as in a spec).
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6GearTile> BuildPieceTiles(const FCombatLoadout &Active, ECharacterClass Class, const FLoadoutV2Entry &Entry,
																	  ELoadoutV6GearSlot Slot, const TArray<FWeaponInventoryEntry> &Weapons,
																	  const TArray<FRingInventoryEntry> &Adapters, const UPoolSubsystem *Pool,
																	  const ULoadoutComponent *Rules);

	// The entry's gear row in the screen model, for its sockets
	WORLD_OF_REFRACTION_API bool FindScreenRow(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, FLoadoutScreenRow &OutRow);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV6GearTile> BuildTiles(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot);

	// Q-648: swapping out a filled socket destroys (or wears) what was in it; empty when nothing is lost
	WORLD_OF_REFRACTION_API FText GetSwapWarning(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot,
												  const FLoadoutV6GearTile &Tile);

	// Puts the tile's piece in the slot; returns the refusal, empty when done
	WORLD_OF_REFRACTION_API FText Equip(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot,
										const FLoadoutV6GearTile &Tile);

	// The piece's own lines (its name line, then its numbers), as v2's details show them
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildTileDetails(const FLoadoutV6GearTile &Tile, ELoadoutV6GearSlot Slot);

	// "Attack power 52 → 47": what the character sheet would read with the piece in, as v2's compare
	WORLD_OF_REFRACTION_API TArray<FCharacterSheetChange> BuildStatChanges(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry,
																		  ELoadoutV6GearSlot Slot, const FLoadoutV6GearTile &Tile);

	WORLD_OF_REFRACTION_API FText GetSlotName(ELoadoutV6GearSlot Slot);

	WORLD_OF_REFRACTION_API FString GetTilesString(const TArray<FLoadoutV6GearTab> &Tabs, int32 Tab, const TArray<FLoadoutV6GearTile> &Tiles);
}
