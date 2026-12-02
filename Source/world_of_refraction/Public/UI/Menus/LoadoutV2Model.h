// D-206, D-209, D-210, D-211

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/FEvolutionInventoryEntry.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "UI/WoRIcon.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"

struct FCombatLoadout;
class UAbilityData;
class UEvolutionItemData;

enum class ELoadoutV2SocketIcon : uint8
{
	Empty,
	Crystal,
	Stone,
	Evolution
};

enum class ELoadoutV2EntryKind : uint8
{
	Weapon,
	Adapter,
	Evolution
};

enum class ELoadoutV2Place : uint8
{
	Primary,
	Secondary,
	Adapter,
	Seat
};

using ELoadoutV2IconKind = EWoRIconKind;
using FLoadoutV2Icon = FWoRIcon;

struct FLoadoutV2Entry
{
	ELoadoutV2EntryKind Kind = ELoadoutV2EntryKind::Weapon;
	ELoadoutV2Place Place = ELoadoutV2Place::Primary;
	int32 AdapterIndex = INDEX_NONE;
	FText Name;
	TArray<ELoadoutV2SocketIcon> Sockets;
	FLoadoutV2Icon TypeIcon;
	TArray<FLoadoutV2Icon> SocketBadges;
	FText SocketName;
	// D-223
	EItemTier Tier = EItemTier::F_Tier;
	bool bActive = false;
	// D-211
	int32 SkillSlots = 0;
	FText CrystalLine;
	FText TypeLine;
};

enum class ELoadoutV2ListRowKind : uint8
{
	GearHeader,
	Innate,
	Entry,
	AddFrame,
	ApparelHeader,
	Apparel,
	AddApparel,
	ItemsHeader,
	Item,
	CosmeticHeader,
	Cosmetic
};

struct FLoadoutV2ListRow
{
	ELoadoutV2ListRowKind Kind = ELoadoutV2ListRowKind::Entry;
	int32 Index = INDEX_NONE;
};

inline bool IsLoadoutV2SectionHeader(ELoadoutV2ListRowKind Kind)
{
	return Kind == ELoadoutV2ListRowKind::GearHeader || Kind == ELoadoutV2ListRowKind::ApparelHeader || Kind == ELoadoutV2ListRowKind::ItemsHeader ||
		   Kind == ELoadoutV2ListRowKind::CosmeticHeader;
}

// D-250
struct FLoadoutV2ItemRow
{
	FText Name;
	// S-58 step 2b: the name without the stack count (v6 shows the count on its own line)
	FText PlainName;
	int32 Count = 0;
	FWoRIcon Icon;
	bool bHasTier = false;
	EItemTier Tier = EItemTier::F_Tier;
	FRuntimeAttachedItem Piece;
};

struct FLoadoutV2WeaponsPage
{
	TArray<FLoadoutV2Entry> Entries;
	TArray<FLoadoutV2ItemRow> Items;
	int32 ItemSlots = 0;
	bool bHasInnate = false;
	ESpellElement InnateElement = ESpellElement::None;
	int32 ApparelWorn = 0;
	int32 ApparelPlaces = 0;
	int32 CellsUsed = 0;
	int32 CellsBudget = 0;
	FText CellsLine;
	FText AddFrameLine;
	// D-210
	bool bCanAdd = false;
};

// D-210
enum class ELoadoutV2DraftKind : uint8
{
	Weapon,
	Adapter,
	Evolution
};

struct FLoadoutV2Draft
{
	ELoadoutV2DraftKind Kind = ELoadoutV2DraftKind::Weapon;
	FWeaponInventoryEntry MainHand;
	// D-209
	FWeaponInventoryEntry OffHand;
	FRingInventoryEntry Adapter;
	// D-210
	FRuntimeAttachedItem Socket1;
	FRuntimeAttachedItem Socket2;
	FGuid EvolutionInstance;
};

struct FLoadoutV2OffHandChoice
{
	FWeaponInventoryEntry Weapon;
	FText Refusal;
};

struct FLoadoutV2MainHandChoice
{
	FWeaponInventoryEntry Weapon;
	FText Refusal;
	int32 CellsAfter = 0;
};

struct FLoadoutV2Compare
{
	int32 EquippedPower = 0;
	int32 SelectedPower = 0;
	// D-206
	int32 CellsChange = 0;
	TArray<FText> BuiltInsGained;
	TArray<FText> BuiltInsLost;
};

struct FLoadoutV2KindChoice
{
	ELoadoutV2DraftKind Kind = ELoadoutV2DraftKind::Weapon;
	FText Name;
	FText Refusal;
};

struct FLoadoutV2PieceChoice
{
	ELoadoutV2DraftKind Kind = ELoadoutV2DraftKind::Adapter;
	FRingInventoryEntry Adapter;
	FEvolutionInventoryEntry Evolution;
	FText Name;
	FText Line;
	FText Refusal;
	int32 CellsAfter = 0;
};

enum class ELoadoutV2DetailKind : uint8
{
	Piece,
	Stat,
	Effect,
	Socket,
	SkillSlots
};

struct FLoadoutV2DetailLine
{
	ELoadoutV2DetailKind Kind = ELoadoutV2DetailKind::Stat;
	int32 Depth = 0;
	FText Label;
	FText Value;
	FLoadoutV2Icon Icon;
	bool bHasTier = false;
	EItemTier Tier = EItemTier::F_Tier;
	FText TypeName;
};

namespace WoRLoadoutV2
{
	WORLD_OF_REFRACTION_API FLoadoutV2Icon MakeSocketIcon(const FRuntimeAttachedItem &Item);

	// D-229
	WORLD_OF_REFRACTION_API FLoadoutV2Icon MakeAdapterIcon(const FRingInventoryEntry &Adapter);

	WORLD_OF_REFRACTION_API bool GetAttachmentTier(const FRuntimeAttachedItem &Item, EItemTier &OutTier);

	// S-58: the evolution's name or the crystal's type; empty for an empty socket
	WORLD_OF_REFRACTION_API FText GetAttachmentName(const FRuntimeAttachedItem &Item);

	WORLD_OF_REFRACTION_API FText GetEvolutionCrystalLine(const UEvolutionItemData *Evolution, EItemTier Tier);

	WORLD_OF_REFRACTION_API FText GetEvolutionTypeLine(const UEvolutionItemData *Evolution, EItemTier Tier);

	WORLD_OF_REFRACTION_API FLoadoutV2WeaponsPage BuildWeaponsPage(const FCombatLoadout &Loadout, ECharacterClass Class);

	WORLD_OF_REFRACTION_API void AddFightItems(FLoadoutV2WeaponsPage &Page, const TArray<FCrystalId> &FightItems, const TMap<FCrystalId, int32> &Stacks, int32 SlotCount);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2ListRow> BuildListRows(const FLoadoutV2WeaponsPage &Page, bool bGearOpen, bool bItemsOpen, bool bApparelOpen = true);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildInnateDetails(ESpellElement Element);

	WORLD_OF_REFRACTION_API FText GetSectionLine(const FLoadoutV2WeaponsPage &Page, ELoadoutV2ListRowKind Header);

	// D-210
	WORLD_OF_REFRACTION_API bool ApplyDraft(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Draft &Draft, FText &OutRefusal);

	WORLD_OF_REFRACTION_API FText GetLeftEntryNames(const FCombatLoadout &Before, const FCombatLoadout &After, ECharacterClass Class);

	WORLD_OF_REFRACTION_API FText CheckDraft(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Draft &Draft, int32 &OutCellsAfter);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2OffHandChoice> BuildOffHandChoices(const FWeaponInventoryEntry &MainHand, const TArray<FWeaponInventoryEntry> &OwnedWeapons,
																		 ECharacterClass Class);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2MainHandChoice> BuildMainHandChoices(const FCombatLoadout &Loadout, ECharacterClass Class,
																			   const TArray<FWeaponInventoryEntry> &OwnedWeapons);

	// Q-476c
	WORLD_OF_REFRACTION_API bool SetMainHand(FLoadoutV2Draft &Draft, const FWeaponInventoryEntry &MainHand);

	WORLD_OF_REFRACTION_API FText GetWeaponRowName(const FText &Name, const UWeaponData *Weapon);

	// D-206
	WORLD_OF_REFRACTION_API FLoadoutV2Compare BuildCompare(const FWeaponInventoryEntry &Equipped, const FWeaponInventoryEntry &Selected);

	// D-210
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2KindChoice> BuildAddKinds(const FCombatLoadout &Loadout, ECharacterClass Class);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2PieceChoice> BuildAdapterChoices(const FCombatLoadout &Loadout, ECharacterClass Class,
																		   const TArray<FRingInventoryEntry> &OwnedAdapters);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2PieceChoice> BuildEvolutionChoices(const FCombatLoadout &Loadout, ECharacterClass Class,
																			 const TArray<FEvolutionInventoryEntry> &Evolutions, const TSet<FGuid> &InUse);

	WORLD_OF_REFRACTION_API FRuntimeAttachedItem MakeEvolutionAttachment(const FEvolutionInventoryEntry &Owned);

	WORLD_OF_REFRACTION_API FLoadoutV2Draft DraftFromEntry(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry);

	// D-230
	WORLD_OF_REFRACTION_API ELoadoutV2DraftKind GetDraftKind(ELoadoutV2EntryKind Kind);

	// D-230
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2KindChoice> BuildEditKinds(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry);

	// D-116
	WORLD_OF_REFRACTION_API bool ReplaceEntry(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry, const FLoadoutV2Draft &Draft,
											  FText &OutRefusal);

	WORLD_OF_REFRACTION_API FText CheckEntryEdit(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry,
												 const FLoadoutV2Draft &Draft, int32 &OutCellsAfter);

	// D-116
	WORLD_OF_REFRACTION_API bool RemoveEntry(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry, FText &OutRefusal);

	// D-116
	WORLD_OF_REFRACTION_API int32 RemoveAllGear(FCombatLoadout &Loadout, ECharacterClass Class);

	// ET-50
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildEntryDetails(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry, bool bSimple);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildWeaponDetails(const FWeaponInventoryEntry &Weapon, bool bSimple);
	// Q-640b
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildWeaponPickDetails(const FWeaponInventoryEntry &Weapon, bool bSimple);
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildAdapterDetails(const FRingInventoryEntry &Adapter, bool bSimple);
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildAttachmentDetails(const FRuntimeAttachedItem &Item, bool bSimple);

	// D-210
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildSocketDetails(const FRuntimeAttachedItem &Item, bool bFirstSocket, bool bSimple);

	WORLD_OF_REFRACTION_API TArray<FLoadoutV2DetailLine> BuildOffHandDetails(const FWeaponInventoryEntry &OffHand, bool bSimple);

	WORLD_OF_REFRACTION_API FLoadoutV2DetailLine MakeNoteLine(const FText &Text);

	WORLD_OF_REFRACTION_API FString GetDetailsString(const TArray<FLoadoutV2DetailLine> &Lines);

	WORLD_OF_REFRACTION_API FString GetWeaponsPageString(const FLoadoutV2WeaponsPage &Page);
}
