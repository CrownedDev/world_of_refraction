// ET-50
// TODO: B-476e: a dual entry's merged list (D-211) once the code merges a pair's slots; the skill's element, scaling and pillar requirement lines.

#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/LoadoutSkillsModel.h"
#include "UI/Menus/LoadoutV2Model.h"

class USkillDataBase;

struct FLoadoutV2SkillEntry
{
	FText Name;
	FText Header;
	int32 Filled = 0;
	int32 Total = 0;
	bool bInnate = false;
	int32 WeaponEntry = INDEX_NONE;
	TArray<int32> Tabs;
};

struct FLoadoutV2SkillRowRef
{
	int32 Tab = INDEX_NONE;
	int32 Row = INDEX_NONE;
	// Q-643
	bool bAdd = false;
	int32 Entry = INDEX_NONE;
	bool bHeader = false;

	bool IsFullAddRow() const { return bAdd && Row == INDEX_NONE; }
};

struct FLoadoutV2SkillsPage
{
	FLoadoutSkillsPage Source;
	TArray<FLoadoutV2SkillEntry> Entries;
};

namespace WoRLoadoutV2Skills
{
	WORLD_OF_REFRACTION_API FLoadoutV2SkillsPage Build(const FLoadoutSkillsPage &Source, const FLoadoutV2WeaponsPage &Weapons);

	WORLD_OF_REFRACTION_API int32 FindEntryFor(const FLoadoutV2SkillsPage &Page, int32 WeaponEntry);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2SkillRowRef> GetRows(const FLoadoutV2SkillsPage &Page, int32 Entry);

	// Q-643
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2SkillRowRef> GetShownRows(const FLoadoutV2SkillsPage &Page, int32 Entry);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2SkillRowRef> GetSectionRows(const FLoadoutV2SkillsPage &Page, const TSet<int32> &ClosedEntries);

	WORLD_OF_REFRACTION_API FText GetAddRowLine(const FLoadoutV2SkillsPage &Page, int32 Entry, const FLoadoutV2SkillRowRef &Add);

	WORLD_OF_REFRACTION_API int32 GetSlotNumber(const FLoadoutV2SkillsPage &Page, int32 Entry, const FLoadoutV2SkillRowRef &Slot);

	WORLD_OF_REFRACTION_API int32 FindShownLine(const TArray<FLoadoutV2SkillRowRef> &Shown, const FLoadoutV2SkillRowRef &Slot);

	WORLD_OF_REFRACTION_API const FLoadoutScreenRow *FindRow(const FLoadoutV2SkillsPage &Page, const FLoadoutV2SkillRowRef &Ref);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildSkillDetails(const USkillDataBase *Skill, bool bSimple, const FText &KindLine = FText::GetEmpty());

	// TODO: B-629: the mockup's "Takes" (the skill kinds that fit) and "Infusion from" (the crystal and its element).
	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenDetail> BuildEntryFacts(const FLoadoutV2SkillsPage &Page, int32 Entry);

	WORLD_OF_REFRACTION_API FString GetSkillsString(const FLoadoutV2SkillsPage &Page);
}
