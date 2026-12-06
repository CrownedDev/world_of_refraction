// D-221, D-228

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Engine/DataAsset.h"
#include "Character/PlayerPicks.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Inventory/InventoryConstants.h"
#include "Loadout/FCombatLoadout.h"
#include "Skills/Definitions/ESpellElement.h"
#include "ClassDefaultLoadoutData.generated.h"

class UAbilityData;
class UApparelData;
class UCharacterData;
class USpellData;
class UTexture2D;
class UEquipmentDataBase;
class USkillDataBase;
class UWeaponData;
class URingData;

namespace ClassPickRules
{
	// D-228
	constexpr int32 PICK_ADAPTER_COUNT = 2;
}

namespace StartKitRules
{
	// D-288: what each class takes from the starter list at the Gate.
	constexpr int32 GENERIC_SKILLS = 2;
	constexpr int32 RESONATOR_ADAPTERS = 2;
	constexpr int32 REFRACTOR_SPELLS = 3;
	// S-33f (D-287): a pick's weapon sets: the first (FStartKitPick's own fields), a Generic's second (FStartKitPick::SecondSet)
	constexpr int32 FIRST_WEAPON_SET = 0;
	constexpr int32 SECOND_WEAPON_SET = 1;
	constexpr int32 WEAPON_SETS = 2;
	// D-297.1: every class brings this many item stacks from its own inventory. TODO: more slots from the Void Market (Deep pouch, VoidMarketUpgrades.md).
	constexpr int32 STARTER_ITEM_KINDS = 2;
	// OBSOLETE (D-297): the run-only supply count (Q-S6d); starting items now come from the inventory, capped by GetStartItemCap.
	constexpr int32 STARTER_ITEM_COUNT = 2;
	// D-288: a member with no Gate kit takes its inventory's first this many item kinds (D-297.1).
	constexpr int32 DEFAULT_ITEM_KINDS = 2;
	// OBSOLETE (D-297.3): Broken Darkness no longer gets free run crystals.
	constexpr int32 BROKEN_DARKNESS_CRYSTALS = 2;
	// OBSOLETE (D-297.3): a Refractor no longer gets free run Energy Potions (D-292's 20% refill stays).
	inline FCrystalId GetRefractorEnergyPotion() { return FCrystalId(ECrystalType::EnergyPotion, EItemTier::F_Tier); }

	// D-306 (S-33h): every class starts the Gate with 1 cell; the Void Market's Starting Cells add to it, never past the class's loadout budget
	constexpr int32 GATE_BASE_CELLS = 1;
	inline int32 GetGateCellBudget(int32 ClassBudget, int32 ExtraCells)
	{
		return FMath::Min(ClassBudget, GATE_BASE_CELLS + FMath::Max(0, ExtraCells));
	}

	// D-297.1: how many of one starting item stack a member brings, by the item's tier: F 3 down to S 1. TODO: the caps between F and S (Crown).
	constexpr int32 START_ITEM_CAP_F = 3;
	constexpr int32 START_ITEM_CAP_E_TO_B = 2;
	constexpr int32 START_ITEM_CAP_A_AND_S = 1;
	inline int32 GetStartItemCap(EItemTier Tier)
	{
		return Tier == EItemTier::F_Tier ? START_ITEM_CAP_F : Tier >= EItemTier::A_Tier ? START_ITEM_CAP_A_AND_S : START_ITEM_CAP_E_TO_B;
	}
}

/** The fixed starter list the Gate picks from: the novice kit, all F tier (Design/CharacterDesigns/README.md). (D-288) */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FClassStarterList
{
	GENERATED_BODY()

	/** A Generic's one weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Starter")
	TArray<TObjectPtr<UWeaponData>> Weapons;

	/** A Resonator's two rings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Starter")
	TArray<TObjectPtr<URingData>> Adapters;

	/** A Generic's two slotted skills; the Gate offers those for the picked weapon's type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Starter")
	TArray<TObjectPtr<UAbilityData>> Abilities;

	/** A Refractor's three spells, in its innate places. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Starter")
	TArray<TObjectPtr<USpellData>> Spells;

	/** Fight items and crystals (a Resonator's crystals count as its items). TODO: picked into the pouch in the Gate kit's items step (Q-S6b). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Starter")
	TArray<FCrystalId> Items;
};

/** S-33f (D-287 MaxWeapons 2, D-293.1): a Generic's second weapon set, held as FStartKitPick holds its first (UClassDefaultLoadoutData::GetStartSet). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FStartKitSet
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TObjectPtr<UWeaponData> Weapon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TObjectPtr<UWeaponData> OffHand = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	FCrystalId Crystal;

	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TArray<TObjectPtr<UAbilityData>> Skills;
};

/** One member's picks at the Gate. (D-288) */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FStartKitPick
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TObjectPtr<UWeaponData> Weapon = nullptr;

	/** D-293.1 point 4: the weapon set's off hand (a Generic's pair, D-209), from the starter list's weapons. */
	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TObjectPtr<UWeaponData> OffHand = nullptr;

	/** D-293.1 point 4: the gem in the weapon's crystal socket (its first augment): the member's own, socketed at trial start (Q-S33 point 10). */
	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	FCrystalId Crystal;

	/** S-33f (D-293.1): the Void Market's extra cells on top of the class's budget (UVoidMarketSubsystem::GetExtraStartCells);
	 *  not saved: set where a pick is shown or saved (WoRGateKit::Save, the v5 page, the trial's default kit). */
	int32 ExtraCells = 0;

	/** S-76 (D-297.1): the Void Market's extra items per kind on top of the tier cap (UVoidMarketSubsystem::GetExtraItemSupply),
	 *  as the run start brings them (HoldHomeItems); not saved: set where a pick is shown (the v5 page, its Print). */
	int32 ExtraItems = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TArray<TObjectPtr<URingData>> Adapters;

	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TArray<TObjectPtr<UAbilityData>> Skills;

	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TArray<TObjectPtr<USpellData>> Spells;

	/** Q-S6b: the item kinds a Generic or Resonator takes, from the starter list's Items. */
	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	TArray<FCrystalId> Items;

	/** S-33f: a Generic's second weapon set, bought with cells (worn in WornGearLayout::SECONDARY_INDEX). */
	UPROPERTY(BlueprintReadOnly, Category = "Starter")
	FStartKitSet SecondSet;
};

/** One kit piece: a weapon or an adapter, at its authored tier (the asset's). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FClassDefaultPiece
{
	GENERATED_BODY()

	/** A weapon (UWeaponData) or an adapter (URingData). Empty: this place stays empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TObjectPtr<UEquipmentDataBase> Piece = nullptr;

	/** Optional: the second weapon of a same-type pair (D-209). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TObjectPtr<UWeaponData> OffHand = nullptr;

	/** A weapon's pick per skill slot (empty: the weapon's built-ins). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TArray<TObjectPtr<UAbilityData>> SkillPicks;

	/** The gem minted into the piece's socket, at full durability. (D-223) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	FCrystalId Crystal;

	/** A piece handed out with its Crystal counts as prebuilt; on, that crystal may be taken out (destroyed). Off: it stays as built. (D-231) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	bool bCrystalRemovable = true;
};

/** One class's kit. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FClassDefaultLoadout
{
	GENERATED_BODY()

	// shortcut: in the WornGearLayout places (0 the primary, 1 the Generic's second weapon, 2+ adapters) until stage 2
	// drops the fixed places; leave a place's Piece empty to skip it.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TArray<FClassDefaultPiece> Pieces;

	/** The place of the piece in hand at the start (the ACTIVE entry). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit", meta = (ClampMin = 0))
	int32 ActiveIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TArray<TObjectPtr<UApparelData>> Apparel;

	/** B-522 (D-224 (2), §5.3): the skills a run starts with, in the run's list, not in a slot (Q9). Field only: stage
	 *  S3 reads it. TODO: tune the starting skills (D-224). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TArray<TObjectPtr<USkillDataBase>> StartingSkills;

	/** D-288: a Refractor's starting spells, worn in its innate places (empty: its own innate spells stay). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TArray<TObjectPtr<USpellData>> InnateSpellPicks;

	/** Q-S6b, Q-S6d: the Gate's item kinds, each given as a run-only supply and picked as a fight item at the run start (UPoolSubsystem::GiveRunSupply). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TArray<FCrystalId> ItemPicks;
};

/** A character's minted kit: the owned GUIDs, place for place with FClassDefaultLoadout (invalid for an empty place). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FClassDefaultKitIDs
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Kit")
	TArray<FGuid> Pieces;

	UPROPERTY(BlueprintReadOnly, Category = "Kit")
	TArray<FGuid> OffHands;

	UPROPERTY(BlueprintReadOnly, Category = "Kit")
	TArray<FGuid> Apparel;

	bool Contains(const FGuid &GearID) const
	{
		return GearID.IsValid() && (Pieces.Contains(GearID) || OffHands.Contains(GearID) || Apparel.Contains(GearID));
	}
};

/** What a class, or one of a Refractor's element choices, gives a character. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FClassElementNumbers
{
	GENERATED_BODY()

	/** A Refractor's element; Broken Darkness is Darkness with the flag. Unused on a class row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table")
	ESpellElement Element = ESpellElement::Darkness;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table")
	bool bBrokenDarkness = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table", meta = (ClampMin = 0, ClampMax = 7))
	int32 WorldMindLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table", meta = (ClampMin = 0, ClampMax = 7))
	int32 WorldBodyLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table", meta = (ClampMin = 0, ClampMax = 7))
	int32 WorldSpiritLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table")
	TSoftObjectPtr<UTexture2D> Portrait; // D-057: a new visual field is soft

	/** A Refractor's innate spells (for Broken Darkness: the Darkness pool). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table")
	TArray<TObjectPtr<USpellData>> InnateSpells;

	/** Broken Darkness only: the element pools, locked until absorbed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table")
	TArray<FBDElementSpellPool> BDSpellPools;
};

/** One class's row; a Refractor's numbers come from its element rows. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FClassNumbers
{
	GENERATED_BODY()

	/** The class's own world levels and portrait (Generic, Resonator); a Refractor reads its element row instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table")
	FClassElementNumbers Base;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table", meta = (ClampMin = 0))
	int32 ActionSpeed = 0;

	/** A Refractor's element choices (the nine elements and Broken Darkness). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table", meta = (TitleProperty = "Element"))
	TArray<FClassElementNumbers> Elements;
};

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UClassDefaultLoadoutData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** TODO: an F-tier kit per class (Generic, Refractor, Resonator), picked from the existing F-tier gear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	TMap<ECharacterClass, FClassDefaultLoadout> Defaults;

	/** The class table (D-228). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class table")
	TMap<ECharacterClass, FClassNumbers> Classes;

	/** The weapon a Generic gets for each weapon type it picks (an F-tier asset: the piece is minted at the asset's tier). A type with no entry gives nothing (logged). (D-228) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	TMap<EWeaponType, TObjectPtr<UWeaponData>> PickWeapons;

	/** The empty adapter a Resonator starts with, PICK_ADAPTER_COUNT of them (an F-tier ring with no crystal). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	TObjectPtr<URingData> PickAdapter;

	// D-228
	FClassDefaultLoadout MakePickedGear(const FPlayerPicks &Picks, const FClassDefaultLoadout *Base) const;

	// D-228
	static TMap<FCrystalId, int32> GetPickedCrystals(const FPlayerPicks &Picks);

	/** The starter list the Gate picks from (D-288). TODO: the editor fills it from the novice kit; the exact picks are trimmed later. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Starter")
	FClassStarterList StarterList;

	/** S-33f step 2: a start set's off hand pairs with its main hand (a Generic only; D-209's pair rule, WeaponSetRules::CheckPair). */
	static bool CanPairStartOffHand(ECharacterClass Class, UWeaponData *Main, UWeaponData *OffHand);

	/** S-33f step 2: a gem the piece's crystal socket takes (D-231, GearSockets::AcceptsCrystal). */
	static bool CanSocketStartCrystal(const UEquipmentDataBase *Piece, const FCrystalId &Crystal);

	/** S-33f step 3 (D-293.1 point 3): the pick's weapon set's skill places, counted as the loadout and the fight count the whole set
	 *  (FWeaponLoadoutEntry::GetSkillSlotCount: the pair's tier places, D-211, then its gem's, Q-098), at the pieces' own tiers.
	 *  TODO: the Void Market's tier upgrade (D-288) can give the run's set more places than this; they start empty. */
	static int32 GetStartSetSkillSlots(const FStartKitPick &Pick);

	/** Place Slot (from 0) of the pick's weapon set takes Skill: the main hand's type, the set's wield mode, a gem place's element. */
	static bool CanStartSetHoldSkill(const FStartKitPick &Pick, int32 Slot, const UAbilityData *Skill);

	/** The picked skills, in order, that the set still takes, each in the next place, up to its places. */
	static TArray<TObjectPtr<UAbilityData>> FitStartSetSkills(const FStartKitPick &Pick);

	/** S-33f: weapon set SetIndex (StartKitRules::FIRST_WEAPON_SET or SECOND_WEAPON_SET) as a pick whose Weapon, OffHand, Crystal
	 *  and Skills are that set's, so the set rules above apply to either set. Any other index: the pick as it is. */
	static FStartKitPick GetStartSet(const FStartKitPick &Pick, int32 SetIndex);

	/** Writes Set's Weapon, OffHand, Crystal and Skills back as weapon set SetIndex (GetStartSet's other half). */
	static void PutStartSet(FStartKitPick &Pick, int32 SetIndex, const FStartKitPick &Set);

	/** A class's starting loadout from its Gate picks, cut to StartKitRules' counts; gear within the class's limits and its cells (D-288, D-293.1). */
	static FClassDefaultLoadout MakeStartKit(ECharacterClass Class, const FStartKitPick &Pick);

	/** The kit a run wears: Base (the picked or class kit) with Start's gear places and innate spells; Base's apparel and starting skills stay, and a place keeping the same piece keeps its crystal and pair. (D-288) */
	static FClassDefaultLoadout ApplyStartKit(const FClassDefaultLoadout *Base, const FClassDefaultLoadout &Start);

	FString GetStarterListString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintStarterList() const;

	/** The hub's walk-up recruits, each the shared character with fixed picks (bRecruit set): name, Starting spirit, class, a Refractor's element, a Generic's weapons, a Resonator's crystals. (D-238) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recruits", meta = (TitleProperty = "Name"))
	TArray<FPlayerPicks> Recruits;

	const FPlayerPicks *FindRecruit(ECharacterClass Class, ESpellElement Element, bool bBrokenDarkness) const;

	// D-238
	static TArray<FPlayerPicks> MakeDefaultRecruits();

	/** The editor step: Recruits = MakeDefaultRecruits() and mark the asset dirty; set each Body, then save. */
	UFUNCTION(CallInEditor, Category = "Recruits")
	void FillRecruits();

	/** The characters FillFromSources reads (today's Lords). Transient, so the table keeps no hold on them. */
	UPROPERTY(EditAnywhere, Transient, Category = "Class table|Fill")
	TArray<TObjectPtr<UCharacterData>> FillSources;

	bool FindNumbers(ECharacterClass Class, ESpellElement Element, bool bBrokenDarkness, FClassElementNumbers &OutNumbers,
					 int32 &OutActionSpeed) const;

	int32 FillFrom(const TArray<UCharacterData *> &Sources);

	/** The editor step: FillFrom(FillSources) and mark the asset dirty; saving it is the user's step. */
	UFUNCTION(CallInEditor, Category = "Class table|Fill")
	void FillFromSources();

	FString GetDefaultsString() const;
	FString GetClassTableString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintDefaults() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintClassTable() const;
};
