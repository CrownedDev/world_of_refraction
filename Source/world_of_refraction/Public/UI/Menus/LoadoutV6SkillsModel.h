// S-58 step 4: Loadout v6's skills view (BUILD.md §3b, 3_skills.png, bd/1_skills_refractor.png, bd/2_skills_broken_darkness.png).
// One grid of every skill an entry (or the innate list) can hold, the placed ones badged with their number; a Refractor's school
// tabs, a Broken Darkness member's pool tabs with the D-301 copies marked. Built on the v2 skills page (BuildSkillChoices, PutSkill,
// ApplySkill); a Broken Darkness element pool edit is its own (v2 edits no pool, B-440d).

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/LoadoutV6Model.h"

class UAbilityData;
class USpellData;

// One place in the list: what sits there now and where it lives in the loadout
struct FLoadoutV6SkillPlace
{
	USkillDataBase *Skill = nullptr;
	// a gear list: the v2 skills page's tab and row
	int32 SourceTab = INDEX_NONE;
	int32 SourceRow = INDEX_NONE;
	// the innate list: the InnateSpells index; a pool: the pool's Spells index
	int32 Index = INDEX_NONE;
	// D-240 points (innate and pools); 0 on gear
	int32 Cost = 0;
};

struct FLoadoutV6SkillTile
{
	USkillDataBase *Skill = nullptr;
	FText Name;
	// "Destruction spell · cost 1", "Fire spell · from Garnet"
	FText KindLine;
	// its place, from 1; 0 when it isn't in
	int32 Number = 0;
	// D-301: a free copy of a Darkness pool pick, sitting in a free place of an element pool
	bool bCopy = false;
	int32 Cost = 0;
	// why A can't put it in the target place
	FText Refusal;

	bool IsPlaced() const { return Number > 0 && !bCopy; }
};

struct FLoadoutV6SkillsView
{
	FText Title;
	// "4 / 9 skills", or "Innate · 18 / 24 points" (D-240)
	FText Count;
	// none for a gear list (Generic, Resonator, an adapter); the schools or the pools for the innate list
	TArray<FLoadoutV6SkillTab> Tabs;
	int32 Tab = 0;
	// "Skill", or the lit school or pool's name
	FText PlaceWord;
	TArray<FLoadoutV6SkillPlace> Places;
	TArray<FLoadoutV6SkillTile> Tiles;
	// the place A puts into: the picked one, else the first empty one; 0 when every place is full
	int32 Target = 0;
	// a placed skill picked to swap (A on a numbered one); 0 none
	int32 Armed = 0;
	bool bInnate = false;
	// the BDSpellPools index on an element pool tab
	int32 Pool = INDEX_NONE;
	int32 Points = 0;
	int32 MaxPoints = 0;
	// the line under the grid
	FText Hint;
	// a gear list's v2 tabs and rows, for its edits
	FLoadoutSkillsPage Source;
};

// A on a tile: what goes where (nullptr Skill takes the place's skill off)
struct FLoadoutV6SkillEdit
{
	FLoadoutSkillTab Tab;
	FLoadoutScreenRow Row;
	int32 Pool = INDEX_NONE;
	USkillDataBase *Skill = nullptr;
};

namespace WoRLoadoutV6Skills
{
	// the WeaponEntry that means the innate list
	constexpr int32 INNATE_ENTRY = INDEX_NONE;

	WORLD_OF_REFRACTION_API FLoadoutV6SkillsView BuildView(const FLoadoutV6MemberPages &Pages, int32 WeaponEntry, int32 Tab, int32 Armed,
														   const TArray<UAbilityData *> &LearnedAbilities, const TArray<USpellData *> &LearnedSpells);

	// the member's learned skills from its inventory
	WORLD_OF_REFRACTION_API FLoadoutV6SkillsView BuildView(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV6MemberPages &Pages, int32 WeaponEntry,
														   int32 Tab, int32 Armed);

	// "Skill 5", "Destruction 4"
	WORLD_OF_REFRACTION_API FText GetPlaceName(const FLoadoutV6SkillsView &View, int32 Number);

	// A on a placed tile takes it off its place; on another, puts it in the target place
	WORLD_OF_REFRACTION_API bool MakeEdit(const FLoadoutV6SkillsView &View, const FLoadoutV6SkillTile &Tile, FLoadoutV6SkillEdit &OutEdit, FText &OutRefusal);

	WORLD_OF_REFRACTION_API bool PutEdit(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV6SkillEdit &Edit, FText &OutRefusal);

	// S-58 3c (step 4 PIE check 50): the picked place and another numbered one trade skills (two edits, one change)
	WORLD_OF_REFRACTION_API bool MakeSwap(const FLoadoutV6SkillsView &View, int32 Picked, int32 Other, TArray<FLoadoutV6SkillEdit> &OutEdits, FText &OutRefusal);

	// through the loadout's rule check (TryChangeGear); the refusal, empty when done
	WORLD_OF_REFRACTION_API FText Apply(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV6SkillEdit &Edit);

	// every edit in one rule-checked change (a swap)
	WORLD_OF_REFRACTION_API FText ApplyAll(UWorld *World, const FLoadoutScreenMember &Member, const TArray<FLoadoutV6SkillEdit> &Edits);

	// v2's skill details (EP, Power, Targets, effects) and the points it costs
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildTileDetails(const FLoadoutV6SkillTile &Tile);

	WORLD_OF_REFRACTION_API FString GetViewString(const FLoadoutV6SkillsView &View);
}
