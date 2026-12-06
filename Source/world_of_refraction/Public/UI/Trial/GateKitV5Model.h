// S-33: the Gate's Starting equipment v5 (docs/Design/screen_mockups/run/gate/kit/v5/BUILD.md), step 1: the model, no UI yet.
// Draws today's start-kit rules (D-288, D-297) in Loadout v6's view structs, so the screen shares v6's look.
// TODO: S-33 later steps: cells buy starting gear, a set's off hand and augments, skills for the whole set (D-293.1).

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "UI/Menus/LoadoutV6GearModel.h"
#include "UI/Menus/LoadoutV6Model.h"

class UEquipmentDataBase;
class USkillDataBase;
class UTexture2D;

// S-33 step 3: one piece of the gear view's grid (BUILD.md §1): a starter list choice for the lit slot
struct FGateKitV5Tile
{
	UEquipmentDataBase *Piece = nullptr;
	FText Name;
	// the piece's own picture; else Icon (its type or adapter frame)
	UTexture2D *Picture = nullptr;
	FWoRIcon Icon;
	EItemTier Tier = EItemTier::F_Tier;
	// in the set now: ticked
	bool bInSet = false;
	// S-33 step 4: a skills view tile (BUILD.md §2): the skill, its place from 1 (0 when it isn't in), "Skill · from Arming Sword"
	USkillDataBase *Skill = nullptr;
	int32 Number = 0;
	FText KindLine;
	// S-33 step 5: an item picker tile: the item kind (Number is its item slot)
	FCrystalId Item;
};

namespace WoRGateKitV5
{
	/** Gear and its cells, the entries (a Generic's weapon, a Resonator's rings, a Caster's Innate first), + Add gear, Items with
	 *  their slots, the item rows ("x2 of max 3 · from your inventory"), and + Add item while a slot is free.
	 *  Owned: the member's pouch stacks (a picked item's count is capped by what it owns). InnateElement: a Caster's. */
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6Row> BuildOverviewRows(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick,
																	const TMap<FCrystalId, int32> &Owned);

	/** The lit entry's "In this set" pieces and numbered skills, and the right panel's numbers. Row: a row of BuildOverviewRows. */
	WORLD_OF_REFRACTION_API FLoadoutV6SetView BuildSetView(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick, const FLoadoutV6Row &Row);

	/** The cells the picked gear costs (D-287's gear costs; a start piece has no crystal yet), against GetCellBudget. */
	WORLD_OF_REFRACTION_API int32 GetCellsUsed(ECharacterClass Class, const FStartKitPick &Pick);

	/** S-33f (D-293.1): the class's budget plus the Void Market's extra cells (Pick.ExtraCells). */
	WORLD_OF_REFRACTION_API int32 GetCellBudget(ECharacterClass Class, const FStartKitPick &Pick);

	/** S-33h-fix (D-306): a pick over its cells becomes what they buy (MakeStartKit's order); one within them is kept as it is, so
	 *  nothing is reshuffled. Pick.ExtraCells must be set. */
	WORLD_OF_REFRACTION_API FStartKitPick FitPickToCells(ECharacterClass Class, const FStartKitPick &Pick);

	/** S-33h-fix: a saved start kit fitted the same way, for the run start (a kit saved under the old budget of 5). */
	WORLD_OF_REFRACTION_API FClassDefaultLoadout FitKitToCells(ECharacterClass Class, const FClassDefaultLoadout &Kit, int32 ExtraCells);

	/** S-33f (D-293.1): the cells left for more starting gear (GetCellBudget less GetCellsUsed). */
	WORLD_OF_REFRACTION_API int32 GetCellsLeft(ECharacterClass Class, const FStartKitPick &Pick);

	/** S-33f: a weapon set's entry (a set with a main hand), as against a ring's entry (Row.Index is the ring's pick index). */
	WORLD_OF_REFRACTION_API bool IsWeaponEntry(const FLoadoutV6Row &Row);

	/** S-33f: which weapon set a weapon entry shows (StartKitRules::FIRST_WEAPON_SET, a Generic's SECOND_WEAPON_SET); INDEX_NONE for any other row. */
	WORLD_OF_REFRACTION_API int32 GetWeaponSet(const FLoadoutV6Row &Row);

	/** S-33f: in a set's gear view, A on its ticked piece takes the set out; never the class's own gear (a Generic's first weapon set, a
	 *  Resonator's last ring), so the member always keeps a set. A Caster has no gear. */
	WORLD_OF_REFRACTION_API bool CanTakeOut(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row);

	/** S-33f step 2: the slots whose ticked piece is the set itself (Main hand, a ring's Adapter); on Off hand or Augment, A takes out just that piece. */
	WORLD_OF_REFRACTION_API bool TakesSetOut(ELoadoutV6GearSlot Slot);

	/** How many of a picked item the run starts with: its tier cap (StartKitRules::GetStartItemCap) plus the Void Market's
	 *  ExtraItems (S-76, as HoldHomeItems), at most what is owned. */
	WORLD_OF_REFRACTION_API int32 GetItemCount(const FCrystalId &Item, const TMap<FCrystalId, int32> &Owned, int32 ExtraItems = 0);

	/** S-76: the most of a kind the run brings: its tier cap plus the Void Market's ExtraItems. */
	WORLD_OF_REFRACTION_API int32 GetItemMax(const FCrystalId &Item, int32 ExtraItems);

	/** S-33 step 2: the old row page's row (UGateKitWidget, WoRGateKit::GetRowKind) for a v5 row, so A lands on the same pick there. */
	WORLD_OF_REFRACTION_API int32 GetOldRow(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row);

	/** S-33 step 3: the gear view's slot tabs for an entry row: a Generic's Main hand, Off hand, Augment, Augment; a ring's Adapter and
	 *  Crystal. A place the set has nothing in is dim (bEmpty). None for the Innate entry (it has no gear).
	 *  S-33f: on + Add gear, one tab per kind of gear the class can still carry with the cells left (Weapon, Adapter). */
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6GearTab> BuildGearTabs(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row);

	/** The starter list's choices for the slot (BUILD.md §1), the one in the set ticked: Main hand the list's weapons, Adapter its rings;
	 *  S-33f step 2: a weapon set's Off hand the weapons that pair (a Generic only), its first Augment the member's own gems its socket takes
	 *  (OwnedGems: its pouch and home storage, Q-S33 point 10), the picked one kept so A can take it out.
	 *  TODO: S-33f: the second Augment (the stone socket) and a ring's crystal. */
	WORLD_OF_REFRACTION_API TArray<FGateKitV5Tile> BuildGearTiles(ECharacterClass Class, const FClassStarterList &List, const FStartKitPick &Pick,
																 const FLoadoutV6Row &Row, ELoadoutV6GearSlot Slot,
																 const TMap<FCrystalId, int32> &OwnedGems = {});

	/** Puts the tile's piece in the slot; a new weapon keeps only the skills it can slot. On + Add gear it adds the piece as a new set;
	 *  on the ticked piece it takes the set out (CanTakeOut). False when nothing changed. */
	WORLD_OF_REFRACTION_API bool PutPiece(FStartKitPick &Pick, ECharacterClass Class, const FClassStarterList &List, const FLoadoutV6Row &Row,
										  ELoadoutV6GearSlot Slot, const FGateKitV5Tile &Tile);

	/** The right panel for a tile: "F  ·  Main hand  ·  Sword", then Power, Scaling, Speed, Cells. */
	WORLD_OF_REFRACTION_API FText GetTileSubLine(const FGateKitV5Tile &Tile, const FText &SlotName);
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6Stat> BuildTileStats(ECharacterClass Class, const FGateKitV5Tile &Tile, ELoadoutV6GearSlot Slot);

	/** S-33 step 4: the skills view's place tabs (BUILD.md §2): a Generic weapon's "Skill 1", "Skill 2"; the Innate entry's "Spell 1".."Spell 3";
	 *  an empty place dim (bEmpty). None for a ring: a start ring has no skill picks yet (Q-S33 point 2). */
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6GearTab> BuildSkillTabs(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row);

	/** Every skill the set can take (a Generic: the starter skills its weapon slots; a Caster: the starter spells), each placed one numbered. */
	WORLD_OF_REFRACTION_API TArray<FGateKitV5Tile> BuildSkillTiles(ECharacterClass Class, const FClassStarterList &List, const FStartKitPick &Pick, const FLoadoutV6Row &Row);

	/** Puts the tile's skill in place Place (from 0): a numbered one swaps with the place's; a place past the filled ones takes it next in line
	 *  (the saved kit keeps no gaps). False when nothing changed. */
	WORLD_OF_REFRACTION_API bool PutSkill(FStartKitPick &Pick, ECharacterClass Class, const FLoadoutV6Row &Row, int32 Place, const FGateKitV5Tile &Tile);

	/** The right panel for a skill tile: EP, Power, Targets, then its effects ("Effect: Fire Ward 15"). */
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6Stat> BuildSkillStats(const FGateKitV5Tile &Tile);

	/** S-33 step 5: the item picker's slot tabs, "Item 1".."Item n" (StartKitRules::STARTER_ITEM_KINDS); an empty slot dim. */
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6GearTab> BuildItemTabs(const FStartKitPick &Pick);

	/** The member's fight items (Choices: WoRGateKit::GetItemChoices) plus any picked one spent since, each picked one numbered by its slot,
	 *  with "xN of max M · from your inventory" as the overview's item rows. */
	WORLD_OF_REFRACTION_API TArray<FGateKitV5Tile> BuildItemTiles(const TArray<FCrystalId> &Choices, const FStartKitPick &Pick, const TMap<FCrystalId, int32> &Owned);

	/** A on an item with slot Place (from 0) lit: the one in that slot comes out; another picked one swaps slots; a new one goes in (an empty
	 *  slot past the filled ones takes it next in line). False when nothing changed. */
	WORLD_OF_REFRACTION_API bool PutItem(FStartKitPick &Pick, int32 Place, const FGateKitV5Tile &Tile);

	/** The right panel for an item tile: Brings (what the run starts with), Max (the tier cap plus ExtraItems), You own, Actions (its fight cost, S-53). */
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6Stat> BuildItemStats(const FGateKitV5Tile &Tile, const TMap<FCrystalId, int32> &Owned, int32 ExtraItems = 0);

	WORLD_OF_REFRACTION_API FString GetOverviewString(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick, const TMap<FCrystalId, int32> &Owned);
}
