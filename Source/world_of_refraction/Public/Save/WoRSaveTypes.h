// D-059

#pragma once

#include "CoreMinimal.h"
#include "UObject/PrimaryAssetId.h"
#include "UObject/SoftObjectPath.h"
#include "Combat/Grid/ECombatRow.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemQuality.h"
#include "Party/Party.h"
#include "Loadout/CarriedGearState.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Equipment/Apparel/ApparelBonusLine.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Infusion/InfusionLook.h"
#include "WoRSaveTypes.generated.h"

/** A data asset by id and path. Resolve loads it (synchronously) or returns null. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedAssetRef
{
	GENERATED_BODY()

	UPROPERTY()
	FPrimaryAssetId Id;

	UPROPERTY()
	FSoftObjectPath Path;

	static FSavedAssetRef Make(const UObject *Asset);
	bool IsSet() const { return Id.IsValid() || Path.IsValid(); }
	UObject *Resolve() const;

	template <typename T>
	T *ResolveAs() const { return Cast<T>(Resolve()); }
};

/** One weapon's or ring's carried attachment. The holder and an evolution's item are saved as refs; the saved Attached has its evolution pointer cleared. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCarriedAttachment
{
	GENERATED_BODY()

	UPROPERTY()
	FSavedAssetRef Holder;

	/** The owned item the attachment sits on; invalid in saves made before it (then matched by Holder). */
	UPROPERTY()
	FGuid GearID;

	UPROPERTY()
	FRuntimeAttachedItem Attached;

	/** The item's stone socket as the fight left it. */
	UPROPERTY()
	FRuntimeAttachedItem StoneSocket;

	UPROPERTY()
	FSavedAssetRef EvolutionItem;
};

/** FCarriedGearState without pointers (D-059). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCarriedGear
{
	GENERATED_BODY()

	UPROPERTY()
	bool bCarried = false;

	UPROPERTY()
	TArray<FSavedCarriedAttachment> Attachments;

	UPROPERTY()
	bool bHasPrimaryEvolution = false;

	/** Item cleared; the ref below carries it. */
	UPROPERTY()
	FEvolutionAttachment PrimaryEvolution;

	UPROPERTY()
	FSavedAssetRef PrimaryEvolutionItem;

	static FSavedCarriedGear Make(const FCarriedGearState &Carried);
	FCarriedGearState Restore() const;
};

/** Carried HP/EP, crystal wear and absorption are written only with a saved run (B-208, Q-090). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedPartyMember
{
	GENERATED_BODY()

	UPROPERTY()
	FSavedAssetRef CharacterData;

	UPROPERTY()
	FSoftClassPath PawnClass;

	UPROPERTY()
	ECombatRow PreferredRow = ECombatRow::Middle;

	UPROPERTY()
	int32 PreferredColumn = PartyConstants::UNSET_FORMATION;

	UPROPERTY()
	bool bPlayerControlled = true;

	/** B-346 / B-348: the AI seat's difficulty (restored only when the member is an AI seat). */
	UPROPERTY()
	EAIDifficulty AISeatDifficulty = EAIDifficulty::Medium;

	/** The head-start pillar allocation (FPartyMember::HeadStart*). */
	UPROPERTY()
	int32 HeadStartMind = 0;

	UPROPERTY()
	int32 HeadStartBody = 0;

	UPROPERTY()
	int32 HeadStartSpirit = 0;

	/** The levels kept from the last run (FPartyMember::Kept*). (D-237) */
	UPROPERTY()
	int32 KeptMind = 0;

	UPROPERTY()
	int32 KeptBody = 0;

	UPROPERTY()
	int32 KeptSpirit = 0;

	UPROPERTY()
	bool bHasKeptLevels = false;

	/** The member is in Broken Darkness (persistent until reverted, Q-348b), and the run's strain (written only with a saved run, like the carried vitals). */
	UPROPERTY()
	bool bBrokenDarkness = false;

	UPROPERTY()
	float RunStrain = 0.0f;

	/** A character found in the trial; written only with a saved run. */
	UPROPERTY()
	bool bRunOnly = false;

	/** D-291: a companion on the party's bench (UParty::Bench), not in the party. */
	UPROPERTY()
	bool bBenched = false;

	UPROPERTY()
	FGuid RunWeapon;

	UPROPERTY()
	FGuid RunRing;

	/** The member apart from other copies of its character, and whether the pool keys it by that id. */
	UPROPERTY()
	FGuid MemberId;

	UPROPERTY()
	bool bKeyedByMember = false;

	/** The member's chosen guard and the weapon it put away (FPartyMember::GuardStyle / GuardWeaponId). (D-170) */
	UPROPERTY()
	EGuardStyle GuardStyle = EGuardStyle::Weapon;

	UPROPERTY()
	FGuid GuardWeaponId;

	/** Which element colours the member's landed-parry effect (FPartyMember::ParryElementPriority). (D-170) */
	UPROPERTY()
	EParryElementPriority ParryElementPriority = EParryElementPriority::Weapon;

	/** The player's new-game picks (FPartyMember::Picks). Set: the load builds the character from them (CharacterData then holds the built copy's transient path, which is not read). (D-228) */
	UPROPERTY()
	FPlayerPicks Picks;

	/** A recruit's worn spirit (FPartyMember). (D-238) */
	UPROPERTY()
	FName SpiritForm;

	UPROPERTY()
	EPlayerBaseForm SpiritBody = EPlayerBaseForm::Manny;

	// D-221

	UPROPERTY()
	int32 CurrentHP = PartyConstants::NO_CARRIED_VITALS;

	UPROPERTY()
	int32 CurrentEP = PartyConstants::NO_CARRIED_VITALS;

	UPROPERTY()
	FSavedCarriedGear CarriedGear;

	/** Plain values (no pointers), saved as the fight left it. */
	UPROPERTY()
	FCarriedAbsorptionState CarriedAbsorption;
};

/** A counted crystal stack. Gem or stone follows from the type (UPoolSubsystem::AddCrystalToPool). Above FSavedRun,
 *  which holds some (B-439b). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCrystalStack
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Type = 0;

	UPROPERTY()
	EItemTier Tier = EItemTier::F_Tier;

	UPROPERTY()
	int32 Count = 0;

	/** A StatStone's sub-stat (ESubStat); ESubStat::None otherwise (and for a stack saved before the field existed, so a gem never reads back with a sub-stat). (D-142) */
	UPROPERTY()
	uint8 StoneStat = static_cast<uint8>(ESubStat::None);
};

/** D-297.2: one pouch's items waiting in home storage during a run (UPoolSubsystem::GetRunHomeHold). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedHomeHold
{
	GENERATED_BODY()

	UPROPERTY()
	FName PouchKey;

	UPROPERTY()
	TArray<FSavedCrystalStack> Stacks;

	/** S-73: what the run brought into this pouch from home storage (UPoolSubsystem::GetRunStoragePull); the unused goes back at run end. */
	UPROPERTY()
	TArray<FSavedCrystalStack> FromStorage;
};

/** A Broken Darkness element's spell pool in a custom loadout. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCustomBDPool
{
	GENERATED_BODY()

	/** ESpellElement. */
	UPROPERTY()
	uint8 Element = 0;

	UPROPERTY()
	TArray<FSavedAssetRef> Spells;
};

/** One entry of a worn-gear record (FLoadoutSlot): the owned piece and its set's off hand. (D-221) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedWornEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid GearID;

	UPROPERTY()
	FGuid OffHandID;

	/** The entry's skill picks, one ref per slot (an unset ref is an empty slot). (D-224) */
	UPROPERTY()
	TArray<FSavedAssetRef> Abilities;

	/** The entry's spell picks, one ref per slot. (D-224) */
	UPROPERTY()
	TArray<FSavedAssetRef> Spells;
};

/** One character's worn-gear record (FWornGear), by owned GUID; the wheel pick moved here from FSavedPartyMember. (D-221) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedWornGear
{
	GENERATED_BODY()

	UPROPERTY()
	FName Character;

	/** In the WornGearLayout places (an empty entry keeps its place). */
	UPROPERTY()
	TArray<FSavedWornEntry> Equipment;

	UPROPERTY()
	FGuid ActiveGearID;

	UPROPERTY()
	FGuid EvolutionID;

	UPROPERTY()
	TArray<FSavedAssetRef> EvolutionSpells;

	UPROPERTY()
	TArray<FGuid> Apparel;

	UPROPERTY()
	TArray<FSavedAssetRef> InnateSpells;

	UPROPERTY()
	TArray<FSavedCustomBDPool> BDSpellPools;

	UPROPERTY()
	EFieldSkillSource FieldSkillSource = EFieldSkillSource::Innate;

	UPROPERTY()
	EFieldMovementType FieldSkillType = EFieldMovementType::Dash;

	UPROPERTY()
	int32 FieldAttackIndex = FieldSkillRules::FIRST_FIELD_ATTACK_INDEX;

	UPROPERTY()
	bool bFieldAttackPicked = false;
};

/** One piece's run mark (UPoolSubsystem's FPoolRunMark) and its home state, pointers as refs. (Q-314) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedRunMark
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid GearID;

	UPROPERTY()
	bool bRunOnly = false;

	/** S-19: an older save has none, so its bought pieces count as found. */
	UPROPERTY()
	bool bBought = false;

	UPROPERTY()
	bool bOnRun = false;

	/** The home attachment with its evolution pointer cleared (HomeEvolution holds it), as FSavedGearDetail does. */
	UPROPERTY()
	FRuntimeAttachedItem HomeAttached;

	UPROPERTY()
	FSavedAssetRef HomeEvolution;

	/** One ref per spell slot, an empty slot as an unset ref. */
	UPROPERTY()
	TArray<FSavedAssetRef> HomeSpells;

	UPROPERTY()
	int32 HomeDurability = 0;
};

/** CS-5 (audit clash 5): one character's run levels (UTrialRunSubsystem::RunLevels and UnspentLevels). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedRunLevels
{
	GENERATED_BODY()

	UPROPERTY()
	FName CharacterKey;

	UPROPERTY()
	int32 Mind = 0;

	UPROPERTY()
	int32 Body = 0;

	UPROPERTY()
	int32 Spirit = 0;

	/** Levels bought from a vendor this run (its rising price, D-102). */
	UPROPERTY()
	int32 Purchases = 0;

	/** Over-cap points per pillar. (D-157) */
	UPROPERTY()
	int32 OverMind = 0;

	UPROPERTY()
	int32 OverBody = 0;

	UPROPERTY()
	int32 OverSpirit = 0;

	/** Dropped levels not yet placed (B-223b). */
	UPROPERTY()
	int32 Unspent = 0;
};

/** The trial run as the last fight's exit left it; reloading resumes it. (Q-090, Q-208) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedRun
{
	GENERATED_BODY()

	UPROPERTY()
	bool bHasRun = false;

	UPROPERTY()
	FSavedAssetRef Trial;

	UPROPERTY()
	int32 RunSeed = 0;

	UPROPERTY()
	int32 VariationIndex = INDEX_NONE;

	/** ETrialDifficulty. */
	UPROPERTY()
	uint8 Difficulty = 0;

	UPROPERTY()
	TArray<FName> BeatenEncounters;

	UPROPERTY()
	TMap<FName, FText> FoundFeatures;

	UPROPERTY()
	TArray<FSavedAssetRef> RunMemories;

	/** The run's Gold rides with the run (never banked into the wallet). (Q-208) */
	UPROPERTY()
	int32 RunGold = 0;

	/** The Pause menu's Items found and run time. An older save has no such fields and reads 0, a fresh count: no save version bump (as B-170e). */
	UPROPERTY()
	int32 ItemsFound = 0;

	UPROPERTY()
	double RunSeconds = 0.0;

	/** The run's party wipes and losses to the main boss, and the last rest spot used. (D-155) */
	UPROPERTY()
	int32 Wipes = 0;

	UPROPERTY()
	int32 MainBossLosses = 0;

	UPROPERTY()
	FName LastRestSpot;

	/** The run's Prisms dropped at a fight, and that fight's map teams. (D-160) */
	UPROPERTY()
	int32 DroppedPrisms = 0;

	/** OBSOLETE (B-362c): no longer written; delete with the next save bump after PIE. */
	UPROPERTY()
	TArray<FName> DropEncounters;

	/** Where the drop's pickup lies on the trial map; false = the trial's start. (D-160) */
	UPROPERTY()
	bool bDropHasSpot = false;

	UPROPERTY()
	FVector DropSpot = FVector::ZeroVector;

	/** The run's reward tally, paid at its end. */
	UPROPERTY()
	int32 TallyHubGold = 0;

	UPROPERTY()
	int32 TallyGearEssence = 0;

	UPROPERTY()
	int32 TallySkillEssence = 0;

	/** The run's boss was beaten, so a resumed run's end still gets the boss bonus. */
	UPROPERTY()
	bool bTallyBossBeaten = false;

	/** The beaten mini-bosses (each a rest spot) and the revivals per mini-boss encounter (Q-187b). */
	UPROPERTY()
	TArray<FName> BeatenMiniBosses;

	UPROPERTY()
	TMap<FName, int32> EncounterRevivals;

	/** The run layer was open; its marks follow, so a resumed run keeps its found gear run-only and puts home gear back as it left home. */
	UPROPERTY()
	bool bHasRunLayer = false;

	UPROPERTY()
	TArray<FSavedRunMark> RunMarks;

	/** The items held when the run began (UPoolSubsystem::GetRunStartItems), so a resumed run that is quit still loses its finds. */
	UPROPERTY()
	bool bHasRunStartItems = false;

	UPROPERTY()
	TArray<FSavedCrystalStack> RunStartItems;
	/** The run party's worn-gear records as the run began; a quit puts them back. (D-219) */
	UPROPERTY()
	TArray<FSavedWornGear> RunStartWornGear;

	/** The members whose innate spells the Gate kit set this run; any ending gives theirs back. (D-288, no bump: an older save gives none back) */
	UPROPERTY()
	TArray<FName> RunInnatePicks;

	/** The run supply not used yet (UPoolSubsystem::GetRunSupplyItems), taken back when the run ends. (Q-S6d, no bump: an older save takes none back) */
	UPROPERTY()
	TArray<FSavedCrystalStack> RunSupplyItems;

	/** The items held at home this run, put back in their pouches when it ends. (D-297.2, no bump: an older save holds none) */
	UPROPERTY()
	TArray<FSavedHomeHold> RunHomeHold;

	/** CS-5 (no version bump: a save without it resumes with no run levels, as before): each character's levels
	 *  earned this run, its vendor purchases, over-cap points and waiting levels. */
	UPROPERTY()
	TArray<FSavedRunLevels> RunLevels;
};

USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedParty
{
	GENERATED_BODY()

	UPROPERTY()
	bool bHasParty = false;

	/** OBSOLETE (S-101): read only from older saves; its binary form failed to load in the packaged game. */
	UPROPERTY()
	FText DisplayName;

	/** S-101: the party's name as FTextStringHelper's export string (localized format kept), which reads the same in every build. */
	UPROPERTY()
	FString DisplayNameExport;

	UPROPERTY()
	bool bLetAIFinish = false;

	UPROPERTY()
	TArray<FSavedPartyMember> Members;
};

/** One banked balance: an ECurrencyType, its essence sub-key, the amount. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedBalance
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Currency = 0;

	UPROPERTY()
	uint8 SubKey = 0;

	UPROPERTY()
	int32 Amount = 0;
};

/** The player's banked currencies. Gold is never banked (CurrencySystem.md), so it is not here. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedWallet
{
	GENERATED_BODY()

	UPROPERTY()
	bool bHasWallet = false;

	UPROPERTY()
	TArray<FSavedBalance> Balances;
};

/** The rest of an owned weapon or ring: its attached crystal or evolution, the spells on it and its rolls. Pointers are saved as refs; the saved Attached has its evolution pointer cleared. (D-059) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedGearDetail
{
	GENERATED_BODY()

	UPROPERTY()
	FRuntimeAttachedItem Attached;

	/** The stone socket (an augment stone carries only its FCrystalId, no asset pointer). (D-141) */
	UPROPERTY()
	FRuntimeAttachedItem StoneSocket;

	/** Granted already built, and whether its own crystal may come out. (D-231) */
	UPROPERTY()
	bool bPrebuilt = false;

	UPROPERTY()
	bool bCrystalRemovable = false;

	/** A Gate starting set's weapon (D-305). New tagged field: an older save reads false; the next run start's kit reset sets it again. */
	UPROPERTY()
	bool bGateStarter = false;

	/** OBSOLETE (D-224, B-517; deleted in stage 6): an owned piece holds no picks now (FSavedWornEntry has them).
	 *  B-351 (D-145): a weapon's skill-slot picks, one ref per slot (an unset ref = the built-in), and whether its
	 *  one list is active. Empty for an adapter. */
	UPROPERTY()
	TArray<FSavedAssetRef> SkillPicks;

	UPROPERTY()
	bool bSkillSlotsActive = false;

	UPROPERTY()
	FSavedAssetRef EvolutionItem;

	/** This and the two spell fields below are written for an adapter only; a weapon gives no spells (D-027), so its spells are not saved. (Q-098) */
	UPROPERTY()
	TArray<FSavedAssetRef> AssignedSpells;

	/** OBSOLETE (D-224, B-517; deleted in stage 6), as SkillPicks.
	 *  B-351d (D-145): the crystal's one spell list, one ref per slot (unset = the built-in), and whether it is active.
	 *  New tagged fields: an older save reads them as empty / false (the old merge), so no version bump. */
	UPROPERTY()
	TArray<FSavedAssetRef> SpellPicks;

	UPROPERTY()
	bool bSpellSlotsActive = false;

	UPROPERTY()
	FEquipmentStatBonus StatBonus;

	UPROPERTY()
	FResistanceBonus ResistanceBonus;

	UPROPERTY()
	int32 StatPool = 0;

	UPROPERTY()
	int32 StatMaxPool = 0;

	UPROPERTY()
	int32 ResistancePool = 0;

	UPROPERTY()
	int32 ResistanceMaxPool = 0;

	/** An apparel piece's rolled bonus line. Added with no version bump: an older save loads none. (D-208) */
	UPROPERTY()
	FApparelBonusLine ApparelBonusLine;
};

/** An owned gear or skill instance. InstanceID is the weapon/ring PersistentID or the
 *  spell/ability/evolution InstanceID. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedOwnedItem
{
	GENERATED_BODY()

	UPROPERTY()
	FSavedAssetRef Def;

	UPROPERTY()
	FGuid InstanceID;

	UPROPERTY()
	EItemTier Tier = EItemTier::F_Tier;

	UPROPERTY()
	EItemQuality Quality = EItemQuality::F_Quality;

	UPROPERTY()
	int32 Durability = 0;

	/** Weapons and rings only. */
	UPROPERTY()
	FSavedGearDetail Gear;
};

/** A piece of shared gear and the character wearing it (UPoolSubsystem::GetCharacterKey). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedWearer
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid GearID;

	UPROPERTY()
	FName Character;
};

/** A set kept in the inventory (UPoolSubsystem::LinkGearSet): its main hand and off hand. (D-059) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedGearSet
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid MainHand;

	UPROPERTY()
	FGuid OffHand;
};

/** One custom loadout; each piece by its owned GUID and asset, the rest by asset. An adapter's spells ride on the adapter itself (FSavedGearDetail). (D-111) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCustomLoadout
{
	GENERATED_BODY()

	UPROPERTY()
	FString Name;

	/** ECharacterClass. */
	UPROPERTY()
	uint8 RequiredClass = 0;

	UPROPERTY()
	bool bShowPrimary = true;

	/** EPrimarySlotType; PrimaryAsset is the weapon, adapter or evolution it names. */
	UPROPERTY()
	uint8 PrimarySlotType = 0;

	UPROPERTY()
	FSavedAssetRef PrimaryAsset;

	UPROPERTY()
	FGuid PrimaryInstance;

	UPROPERTY()
	TArray<FSavedAssetRef> PrimaryAbilities;

	UPROPERTY()
	TArray<FSavedAssetRef> EvolutionSpells;

	/** ESecondarySlotType. */
	UPROPERTY()
	uint8 SecondarySlotType = 0;

	UPROPERTY()
	FSavedAssetRef SecondaryWeapon;

	UPROPERTY()
	FGuid SecondaryInstance;

	UPROPERTY()
	TArray<FSavedAssetRef> SecondaryAbilities;

	/** Each weapon set's off hand (dual wield), by asset and owned GUID; empty for a weapon alone. (D-209) */
	UPROPERTY()
	FSavedAssetRef PrimaryOffHand;

	UPROPERTY()
	FGuid PrimaryOffHandInstance;

	UPROPERTY()
	FSavedAssetRef SecondaryOffHand;

	UPROPERTY()
	FGuid SecondaryOffHandInstance;

	/** Each entry's skill and spell picks by piece (FSavedLoadout::EntryPicks). (D-224) */
	UPROPERTY()
	TArray<FSavedWornEntry> EntryPicks;

	/** A Resonator's adapter loadout, in order; AdapterInstances matches it index for index. */
	UPROPERTY()
	TArray<FSavedAssetRef> Adapters;

	UPROPERTY()
	TArray<FGuid> AdapterInstances;

	UPROPERTY()
	TArray<FSavedAssetRef> InnateSpells;

	UPROPERTY()
	TArray<FSavedCustomBDPool> BDSpellPools;

	/** Apparel worn with this loadout, and each piece's owned instance. (D-164) */
	UPROPERTY()
	TArray<FSavedAssetRef> Apparel;

	UPROPERTY()
	TArray<FGuid> ApparelInstances;
};

/** One character's custom loadouts (UPoolSubsystem::GetCharacterKey). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCharacterLoadouts
{
	GENERATED_BODY()

	UPROPERTY()
	FName Character;

	UPROPERTY()
	TArray<FSavedCustomLoadout> Loadouts;
};

/** One character's learned skills (present once banked, even when empty). (Q-316b) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCharacterSkills
{
	GENERATED_BODY()

	UPROPERTY()
	FName Character;

	UPROPERTY()
	TArray<FSavedOwnedItem> Spells;

	UPROPERTY()
	TArray<FSavedOwnedItem> Abilities;
};

/** One character's pouch. (D-117) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedPouch
{
	GENERATED_BODY()

	UPROPERTY()
	FName Character;

	/** Everything carried, one entry per kind (no limit since D-250). */
	UPROPERTY()
	TArray<FSavedCrystalStack> Stacks;

	UPROPERTY()
	int32 SlotCount = 0;

	/** The fight-item pick, in pick order, as indexes into Stacks. (D-250) */
	UPROPERTY()
	TArray<int32> FightItemStacks;
};

/** A character's minted class default kit, place for place (UPoolSubsystem::MintClassDefaultKit). (D-221) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedClassDefaultKit
{
	GENERATED_BODY()

	UPROPERTY()
	FName CharacterKey;

	UPROPERTY()
	TArray<FGuid> Pieces;

	UPROPERTY()
	TArray<FGuid> OffHands;

	UPROPERTY()
	TArray<FGuid> Apparel;
};

/** One place of a Gate starting kit: the piece (empty keeps the place) and its slotted skills. (D-288) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedStartKitPiece
{
	GENERATED_BODY()

	UPROPERTY()
	FSavedAssetRef Piece;

	UPROPERTY()
	TArray<FSavedAssetRef> SkillPicks;

	/** S-33f step 2 (D-293.1; no bump: an older save has none): the set's off hand and the gem in its crystal socket (Count unused). */
	UPROPERTY()
	FSavedAssetRef OffHand;

	UPROPERTY()
	FSavedCrystalStack Crystal;
};

/** A member's Gate starting kit (UTrialRunSubsystem::SetStartKit). (D-288) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedStartKit
{
	GENERATED_BODY()

	UPROPERTY()
	FName CharacterKey;

	UPROPERTY()
	TArray<FSavedStartKitPiece> Pieces;

	UPROPERTY()
	int32 ActiveIndex = 0;

	UPROPERTY()
	TArray<FSavedAssetRef> InnateSpellPicks;

	/** Q-S6b: the picked item kinds, in order (Count unused). No bump: an older save picks none. */
	UPROPERTY()
	TArray<FSavedCrystalStack> ItemPicks;
};

/** What the portal shop sold a member for the next run (UTrialRunSubsystem::PortalBuys). (D-289) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedPortalBuys
{
	GENERATED_BODY()

	UPROPERTY()
	FName CharacterKey;

	UPROPERTY()
	int32 Mind = 0;

	UPROPERTY()
	int32 Body = 0;

	UPROPERTY()
	int32 Spirit = 0;

	UPROPERTY()
	TArray<FSavedAssetRef> Gear;
};

/** One character's picked infusion look for one look key (an element, or Ice). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedInfusionLookPick
{
	GENERATED_BODY()

	UPROPERTY()
	FName Character;

	UPROPERTY()
	FName LookKey;

	UPROPERTY()
	FSoftObjectPath Look;

	/** The place it is worn in. None: a B-626c save's pick, worn in all three places on load. (D-279) */
	UPROPERTY()
	EInfusionLookKind Place = EInfusionLookKind::None;
};

/** UPoolSubsystem's owned items. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedPool
{
	GENERATED_BODY()

	/** Who wears each piece of the shared armoury. */
	UPROPERTY()
	TArray<FSavedWearer> Wearers;

	/** Who owns each piece (GearID -> character). Empty in an older save: each piece goes to its wearer, else the party leader, at the next draw. (D-117) */
	UPROPERTY()
	TArray<FSavedWearer> Owners;

	/** Characters whose starting gear is already in the pool (it isn't banked twice). */
	UPROPERTY()
	TArray<FName> BankedCharacters;

	/** Owned weapons and adapters in one list; the kind follows from the asset. (D-110) */
	UPROPERTY()
	TArray<FSavedOwnedItem> Gear;

	UPROPERTY()
	TArray<FSavedOwnedItem> Evolutions;

	UPROPERTY()
	TArray<FSavedOwnedItem> Spells;

	UPROPERTY()
	TArray<FSavedOwnedItem> Abilities;

	/** Storage (D-097): crystals and stones not carried. */
	UPROPERTY()
	TArray<FSavedCrystalStack> Crystals;

	/** Each character's pouch. (D-117) */
	UPROPERTY()
	TArray<FSavedPouch> Pouches;

	/** Characters whose starting items are already carried or stored. */
	UPROPERTY()
	TArray<FName> BankedItemCharacters;

	/** Found gear kept as hub gear. (D-221) */
	UPROPERTY()
	TArray<FGuid> HubGear;

	/** Pairs kept as one piece in the inventory. */
	UPROPERTY()
	TArray<FSavedGearSet> GearSets;

	/** The evolutions bonded to their character. (D-285) */
	UPROPERTY()
	TArray<FGuid> BondedEvolutions;

	/** B-511 (D-221, no bump: a save without it mints the kits again at the next trial start). */
	UPROPERTY()
	TArray<FSavedClassDefaultKit> ClassDefaultKits;

	/** D-288 (no bump: a save without it starts runs from the class kits until a Gate kit is set). In the pool so an own save keeps its own kits under a host's copy. */
	UPROPERTY()
	TArray<FSavedStartKit> StartKits;

	/** D-289 (no bump: an older save has none). In the pool beside the Gate kits. */
	UPROPERTY()
	TArray<FSavedPortalBuys> PortalBuys;

	/** Each character's custom loadouts. */
	UPROPERTY()
	TArray<FSavedCharacterLoadouts> CustomLoadouts;

	/** What each character wears now. (D-221) */
	UPROPERTY()
	TArray<FSavedWornGear> WornGear;

	/** Gear definition key -> the highest tier a run-only copy of it reached. (D-097) */
	UPROPERTY()
	TMap<FName, EItemTier> UpgradeMemory;

	/** Each character's learned skills. */
	UPROPERTY()
	TArray<FSavedCharacterSkills> CharacterSkills;

	/** Each hub list kept aside while a run uses its run list (UPoolSubsystem::GetRunStartSkills). (D-224) */
	UPROPERTY()
	TArray<FSavedCharacterSkills> RunStartSkills;

	/** The owned infusion looks. */
	UPROPERTY()
	TArray<FSoftObjectPath> OwnedInfusionLooks;

	/** Each character's picked look per look key. */
	UPROPERTY()
	TArray<FSavedInfusionLookPick> InfusionLookPicks;

	int32 Num() const
	{
		int32 Carried = 0;
		for (const FSavedPouch &Pouch : Pouches)
		{
			Carried += Pouch.Stacks.Num();
		}
		return Gear.Num() + Evolutions.Num() + Spells.Num() + Abilities.Num() + Crystals.Num() + Carried;
	}
};

/** Each character form's loadout-match meter, by form asset name (0..1; 1 = unlocked). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedForms
{
	GENERATED_BODY()

	UPROPERTY()
	TMap<FName, float> Progress;

	/** The worn skin's form asset name (None: no skin). */
	UPROPERTY()
	FName WornForm;

	/** EPlayerBaseForm as a byte (0 Manny, 1 Quinn). */
	UPROPERTY()
	uint8 BaseForm = 0;

	/** The current outfit, one soft path per EOutfitSlot (empty in an older save: no outfit). */
	UPROPERTY()
	TArray<FSoftObjectPath> CurrentOutfit;
};

/** One hidden quest's progress (MemoryCatalogue §3.6): steps done are kept across runs. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedQuestProgress
{
	GENERATED_BODY()

	UPROPERTY()
	FName QuestId;

	UPROPERTY()
	int32 StepsDone = 0;

	UPROPERTY()
	bool bFinished = false;

	/** When this player found it (higher = newer), for the journal's newest-first order. (Q-397) */
	UPROPERTY()
	int32 FoundOrder = 0;
};

/** This player's hidden quests (save v25). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedHiddenQuests
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FSavedQuestProgress> Quests;

	/** The quest this player tracks (none: NAME_None; an older save tracks none, no version bump). */
	UPROPERTY()
	FName TrackedQuest;
};

/** The curses this player holds (save v26); they last across runs until removed. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCurses
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FName> Held;

	/** Lifted before (Q-378 changed: a lifted curse can be regained; this list feeds logging and WasLifted). */
	UPROPERTY()
	TArray<FName> Lifted;

	/** D-296.1: battles or runs left on a counted brand once one has passed (an older save: none passed). */
	UPROPERTY()
	TMap<FName, int32> CountsLeft;
};

/** One hidden counter's count for a character (None: all characters). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCounter
{
	GENERATED_BODY()

	UPROPERTY()
	FName Counter;

	UPROPERTY()
	FName Character;

	UPROPERTY()
	int32 Count = 0;
};

/** This player's hidden counters (save v27); they keep counting across runs. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedCounters
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FSavedCounter> Counts;
};

/** A lore entry the journal kept. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedLore
{
	GENERATED_BODY()

	UPROPERTY()
	FName LoreId;

	UPROPERTY()
	FText Title;

	UPROPERTY()
	FText Body;

	/** B-463c (no version bump: an older save loads empty / Inscription). */
	UPROPERTY()
	FText Place;

	/** ELoreKind as its byte. */
	UPROPERTY()
	uint8 Kind = 0;
};

/** This player's memory journal (save v28; it was transient before): memories in order with where each came from (EMemorySource as a byte), lore, V lines heard, conversations played. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedJournal
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FSavedAssetRef> Memories;

	UPROPERTY()
	TArray<uint8> Sources;

	UPROPERTY()
	TArray<FSavedLore> Lore;

	UPROPERTY()
	TArray<FName> HeardVLines;

	UPROPERTY()
	TArray<FName> PlayedConversations;

	/** Where each memory was found, parallel to Memories. */
	UPROPERTY()
	TArray<FText> MemoryPlaces;

	/** Memory and lore ids not opened in the journal yet. */
	UPROPERTY()
	TArray<FName> NewEntries;
};

/** The player's own settings (the settings save, D-024's screen later). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedSettings
{
	GENERATED_BODY()

	/** ETurnViewStyle; 1 = Over the Shoulder, the default since B-600g (Q-600g; it was 0, Centred Wide, D-074). */
	UPROPERTY()
	uint8 TurnViewStyle = 1;

	/** The player picked TurnViewStyle since B-600g. */
	UPROPERTY()
	bool bTurnViewStylePicked = false;

	/** Hide the End Turn button; false = shown, the default. An older save has no such field and reads false, which is the default: no save version bump. */
	UPROPERTY()
	bool bHideEndTurnButton = false;

	/** "Switch to the weapon of the skill you use": the battle menu offers the other weapon's skills too, and using one makes that weapon active. (D-207) */
	UPROPERTY()
	bool bSwitchToSkillWeapon = true;
	/** EScreenShakeLevel; 0 = Full, the default. An older save has no such field and reads 0, the default: no save version bump (as B-170e). (D-190) */
	UPROPERTY()
	uint8 ScreenShake = 0;

	/** Camera movement in fights off (the motion-sickness switch: one still view, no cinematics when they follow the movement); false = moving, the default. (D-190, D-078) */
	UPROPERTY()
	bool bFightCameraStill = false;

	/** The fight's Intel key (V / R3) opens and closes; false = Cycle (party, then enemies, then close), the default. An older save reads false: no bump. (D-262) */
	UPROPERTY()
	bool bIntelKeyOpenClose = false;

	/** A press confirms what can't be undone (quit, start over) instead of a hold; false = hold, the default. An older save reads false: no bump. (D-190) */
	UPROPERTY()
	bool bPressToConfirm = false;

	/** ETextSizeLevel; 0 = Normal, the default. An older save reads 0: no bump. (D-190) */
	UPROPERTY()
	uint8 TextSize = 0;

	/** "AI finishes my turn when I idle"; false = off, the default. An older save reads false: no bump. (D-190) */
	UPROPERTY()
	bool bAIFinishesIdleTurn = false;

	/** "Element letters on colours"; false = off, the default. An older save reads false: no bump. (D-190) */
	UPROPERTY()
	bool bElementLetters = false;

	/** The fight's turn order runs down the right side; false = a row at the top right, the default. An older save reads false: no bump. (D-264) */
	UPROPERTY()
	bool bTurnOrderColumn = false;

	/** How many turns the turn order shows, the current one included (1 to 6); 0 = the default, 6. An older save reads 0: no bump. (D-264) */
	UPROPERTY()
	uint8 TurnsShown = 0;
};

/** The best rank an aura (EFieldAura as a byte) has reached in an element (ESpellElement as a byte). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedFieldAuraRank
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Aura = 0;

	UPROPERTY()
	uint8 Element = 0;

	UPROPERTY()
	int32 Rank = 0;
};

/** The account's field skill unlocks (UFieldSkillUnlockSubsystem). Added with no version bump: an older 38 loads none, which is right (nothing was unlocked before). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedFieldUnlocks
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FSavedFieldAuraRank> Ranks;
};

/** The Void Market upgrades this player bought (UVoidMarketSubsystem, D-288). Added with no version bump: an older save loads none bought, which is right. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FSavedVoidMarket
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FName> Bought;
};

/** Everything one save slot holds. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FWoRSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	FSavedParty Party;

	UPROPERTY()
	FSavedWallet Wallet;

	UPROPERTY()
	FSavedPool Pool;

	UPROPERTY()
	FSavedRun Run;

	UPROPERTY()
	FSavedForms Forms;

	UPROPERTY()
	FSavedHiddenQuests HiddenQuests; // B-377

	UPROPERTY()
	FSavedCurses Curses; // B-378

	UPROPERTY()
	FSavedCounters Counters; // B-379

	UPROPERTY()
	FSavedJournal Journal; // B-377b

	UPROPERTY()
	FSavedSettings Settings; // B-398

	UPROPERTY()
	FSavedFieldUnlocks FieldUnlocks; // B-214b

	UPROPERTY()
	FSavedVoidMarket VoidMarket; // D-288

	/** Time played, in seconds, for the title's Continue line. Added with no version bump: an older 38 loads 0. */
	UPROPERTY()
	double PlaySeconds = 0.0;

	/** The fingerprint of the test set last applied to this save (WoRTestSet::GetFingerprint). Added with no version bump: an older 45 loads empty, so the set applies once. */
	UPROPERTY()
	FString AppliedTestSet;
};
