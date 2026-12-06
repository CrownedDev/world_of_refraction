// S-58: Loadout v6 (docs/Design/screen_mockups/menus/loadout/v6/BUILD.md), built on the v2 models

#pragma once

#include "CoreMinimal.h"
#include "Loadout/FCombatLoadout.h"
#include "UI/Menus/InventoryScreenModel.h"
#include "UI/Menus/LoadoutV2SkillsModel.h"

enum class ELoadoutV6SkillTabKind : uint8
{
	School,
	Pool
};

struct FLoadoutV6SetPiece
{
	FText Place;
	FText Name;
	bool bEmpty = false;
	// the piece's own icon; when it finds no texture the widget shows the entry's icon
	FLoadoutV2Icon Icon;
};

struct FLoadoutV6SkillLine
{
	int32 Number = 0;
	FText Name;
	FText Source;
	int32 EnergyCost = 0;
};

struct FLoadoutV6Stat
{
	FText Label;
	FText Value;
};

// The overview's middle panel, "In this set", and the right panel's numbers
struct FLoadoutV6SetView
{
	TArray<FLoadoutV6SetPiece> Pieces;
	FText SkillsLine;
	int32 SkillsFilled = 0;
	int32 SkillsTotal = 0;
	TArray<FLoadoutV6SkillLine> Skills;
	FText EmptySlotsLine;
	// the empty line's number box; 0 when no slot is empty
	int32 FirstEmptyNumber = 0;
	// 1_overview.png: Power, Scaling, Speed, Element, Cells, Skills (a ring: Element, Cells, Skills)
	TArray<FLoadoutV6Stat> Stats;
};

// BUILD.md §3b: the skills view's LB / RB row
struct FLoadoutV6SkillTab
{
	ELoadoutV6SkillTabKind Kind = ELoadoutV6SkillTabKind::School;
	ESpellSchool School = ESpellSchool::Destruction;
	ESpellElement Element = ESpellElement::None;
	int32 Used = 0;
	int32 Room = 0;
	// D-301: free Generic copies from the Darkness pool, filling this pool's free places
	int32 Copies = 0;
	FText Label;
};

enum class ELoadoutV6RowKind : uint8
{
	GearHeader,
	// S-58 step 4: a Refractor's innate spells (bd/1_skills_refractor.png), first under Gear
	Innate,
	Entry,
	AddGear,
	ItemsHeader,
	Item,
	AddItem
};

// One line of the overview's left list (BUILD.md §1)
struct FLoadoutV6Row
{
	ELoadoutV6RowKind Kind = ELoadoutV6RowKind::Entry;
	// the Weapons page entry or item
	int32 Index = INDEX_NONE;
	FText Name;
	FText Line;
	FText Chip;
	FLoadoutV2Icon Icon;
	// an item's effect icon, as v2's inventory grid shows it, when Icon finds no texture
	FLoadoutV2Icon FallbackIcon;
	bool bDim = false;

	bool IsHeader() const { return Kind == ELoadoutV6RowKind::GearHeader || Kind == ELoadoutV6RowKind::ItemsHeader; }
};

// One member's pages as the screen shows them: the active loadout, its weapons page with the real pouch, its skills page with the real points
struct FLoadoutV6MemberPages
{
	bool bFound = false;
	FCombatLoadout Loadout;
	ECharacterClass Class = ECharacterClass::Generic;
	bool bBrokenDarkness = false;
	FLoadoutV2WeaponsPage Weapons;
	FLoadoutV2SkillsPage Skills;
};

namespace WoRLoadoutV6
{
	WORLD_OF_REFRACTION_API FLoadoutV6MemberPages BuildMemberPages(UWorld *World, const FLoadoutScreenMember &Member);

	// S-58 step 5: the items view's tiles: the pouch's stacks that can go in a fight (D-250), the picked ones first in pick order
	WORLD_OF_REFRACTION_API TArray<FInventoryScreenTile> BuildItemTiles(UWorld *World, FName MemberKey);

	// "Skills 4/9"; empty for an entry with no skill slots (the evolution line)
	WORLD_OF_REFRACTION_API FText GetSkillsChip(const FLoadoutV2SkillsPage &Skills, int32 WeaponEntry);

	// "Items · 3 of 10"
	WORLD_OF_REFRACTION_API FText GetItemsLine(const FLoadoutV2WeaponsPage &Weapons);

	// D-207: the weapon entry in hand; a lone weapon is in hand though v2 marks none active (as SetRowActive reads it)
	WORLD_OF_REFRACTION_API bool IsInHand(const FLoadoutV2WeaponsPage &Weapons, int32 WeaponEntry);

	// D-287: the cells one entry costs (its gear and its sockets), as FLoadoutRules::SlotCost counts them
	WORLD_OF_REFRACTION_API int32 GetEntryCells(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry);

	// Gear and its cells, the entries, + Add gear, Items, the item rows, + Add item
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6Row> BuildOverviewRows(const FLoadoutV2WeaponsPage &Weapons, const FLoadoutV2SkillsPage &Skills);

	// S-58 step 4: the rows above, with the Innate row first under Gear for a member with skill tabs (a Refractor, Broken Darkness)
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6Row> BuildOverviewRows(const FLoadoutV6MemberPages &Pages);

	// "Innate: Fire" (the innate element; Darkness for Broken Darkness)
	WORLD_OF_REFRACTION_API FText GetInnateName(const FLoadoutV6MemberPages &Pages);

	// D-240: the points the innate spells use (and Broken Darkness's pools, CL-35), after the pillar discount
	WORLD_OF_REFRACTION_API int32 GetInnatePoints(const FLoadoutV6MemberPages &Pages);

	// "Innate · 18 / 24 points" against the live budget (ULoadoutComponent::GetSpellBudget, Q-S59)
	WORLD_OF_REFRACTION_API FText GetInnatePointsLine(const FLoadoutV6MemberPages &Pages);

	// The Innate row's middle panel: its spells numbered (the school or pool as the source), Element, Points, Skills
	WORLD_OF_REFRACTION_API FLoadoutV6SetView BuildInnateSetView(const FLoadoutV6MemberPages &Pages);

	WORLD_OF_REFRACTION_API FLoadoutV6SetView BuildSetView(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2WeaponsPage &Weapons,
														  const FLoadoutV2SkillsPage &Skills, int32 WeaponEntry);

	// "Skill slots 5 – 9 empty"; several runs are joined ("2, 5 – 9")
	WORLD_OF_REFRACTION_API FText GetEmptySlotsLine(const TArray<int32> &EmptyNumbers);

	// Generic and Resonator: none; Refractor: every school; Broken Darkness: Darkness, then each element pool
	WORLD_OF_REFRACTION_API TArray<FLoadoutV6SkillTab> BuildSkillTabs(const FCombatLoadout &Loadout, ECharacterClass Class, bool bBrokenDarkness);

	WORLD_OF_REFRACTION_API FString GetOverviewString(const FCombatLoadout &Loadout, ECharacterClass Class, bool bBrokenDarkness,
													   const FLoadoutV2WeaponsPage &Weapons, const FLoadoutV2SkillsPage &Skills);
}
