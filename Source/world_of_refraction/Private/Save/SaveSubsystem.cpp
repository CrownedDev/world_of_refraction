// SaveSubsystem.cpp

#include "Save/SaveSubsystem.h"
#include "Misc/PackageName.h"
#include "Save/CoopCheckpoint.h"
#include "Equipment/Crystals/FFusionId.h" // FusionRules::RETIRED (B-352)
#include "Save/WoRSaveGame.h"
#include "Combat/Camera/CombatCameraTypes.h" // ETurnViewStyle (B-398)
#include "UI/Settings/TextSizeSetting.h" // B-453d
#include "UI/Combat/Battle/BattleHUDView.h" // B-590: the turns-shown range
#include "Character/CharacterData.h"
#include "Character/PlayerBuild.h" // B-554
#include "Misc/ConfigCacheIni.h" // B-554: the last played slot
#include "Character/Forms/CharacterFormSubsystem.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Player/WoRFrontEndGameMode.h"
#include "Player/WoRPlayerState.h"
#include "WoRAuthority.h"
#include "GameFramework/GameStateBase.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Equipment/Crystals/StatStone.h"
#include "Skills/Definitions/SpellData.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryComponent.h"
#include "UObject/UObjectIterator.h"
#include "Field/FieldSkillUnlockSubsystem.h"
#include "Memory/CurseSubsystem.h"
#include "Memory/HiddenCounterSubsystem.h"
#include "Memory/HiddenQuestSubsystem.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "Memory/MemoryData.h"
#include "Equipment/Apparel/ApparelData.h"
#include "TimerManager.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"
#include "Inventory/ItemTier.h" // TierHelpers (B-234d: the run's upgrade memory)
#include "WoRLog.h"
#include <type_traits> // std::is_same_v (B-351), as InventoryComponent.cpp does

const TCHAR *USaveSubsystem::SLOT_NAME = TEXT("WoR_Main");

namespace
{
	/** The banked scalar currencies (B-333: six of the seven balances; B-361b: Mentor Tokens); Gold is run-only and
	 *  the OBSOLETE EssenceTyped is per key. */
	constexpr ECurrencyType BANKED_SCALARS[] = {ECurrencyType::Prisms, ECurrencyType::Diamond,
												ECurrencyType::GearEssence, // B-550: Skill essence is kept here
												ECurrencyType::ElementalEssence, ECurrencyType::PillarEssence,
												ECurrencyType::MentorTokens};

	UCurrencyComponent *FindLocalWallet(UWorld *World)
	{
		APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
		const AWoRPlayerState *PS = PC && PC->IsLocalController() ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
		return PS ? PS->GetWallet() : nullptr;
	}

	template <typename TEntry>
	FSavedOwnedItem SaveItem(const UObject *Def, const TEntry &Entry, const FGuid &InstanceID)
	{
		FSavedOwnedItem Item;
		Item.Def = FSavedAssetRef::Make(Def);
		Item.InstanceID = InstanceID;
		Item.Tier = Entry.Tier;
		Item.Quality = Entry.Quality;
		return Item;
	}

	/** B-314b: a run mark with its pointers as refs (the evolution as SaveGearDetail keeps it). */
	FSavedRunMark SaveRunMark(const FGuid &GearID, const FPoolRunMark &Mark)
	{
		FSavedRunMark Out;
		Out.GearID = GearID;
		Out.bRunOnly = Mark.bRunOnly;
		Out.bOnRun = Mark.bOnRun;
		Out.HomeAttached = Mark.HomeAttached;
		Out.HomeEvolution = FSavedAssetRef::Make(Mark.HomeAttached.Evolution.Item);
		Out.HomeAttached.Evolution.Item = nullptr;
		for (const USpellData *Spell : Mark.HomeSpells)
		{
			Out.HomeSpells.Add(FSavedAssetRef::Make(Spell));
		}
		Out.HomeDurability = Mark.HomeDurability;
		return Out;
	}

	FPoolRunMark RestoreRunMark(const FSavedRunMark &In)
	{
		FPoolRunMark Mark;
		Mark.bRunOnly = In.bRunOnly;
		Mark.bOnRun = In.bOnRun;
		Mark.HomeAttached = In.HomeAttached;
		if (FusionRules::RETIRED && Mark.HomeAttached.Kind == EAttachedItemKind::Fusion)
		{
			Mark.HomeAttached = FRuntimeAttachedItem(); // B-352 (D-141): as RestoreGearDetail, a retired fusion is an empty socket
		}
		Mark.HomeAttached.Evolution.Item = In.HomeEvolution.IsSet() ? In.HomeEvolution.ResolveAs<UEvolutionItemData>() : nullptr;
		Mark.HomeAttached.Crystal.Id = StatStone::Normalize(Mark.HomeAttached.Crystal.Id); // B-353 (D-142)
		for (const FSavedAssetRef &Ref : In.HomeSpells)
		{
			Mark.HomeSpells.Add(Ref.IsSet() ? Ref.ResolveAs<USpellData>() : nullptr);
		}
		Mark.HomeDurability = In.HomeDurability;
		return Mark;
	}

	/** B-124: a weapon or ring entry's attachment, spells and rolls. */
	template <typename TGearEntry>
	FSavedGearDetail SaveGearDetail(const TGearEntry &Entry)
	{
		FSavedGearDetail Gear;
		Gear.Attached = Entry.AttachedItem;
		Gear.EvolutionItem = FSavedAssetRef::Make(Entry.AttachedItem.Evolution.Item);
		Gear.Attached.Evolution.Item = nullptr;
		Gear.StoneSocket = Entry.StoneSocket; // B-351
		Gear.bPrebuilt = Entry.bPrebuilt;	  // D-231 (B-532)
		Gear.bCrystalRemovable = Entry.bCrystalRemovable;
		if constexpr (std::is_same_v<TGearEntry, FWeaponInventoryEntry>)
		{
			for (const UAbilityData *Pick : Entry.SkillPicks) // B-351 (D-145), one ref per slot
			{
				Gear.SkillPicks.Add(FSavedAssetRef::Make(Pick));
			}
			Gear.bSkillSlotsActive = Entry.bSkillSlotsActive;
		}
		else // B-098 (D-027, Q-098 Crown: deleted): a weapon's spells are not saved; only an adapter's are
		{
			// One ref per spell slot, an empty slot as an unset ref, so slot positions survive.
			for (const USpellData *Spell : Entry.AssignedSpells)
			{
				Gear.AssignedSpells.Add(FSavedAssetRef::Make(Spell));
			}
			for (const USpellData *Pick : Entry.SpellPicks) // B-351d (D-145), one ref per slot
			{
				Gear.SpellPicks.Add(FSavedAssetRef::Make(Pick));
			}
			Gear.bSpellSlotsActive = Entry.bSpellSlotsActive;
		}
		Gear.StatBonus = Entry.StatBonus;
		Gear.ResistanceBonus = Entry.ResistanceBonus;
		Gear.StatPool = Entry.StatPool;
		Gear.StatMaxPool = Entry.StatMaxPool;
		Gear.ResistancePool = Entry.ResistancePool;
		Gear.ResistanceMaxPool = Entry.ResistanceMaxPool;
		return Gear;
	}

	/** B-124: puts the saved detail on a freshly made entry. */
	template <typename TGearEntry>
	void RestoreGearDetail(const FSavedGearDetail &Gear, TGearEntry &Entry)
	{
		Entry.AttachedItem = Gear.Attached;
		if (FusionRules::RETIRED && Entry.AttachedItem.Kind == EAttachedItemKind::Fusion)
		{
			Entry.AttachedItem = FRuntimeAttachedItem(); // B-352 (D-141): a fusion saved by an earlier dev build reads as an empty socket
		}
		Entry.AttachedItem.Evolution.Item = Gear.EvolutionItem.IsSet() ? Gear.EvolutionItem.ResolveAs<UEvolutionItemData>() : nullptr;
		Entry.StoneSocket = Gear.StoneSocket; // B-351
		Entry.bPrebuilt = Gear.bPrebuilt;	  // D-231 (B-532)
		Entry.bCrystalRemovable = Gear.bCrystalRemovable;
		Entry.StoneSocket.Crystal.Id = StatStone::Normalize(Entry.StoneSocket.Crystal.Id);   // B-353 (D-142)
		Entry.AttachedItem.Crystal.Id = StatStone::Normalize(Entry.AttachedItem.Crystal.Id); // B-353: a pre-B-351 stone
		if constexpr (std::is_same_v<TGearEntry, FWeaponInventoryEntry>)
		{
			Entry.SkillPicks.Reset();
			for (const FSavedAssetRef &Ref : Gear.SkillPicks) // B-351 (D-145); a gone ability leaves its slot to the built-in
			{
				Entry.SkillPicks.Add(Ref.IsSet() ? Ref.ResolveAs<UAbilityData>() : nullptr);
			}
			Entry.bSkillSlotsActive = Gear.bSkillSlotsActive;
			// B-098 (D-027, Q-098 Crown: deleted): a loaded weapon holds no spells, not even its asset's defaults.
			Entry.AssignedSpells.Reset();
			Entry.SpellPicks.Reset();
			Entry.bSpellSlotsActive = false;
		}
		else // an adapter's spells
		{
			Entry.SpellPicks.Reset();
			for (const FSavedAssetRef &Ref : Gear.SpellPicks) // B-351d (D-145); a gone spell leaves its slot to the built-in
			{
				Entry.SpellPicks.Add(Ref.IsSet() ? Ref.ResolveAs<USpellData>() : nullptr);
			}
			Entry.bSpellSlotsActive = Gear.bSpellSlotsActive;
			Entry.AssignedSpells.Reset();
			for (const FSavedAssetRef &Ref : Gear.AssignedSpells)
			{
				USpellData *Spell = Ref.IsSet() ? Ref.ResolveAs<USpellData>() : nullptr;
				if (Ref.IsSet() && !Spell)
				{
					UE_LOG(LogWoR, Warning, TEXT("[Save] A saved gear spell %s is gone: its slot stays empty"), *Ref.Path.ToString());
				}
				Entry.AssignedSpells.Add(Spell);
			}
		}
		Entry.StatBonus = Gear.StatBonus;
		Entry.ResistanceBonus = Gear.ResistanceBonus;
		Entry.StatPool = Gear.StatPool;
		Entry.StatMaxPool = Gear.StatMaxPool;
		Entry.ResistancePool = Gear.ResistancePool;
		Entry.ResistanceMaxPool = Gear.ResistanceMaxPool;
	}
}

namespace
{
/** B-311: asset lists to refs and back (a gone asset is dropped). */
template <typename TAsset>
TArray<FSavedAssetRef> SaveLoadoutRefs(const TArray<TAsset *> &Assets)
{
	TArray<FSavedAssetRef> Refs;
	for (const TAsset *Asset : Assets)
	{
		if (Asset)
		{
			Refs.Add(FSavedAssetRef::Make(Asset));
		}
	}
	return Refs;
}

template <typename TAsset>
TArray<TAsset *> RestoreLoadoutRefs(const TArray<FSavedAssetRef> &Refs)
{
	TArray<TAsset *> Assets;
	for (const FSavedAssetRef &Ref : Refs)
	{
		if (TAsset *Asset = Ref.ResolveAs<TAsset>())
		{
			Assets.Add(Asset);
		}
	}
	return Assets;
}

TArray<FSavedAssetRef> SaveLoadoutSpellRefs(const TArray<FSpellRef> &Spells)
{
	return SaveLoadoutRefs(FSpellRef::ExtractSpells(Spells));
}

TArray<FSpellRef> RestoreLoadoutSpellRefs(const TArray<FSavedAssetRef> &Refs)
{
	TArray<FSpellRef> Spells;
	for (USpellData *Spell : RestoreLoadoutRefs<USpellData>(Refs))
	{
		Spells.Emplace(Spell);
	}
	return Spells;
}

/** D-224 (B-517): one worn or loadout entry, its picks one ref per slot (an empty slot kept). */
FSavedWornEntry SaveWornEntry(const FLoadoutSlot &Entry)
{
	FSavedWornEntry Out;
	Out.GearID = Entry.GearID;
	Out.OffHandID = Entry.OffHandID;
	for (const UAbilityData *Pick : Entry.AssignedAbilities)
	{
		Out.Abilities.Add(FSavedAssetRef::Make(Pick));
	}
	for (const USpellData *Pick : Entry.SpellOverrides)
	{
		Out.Spells.Add(FSavedAssetRef::Make(Pick));
	}
	return Out;
}

/** SaveWornEntry's way back; a gone skill leaves its slot empty. */
FLoadoutSlot RestoreWornEntry(const FSavedWornEntry &In)
{
	FLoadoutSlot Entry;
	Entry.GearID = In.GearID;
	Entry.OffHandID = In.OffHandID;
	for (const FSavedAssetRef &Ref : In.Abilities)
	{
		Entry.AssignedAbilities.Add(Ref.IsSet() ? Ref.ResolveAs<UAbilityData>() : nullptr);
	}
	for (const FSavedAssetRef &Ref : In.Spells)
	{
		Entry.SpellOverrides.Add(Ref.IsSet() ? Ref.ResolveAs<USpellData>() : nullptr);
	}
	return Entry;
}

FSavedCustomLoadout SaveCustomLoadout(const FSavedLoadout &Loadout)
{
	FSavedCustomLoadout Saved;
	Saved.Name = Loadout.LoadoutName;
	Saved.RequiredClass = static_cast<uint8>(Loadout.RequiredClass);
	Saved.bShowPrimary = Loadout.bShowPrimary;
	Saved.PrimarySlotType = static_cast<uint8>(Loadout.PrimarySlotType);
	switch (Loadout.PrimarySlotType)
	{
	case EPrimarySlotType::Weapon:
		Saved.PrimaryAsset = FSavedAssetRef::Make(Loadout.PrimaryWeapon);
		Saved.PrimaryInstance = Loadout.PrimaryWeaponInstance;
		break;
	case EPrimarySlotType::Ring:
		Saved.PrimaryAsset = FSavedAssetRef::Make(Loadout.PrimaryRing);
		Saved.PrimaryInstance = Loadout.PrimaryRingInstance;
		break;
	case EPrimarySlotType::Evolution:
		Saved.PrimaryAsset = FSavedAssetRef::Make(Loadout.PrimaryEvolution);
		Saved.PrimaryInstance = Loadout.PrimaryEvolutionInstance;
		break;
	default:
		break;
	}
	Saved.PrimaryAbilities = SaveLoadoutRefs(Loadout.PrimaryWeaponAbilities);
	Saved.EvolutionSpells = SaveLoadoutSpellRefs(Loadout.EvolutionSpells);
	Saved.SecondarySlotType = static_cast<uint8>(Loadout.SecondarySlotType);
	Saved.SecondaryWeapon = FSavedAssetRef::Make(Loadout.SecondaryWeapon);
	Saved.SecondaryInstance = Loadout.SecondaryWeaponInstance;
	Saved.SecondaryAbilities = SaveLoadoutRefs(Loadout.SecondaryWeaponAbilities);
	Saved.PrimaryOffHand = FSavedAssetRef::Make(Loadout.PrimaryOffHandWeapon); // B-477 (D-209)
	Saved.PrimaryOffHandInstance = Loadout.PrimaryOffHandInstance;
	Saved.SecondaryOffHand = FSavedAssetRef::Make(Loadout.SecondaryOffHandWeapon);
	Saved.SecondaryOffHandInstance = Loadout.SecondaryOffHandInstance;
	for (const FResonatorRingSlot &Slot : Loadout.EquippedRings)
	{
		if (Slot.Ring)
		{
			Saved.Adapters.Add(FSavedAssetRef::Make(Slot.Ring));
			Saved.AdapterInstances.Add(Slot.RingInstance);
		}
	}
	for (int32 Index = 0; Index < Loadout.Apparel.Num(); ++Index) // B-380c
	{
		if (Loadout.Apparel[Index])
		{
			Saved.Apparel.Add(FSavedAssetRef::Make(Loadout.Apparel[Index].Get()));
			Saved.ApparelInstances.Add(Loadout.ApparelInstances.IsValidIndex(Index) ? Loadout.ApparelInstances[Index] : FGuid());
		}
	}
	Saved.InnateSpells = SaveLoadoutSpellRefs(Loadout.InnateSpells);
	for (const FSavedBDElementSpellPool &Pool : Loadout.BDSpellPools)
	{
		FSavedCustomBDPool &Out = Saved.BDSpellPools.AddDefaulted_GetRef();
		Out.Element = static_cast<uint8>(Pool.Element);
		Out.Spells = SaveLoadoutSpellRefs(Pool.Spells);
	}
	for (const FLoadoutSlot &Entry : Loadout.EntryPicks)
	{
		Saved.EntryPicks.Add(SaveWornEntry(Entry));
	}
	return Saved;
}

FSavedLoadout RestoreCustomLoadout(const FSavedCustomLoadout &Saved)
{
	FSavedLoadout Loadout;
	Loadout.LoadoutName = Saved.Name;
	Loadout.RequiredClass = static_cast<ECharacterClass>(Saved.RequiredClass);
	Loadout.bShowPrimary = Saved.bShowPrimary;
	Loadout.PrimarySlotType = static_cast<EPrimarySlotType>(Saved.PrimarySlotType);
	Loadout.PrimaryWeapon = Saved.PrimaryAsset.ResolveAs<UWeaponData>();
	Loadout.PrimaryRing = Saved.PrimaryAsset.ResolveAs<URingData>();
	Loadout.PrimaryEvolution = Saved.PrimaryAsset.ResolveAs<UEvolutionItemData>();
	Loadout.PrimaryWeaponInstance = Loadout.PrimaryWeapon ? Saved.PrimaryInstance : FGuid();
	Loadout.PrimaryRingInstance = Loadout.PrimaryRing ? Saved.PrimaryInstance : FGuid();
	Loadout.PrimaryEvolutionInstance = Loadout.PrimaryEvolution ? Saved.PrimaryInstance : FGuid();
	Loadout.PrimaryWeaponAbilities = RestoreLoadoutRefs<UAbilityData>(Saved.PrimaryAbilities);
	Loadout.EvolutionSpells = RestoreLoadoutSpellRefs(Saved.EvolutionSpells);
	Loadout.SecondarySlotType = static_cast<ESecondarySlotType>(Saved.SecondarySlotType);
	Loadout.SecondaryWeapon = Saved.SecondaryWeapon.ResolveAs<UWeaponData>();
	Loadout.SecondaryWeaponInstance = Saved.SecondaryInstance;
	Loadout.SecondaryWeaponAbilities = RestoreLoadoutRefs<UAbilityData>(Saved.SecondaryAbilities);
	Loadout.PrimaryOffHandWeapon = Saved.PrimaryOffHand.ResolveAs<UWeaponData>(); // B-477 (D-209)
	Loadout.PrimaryOffHandInstance = Loadout.PrimaryOffHandWeapon ? Saved.PrimaryOffHandInstance : FGuid();
	Loadout.SecondaryOffHandWeapon = Saved.SecondaryOffHand.ResolveAs<UWeaponData>();
	Loadout.SecondaryOffHandInstance = Loadout.SecondaryOffHandWeapon ? Saved.SecondaryOffHandInstance : FGuid();
	for (int32 Index = 0; Index < Saved.Adapters.Num(); ++Index)
	{
		if (URingData *Ring = Saved.Adapters[Index].ResolveAs<URingData>())
		{
			FResonatorRingSlot &Slot = Loadout.EquippedRings.AddDefaulted_GetRef();
			Slot.Ring = Ring;
			Slot.RingInstance = Saved.AdapterInstances.IsValidIndex(Index) ? Saved.AdapterInstances[Index] : FGuid();
		}
	}
	for (int32 Index = 0; Index < Saved.Apparel.Num(); ++Index) // B-380c
	{
		if (UApparelData *Piece = Saved.Apparel[Index].ResolveAs<UApparelData>())
		{
			Loadout.Apparel.Add(Piece);
			Loadout.ApparelInstances.Add(Saved.ApparelInstances.IsValidIndex(Index) ? Saved.ApparelInstances[Index] : FGuid());
		}
	}
	Loadout.InnateSpells = RestoreLoadoutSpellRefs(Saved.InnateSpells);
	for (const FSavedCustomBDPool &In : Saved.BDSpellPools)
	{
		FSavedBDElementSpellPool &Pool = Loadout.BDSpellPools.AddDefaulted_GetRef();
		Pool.Element = static_cast<ESpellElement>(In.Element);
		Pool.Spells = RestoreLoadoutSpellRefs(In.Spells);
	}
	for (const FSavedWornEntry &In : Saved.EntryPicks)
	{
		Loadout.EntryPicks.Add(RestoreWornEntry(In));
	}
	return Loadout;
}

/** D-221 (B-507): a worn-gear record by owned GUID, its wheel pick included (the pool's and the run's start copy). */
FSavedWornGear SaveWornGearRecord(FName Character, const FWornGear &Worn)
{
	FSavedWornGear Out;
	Out.Character = Character;
	for (const FLoadoutSlot &Entry : Worn.Equipment)
	{
		Out.Equipment.Add(SaveWornEntry(Entry));
	}
	Out.ActiveGearID = Worn.ActiveGearID;
	Out.EvolutionID = Worn.EvolutionID;
	Out.EvolutionSpells = SaveLoadoutRefs(ObjectPtrDecay(Worn.EvolutionSpells));
	Out.Apparel = Worn.Apparel;
	Out.InnateSpells = SaveLoadoutRefs(ObjectPtrDecay(Worn.InnateSpells));
	for (const FBDElementSpellPool &BDPool : Worn.BDSpellPools)
	{
		FSavedCustomBDPool &OutPool = Out.BDSpellPools.AddDefaulted_GetRef();
		OutPool.Element = static_cast<uint8>(BDPool.Element);
		OutPool.Spells = SaveLoadoutRefs(BDPool.Spells);
	}
	Out.FieldSkillSource = Worn.WheelPick.FieldSkill.Source;
	Out.FieldSkillType = Worn.WheelPick.FieldSkill.Type;
	Out.FieldAttackIndex = Worn.WheelPick.FieldAttackIndex;
	Out.bFieldAttackPicked = Worn.WheelPick.bPicked;
	return Out;
}

/** SaveWornGearRecord's way back, by character (a record with no character is dropped). */
TMap<FName, FWornGear> RestoreWornGearRecords(const TArray<FSavedWornGear> &Saved)
{
	TMap<FName, FWornGear> WornGear;
	for (const FSavedWornGear &In : Saved)
	{
		if (In.Character.IsNone())
		{
			continue;
		}
		FWornGear &Worn = WornGear.Add(In.Character);
		for (const FSavedWornEntry &InEntry : In.Equipment)
		{
			Worn.Equipment.Add(RestoreWornEntry(InEntry));
		}
		Worn.ActiveGearID = In.ActiveGearID;
		Worn.EvolutionID = In.EvolutionID;
		Worn.EvolutionSpells.Append(RestoreLoadoutRefs<USpellData>(In.EvolutionSpells));
		Worn.Apparel = In.Apparel;
		Worn.InnateSpells.Append(RestoreLoadoutRefs<USpellData>(In.InnateSpells));
		for (const FSavedCustomBDPool &InPool : In.BDSpellPools)
		{
			FBDElementSpellPool &BDPool = Worn.BDSpellPools.AddDefaulted_GetRef();
			BDPool.Element = static_cast<ESpellElement>(InPool.Element);
			BDPool.Spells = RestoreLoadoutRefs<USpellData>(InPool.Spells);
		}
		Worn.WheelPick.FieldSkill.Source = In.FieldSkillSource;
		Worn.WheelPick.FieldSkill.Type = In.FieldSkillType;
		Worn.WheelPick.FieldAttackIndex = In.FieldAttackIndex;
		Worn.WheelPick.bPicked = In.bFieldAttackPicked;
	}
	return WornGear;
}
}

void USaveSubsystem::Initialize(FSubsystemCollectionBase &Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UPartySessionSubsystem>();
	Collection.InitializeDependency<UPoolSubsystem>();
	Collection.InitializeDependency<UTrialRunSubsystem>();

	SaveGame = NewObject<UWoRSaveGame>(this);
	PlayClock = FPlatformTime::Seconds();
	UGameInstance *GI = GetGameInstance();
	LocalPlayerAddedHandle = GI->OnLocalPlayerAddedEvent.AddUObject(this, &USaveSubsystem::HandleLocalPlayerAdded);
	LocalPlayerRemovedHandle = GI->OnLocalPlayerRemovedEvent.AddUObject(this, &USaveSubsystem::HandleLocalPlayerRemoved);
	if (ULocalPlayer *First = GI->GetFirstGamePlayer())
	{
		LoadForPlayer(First);
	}
}

void USaveSubsystem::Deinitialize()
{
	// No save here: the subsystems deinitialise in creation order, so the party may already be
	// gone. The shutdown save runs when the local player is removed, before any of them.
	WoRTextSize::Restore(this); // B-453d: the project's own scale back (the editor keeps it across PIE)
	UGameInstance *GI = GetGameInstance();
	GI->OnLocalPlayerAddedEvent.Remove(LocalPlayerAddedHandle);
	GI->OnLocalPlayerRemovedEvent.Remove(LocalPlayerRemovedHandle);
	FWorldDelegates::OnWorldInitializedActors.Remove(WorldActorsInitializedHandle);
	FWorldDelegates::OnWorldInitializedActors.Remove(OwnSaveReturnHandle); // B-234d
	Super::Deinitialize();
}

void USaveSubsystem::HandleLocalPlayerAdded(ULocalPlayer *LocalPlayer)
{
	if (!IsBoundToPlayer() && !bPlayingHostCopy) // B-234b review: a handed-over run keeps the host's copy
	{
		ActiveSlot = ReadLastSlot(); // B-554 (D-229): the last played character
		LoadForPlayer(LocalPlayer);
	}
}

void USaveSubsystem::HandleLocalPlayerRemoved(ULocalPlayer *LocalPlayer)
{
	if (IsBoundToPlayer() && SaveGame->GetLocalPlayer() == LocalPlayer)
	{
		// The PlayerState banked the wallet at EndPlay; the world is gone by now.
		CaptureInto(nullptr);
		WriteSlot(false);
	}
}

void USaveSubsystem::LoadForPlayer(ULocalPlayer *LocalPlayer)
{
	UWoRSaveGame *Loaded = Cast<UWoRSaveGame>(
		ULocalPlayerSaveGame::LoadOrCreateSaveGameForLocalPlayer(UWoRSaveGame::StaticClass(), LocalPlayer, GetSlotName(ActiveSlot)));
	if (!Loaded)
	{
		UE_LOG(LogWoR, Error, TEXT("[Save] Could not load or create slot '%s'"), *GetSlotName(ActiveSlot));
		return;
	}
	AddPlayTime(); // the clock starts again for the loaded slot
	SaveGame = Loaded;
	if (!Loaded->WasLoaded())
	{
		UE_LOG(LogWoR, Log, TEXT("[Save] No save in slot '%s': starting fresh"), *GetSlotName(ActiveSlot));
		return;
	}

	const FWoRSaveData &Data = Loaded->Data;
	UGameInstance *GI = GetGameInstance();
	const bool bParty = Data.Party.bHasParty && RestoreParty(Data.Party, *GI->GetSubsystem<UPartySessionSubsystem>());
	// B-554 review: a built player that could not be built again (no player asset) must not be saved away as an empty party.
	auto CountBuilt = [](const auto &Members) { return Members.FilterByPredicate([](const auto &Member) { return Member.Picks.IsSet(); }).Num(); };
	const UParty *Restored = GI->GetSubsystem<UPartySessionSubsystem>()->GetLocalParty();
	if (CountBuilt(Data.Party.Members) > (Restored && bParty ? CountBuilt(Restored->Members) : 0))
	{
		bWritesStopped = true;
		UE_LOG(LogWoR, Error, TEXT("[Save] Slot '%s': a player built from picks could not be built again (UPartySessionSubsystem PlayerCharacter); no automatic saves, so the file is kept as it is"),
			   *GetSlotName(ActiveSlot));
	}
	const int32 PoolEntries = RestorePool(Data.Pool, *GI->GetSubsystem<UPoolSubsystem>());
	UCharacterFormSubsystem *Forms = GI->GetSubsystem<UCharacterFormSubsystem>();
	Forms->RestoreProgress(Data.Forms.Progress);
	Forms->RestoreWorn(Data.Forms.WornForm, Data.Forms.BaseForm == static_cast<uint8>(EPlayerBaseForm::Quinn) ? EPlayerBaseForm::Quinn : EPlayerBaseForm::Manny);
	Forms->RestoreOutfit(FOutfitSet::FromSaved(Data.Forms.CurrentOutfit)); // B-279c: after the skin, so its authored outfit does not overwrite it
	GI->GetSubsystem<UMemoryJournalSubsystem>()->Restore(Data.Journal); // B-377b: before the quests that start from it
	GI->GetSubsystem<UHiddenQuestSubsystem>()->Restore(Data.HiddenQuests); // B-377
	GI->GetSubsystem<UCurseSubsystem>()->Restore(Data.Curses); // B-378
	GI->GetSubsystem<UHiddenCounterSubsystem>()->Restore(Data.Counters); // B-379
	GI->GetSubsystem<UFieldSkillUnlockSubsystem>()->Restore(Data.FieldUnlocks); // B-214b: after the store, which it scans
	WoRTextSize::Apply(GetTextSizeLevel(), this); // B-453d: the player's text size from the start
	UE_LOG(LogWoR, Log, TEXT("[Save] Loaded slot '%s' (version %d): party %s, %d pool entries, wallet %s"),
		   *GetSlotName(ActiveSlot), Loaded->GetSavedDataVersion(), bParty ? TEXT("restored") : TEXT("not restored"), PoolEntries,
		   Data.Wallet.bHasWallet ? TEXT("banked") : TEXT("empty"));

	// B-208: a saved run waits for the first game world. B-408a (Q-408): from the own slot it is settled as a quit there;
	// a handed-over copy resumes from the hub (Q-208).
	if (Data.Run.bHasRun)
	{
		PendingRun = Data.Run;
		UWorld *World = GI->GetWorld();
		if (World && World->IsGameWorld() && World->AreActorsInitialized() && !WoRFrontEnd::IsFrontEndWorld(World)) // B-537: not in the menu level
		{
			TryResumeRun(World);
		}
		else
		{
			WorldActorsInitializedHandle =
				FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &USaveSubsystem::HandleWorldActorsInitialized);
		}
	}
}

bool USaveSubsystem::AdoptCheckpoint(const FString &OldHostKey, const FString &NewHostKey)
{
	return AdoptCheckpointFrom(WoRCheckpoint::SLOT_NAME, OldHostKey, NewHostKey);
}

namespace
{
	/** B-428 review: a per-player feature's object name holds this (ATrialChest and its Blueprints, ContentNaming). */
	const TCHAR *const PERSONAL_FEATURE_NAME_MARK = TEXT("Chest");
}

void USaveSubsystem::RekeyRunForNewHost(FSavedRun &Run, const FString &OldHostKey, const FString &NewHostKey)
{
	if (OldHostKey.IsEmpty() || NewHostKey.IsEmpty() || OldHostKey == NewHostKey)
	{
		return;
	}
	const FString PlayerSeparator = TEXT("@"); // ATrialMapFeature::GetFeatureIdFor's "<id>@<player key>"
	const FString NewHostSuffix = PlayerSeparator + NewHostKey;
	TMap<FName, FText> Rekeyed;
	int32 OldHostRecords = 0;
	int32 NewHostRecords = 0;
	for (const TPair<FName, FText> &Found : Run.FoundFeatures)
	{
		const FString Key = Found.Key.ToString();
		// Review: only chests are per-player (B-235c); fragments, spots and lore keep shared plain keys, which stay.
		// The chests aren't loaded at adoption (the run resumes in the hub), so the feature path's object name tells.
		// TODO: a per-player flag on the record if a personal feature ever isn't a chest.
		const FString ObjectName = FPackageName::ObjectPathToObjectName(Key.Contains(PlayerSeparator) ? Key.Left(Key.Find(PlayerSeparator)) : Key);
		const bool bPersonal = ObjectName.Contains(PERSONAL_FEATURE_NAME_MARK, ESearchCase::IgnoreCase);
		if (!bPersonal)
		{
			Rekeyed.Add(Found.Key, Found.Value);
		}
		else if (!Key.Contains(PlayerSeparator))
		{
			Rekeyed.Add(FName(*(Key + PlayerSeparator + OldHostKey)), Found.Value);
			++OldHostRecords;
		}
		else if (Key.EndsWith(NewHostSuffix))
		{
			Rekeyed.Add(FName(*Key.LeftChop(NewHostSuffix.Len())), Found.Value);
			++NewHostRecords;
		}
		else
		{
			Rekeyed.Add(Found.Key, Found.Value);
		}
	}
	Run.FoundFeatures = MoveTemp(Rekeyed);
	UE_LOG(LogWoR, Log, TEXT("[Save] Hand-over re-key (B-428): %d of the old host's record(s) kept as theirs, %d of the new host's now plain"),
		   OldHostRecords, NewHostRecords);
}

bool USaveSubsystem::AdoptCheckpointFrom(const FString &SlotName, const FString &OldHostKey, const FString &NewHostKey)
{
	UGameInstance *GI = GetGameInstance();
	const ULocalPlayer *Local = GI ? GI->GetFirstGamePlayer() : nullptr;
	const int32 UserIndex = Local ? Local->GetPlatformUserIndex() : 0;
	UWoRSaveGame *Copy = UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex)
							 ? Cast<UWoRSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex))
							 : nullptr;
	if (Copy)
	{
		// The version check and migrations (D-060), as a loaded slot gets. InitializeSaveGame, not HandlePostLoad alone:
		// only it reads the saved version, and it binds the copy to this player, so a local player joining later
		// doesn't swap this player's own save in, and the shutdown save writes the copy (desktop review).
		Copy->InitializeSaveGame(Local, SlotName, /*bWasLoaded=*/true);
	}
	if (!GI || !Copy || !Copy->Data.Run.bHasRun)
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] Hand-over: %s"), Copy ? TEXT("the copy holds no run") : TEXT("no checkpoint copy to host from"));
		return false;
	}
	// This player's own wallet, look and settings stay its own (Q-234b (2); settings B-398).
	if (SaveGame)
	{
		Copy->Data.Wallet = SaveGame->Data.Wallet;
		Copy->Data.Forms = SaveGame->Data.Forms;
		Copy->Data.Settings = SaveGame->Data.Settings;
	}
	UPartySessionSubsystem *PartySession = GI->GetSubsystem<UPartySessionSubsystem>();
	UPoolSubsystem *Pool = GI->GetSubsystem<UPoolSubsystem>();
	if (!PartySession || !Pool)
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] Hand-over: no party or pool subsystem; the copy isn't adopted"));
		return false;
	}
	PartySession->ForgetLocalParty();
	const bool bParty = Copy->Data.Party.bHasParty && RestoreParty(Copy->Data.Party, *PartySession);
	// The old host's gear joins the pool until the run ends (party gear points into it); never written to this
	// player's own slot. B-234d: the run's end gives this player its own pool back (ReturnToOwnSave).
	const int32 PoolEntries = RestorePool(Copy->Data.Pool, *Pool);
	AddPlayTime(); // time played so far stays with this player's own save
	SaveGame = Copy;
	bPlayingHostCopy = true;
	AdoptedSlotName = SlotName;
	AdoptedUpgradeMemory = Copy->Data.Pool.UpgradeMemory; // B-234d review: what the run raises is told apart from this
	RekeyRunForNewHost(Copy->Data.Run, OldHostKey, NewHostKey); // B-428 (a)
	PendingRun = Copy->Data.Run;
	FWorldDelegates::OnWorldInitializedActors.Remove(WorldActorsInitializedHandle);
	WorldActorsInitializedHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &USaveSubsystem::HandleWorldActorsInitialized);
	UE_LOG(LogWoR, Display, TEXT("[Save] Hand-over: hosting from the copy (party %s, %d pool entries); the run resumes in the next hub"),
		   bParty ? TEXT("restored") : TEXT("not restored"), PoolEntries);
	return true;
}

TMap<FName, EItemTier> USaveSubsystem::MergeRunUpgradeMemory(const TMap<FName, EItemTier> &Own, const TMap<FName, EItemTier> &AtHandOver,
															 const TMap<FName, EItemTier> &Played)
{
	TMap<FName, EItemTier> Merged = Own;
	for (const TPair<FName, EItemTier> &Entry : Played)
	{
		const EItemTier *Before = AtHandOver.Find(Entry.Key);
		if (Before && TierHelpers::GetTierValue(Entry.Value) <= TierHelpers::GetTierValue(*Before))
		{
			continue; // the old host's memory, not raised in this run
		}
		EItemTier &Kept = Merged.FindOrAdd(Entry.Key, Entry.Value);
		if (TierHelpers::GetTierValue(Entry.Value) > TierHelpers::GetTierValue(Kept))
		{
			Kept = Entry.Value;
		}
	}
	return Merged;
}

UWoRSaveGame *USaveSubsystem::LoadOwnSaveGame(const FString &SlotName) const
{
	const UGameInstance *GI = GetGameInstance();
	const ULocalPlayer *Local = GI ? GI->GetFirstGamePlayer() : nullptr;
	const int32 UserIndex = Local ? Local->GetPlatformUserIndex() : 0;
	const bool bOwnExists = UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex);
	UWoRSaveGame *Own = bOwnExists ? Cast<UWoRSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex))
								   : Cast<UWoRSaveGame>(UGameplayStatics::CreateSaveGameObject(UWoRSaveGame::StaticClass()));
	if (!Own)
	{
		UE_LOG(LogWoR, Error, TEXT("[Save] Handed-over run's end: this player's own save '%s' could not be read"), *SlotName);
		return nullptr;
	}
	// The version check and migrations (D-060) and bound to this player, as AdoptCheckpointFrom does. No own save (or
	// one the version check wiped) gives this player a fresh party and pool, as a first start does.
	Own->InitializeSaveGame(Local, SlotName, /*bWasLoaded=*/bOwnExists);
	return Own;
}

bool USaveSubsystem::BuildOwnSaveFrom(const FString &SlotName, FWoRSaveData &OutData) const
{
	const UWoRSaveGame *Own = bPlayingHostCopy ? LoadOwnSaveGame(SlotName) : nullptr;
	if (!Own)
	{
		return false;
	}
	// Q-234d: only the party, the pool and the run came from the old host's copy. The rest (wallet with the run's
	// payout, forms, journal, quests, curses, counters) was this player's own all along, and the exit save has just
	// captured it, so it stays as played. The run is over. Review (D-097): the upgrade memory the run raised is kept.
	OutData = SaveGame->Data;
	OutData.Party = Own->Data.Party;
	OutData.Pool = Own->Data.Pool;
	OutData.Pool.UpgradeMemory = MergeRunUpgradeMemory(Own->Data.Pool.UpgradeMemory, AdoptedUpgradeMemory, SaveGame->Data.Pool.UpgradeMemory);
	OutData.Run = FSavedRun();
	// shortcut: the copy's play time is the old host's, so the own save keeps its own; the handed-over run's time is
	// not added to it. Upgrade if the title's hours must count a taken-over run.
	OutData.PlaySeconds = Own->Data.PlaySeconds;
	return true;
}

void USaveSubsystem::EndHandedOverRun()
{
	if (!bPlayingHostCopy)
	{
		return;
	}
	// Review (save safety): the own slot is written now, so a quit or crash before the hub keeps the run's gains (the
	// exit save and the shutdown save still go to the copy's slot). Memory is not touched until the hub.
	UWoRSaveGame *Own = LoadOwnSaveGame(GetSlotName(ActiveSlot));
	bool bWritten = false;
	if (Own && BuildOwnSaveFrom(GetSlotName(ActiveSlot), Own->Data) && Own->GetLocalPlayer() && !bWritesStopped)
	{
		bWritten = Own->SaveGameToSlotForLocalPlayer();
	}
	// The in-memory return waits: the run's members still stand in this level and push their loadouts into the pool
	// as it goes.
	FWorldDelegates::OnWorldInitializedActors.Remove(OwnSaveReturnHandle);
	OwnSaveReturnHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &USaveSubsystem::HandleOwnSaveReturnWorld);
	UE_LOG(LogWoR, Display, TEXT("[Save] Handed-over run ended: own save written %s; this player's own party and pool come back in the hub"),
		   bWritten ? TEXT("yes") : TEXT("no"));
}

void USaveSubsystem::CancelHandedOverRunEnd()
{
	if (!OwnSaveReturnHandle.IsValid())
	{
		return;
	}
	FWorldDelegates::OnWorldInitializedActors.Remove(OwnSaveReturnHandle);
	OwnSaveReturnHandle.Reset();
	UE_LOG(LogWoR, Warning, TEXT("[Save] The travel to the hub was refused: still playing the copy this session (the own save is written; a restart loads it)"));
}

void USaveSubsystem::HandleOwnSaveReturnWorld(const FActorsInitializedParams &Params)
{
	if (!Params.World || !Params.World->IsGameWorld() || Params.World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	// Review: only the hub (ExitTrial's destination), never a transition map or a level reached some other way.
	const UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
	if (!TrialRun || !TrialRun->IsHubWorld(Params.World))
	{
		UE_LOG(LogWoR, Verbose, TEXT("[Save] %s is not the hub: the handed-over run's return keeps waiting"), *Params.World->GetMapName());
		return;
	}
	FWorldDelegates::OnWorldInitializedActors.Remove(OwnSaveReturnHandle);
	OwnSaveReturnHandle.Reset();
	ReturnToOwnSave(); // before the level's BeginPlay builds the party from it
}

bool USaveSubsystem::ReturnToOwnSave()
{
	return ReturnToOwnSaveFrom(GetSlotName(ActiveSlot));
}

bool USaveSubsystem::ReturnToOwnSaveFrom(const FString &SlotName)
{
	UGameInstance *GI = GetGameInstance();
	UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	UWoRSaveGame *Own = bPlayingHostCopy && PartySession && Pool ? LoadOwnSaveGame(SlotName) : nullptr;
	if (!Own || !BuildOwnSaveFrom(SlotName, Own->Data))
	{
		return false;
	}

	FWorldDelegates::OnWorldInitializedActors.Remove(WorldActorsInitializedHandle);
	WorldActorsInitializedHandle.Reset();
	PendingRun = FSavedRun();
	PartySession->ForgetLocalParty();
	const bool bParty = Own->Data.Party.bHasParty && RestoreParty(Own->Data.Party, *PartySession);
	Pool->ResetStore();
	const int32 PoolEntries = RestorePool(Own->Data.Pool, *Pool);
	AddPlayTime(); // the handed-over run's time stays with the copy
	SaveGame = Own;
	bPlayingHostCopy = false;
	AdoptedSlotName.Reset();
	AdoptedUpgradeMemory.Reset();
	const bool bWritten = WriteSlot(/*bAsync=*/false);
	UE_LOG(LogWoR, Display, TEXT("[Save] Handed-over run over: back to this player's own save (party %s, %d pool entries; written %s)"),
		   bParty ? TEXT("restored") : TEXT("fresh"), PoolEntries, bWritten ? TEXT("yes") : TEXT("no"));
	return true;
}

void USaveSubsystem::HandleWorldActorsInitialized(const FActorsInitializedParams &Params)
{
	// B-537: the menu level is not where play starts; the saved run settles in the first map after it (the hub).
	if (Params.World && Params.World->IsGameWorld() && Params.World->GetGameInstance() == GetGameInstance() &&
		!WoRFrontEnd::IsFrontEndWorld(Params.World))
	{
		TryResumeRun(Params.World);
	}
}

void USaveSubsystem::TryResumeRun(UWorld *World)
{
	FWorldDelegates::OnWorldInitializedActors.Remove(WorldActorsInitializedHandle);
	WorldActorsInitializedHandle.Reset();
	const FSavedRun Run = PendingRun;
	PendingRun = FSavedRun();

	UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
	// B-408a (D-172, Q-408): the player's own save never resumes a run: the game closed mid-run, so it counts as a quit.
	if (!bPlayingHostCopy)
	{
		SettleClosedRun(Run, World);
		return;
	}
	if (!TrialRun || !TrialRun->IsHubWorld(World))
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] Handed-over run of %s not resumed (started in %s, not the hub); it is dropped at the next save"),
			   *Run.Trial.Path.ToString(), World ? *World->GetMapName() : TEXT("<no world>"));
		DropRunVitals();
		return;
	}
	if (!RestoreRun(Run, *TrialRun))
	{
		DropRunVitals();
		return;
	}
	CarriedGold = Run.RunGold;
	// Loaded after the PlayerState's BeginPlay: its wallet takes the run's Gold now.
	if (UCurrencyComponent *Wallet = FindLocalWallet(World))
	{
		ApplyWalletTo(Wallet);
	}
	// Not inside world initialisation: open the trial on the next tick.
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (UTrialRunSubsystem *Resumed = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>())
		{
			Resumed->ResumeRun();
		}
	}));
}

void USaveSubsystem::SettleClosedRun(const FSavedRun &Run, UWorld *World)
{
	bSettledClosedRun = true;
	UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
	if (TrialRun && World && RestoreRun(Run, *TrialRun))
	{
		// Restored only to be ended as D-176's quit; not inside world initialisation, so on the next tick.
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (UTrialRunSubsystem *Settled = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>())
			{
				// No travel: the player is wherever the game started (the hub and its title in a real start).
				Settled->SettleRunAsQuit(/*bTravelIfAway=*/false);
			}
		}));
		return;
	}
	// The run can't be restored (its trial asset is gone, no seed): its store changes are settled all the same, so
	// the run's finds don't stay as home gear (the survey's gap).
	UPoolSubsystem *Pool = GetGameInstance()->GetSubsystem<UPoolSubsystem>();
	if (Pool && Run.bHasRun && Run.bHasRunLayer)
	{
		RestoreSavedRunLayer(Run, *Pool);
		Pool->CloseRun(EPoolRunEnding::Quit); // B-508: as FinishRun's quit, the run-start gear included
	}
	// The rest of FinishRun's quit (D-176): run recruits leave, a hidden quest's step in progress starts again.
	if (UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>())
	{
		PartySession->DismissRunMembers();
		PartySession->PullWheelPicksFromPool(); // B-508: the picks follow the put-back records
	}
	if (UHiddenQuestSubsystem *Quests = GetGameInstance()->GetSubsystem<UHiddenQuestSubsystem>())
	{
		Quests->EndRun();
	}
	DropRunVitals();
	UE_LOG(LogWoR, Warning, TEXT("[Save] The run of %s couldn't be restored: its gear settled as a quit (D-176), the party back in the hub"),
		   *Run.Trial.Path.ToString());
	if (World)
	{
		// The settled store and no run (PendingRun is cleared), so a close before the next save doesn't settle again.
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (UWorld *SaveWorld = GetGameInstance()->GetWorld())
			{
				SaveNow(SaveWorld, /*bAsync=*/true);
			}
		}));
	}
}

void USaveSubsystem::DropRunVitals()
{
	// The restored party carried the run's HP, wear and absorption; outside the run they start fresh.
	if (UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>())
	{
		// B-076: and the characters found in that run leave with it.
		PartySession->DismissRunMembers();
		PartySession->ClearAllMemberVitals();
	}
}

void USaveSubsystem::CaptureInto(UWorld *World)
{
	UGameInstance *GI = GetGameInstance();
	FWoRSaveData &Data = SaveGame->Data;
	AddPlayTime();
	// A level that never builds a party keeps the saved one.
	const UTrialRunSubsystem *TrialRun = GI->GetSubsystem<UTrialRunSubsystem>();
	// A loaded run not yet resumed is still a run: its vitals and recruits stay with it.
	const bool bInRun = (TrialRun && TrialRun->IsRunActive()) || PendingRun.bHasRun;
	if (const UParty *Party = GI->GetSubsystem<UPartySessionSubsystem>()->GetLocalParty())
	{
		Data.Party = CaptureParty(Party, bInRun);
	}
	// B-311: live edits to custom loadouts reach the pool before it is captured.
	for (TObjectIterator<UInventoryComponent> It; It; ++It)
	{
		if (!It->IsTemplate() && It->GetWorld() == World)
		{
			It->PushCustomLoadoutsToPool();
		}
	}
	Data.Pool = CapturePool(*GI->GetSubsystem<UPoolSubsystem>());
	const UCharacterFormSubsystem *Forms = GI->GetSubsystem<UCharacterFormSubsystem>();
	Data.Forms.Progress = Forms->GetProgressByName();
	Data.Forms.WornForm = Forms->GetWornFormName();
	Data.Forms.BaseForm = static_cast<uint8>(Forms->GetBaseForm());
	Data.Forms.CurrentOutfit = Forms->GetCurrentOutfit().ToSaved();
	Data.Journal = GI->GetSubsystem<UMemoryJournalSubsystem>()->Capture(); // B-377b
	Data.HiddenQuests = GI->GetSubsystem<UHiddenQuestSubsystem>()->Capture(); // B-377: steps done, kept across runs
	Data.Curses = GI->GetSubsystem<UCurseSubsystem>()->Capture(); // B-378: held across runs until removed
	Data.Counters = GI->GetSubsystem<UHiddenCounterSubsystem>()->Capture(); // B-379: counting across runs
	Data.FieldUnlocks = GI->GetSubsystem<UFieldSkillUnlockSubsystem>()->Capture(); // B-214b: account-wide
	// B-425: a co-op guest's wallet is the host's mirror; banking it would overwrite the guest's own balances.
	const UCurrencyComponent *Wallet = FindLocalWallet(World);
	if (Wallet && WoRAuthority::HasAuthority(Wallet->GetOwner()))
	{
		BankWallet(Wallet);
	}
	// A run still waiting to resume stays as loaded.
	if (TrialRun && !PendingRun.bHasRun)
	{
		Data.Run = CaptureRun(*TrialRun, CarriedGold);
	}
}

bool USaveSubsystem::SaveNow(UWorld *World, bool bAsync)
{
	CaptureInto(World);
	const bool bWritten = WriteSlot(bAsync);
	if (bWritten)
	{
		WoRCheckpoint::SendToClients(World, SaveGame); // B-234: every other player keeps the host's checkpoint (review: only a written one)
	}
	return bWritten;
}

bool USaveSubsystem::WriteSlot(bool bAsync)
{
	if (bPlayingHostCopy && !bWritesStopped)
	{
		// B-234b: a handed-over run saves into the copy's slot; this player's own save is never overwritten.
		const ULocalPlayer *Local = GetGameInstance() ? GetGameInstance()->GetFirstGamePlayer() : nullptr;
		const int32 UserIndex = Local ? Local->GetPlatformUserIndex() : 0;
		const bool bCopyWritten = UGameplayStatics::SaveGameToSlot(SaveGame, AdoptedSlotName, UserIndex);
		UE_LOG(LogWoR, Log, TEXT("[Save] Handed-over run saved to '%s': %s"), *AdoptedSlotName, bCopyWritten ? TEXT("yes") : TEXT("no"));
		return bCopyWritten;
	}
	if (!IsBoundToPlayer() || bWritesStopped)
	{
		return false;
	}
	const bool bStarted = bAsync ? SaveGame->AsyncSaveGameToSlotForLocalPlayer() : SaveGame->SaveGameToSlotForLocalPlayer();
	UE_LOG(LogWoR, Log, TEXT("[Save] %s save to '%s': %d member(s), %d pool entries, %d balance(s)"),
		   bAsync ? TEXT("Async") : TEXT("Sync"), *GetSlotName(ActiveSlot), SaveGame->Data.Party.Members.Num(),
		   SaveGame->Data.Pool.Num(), SaveGame->Data.Wallet.Balances.Num());
	return bStarted;
}

void USaveSubsystem::DeleteSave()
{
	const ULocalPlayer *Player = SaveGame->GetLocalPlayer();
	const int32 UserIndex = Player ? Player->GetPlatformUserIndex() : 0;
	UGameplayStatics::DeleteGameInSlot(GetSlotName(ActiveSlot), UserIndex);
	SaveGame->ResetToDefault();
	PlayClock = FPlatformTime::Seconds();
	bWritesStopped = true;
	UE_LOG(LogWoR, Warning, TEXT("[Save] Slot '%s' deleted; no automatic saves until the next start (or wor.Save.Now)"), *GetSlotName(ActiveSlot));
}

bool USaveSubsystem::StartFreshGame(const FPartyMember &Leader, EPlayerBaseForm BaseForm, int32 Slot)
{
	UGameInstance *GI = GetGameInstance();
	if (bPlayingHostCopy || !GI || !Leader.IsValidMember())
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] New game not started: %s"),
			   bPlayingHostCopy ? TEXT("a handed-over run is being played") : TEXT("no leader character"));
		return false;
	}

	// B-554 (D-229): the new character gets its own slot; the one played before keeps its file. The new slot is made
	// first: if it can't be, nothing changes (writing the new game through the old slot's object would overwrite it).
	const bool bNewSlot = Slot != INDEX_NONE && Slot != ActiveSlot;
	const ULocalPlayer *Local = IsBoundToPlayer() ? SaveGame->GetLocalPlayer() : nullptr;
	UWoRSaveGame *NewSlot = bNewSlot && Local
		? Cast<UWoRSaveGame>(ULocalPlayerSaveGame::CreateNewSaveGameForLocalPlayer(UWoRSaveGame::StaticClass(), Local, GetSlotName(Slot)))
		: nullptr;
	if (bNewSlot && Local && !NewSlot)
	{
		UE_LOG(LogWoR, Error, TEXT("[Save] New game not started: slot '%s' could not be made"), *GetSlotName(Slot));
		return false;
	}
	// The player's settings (text size, turn view...) go with them to the new character.
	const FSavedSettings KeptSettings = SaveGame ? SaveGame->Data.Settings : FSavedSettings();

	ResetGameInMemory(BaseForm);
	UPartySessionSubsystem *PartySession = GI->GetSubsystem<UPartySessionSubsystem>();
	FPartyMember Member = Leader;
	Member.bPlayerControlled = true;
	if (!Member.MemberId.IsValid())
	{
		Member.MemberId = FGuid::NewGuid();
	}
	// No leader yet: the next level's CreateSoloParty / EnsureLocalParty binds the player and names the party.
	const UParty *Party = PartySession->RestoreLocalParty(FText::GetEmpty(), /*bLetAIFinish=*/false, {Member});

	if (bNewSlot)
	{
		AddPlayTime();
		if (NewSlot)
		{
			SaveGame = NewSlot;
			WriteLastSlot(Slot);
		}
		ActiveSlot = Slot;
	}

	bWritesStopped = false;
	PlayClock = FPlatformTime::Seconds();
	bool bWritten = false;
	if (IsBoundToPlayer())
	{
		SaveGame->ResetToDefault();
		SaveGame->Data.Settings = KeptSettings;
		SaveGame->Data.Party = CaptureParty(Party, /*bKeepVitals=*/false);
		SaveGame->Data.Forms.BaseForm = static_cast<uint8>(BaseForm);
		bWritten = WriteSlot(/*bAsync=*/false);
	}
	UE_LOG(LogWoR, Display, TEXT("[Save] New game in slot '%s': %s, base %s (written %s)"), *GetSlotName(ActiveSlot),
		   *GetNameSafe(Member.CharacterData), *UEnum::GetValueAsString(BaseForm), bWritten ? TEXT("yes") : TEXT("no"));
	return Party != nullptr;
}

void USaveSubsystem::ResetGameInMemory(EPlayerBaseForm BaseForm)
{
	UGameInstance *GI = GetGameInstance();
	FWorldDelegates::OnWorldInitializedActors.Remove(WorldActorsInitializedHandle);
	WorldActorsInitializedHandle.Reset();
	PendingRun = FSavedRun();
	CarriedGold = 0;
	// The live wallet is banked again when its level ends: empty it, so the old balances don't come back.
	if (UCurrencyComponent *Wallet = FindLocalWallet(GI->GetWorld()))
	{
		for (const FSavedBalance &Balance : CaptureWallet(Wallet).Balances)
		{
			if (Balance.Amount > 0 && StaticEnum<ECurrencyType>()->IsValidEnumValue(Balance.Currency))
			{
				Wallet->Spend(static_cast<ECurrencyType>(Balance.Currency), Balance.Amount, Balance.SubKey);
			}
		}
		for (const FSavedBalance &Left : CaptureWallet(Wallet).Balances)
		{
			UE_CLOG(Left.Amount > 0, LogWoR, Warning, TEXT("[Save] New game: currency %d (key %d) still holds %d after the wallet was emptied"),
					Left.Currency, Left.SubKey, Left.Amount);
		}
	}

	const FWoRSaveData Fresh;
	UPartySessionSubsystem *PartySession = GI->GetSubsystem<UPartySessionSubsystem>();
	PartySession->ForgetLocalParty();
	GI->GetSubsystem<UPoolSubsystem>()->ResetStore();
	UCharacterFormSubsystem *Forms = GI->GetSubsystem<UCharacterFormSubsystem>();
	Forms->RestoreProgress(Fresh.Forms.Progress);
	Forms->RestoreWorn(NAME_None, BaseForm);
	Forms->RestoreOutfit(FOutfitSet::FromSaved(Fresh.Forms.CurrentOutfit));
	GI->GetSubsystem<UMemoryJournalSubsystem>()->Restore(Fresh.Journal);
	GI->GetSubsystem<UHiddenQuestSubsystem>()->Restore(Fresh.HiddenQuests);
	GI->GetSubsystem<UCurseSubsystem>()->Restore(Fresh.Curses);
	GI->GetSubsystem<UHiddenCounterSubsystem>()->Restore(Fresh.Counters);
	GI->GetSubsystem<UFieldSkillUnlockSubsystem>()->Restore(Fresh.FieldUnlocks);
}

FString USaveSubsystem::GetSlotName(int32 Index)
{
	return Index <= 0 ? FString(SLOT_NAME) : FString::Printf(TEXT("%s_%d"), SLOT_NAME, Index);
}

int32 USaveSubsystem::GetSlotUserIndex() const
{
	const ULocalPlayer *Local = GetGameInstance() ? GetGameInstance()->GetFirstGamePlayer() : nullptr;
	return Local ? Local->GetPlatformUserIndex() : 0;
}

bool USaveSubsystem::HasSaveInSlot(int32 Index) const
{
	if (Index == ActiveSlot && IsBoundToPlayer())
	{
		return HasSave();
	}
	return Index >= 0 && UGameplayStatics::DoesSaveGameExist(GetSlotName(Index), GetSlotUserIndex());
}

bool USaveSubsystem::ReadSlot(int32 Index, FWoRSaveData &OutData, double &OutPlaySeconds) const
{
	if (Index == ActiveSlot && IsBoundToPlayer())
	{
		OutData = GetData();
		OutPlaySeconds = GetPlaySeconds();
		return HasSave();
	}
	if (!HasSaveInSlot(Index))
	{
		return false;
	}
	const UWoRSaveGame *Read = Cast<UWoRSaveGame>(UGameplayStatics::LoadGameFromSlot(GetSlotName(Index), GetSlotUserIndex()));
	if (!Read || Read->GetSavedDataVersion() < WoRSaveVersion::MIN_SUPPORTED)
	{
		return false; // D-060: an out-of-date save is wiped when it is loaded
	}
	OutData = Read->Data;
	OutPlaySeconds = Read->Data.PlaySeconds;
	return true;
}

bool USaveSubsystem::WriteSlotData(int32 Index, const FWoRSaveData &Data)
{
	const ULocalPlayer *Local = IsBoundToPlayer() ? SaveGame->GetLocalPlayer() : nullptr;
	if (bPlayingHostCopy || !Local || Index == INDEX_NONE || (Index == ActiveSlot && bWritesStopped))
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] Slot %d not written: %s"), Index, bPlayingHostCopy ? TEXT("a handed-over run is played") : TEXT("no local player"));
		return false;
	}
	if (Index == ActiveSlot)
	{
		SaveGame->Data = Data;
		return WriteSlot(/*bAsync=*/false);
	}
	UWoRSaveGame *Other = Cast<UWoRSaveGame>(ULocalPlayerSaveGame::CreateNewSaveGameForLocalPlayer(UWoRSaveGame::StaticClass(), Local, GetSlotName(Index)));
	if (!Other)
	{
		return false;
	}
	Other->Data = Data;
	const bool bWritten = Other->SaveGameToSlotForLocalPlayer();
	UE_LOG(LogWoR, Log, TEXT("[Save] Slot '%s' written from outside play: %s"), *GetSlotName(Index), bWritten ? TEXT("yes") : TEXT("no"));
	return bWritten;
}

int32 USaveSubsystem::FindFreeSlot(int32 MaxSlots) const
{
	for (int32 Index = 0; Index < MaxSlots; ++Index)
	{
		if (!HasSaveInSlot(Index))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool USaveSubsystem::SwitchToSlot(int32 Index)
{
	ULocalPlayer *Local = GetGameInstance() ? GetGameInstance()->GetFirstGamePlayer() : nullptr;
	if (bPlayingHostCopy || !Local || Index < 0)
	{
		return false;
	}
	if (Index == ActiveSlot && IsBoundToPlayer())
	{
		WriteLastSlot(Index);
		return true;
	}
	// The slot left behind was written as it stood (the title is reached at the start, or after the game menu's quit,
	// which saves first: WoRPauseMenu::Quit).
	AddPlayTime();
	ResetGameInMemory(EPlayerBaseForm::Manny); // the load puts the slot's own body back
	ActiveSlot = Index;
	bWritesStopped = false;
	LoadForPlayer(Local);
	if (!SaveGame || SaveGame->GetSaveSlotName() != GetSlotName(Index))
	{
		// The load failed: SaveGame is still the slot left behind, and memory is empty; never write that over it.
		bWritesStopped = true;
		UE_LOG(LogWoR, Error, TEXT("[Save] Could not switch to slot '%s'; no automatic saves until the next start"), *GetSlotName(Index));
		return false;
	}
	WriteLastSlot(Index);
	UE_LOG(LogWoR, Log, TEXT("[Save] Switched to slot '%s'"), *GetSlotName(Index));
	return true;
}

void USaveSubsystem::DeleteSlot(int32 Index)
{
	if (Index == ActiveSlot)
	{
		DeleteSave();
		return;
	}
	UGameplayStatics::DeleteGameInSlot(GetSlotName(Index), GetSlotUserIndex());
	UE_LOG(LogWoR, Warning, TEXT("[Save] Slot '%s' deleted"), *GetSlotName(Index));
}

namespace
{
	const TCHAR *SAVE_CONFIG_SECTION = TEXT("WoR.Save");
	const TCHAR *LAST_SLOT_KEY = TEXT("LastSlot");
}

int32 USaveSubsystem::ReadLastSlot()
{
	int32 Last = 0;
	if (GConfig)
	{
		GConfig->GetInt(SAVE_CONFIG_SECTION, LAST_SLOT_KEY, Last, GGameUserSettingsIni);
	}
	return FMath::Max(0, Last);
}

void USaveSubsystem::WriteLastSlot(int32 Index)
{
	if (GConfig)
	{
		GConfig->SetInt(SAVE_CONFIG_SECTION, LAST_SLOT_KEY, Index, GGameUserSettingsIni);
		GConfig->Flush(/*bRemoveFromCache=*/false, GGameUserSettingsIni);
	}
}

void USaveSubsystem::BankWallet(const UCurrencyComponent *Wallet)
{
	if (Wallet)
	{
		SaveGame->Data.Wallet = CaptureWallet(Wallet);
		CarriedGold = Wallet->GetBalance(ECurrencyType::Gold);
	}
}

void USaveSubsystem::ApplyWalletTo(UCurrencyComponent *Wallet) const
{
	ApplyWallet(SaveGame->Data.Wallet, Wallet);
	const int32 MissingGold = Wallet ? CarriedGold - Wallet->GetBalance(ECurrencyType::Gold) : 0;
	if (MissingGold > 0)
	{
		Wallet->Add(ECurrencyType::Gold, MissingGold);
	}
}

void USaveSubsystem::ClearRunGold(UWorld *World)
{
	CarriedGold = 0;
	// The live wallets too: the local one is banked again at EndPlay, during the level change. B-426: every player's
	// (as DefeatRules::ApplyWipe walks them), so a co-op guest doesn't carry run Gold into the next run.
	TArray<UCurrencyComponent *, TInlineAllocator<4>> Wallets;
	if (UCurrencyComponent *Local = FindLocalWallet(World))
	{
		Wallets.Add(Local);
	}
	const AGameStateBase *GameState = World ? World->GetGameState() : nullptr;
	for (APlayerState *Player : GameState ? GameState->PlayerArray : TArray<TObjectPtr<APlayerState>>())
	{
		const AWoRPlayerState *WoRPlayer = Cast<AWoRPlayerState>(Player);
		if (UCurrencyComponent *Wallet = WoRPlayer ? WoRPlayer->GetWallet() : nullptr)
		{
			Wallets.AddUnique(Wallet);
		}
	}
	for (UCurrencyComponent *Wallet : Wallets)
	{
		const int32 Gold = Wallet->GetBalance(ECurrencyType::Gold);
		if (Gold > 0)
		{
			Wallet->Spend(ECurrencyType::Gold, Gold);
		}
	}
}

const FWoRSaveData &USaveSubsystem::GetData() const
{
	return SaveGame->Data;
}

ETurnViewStyle USaveSubsystem::GetTurnViewStyle() const
{
	return ReadTurnViewStyle(SaveGame->Data.Settings);
}

ETurnViewStyle USaveSubsystem::ReadTurnViewStyle(const FSavedSettings &Settings)
{
	const bool bKnown = Settings.TurnViewStyle <= static_cast<uint8>(ETurnViewStyle::Tactical);
	// Only an older save's 0 is ambiguous (the old default, picked or not); any other stored style was picked on purpose.
	const bool bOldDefault = !Settings.bTurnViewStylePicked && Settings.TurnViewStyle == static_cast<uint8>(ETurnViewStyle::CentredWide);
	return bKnown && !bOldDefault ? static_cast<ETurnViewStyle>(Settings.TurnViewStyle) : ETurnViewStyle::OverTheShoulder;
}

void USaveSubsystem::SetTurnViewStyle(ETurnViewStyle Style)
{
	SaveGame->Data.Settings.TurnViewStyle = static_cast<uint8>(Style);
	SaveGame->Data.Settings.bTurnViewStylePicked = true;
}

bool USaveSubsystem::IsEndTurnButtonHidden() const
{
	return SaveGame->Data.Settings.bHideEndTurnButton;
}

void USaveSubsystem::SetEndTurnButtonHidden(bool bHidden)
{
	SaveGame->Data.Settings.bHideEndTurnButton = bHidden;
}

bool USaveSubsystem::IsSwitchToSkillWeaponOn() const
{
	return SaveGame->Data.Settings.bSwitchToSkillWeapon;
}

void USaveSubsystem::SetSwitchToSkillWeapon(bool bOn)
{
	SaveGame->Data.Settings.bSwitchToSkillWeapon = bOn;
}

EScreenShakeLevel USaveSubsystem::GetScreenShakeLevel() const
{
	const uint8 Saved = SaveGame->Data.Settings.ScreenShake;
	return Saved <= static_cast<uint8>(EScreenShakeLevel::Off) ? static_cast<EScreenShakeLevel>(Saved) : EScreenShakeLevel::Full;
}

void USaveSubsystem::SetScreenShakeLevel(EScreenShakeLevel Level)
{
	SaveGame->Data.Settings.ScreenShake = static_cast<uint8>(Level);
}

bool USaveSubsystem::IsFightCameraMovementOff() const
{
	return SaveGame->Data.Settings.bFightCameraStill;
}

void USaveSubsystem::SetFightCameraMovementOff(bool bOff)
{
	SaveGame->Data.Settings.bFightCameraStill = bOff;
}

bool USaveSubsystem::IsIntelKeyCycle() const
{
	return !SaveGame->Data.Settings.bIntelKeyOpenClose;
}

void USaveSubsystem::SetIntelKeyCycle(bool bCycle)
{
	SaveGame->Data.Settings.bIntelKeyOpenClose = !bCycle;
}

bool USaveSubsystem::IsTurnOrderColumn() const
{
	return SaveGame->Data.Settings.bTurnOrderColumn;
}

void USaveSubsystem::SetTurnOrderColumn(bool bColumn)
{
	SaveGame->Data.Settings.bTurnOrderColumn = bColumn;
}

int32 USaveSubsystem::GetTurnsShown() const
{
	return BattleHUDView::ReadTurnsShown(SaveGame->Data.Settings.TurnsShown);
}

void USaveSubsystem::SetTurnsShown(int32 Turns)
{
	SaveGame->Data.Settings.TurnsShown = static_cast<uint8>(FMath::Clamp(Turns, BattleHUDView::MIN_TURNS_SHOWN, BattleHUDView::MAX_TURNS_SHOWN));
}

bool USaveSubsystem::IsHoldToConfirmOn() const
{
	return !SaveGame->Data.Settings.bPressToConfirm;
}

void USaveSubsystem::SetHoldToConfirmOn(bool bOn)
{
	SaveGame->Data.Settings.bPressToConfirm = !bOn;
}

ETextSizeLevel USaveSubsystem::GetTextSizeLevel() const
{
	const uint8 Saved = SaveGame->Data.Settings.TextSize;
	return Saved <= static_cast<uint8>(ETextSizeLevel::Larger) ? static_cast<ETextSizeLevel>(Saved) : ETextSizeLevel::Normal;
}

bool USaveSubsystem::IsElementLettersOn() const
{
	return SaveGame->Data.Settings.bElementLetters;
}

void USaveSubsystem::SetElementLettersOn(bool bOn)
{
	SaveGame->Data.Settings.bElementLetters = bOn;
}

bool USaveSubsystem::IsAIFinishesIdleTurnOn() const
{
	return SaveGame->Data.Settings.bAIFinishesIdleTurn;
}

void USaveSubsystem::SetAIFinishesIdleTurnOn(bool bOn)
{
	SaveGame->Data.Settings.bAIFinishesIdleTurn = bOn;
}

void USaveSubsystem::SetTextSizeLevel(ETextSizeLevel Level)
{
	SaveGame->Data.Settings.TextSize = static_cast<uint8>(Level);
	WoRTextSize::Apply(Level, this);
}

bool USaveSubsystem::IsBoundToPlayer() const
{
	return SaveGame && SaveGame->GetLocalPlayer() != nullptr;
}

bool USaveSubsystem::HasSave() const
{
	// Bound first: the placeholder object made before a player joins has version 0, not the invalid one.
	return IsBoundToPlayer() && SaveGame->GetSavedDataVersion() != SaveGame->GetInvalidDataVersion();
}

void USaveSubsystem::AddPlayTime()
{
	const double Now = FPlatformTime::Seconds();
	SaveGame->Data.PlaySeconds += Now - PlayClock;
	PlayClock = Now;
}

bool USaveSubsystem::WasWiped() const
{
	return SaveGame && SaveGame->WasWiped();
}

int32 USaveSubsystem::GetWipedFromVersion() const
{
	return SaveGame ? SaveGame->GetWipedFromVersion() : 0;
}

double USaveSubsystem::GetPlaySeconds() const
{
	return SaveGame ? SaveGame->Data.PlaySeconds + (FPlatformTime::Seconds() - PlayClock) : 0.0;
}

FString USaveSubsystem::GetAppliedTestSet() const
{
	return SaveGame ? SaveGame->Data.AppliedTestSet : FString();
}

void USaveSubsystem::SetAppliedTestSet(const FString &Fingerprint)
{
	if (SaveGame)
	{
		SaveGame->Data.AppliedTestSet = Fingerprint;
	}
}

// ==================== CAPTURE ====================

FSavedParty USaveSubsystem::CaptureParty(const UParty *Party, bool bKeepVitals)
{
	FSavedParty Saved;
	if (!Party)
	{
		return Saved;
	}
	Saved.bHasParty = true;
	Saved.DisplayName = Party->DisplayName;
	Saved.bLetAIFinish = Party->bLetAIFinish;
	for (const FPartyMember &Member : Party->Members)
	{
		// B-076: a run-only member belongs to the run; without one it isn't kept.
		if (Member.bRunOnly && !bKeepVitals)
		{
			continue;
		}
		FSavedPartyMember &Out = Saved.Members.AddDefaulted_GetRef();
		Out.CharacterData = FSavedAssetRef::Make(Member.CharacterData);
		Out.PawnClass = FSoftClassPath(Member.PawnClass.ToSoftObjectPath().ToString());
		Out.PreferredRow = Member.PreferredRow;
		Out.PreferredColumn = Member.PreferredColumn;
		Out.bPlayerControlled = Member.bPlayerControlled;
		Out.AISeatDifficulty = Member.AISeatDifficulty;
		Out.HeadStartMind = Member.HeadStartMind; // B-348b
		Out.HeadStartBody = Member.HeadStartBody;
		Out.HeadStartSpirit = Member.HeadStartSpirit;
		Out.KeptMind = Member.KeptMind; // B-555 (D-237)
		Out.KeptBody = Member.KeptBody;
		Out.KeptSpirit = Member.KeptSpirit;
		Out.bHasKeptLevels = Member.bHasKeptLevels;
		Out.bBrokenDarkness = Member.bBrokenDarkness; // B-348c: beyond the run
		Out.bRunOnly = Member.bRunOnly;
		Out.RunWeapon = Member.RunWeapon;
		Out.RunRing = Member.RunRing;
		Out.MemberId = Member.MemberId; // B-360b: the pool's keys for a copy name this id
		Out.bKeyedByMember = Member.bKeyedByMember;
		Out.GuardStyle = Member.GuardStyle; // B-392 (D-170)
		Out.GuardWeaponId = Member.GuardWeaponId;
		Out.ParryElementPriority = Member.ParryElementPriority; // B-393 (D-170)
		Out.Picks = Member.Picks; // B-554 (D-228)
		Out.SpiritForm = Member.SpiritForm; // B-558 (D-238)
		Out.SpiritBody = Member.SpiritBody;
		// B-507 (D-221, v40): the field skill, the field attack pick and the weapon in hand are saved on the worn-gear record.
		if (bKeepVitals)
		{
			Out.CurrentHP = Member.CurrentHP;
			Out.CurrentEP = Member.CurrentEP;
			Out.CarriedGear = FSavedCarriedGear::Make(Member.CarriedGear);
			Out.CarriedAbsorption = Member.CarriedAbsorption;
			Out.RunStrain = Member.RunStrain; // B-348c: the run's strain goes with the run
		}
	}
	return Saved;
}

FSavedWallet USaveSubsystem::CaptureWallet(const UCurrencyComponent *Wallet)
{
	FSavedWallet Saved;
	if (!Wallet)
	{
		return Saved;
	}
	Saved.bHasWallet = true;
	auto Bank = [&Saved, Wallet](ECurrencyType Currency, uint8 SubKey)
	{
		const int32 Amount = Wallet->GetBalance(Currency, SubKey);
		if (Amount > 0)
		{
			FSavedBalance &Balance = Saved.Balances.AddDefaulted_GetRef();
			Balance.Currency = static_cast<uint8>(Currency);
			Balance.SubKey = SubKey;
			Balance.Amount = Amount;
		}
	};
	for (const ECurrencyType Currency : BANKED_SCALARS)
	{
		Bank(Currency, 0);
	}
	// OBSOLETE (B-333): nothing earns typed essence now (D-125); delete in the sweep (D-124).
	for (uint8 Key = 0; Key <= static_cast<uint8>(EEssenceType::Ability); ++Key)
	{
		Bank(ECurrencyType::EssenceTyped, Key);
	}
	return Saved;
}

FSavedPool USaveSubsystem::CapturePool(const UPoolSubsystem &Pool)
{
	FSavedPool Saved;
	for (const FWeaponInventoryEntry &E : Pool.GetOwnedWeapons())
	{
		Saved.Gear.Add_GetRef(SaveItem(E.Weapon, E, E.PersistentID)).Gear = SaveGearDetail(E);
	}
	for (const FRingInventoryEntry &E : Pool.GetOwnedRings())
	{
		Saved.Gear.Add_GetRef(SaveItem(E.Ring, E, E.PersistentID)).Gear = SaveGearDetail(E);
	}
	// B-380b (D-164): owned apparel in the one gear list (the kind follows from the asset), with its socket; an
	// evolution there is kept as a ref, as SaveGearDetail does.
	for (const FApparelEntry &E : Pool.GetOwnedApparel())
	{
		FSavedOwnedItem &Item = Saved.Gear.Add_GetRef(SaveItem(E.Apparel.Get(), E, E.PersistentID));
		Item.Gear.Attached = E.AttachedItem;
		Item.Gear.EvolutionItem = FSavedAssetRef::Make(E.AttachedItem.Evolution.Item);
		Item.Gear.Attached.Evolution.Item = nullptr;
		Item.Gear.StatBonus = E.StatBonus;
		Item.Gear.ApparelBonusLine = E.BonusLine; // B-475
	}
	for (const FEvolutionInventoryEntry &E : Pool.GetOwnedEvolutions())
	{
		FSavedOwnedItem &Item = Saved.Evolutions.Add_GetRef(SaveItem(E.Item, E, E.InstanceID));
		Item.Durability = E.CurrentDurability;
	}
	for (const FSpellInstance &E : Pool.GetOwnedSpells())
	{
		Saved.Spells.Add(SaveItem(E.Spell, E, E.InstanceID));
	}
	for (const FAbilityInstance &E : Pool.GetOwnedAbilities())
	{
		Saved.Abilities.Add(SaveItem(E.Ability, E, E.InstanceID));
	}
	for (const TMap<FCrystalId, int32> *Stacks : {&Pool.GetCrystals(), &Pool.GetStones()})
	{
		for (const TPair<FCrystalId, int32> &Stack : *Stacks)
		{
			FSavedCrystalStack &Out = Saved.Crystals.AddDefaulted_GetRef();
			Out.Type = static_cast<uint8>(Stack.Key.Type);
			Out.Tier = Stack.Key.Tier;
			Out.StoneStat = static_cast<uint8>(Stack.Key.StoneStat); // B-353
			Out.Count = Stack.Value;
		}
	}
	for (const TPair<FGuid, FName> &Worn : Pool.GetWearers())
	{
		Saved.Wearers.Add({Worn.Key, Worn.Value});
	}
	for (const TPair<FGuid, FName> &Owned : Pool.GetGearOwners())
	{
		Saved.Owners.Add({Owned.Key, Owned.Value});
	}
	Saved.BankedCharacters = Pool.GetBankedCharacters().Array();
	// B-322: a pouch per character.
	for (const TPair<FName, FPoolPouch> &Pouch : Pool.GetPouches())
	{
		FSavedPouch &Out = Saved.Pouches.AddDefaulted_GetRef();
		Out.Character = Pouch.Key;
		Out.SlotCount = Pouch.Value.SlotCount;
		TArray<FCrystalId> StackIds; // in the order written, so the pick can name its stacks by index
		for (const TPair<FCrystalId, int32> &Stack : Pouch.Value.Stacks)
		{
			FSavedCrystalStack &OutStack = Out.Stacks.AddDefaulted_GetRef();
			OutStack.Type = static_cast<uint8>(Stack.Key.Type);
			OutStack.Tier = Stack.Key.Tier;
			OutStack.StoneStat = static_cast<uint8>(Stack.Key.StoneStat); // B-353
			OutStack.Count = Stack.Value;
			StackIds.Add(Stack.Key);
		}
		// B-575 (D-250, v45): the fight-item pick, in pick order.
		for (const FCrystalId &Picked : Pouch.Value.FightItems)
		{
			const int32 StackIndex = StackIds.IndexOfByKey(Picked);
			if (StackIndex != INDEX_NONE)
			{
				Out.FightItemStacks.Add(StackIndex);
			}
		}
	}
	Saved.BankedItemCharacters = Pool.GetBankedItemCharacters().Array();
	Saved.HubGear = Pool.GetHubGear().Array(); // B-509
	for (const TPair<FGuid, FGuid> &Set : Pool.GetGearSets()) // B-655
	{
		Saved.GearSets.Add({Set.Key, Set.Value});
	}
	Saved.BondedEvolutions = Pool.GetBondedEvolutions().Array(); // B-656
	for (const TPair<FName, FClassDefaultKitIDs> &Kit : Pool.GetAllClassDefaultKits()) // B-511
	{
		Saved.ClassDefaultKits.Add({Kit.Key, Kit.Value.Pieces, Kit.Value.OffHands, Kit.Value.Apparel});
	}
	for (const TPair<FName, FPoolCustomLoadouts> &Custom : Pool.GetAllCustomLoadouts())
	{
		FSavedCharacterLoadouts &Out = Saved.CustomLoadouts.AddDefaulted_GetRef();
		Out.Character = Custom.Key;
		for (const FSavedLoadout &Loadout : Custom.Value.Loadouts)
		{
			Out.Loadouts.Add(SaveCustomLoadout(Loadout));
		}
	}
	for (const TPair<FName, FWornGear> &Record : Pool.GetAllWornGear()) // D-221 (B-507, v40)
	{
		Saved.WornGear.Add(SaveWornGearRecord(Record.Key, Record.Value));
	}
	Saved.UpgradeMemory = Pool.GetUpgradeMemory(); // B-314b (D-097)
	const auto SaveSkills = [](const TMap<FName, FPoolSkills> &From, TArray<FSavedCharacterSkills> &To)
	{
		for (const TPair<FName, FPoolSkills> &Skills : From)
		{
			FSavedCharacterSkills &Out = To.AddDefaulted_GetRef();
			Out.Character = Skills.Key;
			for (const FSpellInstance &E : Skills.Value.Spells)
			{
				Out.Spells.Add(SaveItem(E.Spell, E, E.InstanceID));
			}
			for (const FAbilityInstance &E : Skills.Value.Abilities)
			{
				Out.Abilities.Add(SaveItem(E.Ability, E, E.InstanceID));
			}
		}
	};
	SaveSkills(Pool.GetCharacterSkills(), Saved.CharacterSkills); // B-316b
	SaveSkills(Pool.GetRunStartSkills(), Saved.RunStartSkills); // B-523
	Saved.OwnedInfusionLooks = Pool.GetOwnedInfusionLookPaths(); // B-626c
	for (const TPair<FName, FPoolLookPicks> &Character : Pool.GetAllInfusionLookPicks())
	{
		for (const EInfusionLookKind Place : {EInfusionLookKind::Weapon, EInfusionLookKind::Ring, EInfusionLookKind::Aura}) // D-279
		{
			for (const TPair<FName, FSoftObjectPath> &Pick : *Character.Value.ForPlace(Place))
			{
				Saved.InfusionLookPicks.Add({Character.Key, Pick.Key, Pick.Value, Place});
			}
		}
	}
	return Saved;
}

FSavedRun USaveSubsystem::CaptureRun(const UTrialRunSubsystem &TrialRun, int32 RunGold)
{
	FSavedRun Saved;
	if (!TrialRun.IsRunActive())
	{
		return Saved;
	}
	Saved.bHasRun = true;
	Saved.Trial = FSavedAssetRef::Make(TrialRun.GetActiveTrial());
	Saved.RunSeed = TrialRun.GetRunSeed();
	Saved.VariationIndex = TrialRun.GetVariationIndex();
	Saved.Difficulty = static_cast<uint8>(TrialRun.GetTrialDifficulty());
	Saved.BeatenEncounters = TrialRun.GetBeatenEncounters().Array();
	Saved.FoundFeatures = TrialRun.GetFoundFeatures();
	Saved.ItemsFound = TrialRun.GetRunItemsFound(); // B-632
	Saved.RunSeconds = TrialRun.GetRunSeconds();
	for (const UMemoryData *Memory : TrialRun.GetRunMemories())
	{
		Saved.RunMemories.Add(FSavedAssetRef::Make(Memory));
	}
	Saved.RunGold = RunGold;
	Saved.Wipes = TrialRun.GetRunWipes(); // B-362
	Saved.MainBossLosses = TrialRun.GetRunMainBossLosses();
	Saved.LastRestSpot = TrialRun.GetLastRestSpot();
	Saved.DroppedPrisms = TrialRun.GetDroppedPrisms(); // B-362b
	Saved.bDropHasSpot = TrialRun.GetDropSpot(Saved.DropSpot); // B-362c
	Saved.TallyHubGold = TrialRun.GetRunTally().HubGold; // B-073
	Saved.TallyGearEssence = TrialRun.GetRunTally().GearEssence;
	Saved.TallySkillEssence = TrialRun.GetRunTally().SkillEssence;
	Saved.bTallyBossBeaten = TrialRun.IsRunBossBeaten();
	Saved.BeatenMiniBosses = TrialRun.GetBeatenMiniBosses(); // B-187c
	Saved.EncounterRevivals = TrialRun.GetEncounterRevivalCounts();
	// CS-5 (audit clash 5): the run's levels, so a resumed run keeps them, the vendor's price step and the waiting ones.
	TSet<FName> LevelKeys(TrialRun.GetRunLevelKeys());
	for (const TPair<FName, int32> &Waiting : TrialRun.GetAllUnspentLevels())
	{
		LevelKeys.Add(Waiting.Key);
	}
	for (const FName &Key : LevelKeys)
	{
		FSavedRunLevels &Out = Saved.RunLevels.AddDefaulted_GetRef();
		Out.CharacterKey = Key;
		Out.Mind = TrialRun.GetRunEarnedLevels(Key, EWorldPillar::Mind);
		Out.Body = TrialRun.GetRunEarnedLevels(Key, EWorldPillar::Body);
		Out.Spirit = TrialRun.GetRunEarnedLevels(Key, EWorldPillar::Spirit);
		Out.Purchases = TrialRun.GetRunLevelPurchases(Key);
		Out.OverMind = TrialRun.GetRunOverCap(Key, EWorldPillar::Mind);
		Out.OverBody = TrialRun.GetRunOverCap(Key, EWorldPillar::Body);
		Out.OverSpirit = TrialRun.GetRunOverCap(Key, EWorldPillar::Spirit);
		Out.Unspent = TrialRun.GetUnspentLevels(Key);
	}
	// B-314b (Q-314): the open run layer, so a resumed run keeps its found gear run-only and its home gear's home state.
	const UGameInstance *GI = TrialRun.GetGameInstance();
	const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	if (Pool && Pool->IsRunLayerActive())
	{
		Saved.bHasRunLayer = true;
		for (const TPair<FGuid, FPoolRunMark> &Mark : Pool->GetRunMarks())
		{
			Saved.RunMarks.Add(SaveRunMark(Mark.Key, Mark.Value));
		}
		Saved.bHasRunStartItems = true; // B-439b
		for (const TPair<FCrystalId, int32> &Stack : Pool->GetRunStartItems())
		{
			FSavedCrystalStack &Out = Saved.RunStartItems.AddDefaulted_GetRef();
			Out.Type = static_cast<uint8>(Stack.Key.Type);
			Out.Tier = Stack.Key.Tier;
			Out.StoneStat = static_cast<uint8>(Stack.Key.StoneStat);
			Out.Count = Stack.Value;
		}
		for (const TPair<FName, FWornGear> &Start : Pool->GetRunStartWornGear()) // B-508 (D-219, v41)
		{
			Saved.RunStartWornGear.Add(SaveWornGearRecord(Start.Key, Start.Value));
		}
	}
	return Saved;
}

// ==================== RESTORE ====================

bool USaveSubsystem::RestoreRun(const FSavedRun &Saved, UTrialRunSubsystem &TrialRun)
{
	if (!Saved.bHasRun)
	{
		return false;
	}
	UTrialData *Trial = Saved.Trial.ResolveAs<UTrialData>();
	if (!Trial)
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] Saved run dropped: trial %s not found"), *Saved.Trial.Path.ToString());
		return false;
	}
	if (Saved.RunSeed == 0)
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] Saved run of %s dropped: no run seed"), *Saved.Trial.Path.ToString());
		return false;
	}
	TArray<UMemoryData *> Memories;
	for (const FSavedAssetRef &Ref : Saved.RunMemories)
	{
		if (UMemoryData *Memory = Ref.ResolveAs<UMemoryData>())
		{
			Memories.Add(Memory);
		}
		else
		{
			UE_LOG(LogWoR, Warning, TEXT("[Save] Run memory %s not found; dropped"), *Ref.Path.ToString());
		}
	}
	const ETrialDifficulty Difficulty = StaticEnum<ETrialDifficulty>()->IsValidEnumValue(Saved.Difficulty)
		? static_cast<ETrialDifficulty>(Saved.Difficulty)
		: TrialGate::DEFAULT_DIFFICULTY;
	TrialRun.RestoreRun(Trial, Saved.RunSeed, Saved.VariationIndex, Difficulty, Saved.BeatenEncounters,
						Saved.FoundFeatures, Memories);
	TrialRun.RestoreRunLosses(Saved.Wipes, Saved.MainBossLosses, Saved.LastRestSpot); // B-362
	TrialRun.RestoreRunStats(Saved.ItemsFound, Saved.RunSeconds); // B-632: after RestoreRun cleared them
	TrialRun.RestoreDrop(Saved.DroppedPrisms, Saved.bDropHasSpot, Saved.DropSpot); // B-362b, B-362c: with its spot
	FRunPayout Tally; // B-073: the run's reward tally, still to be paid at its end
	Tally.HubGold = Saved.TallyHubGold;
	Tally.GearEssence = Saved.TallyGearEssence;
	Tally.SkillEssence = Saved.TallySkillEssence;
	TrialRun.RestoreRunTally(Tally);
	if (Saved.bTallyBossBeaten)
	{
		TrialRun.MarkRunBossBeaten();
	}
	TrialRun.RestoreMiniBossRevivals(Saved.BeatenMiniBosses, Saved.EncounterRevivals); // B-187c: after RestoreRun cleared them
	for (const FSavedRunLevels &Levels : Saved.RunLevels) // CS-5: after RestoreRun cleared them
	{
		const FName Key = Levels.CharacterKey;
		TrialRun.AddRunEarnedLevels(Key, EWorldPillar::Mind, Levels.Mind);
		TrialRun.AddRunEarnedLevels(Key, EWorldPillar::Body, Levels.Body);
		TrialRun.AddRunEarnedLevels(Key, EWorldPillar::Spirit, Levels.Spirit);
		for (int32 Bought = 0; Bought < Levels.Purchases; ++Bought)
		{
			TrialRun.AddRunLevelPurchase(Key);
		}
		const auto RestoreOverCap = [&TrialRun, Key](EWorldPillar Pillar, int32 Points)
		{
			for (int32 Point = 0; Point < Points; ++Point)
			{
				TrialRun.AddRunOverCap(Key, Pillar); // false at the cap: the rest are dropped
			}
		};
		RestoreOverCap(EWorldPillar::Mind, Levels.OverMind);
		RestoreOverCap(EWorldPillar::Body, Levels.OverBody);
		RestoreOverCap(EWorldPillar::Spirit, Levels.OverSpirit);
		TrialRun.AddUnspentLevels(Key, Levels.Unspent);
	}
	// B-314b: the saved layer replaces the fresh one RestoreRun opened (the store was loaded from this same save).
	UGameInstance *GI = TrialRun.GetGameInstance();
	UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	if (Pool && !Saved.bHasRunLayer)
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] The saved run has no run layer: the resumed run takes the gear as saved as its home state"));
	}
	else if (Pool)
	{
		RestoreSavedRunLayer(Saved, *Pool);
	}
	return true;
}

void USaveSubsystem::RestoreSavedRunLayer(const FSavedRun &Saved, UPoolSubsystem &Pool)
{
	TMap<FGuid, FPoolRunMark> Marks;
	for (const FSavedRunMark &In : Saved.RunMarks)
	{
		Marks.Add(In.GearID, RestoreRunMark(In));
	}
	Pool.RestoreRunLayer(Marks);
	if (Saved.bHasRunStartItems) // B-439b: else RestoreRunLayer's own count (what is held now) stands
	{
		TMap<FCrystalId, int32> StartItems;
		for (const FSavedCrystalStack &Stack : Saved.RunStartItems)
		{
			if (Stack.Count > 0 && StaticEnum<ECrystalType>()->IsValidEnumValue(Stack.Type))
			{
				StartItems.FindOrAdd(StatStone::Normalize(FCrystalId(static_cast<ECrystalType>(Stack.Type), Stack.Tier,
																	 static_cast<ESubStat>(Stack.StoneStat)))) += Stack.Count;
			}
		}
		Pool.RestoreRunStartItems(StartItems);
	}
	Pool.RestoreRunStartWornGear(RestoreWornGearRecords(Saved.RunStartWornGear)); // B-508 (D-219, v41)
}

bool USaveSubsystem::RestoreParty(const FSavedParty &Saved, UPartySessionSubsystem &PartySession)
{
	TArray<FPartyMember> Members;
	for (const FSavedPartyMember &In : Saved.Members)
	{
		FPartyMember Member;
		Member.Picks = In.Picks; // B-554 (D-228): a built player is built again from its picks
		Member.SpiritForm = In.SpiritForm; // B-558 (D-238)
		Member.SpiritBody = In.SpiritBody;
		Member.CharacterData = In.Picks.IsSet() ? WoRPlayerBuild::Build(In.Picks, PartySession.GetGameInstance())
												: In.CharacterData.ResolveAs<UCharacterData>();
		Member.PawnClass = TSoftClassPtr<ACombatCharacter>(FSoftObjectPath(In.PawnClass.ToString()));
		if (!Member.IsValidMember())
		{
			UE_LOG(LogWoR, Warning, TEXT("[Save] Party member %s dropped: character or pawn class not found"),
				   *In.CharacterData.Path.ToString());
			continue;
		}
		Member.PreferredRow = In.PreferredRow;
		Member.PreferredColumn = In.PreferredColumn;
		Member.bPlayerControlled = In.bPlayerControlled;
		Member.AISeatDifficulty = In.AISeatDifficulty;
		Member.HeadStartMind = In.HeadStartMind; // B-348b
		Member.HeadStartBody = In.HeadStartBody;
		Member.HeadStartSpirit = In.HeadStartSpirit;
		Member.KeptMind = In.KeptMind; // B-555 (D-237)
		Member.KeptBody = In.KeptBody;
		Member.KeptSpirit = In.KeptSpirit;
		Member.bHasKeptLevels = In.bHasKeptLevels;
		Member.bBrokenDarkness = In.bBrokenDarkness; // B-348c
		Member.RunStrain = In.RunStrain;
		Member.bRunOnly = In.bRunOnly;
		Member.RunWeapon = In.RunWeapon;
		Member.RunRing = In.RunRing;
		Member.MemberId = In.MemberId; // B-360b (RestoreLocalParty mints one when invalid)
		Member.bKeyedByMember = In.bKeyedByMember;
		Member.GuardStyle = In.GuardStyle; // B-392 (D-170)
		Member.GuardWeaponId = In.GuardWeaponId;
		Member.ParryElementPriority = In.ParryElementPriority; // B-393 (D-170)
		// B-507 (D-221, v40): the wheel pick and weapon in hand come from the worn-gear record (RestorePool).
		Member.CurrentHP = In.CurrentHP;
		Member.CurrentEP = In.CurrentEP;
		Member.CarriedGear = In.CarriedGear.Restore();
		Member.CarriedAbsorption = In.CarriedAbsorption;
		Members.Add(Member);
	}
	return PartySession.RestoreLocalParty(Saved.DisplayName, Saved.bLetAIFinish, Members) != nullptr;
}

void USaveSubsystem::ApplyWallet(const FSavedWallet &Saved, UCurrencyComponent *Wallet)
{
	if (!Wallet || !Saved.bHasWallet)
	{
		return;
	}
	// B-550 (D-235): an older save's Gear and Skill essence are added together into Dormant Essence.
	TMap<TPair<ECurrencyType, uint8>, int32> Kept;
	for (const FSavedBalance &Balance : Saved.Balances)
	{
		if (StaticEnum<ECurrencyType>()->IsValidEnumValue(Balance.Currency))
		{
			Kept.FindOrAdd({CurrencyBalances::KeptIn(static_cast<ECurrencyType>(Balance.Currency)), Balance.SubKey}) += Balance.Amount;
		}
	}
	for (const TPair<TPair<ECurrencyType, uint8>, int32> &Balance : Kept)
	{
		const ECurrencyType Currency = Balance.Key.Key;
		const int32 Missing = Balance.Value - Wallet->GetBalance(Currency, Balance.Key.Value);
		if (Currency != ECurrencyType::Gold && Missing > 0)
		{
			Wallet->Add(Currency, Missing, Balance.Key.Value);
		}
	}
}

int32 USaveSubsystem::RestorePool(const FSavedPool &Saved, UPoolSubsystem &Pool)
{
	int32 Restored = 0;
	// B-308: one gear list; the kind follows from the asset.
	for (const FSavedOwnedItem &In : Saved.Gear)
	{
		UObject *Asset = In.Def.Resolve();
		if (UWeaponData *Weapon = Cast<UWeaponData>(Asset))
		{
			FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(Weapon);
			Entry.PersistentID = In.InstanceID;
			Entry.Tier = In.Tier;
			Entry.Quality = In.Quality;
			RestoreGearDetail(In.Gear, Entry);
			Pool.AddWeaponToPool(Entry);
			++Restored;
		}
		else if (URingData *Ring = Cast<URingData>(Asset))
		{
			FRingInventoryEntry Entry = FRingInventoryEntry::CreateFromRing(Ring);
			Entry.PersistentID = In.InstanceID;
			Entry.Tier = In.Tier;
			Entry.Quality = In.Quality;
			RestoreGearDetail(In.Gear, Entry);
			Pool.AddRingToPool(Entry);
			++Restored;
		}
		else if (UApparelData *Apparel = Cast<UApparelData>(Asset)) // B-380b
		{
			FApparelEntry Entry = FApparelEntry::CreateFromApparel(Apparel);
			Entry.PersistentID = In.InstanceID;
			Entry.Tier = In.Tier;
			Entry.Quality = In.Quality;
			Entry.AttachedItem = In.Gear.Attached;
			Entry.AttachedItem.Evolution.Item = In.Gear.EvolutionItem.ResolveAs<UEvolutionItemData>();
			// Review: a socket apparel cannot hold (a corrupt or retired attachment) loads empty.
			if (!Entry.AttachedItem.IsEmpty() && (!ApparelRules::CanSocket(Entry.AttachedItem) ||
												  (Entry.AttachedItem.IsEvolution() && !Entry.AttachedItem.Evolution.Item)))
			{
				UE_LOG(LogWoR, Warning, TEXT("[Save] apparel %s: its socket could not be restored - left empty"), *Apparel->GetName());
				Entry.AttachedItem = FRuntimeAttachedItem();
			}
			Entry.StatBonus = In.Gear.StatBonus;
			Entry.BonusLine = In.Gear.ApparelBonusLine; // B-475: kept (an id is set, so the pool rolls none)
			Pool.AddApparelToPool(Entry);
			++Restored;
		}
	}
	for (const FSavedOwnedItem &In : Saved.Evolutions)
	{
		if (UEvolutionItemData *Item = In.Def.ResolveAs<UEvolutionItemData>())
		{
			FEvolutionInventoryEntry Entry;
			Entry.Item = Item;
			Entry.InstanceID = In.InstanceID;
			Entry.Tier = In.Tier;
			Entry.Quality = In.Quality;
			Entry.CurrentDurability = In.Durability;
			Pool.AddEvolutionToPool(Entry);
			++Restored;
		}
	}
	for (const FSavedOwnedItem &In : Saved.Spells)
	{
		if (USpellData *Spell = In.Def.ResolveAs<USpellData>())
		{
			FSpellInstance Instance(Spell);
			Instance.InstanceID = In.InstanceID;
			Instance.Tier = In.Tier;
			Instance.Quality = In.Quality;
			Pool.AddSpellToPool(Instance);
			++Restored;
		}
	}
	for (const FSavedOwnedItem &In : Saved.Abilities)
	{
		if (UAbilityData *Ability = In.Def.ResolveAs<UAbilityData>())
		{
			FAbilityInstance Instance(Ability);
			Instance.InstanceID = In.InstanceID;
			Instance.Tier = In.Tier;
			Instance.Quality = In.Quality;
			Pool.AddAbilityToPool(Instance);
			++Restored;
		}
	}
	for (const FSavedCrystalStack &In : Saved.Crystals)
	{
		if (!StaticEnum<ECrystalType>()->IsValidEnumValue(In.Type))
		{
			continue;
		}
		// B-353 (D-142): a StatStone keeps its sub-stat; an old single-stat stone loads as the StatStone it now is.
		const FCrystalId Id = StatStone::Normalize(FCrystalId(static_cast<ECrystalType>(In.Type), In.Tier, static_cast<ESubStat>(In.StoneStat)));
		Pool.AddCrystalToPool(Id, In.Count);
		++Restored;
	}
	TMap<FGuid, FName> Wearers;
	for (const FSavedWearer &Worn : Saved.Wearers)
	{
		Wearers.Add(Worn.GearID, Worn.Character);
	}
	Pool.RestoreSharedGear(Wearers, Saved.BankedCharacters);
	TMap<FGuid, FName> Owners;
	for (const FSavedWearer &Owned : Saved.Owners)
	{
		Owners.Add(Owned.GearID, Owned.Character);
	}
	Pool.RestoreGearOwners(Owners);
	// B-322: a pouch per character.
	auto ReadStackId = [](const FSavedCrystalStack &Stack, FCrystalId &OutId)
	{
		if (Stack.Count <= 0 || !StaticEnum<ECrystalType>()->IsValidEnumValue(Stack.Type))
		{
			return false;
		}
		OutId = StatStone::Normalize(FCrystalId(static_cast<ECrystalType>(Stack.Type), Stack.Tier, static_cast<ESubStat>(Stack.StoneStat))); // B-353
		return true;
	};
	auto ReadStacks = [&Restored, &ReadStackId](const TArray<FSavedCrystalStack> &In, TMap<FCrystalId, int32> &Out)
	{
		for (const FSavedCrystalStack &Stack : In)
		{
			FCrystalId Id;
			if (ReadStackId(Stack, Id))
			{
				Out.FindOrAdd(Id) += Stack.Count;
				++Restored;
			}
		}
	};
	TMap<FName, FPoolPouch> Pouches;
	for (const FSavedPouch &In : Saved.Pouches)
	{
		if (In.Character.IsNone())
		{
			continue;
		}
		FPoolPouch &Pouch = Pouches.FindOrAdd(In.Character);
		Pouch.SlotCount = In.SlotCount;
		ReadStacks(In.Stacks, Pouch.Stacks);
		// B-575 (D-250, v45): the pick, as saved. RestorePouches drops what a damaged save can't back.
		for (const int32 StackIndex : In.FightItemStacks)
		{
			FCrystalId Picked;
			if (In.Stacks.IsValidIndex(StackIndex) && ReadStackId(In.Stacks[StackIndex], Picked))
			{
				Pouch.FightItems.AddUnique(Picked);
			}
		}
	}
	Pool.RestorePouches(Pouches, Saved.BankedItemCharacters);
	Pool.RestoreHubGear(TSet<FGuid>(Saved.HubGear)); // B-509
	TMap<FGuid, FGuid> GearSets; // B-655: a set whose hand is gone is left out
	for (const FSavedGearSet &Set : Saved.GearSets)
	{
		if (Pool.FindWeaponInPool(Set.MainHand) && Pool.FindWeaponInPool(Set.OffHand))
		{
			GearSets.Add(Set.MainHand, Set.OffHand);
		}
	}
	Pool.RestoreGearSets(GearSets);
	TSet<FGuid> Bonds; // B-656: a bond whose evolution is gone is left out
	for (const FGuid &Bonded : Saved.BondedEvolutions)
	{
		if (Pool.FindEvolutionInPool(Bonded))
		{
			Bonds.Add(Bonded);
		}
	}
	Pool.RestoreEvolutionBonds(Bonds);
	TMap<FName, FClassDefaultKitIDs> Kits; // B-511
	for (const FSavedClassDefaultKit &Kit : Saved.ClassDefaultKits)
	{
		Kits.Add(Kit.CharacterKey, {Kit.Pieces, Kit.OffHands, Kit.Apparel});
	}
	Pool.RestoreClassDefaultKits(Kits);
	for (const FSavedCharacterLoadouts &Custom : Saved.CustomLoadouts)
	{
		TArray<FSavedLoadout> Loadouts;
		for (const FSavedCustomLoadout &Loadout : Custom.Loadouts)
		{
			Loadouts.Add(RestoreCustomLoadout(Loadout));
		}
		Pool.SetCustomLoadouts(Custom.Character, Loadouts);
	}
	// D-221 (B-507, v40); a piece that's gone leaves its place empty at the next draw
	const TMap<FName, FWornGear> WornGear = RestoreWornGearRecords(Saved.WornGear);
	Pool.RestoreWornGear(WornGear);
	// The wheel pick's home is the record: a party restored before the pool takes its members' picks from it.
	UPartySessionSubsystem *PartySession = Pool.GetGameInstance() ? Pool.GetGameInstance()->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	if (PartySession && !WornGear.IsEmpty())
	{
		PartySession->PullWheelPicksFromPool();
	}
	Pool.RestoreUpgradeMemory(Saved.UpgradeMemory); // B-314b (D-097)
	const auto RestoreSkills = [](const TArray<FSavedCharacterSkills> &From)
	{
		TMap<FName, FPoolSkills> CharacterSkills; // B-316b: a skill whose asset is gone is dropped
		for (const FSavedCharacterSkills &In : From)
		{
			if (In.Character.IsNone())
			{
				continue;
			}
			FPoolSkills &Skills = CharacterSkills.FindOrAdd(In.Character);
			for (const FSavedOwnedItem &Item : In.Spells)
			{
				if (USpellData *Spell = Item.Def.ResolveAs<USpellData>())
				{
					FSpellInstance &Instance = Skills.Spells.Add_GetRef(FSpellInstance(Spell));
					Instance.InstanceID = Item.InstanceID;
					Instance.Tier = Item.Tier;
					Instance.Quality = Item.Quality;
				}
			}
			for (const FSavedOwnedItem &Item : In.Abilities)
			{
				if (UAbilityData *Ability = Item.Def.ResolveAs<UAbilityData>())
				{
					FAbilityInstance &Instance = Skills.Abilities.Add_GetRef(FAbilityInstance(Ability));
					Instance.InstanceID = Item.InstanceID;
					Instance.Tier = Item.Tier;
					Instance.Quality = Item.Quality;
				}
			}
		}
		return CharacterSkills;
	};
	Pool.RestoreRunStartSkills(RestoreSkills(Saved.RunStartSkills)); // B-523: before the skills, whose listeners may read it
	Pool.RestoreCharacterSkills(RestoreSkills(Saved.CharacterSkills));
	TMap<FName, FPoolLookPicks> LookPicks; // B-626c: a pick whose look isn't owned is dropped
	for (const FSavedInfusionLookPick &Pick : Saved.InfusionLookPicks)
	{
		if (!Saved.OwnedInfusionLooks.Contains(Pick.Look))
		{
			continue;
		}
		FPoolLookPicks &Mine = LookPicks.FindOrAdd(Pick.Character);
		if (Pick.Place == EInfusionLookKind::None) // B-638 (D-279): a B-626c pick covered all three places
		{
			Mine.Weapon.Add(Pick.LookKey, Pick.Look);
			Mine.Hand.Add(Pick.LookKey, Pick.Look);
			Mine.Body.Add(Pick.LookKey, Pick.Look);
		}
		else if (TMap<FName, FSoftObjectPath> *InPlace = Mine.ForPlace(Pick.Place))
		{
			InPlace->Add(Pick.LookKey, Pick.Look);
		}
	}
	Pool.RestoreInfusionLooks(Saved.OwnedInfusionLooks, LookPicks);
	if (Restored > 0)
	{
		Pool.MarkPopulated();
	}
	return Restored;
}
