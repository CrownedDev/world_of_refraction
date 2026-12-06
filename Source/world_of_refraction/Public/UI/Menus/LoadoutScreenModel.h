// D-181, D-180

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Skills/Definitions/ESpellElement.h"
#include "UI/WoRIcon.h"

class UInventoryComponent;
class ULoadoutComponent;
class USkillDataBase;
class UWorld;
struct FApparelEntry;
struct FCombatLoadout;
struct FLoadoutSlot;
struct FEvolutionInventoryEntry;
struct FRingInventoryEntry;
struct FWeaponInventoryEntry;

enum class ELoadoutScreenRowKind : uint8
{
	Weapon,
	Adapter,
	EvolutionSeat,
	Apparel,
	EmptyApparel,
	EmptyGear,
	Skill,
	EmptySkill
};

enum class ELoadoutScreenPlace : uint8
{
	None,
	// D-116
	Primary,
	Secondary,
	Adapter
};

struct FLoadoutScreenSocket
{
	FText Label;
	FText Name;
	ESpellElement Element = ESpellElement::None;
	bool bEmpty = true;
	bool bEvolution = false;
	bool bBroken = false;
	bool bWorn = false;
};

namespace LoadoutScreenSockets
{
	constexpr int32 CRYSTAL = 0;
	constexpr int32 STONE = 1;
}

struct FLoadoutScreenDetail
{
	FText Label;
	FText Value;
	FWoRIcon Icon;
};

struct FLoadoutScreenRow
{
	ELoadoutScreenRowKind Kind = ELoadoutScreenRowKind::Weapon;
	FText Name;
	FText KindLine;
	FText Tier;
	bool bActive = false;
	TArray<FLoadoutScreenSocket> Sockets;
	// D-231
	bool bCrystalFixed = false;
	// D-231
	ECrystalType AcceptedCrystal = ECrystalType::None;
	// D-164
	bool bCountsToBudget = true;
	int32 Cost = 0;
	FText CostLine;
	TArray<FLoadoutScreenDetail> Details;
	FText Note;
	ELoadoutScreenPlace Place = ELoadoutScreenPlace::None;
	int32 AdapterIndex = INDEX_NONE;
	FGuid GearID;
	int32 SkillSlot = INDEX_NONE;
	USkillDataBase *Skill = nullptr;
	bool bPick = false;
};

struct FLoadoutScreenChoice
{
	FLoadoutScreenRow Row;
	bool bMakeActive = false;
	FWeaponLoadoutEntry Weapon;
	FRingLoadoutEntry Adapter;
	FCrystalId Crystal;
	FGuid EvolutionID;
	FRuntimeAttachedItem Attachment;
	int32 NewSpent = 0;
	FText Refusal;
	bool bSlotted = false;
};

struct FLoadoutScreenPage
{
	FText LoadoutTitle;
	int32 Budget = 0;
	int32 Spent = 0;
	TArray<FLoadoutScreenRow> Rows;
	int32 FirstApparelRow = INDEX_NONE;
	FText Refusal;
};

struct FLoadoutScreenMember
{
	FName Key;
	FText Name;
	ECharacterClass Class = ECharacterClass::Generic;
};

namespace WoRLoadoutScreen
{
	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenMember> BuildMembers(const UWorld *World);

	WORLD_OF_REFRACTION_API FLoadoutScreenPage BuildGearPage(const FCombatLoadout &Loadout, ECharacterClass Class);

	WORLD_OF_REFRACTION_API FLoadoutScreenPage BuildGearPage(UWorld *World, const FLoadoutScreenMember &Member);

	WORLD_OF_REFRACTION_API FLoadoutScreenRow BuildGearRow(const FLoadoutSlot &Slot, ECharacterClass Class);

	WORLD_OF_REFRACTION_API FLoadoutScreenRow BuildApparelRow(const FApparelEntry &Entry);

	/** S-33i-b: an apparel piece's own Max HP and Defence lines (its asset's and its roll; none when 0), as the Equipment row and the inventory tile show them. */
	WORLD_OF_REFRACTION_API void AddApparelStatDetails(const FApparelEntry &Entry, TArray<FLoadoutScreenDetail> &Details);

	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenChoice> BuildGearChoices(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutScreenRow &Row,
																	   const TArray<FWeaponInventoryEntry> &OwnedWeapons, const TArray<FRingInventoryEntry> &OwnedAdapters,
																	   const TSet<FGuid> &WornElsewhere);

	WORLD_OF_REFRACTION_API bool PutGearChoice(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutScreenRow &Row, const FLoadoutScreenChoice &Choice);

	// D-116
	WORLD_OF_REFRACTION_API bool TakeOffGear(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutScreenRow &Row, FText &OutRefusal);

	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenChoice> BuildGearChoices(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row);

	WORLD_OF_REFRACTION_API FText ApplyGearChoice(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row,
												 const FLoadoutScreenChoice &Choice);

	// D-207
	WORLD_OF_REFRACTION_API FText SetRowActive(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row);

	WORLD_OF_REFRACTION_API FText UnequipRow(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row);

	// Q-648, CL-28d
	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenChoice> BuildSocketChoices(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutScreenRow &Row,
																		 int32 Socket, const TMap<FCrystalId, int32> &Carried,
																		 const TArray<FEvolutionInventoryEntry> &Evolutions, const TSet<FGuid> &EvolutionsInUse);

	WORLD_OF_REFRACTION_API bool PutSocketChoice(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutScreenRow &Row, int32 Socket,
												 const FLoadoutScreenChoice &Choice);

	WORLD_OF_REFRACTION_API TArray<FLoadoutScreenChoice> BuildSocketChoices(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row,
																		 int32 Socket, const FCombatLoadout *Preview = nullptr);

	// Q-648
	WORLD_OF_REFRACTION_API FText ApplySocketChoice(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row, int32 Socket,
												   const FLoadoutScreenChoice &Choice);

	// Q-440c, CL-28b
	WORLD_OF_REFRACTION_API FText GetTakeOffSocketWarning(const FLoadoutScreenRow &Row, int32 Socket, FText &OutRefusal);

	// Q-648
	WORLD_OF_REFRACTION_API FText GetSwapSocketWarning(const FLoadoutScreenRow &Row, int32 Socket, const FLoadoutScreenChoice &Choice);

	WORLD_OF_REFRACTION_API FText TakeOffSocket(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row, int32 Socket);

	// Q-655
	WORLD_OF_REFRACTION_API FText GetStripWarning();

	// Q-655, D-231
	WORLD_OF_REFRACTION_API FText StripSockets(UWorld *World, const FLoadoutScreenMember &Member, const FGuid &GearID, FText &OutNote);

	// Q-655
	WORLD_OF_REFRACTION_API FText BreakDownSet(UWorld *World, const FLoadoutScreenMember &Member, const FGuid &GearID, FText &OutNote);

	// D-285
	WORLD_OF_REFRACTION_API FGuid FindBondedEvolution(UWorld *World, const FLoadoutScreenMember &Member);

	// D-285
	WORLD_OF_REFRACTION_API FText ReleaseEvolution(UWorld *World, const FLoadoutScreenMember &Member);

	// D-231
	WORLD_OF_REFRACTION_API bool IsRestoreOffered(const FLoadoutScreenRow &Row, int32 Socket);

	WORLD_OF_REFRACTION_API FText DescribeRestore(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row, FText &OutRefusal);

	WORLD_OF_REFRACTION_API FText RestoreSocket(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutScreenRow &Row);

	WORLD_OF_REFRACTION_API void FindRowGear(FCombatLoadout &Loadout, const FLoadoutScreenRow &Row, FWeaponLoadoutEntry *&OutWeapon,
											 FRingLoadoutEntry *&OutAdapter);

	WORLD_OF_REFRACTION_API bool EditRowGear(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutScreenRow &Row,
											 TFunctionRef<bool(FWeaponLoadoutEntry *, FRingLoadoutEntry *)> Edit);

	WORLD_OF_REFRACTION_API ULoadoutComponent *FindMemberLoadout(UWorld *World, const FLoadoutScreenMember &Member, UInventoryComponent *&OutInventory);

	WORLD_OF_REFRACTION_API FText FormatLoadoutTitle(const FString &LoadoutName, int32 Index, int32 Count);

	WORLD_OF_REFRACTION_API FString GetLoadoutScreenString(UWorld *World);
}
