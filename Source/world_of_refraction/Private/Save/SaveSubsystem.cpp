
#include "Save/SaveSubsystem.h"
#include "Misc/PackageName.h"
#include "Save/CoopCheckpoint.h"
#include "Equipment/Crystals/FFusionId.h"
#include "Save/WoRSaveGame.h"
#include "Combat/Camera/CombatCameraTypes.h"
#include "UI/Settings/TextSizeSetting.h"
#include "UI/Combat/Battle/BattleHUDView.h"
#include "Character/CharacterData.h"
#include "Character/PlayerBuild.h"
#include "Misc/ConfigCacheIni.h"
#include "Character/Forms/CharacterFormSubsystem.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/EquipmentDataBase.h"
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
#include "Hub/VoidMarketSubsystem.h"
#include "Inventory/ItemTier.h"
#include "WoRLog.h"
#include <type_traits>

const TCHAR *USaveSubsystem::SLOT_NAME = TEXT("WoR_Main");

namespace
{
	// OBSOLETE EssenceTyped is per key.
	constexpr ECurrencyType BANKED_SCALARS[] = {ECurrencyType::Prisms, ECurrencyType::Diamond,
												ECurrencyType::GearEssence,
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

	FSavedRunMark SaveRunMark(const FGuid &GearID, const FPoolRunMark &Mark)
	{
		FSavedRunMark Out;
		Out.GearID = GearID;
		Out.bRunOnly = Mark.bRunOnly;
		Out.bBought = Mark.bBought;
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
		Mark.bBought = In.bBought;
		Mark.bOnRun = In.bOnRun;
		Mark.HomeAttached = In.HomeAttached;
		if (FusionRules::RETIRED && Mark.HomeAttached.Kind == EAttachedItemKind::Fusion)
		{
			Mark.HomeAttached = FRuntimeAttachedItem();  // D-141
		}
		Mark.HomeAttached.Evolution.Item = In.HomeEvolution.IsSet() ? In.HomeEvolution.ResolveAs<UEvolutionItemData>() : nullptr;
		Mark.HomeAttached.Crystal.Id = StatStone::Normalize(Mark.HomeAttached.Crystal.Id);  // D-142
		for (const FSavedAssetRef &Ref : In.HomeSpells)
		{
			Mark.HomeSpells.Add(Ref.IsSet() ? Ref.ResolveAs<USpellData>() : nullptr);
		}
		Mark.HomeDurability = In.HomeDurability;
		return Mark;
	}

	template <typename TGearEntry>
	FSavedGearDetail SaveGearDetail(const TGearEntry &Entry)
	{
		FSavedGearDetail Gear;
		Gear.Attached = Entry.AttachedItem;
		Gear.EvolutionItem = FSavedAssetRef::Make(Entry.AttachedItem.Evolution.Item);
		Gear.Attached.Evolution.Item = nullptr;
		Gear.StoneSocket = Entry.StoneSocket;
		Gear.bPrebuilt = Entry.bPrebuilt;  // D-231
		Gear.bCrystalRemovable = Entry.bCrystalRemovable;
		if constexpr (std::is_same_v<TGearEntry, FWeaponInventoryEntry>)
		{
			for (const UAbilityData *Pick : Entry.SkillPicks)  // D-145
			{
				Gear.SkillPicks.Add(FSavedAssetRef::Make(Pick));
			}
			Gear.bSkillSlotsActive = Entry.bSkillSlotsActive;
			Gear.bGateStarter = Entry.bGateStarter;  // D-305
		}
		else  // D-027, Q-098
		{
			for (const USpellData *Spell : Entry.AssignedSpells)
			{
				Gear.AssignedSpells.Add(FSavedAssetRef::Make(Spell));
			}
			for (const USpellData *Pick : Entry.SpellPicks)  // D-145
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

	template <typename TGearEntry>
	void RestoreGearDetail(const FSavedGearDetail &Gear, TGearEntry &Entry)
	{
		Entry.AttachedItem = Gear.Attached;
		if (FusionRules::RETIRED && Entry.AttachedItem.Kind == EAttachedItemKind::Fusion)
		{
			Entry.AttachedItem = FRuntimeAttachedItem();  // D-141
		}
		Entry.AttachedItem.Evolution.Item = Gear.EvolutionItem.IsSet() ? Gear.EvolutionItem.ResolveAs<UEvolutionItemData>() : nullptr;
		Entry.StoneSocket = Gear.StoneSocket;
		Entry.bPrebuilt = Gear.bPrebuilt;  // D-231
		Entry.bCrystalRemovable = Gear.bCrystalRemovable;
		Entry.StoneSocket.Crystal.Id = StatStone::Normalize(Entry.StoneSocket.Crystal.Id);  // D-142
		Entry.AttachedItem.Crystal.Id = StatStone::Normalize(Entry.AttachedItem.Crystal.Id);
		if constexpr (std::is_same_v<TGearEntry, FWeaponInventoryEntry>)
		{
			Entry.SkillPicks.Reset();
			for (const FSavedAssetRef &Ref : Gear.SkillPicks)  // D-145
			{
				Entry.SkillPicks.Add(Ref.IsSet() ? Ref.ResolveAs<UAbilityData>() : nullptr);
			}
			Entry.bSkillSlotsActive = Gear.bSkillSlotsActive;
			Entry.bGateStarter = Gear.bGateStarter;  // D-305
			// D-027, Q-098
			Entry.AssignedSpells.Reset();
			Entry.SpellPicks.Reset();
			Entry.bSpellSlotsActive = false;
		}
		else
		{
			Entry.SpellPicks.Reset();
			for (const FSavedAssetRef &Ref : Gear.SpellPicks)  // D-145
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

FSavedCrystalStack SaveCrystalStack(const FCrystalId &Id, int32 Count)
{
	FSavedCrystalStack Out;
	Out.Type = static_cast<uint8>(Id.Type);
	Out.Tier = Id.Tier;
	Out.StoneStat = static_cast<uint8>(Id.StoneStat);
	Out.Count = Count;
	return Out;
}

bool RestoreCrystalId(const FSavedCrystalStack &Stack, FCrystalId &OutId)
{
	if (!StaticEnum<ECrystalType>()->IsValidEnumValue(Stack.Type) || static_cast<ECrystalType>(Stack.Type) == ECrystalType::None)
	{
		return false;
	}
	OutId = StatStone::Normalize(FCrystalId(static_cast<ECrystalType>(Stack.Type), Stack.Tier, static_cast<ESubStat>(Stack.StoneStat)));
	return true;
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

// D-224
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
	Saved.PrimaryOffHand = FSavedAssetRef::Make(Loadout.PrimaryOffHandWeapon);  // D-209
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
	for (int32 Index = 0; Index < Loadout.Apparel.Num(); ++Index)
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
	Loadout.PrimaryOffHandWeapon = Saved.PrimaryOffHand.ResolveAs<UWeaponData>();  // D-209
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
	for (int32 Index = 0; Index < Saved.Apparel.Num(); ++Index)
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

// D-221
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
	WoRTextSize::Restore(this);
	UGameInstance *GI = GetGameInstance();
	GI->OnLocalPlayerAddedEvent.Remove(LocalPlayerAddedHandle);
	GI->OnLocalPlayerRemovedEvent.Remove(LocalPlayerRemovedHandle);
	FWorldDelegates::OnWorldInitializedActors.Remove(WorldActorsInitializedHandle);
	FWorldDelegates::OnWorldInitializedActors.Remove(OwnSaveReturnHandle);
	Super::Deinitialize();
}

void USaveSubsystem::HandleLocalPlayerAdded(ULocalPlayer *LocalPlayer)
{
	if (!IsBoundToPlayer() && !bPlayingHostCopy)
	{
		ActiveSlot = ReadLastSlot();  // D-229
		LoadForPlayer(LocalPlayer);
	}
}

void USaveSubsystem::HandleLocalPlayerRemoved(ULocalPlayer *LocalPlayer)
{
	if (IsBoundToPlayer() && SaveGame->GetLocalPlayer() == LocalPlayer)
	{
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
	AddPlayTime();
	SaveGame = Loaded;
	if (!Loaded->WasLoaded())
	{
		UE_LOG(LogWoR, Log, TEXT("[Save] No save in slot '%s': starting fresh"), *GetSlotName(ActiveSlot));
		return;
	}

	const FWoRSaveData &Data = Loaded->Data;
	UGameInstance *GI = GetGameInstance();
	const bool bParty = Data.Party.bHasParty && RestoreParty(Data.Party, *GI->GetSubsystem<UPartySessionSubsystem>());
	auto CountBuilt = [](const auto &Members) { return Members.FilterByPredicate([](const auto &Member) { return Member.Picks.IsSet(); }).Num(); };
	const UParty *Restored = GI->GetSubsystem<UPartySessionSubsystem>()->GetLocalParty();
	if (CountBuilt(Data.Party.Members) > (Restored && bParty ? CountBuilt(Restored->Members) + CountBuilt(Restored->Bench) : 0))
	{
		bWritesStopped = true;
		UE_LOG(LogWoR, Error, TEXT("[Save] Slot '%s': a player built from picks could not be built again (UPartySessionSubsystem PlayerCharacter); no automatic saves, so the file is kept as it is"),
			   *GetSlotName(ActiveSlot));
	}
	const int32 PoolEntries = RestorePool(Data.Pool, *GI->GetSubsystem<UPoolSubsystem>());
	RestoreStartKits(Data.Pool.StartKits, *GI->GetSubsystem<UTrialRunSubsystem>());
	RestorePortalBuys(Data.Pool.PortalBuys, *GI->GetSubsystem<UTrialRunSubsystem>());
	UCharacterFormSubsystem *Forms = GI->GetSubsystem<UCharacterFormSubsystem>();
	Forms->RestoreProgress(Data.Forms.Progress);
	Forms->RestoreWorn(Data.Forms.WornForm, Data.Forms.BaseForm == static_cast<uint8>(EPlayerBaseForm::Quinn) ? EPlayerBaseForm::Quinn : EPlayerBaseForm::Manny);
	Forms->RestoreOutfit(FOutfitSet::FromSaved(Data.Forms.CurrentOutfit));
	GI->GetSubsystem<UMemoryJournalSubsystem>()->Restore(Data.Journal);
	GI->GetSubsystem<UHiddenQuestSubsystem>()->Restore(Data.HiddenQuests);
	GI->GetSubsystem<UCurseSubsystem>()->Restore(Data.Curses);
	GI->GetSubsystem<UHiddenCounterSubsystem>()->Restore(Data.Counters);
	GI->GetSubsystem<UFieldSkillUnlockSubsystem>()->Restore(Data.FieldUnlocks);
	GI->GetSubsystem<UVoidMarketSubsystem>()->Restore(Data.VoidMarket.Bought);
	WoRTextSize::Apply(GetTextSizeLevel(), this);
	UE_LOG(LogWoR, Log, TEXT("[Save] Loaded slot '%s' (version %d): party %s, %d pool entries, wallet %s"),
		   *GetSlotName(ActiveSlot), Loaded->GetSavedDataVersion(), bParty ? TEXT("restored") : TEXT("not restored"), PoolEntries,
		   Data.Wallet.bHasWallet ? TEXT("banked") : TEXT("empty"));

	// D-291: a hub save starts with the leader alone (an older save may still hold companions)
	if (bParty && !Data.Run.bHasRun)
	{
		GI->GetSubsystem<UPartySessionSubsystem>()->EmptyToLeader();
	}
	// Q-408, Q-208
	if (Data.Run.bHasRun)
	{
		PendingRun = Data.Run;
		UWorld *World = GI->GetWorld();
		if (World && World->IsGameWorld() && World->AreActorsInitialized() && !WoRFrontEnd::IsFrontEndWorld(World))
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
	const TCHAR *const PERSONAL_FEATURE_NAME_MARK = TEXT("Chest");
}

void USaveSubsystem::RekeyRunForNewHost(FSavedRun &Run, const FString &OldHostKey, const FString &NewHostKey)
{
	if (OldHostKey.IsEmpty() || NewHostKey.IsEmpty() || OldHostKey == NewHostKey)
	{
		return;
	}
	const FString PlayerSeparator = TEXT("@");
	const FString NewHostSuffix = PlayerSeparator + NewHostKey;
	TMap<FName, FText> Rekeyed;
	int32 OldHostRecords = 0;
	int32 NewHostRecords = 0;
	for (const TPair<FName, FText> &Found : Run.FoundFeatures)
	{
		const FString Key = Found.Key.ToString();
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
		// D-060
		Copy->InitializeSaveGame(Local, SlotName, /*bWasLoaded=*/true);
	}
	if (!GI || !Copy || !Copy->Data.Run.bHasRun)
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] Hand-over: %s"), Copy ? TEXT("the copy holds no run") : TEXT("no checkpoint copy to host from"));
		return false;
	}
	// Q-234b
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
	const int32 PoolEntries = RestorePool(Copy->Data.Pool, *Pool);
	RestoreStartKits(Copy->Data.Pool.StartKits, *GI->GetSubsystem<UTrialRunSubsystem>());
	RestorePortalBuys(Copy->Data.Pool.PortalBuys, *GI->GetSubsystem<UTrialRunSubsystem>());
	AddPlayTime();
	SaveGame = Copy;
	bPlayingHostCopy = true;
	AdoptedSlotName = SlotName;
	AdoptedUpgradeMemory = Copy->Data.Pool.UpgradeMemory;
	RekeyRunForNewHost(Copy->Data.Run, OldHostKey, NewHostKey);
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
			continue;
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
	// D-060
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
	// Q-234d, D-097
	OutData = SaveGame->Data;
	OutData.Party = Own->Data.Party;
	OutData.Pool = Own->Data.Pool;
	OutData.Pool.UpgradeMemory = MergeRunUpgradeMemory(Own->Data.Pool.UpgradeMemory, AdoptedUpgradeMemory, SaveGame->Data.Pool.UpgradeMemory);
	OutData.Run = FSavedRun();
	// shortcut: the copy's play time is the old host's, so the own save keeps its own; the handed-over run's time is not added to it.
	OutData.PlaySeconds = Own->Data.PlaySeconds;
	return true;
}

void USaveSubsystem::EndHandedOverRun()
{
	if (!bPlayingHostCopy)
	{
		return;
	}
	UWoRSaveGame *Own = LoadOwnSaveGame(GetSlotName(ActiveSlot));
	bool bWritten = false;
	if (Own && BuildOwnSaveFrom(GetSlotName(ActiveSlot), Own->Data) && Own->GetLocalPlayer() && !bWritesStopped)
	{
		bWritten = Own->SaveGameToSlotForLocalPlayer();
	}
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
	const UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
	if (!TrialRun || !TrialRun->IsHubWorld(Params.World))
	{
		UE_LOG(LogWoR, Verbose, TEXT("[Save] %s is not the hub: the handed-over run's return keeps waiting"), *Params.World->GetMapName());
		return;
	}
	FWorldDelegates::OnWorldInitializedActors.Remove(OwnSaveReturnHandle);
	OwnSaveReturnHandle.Reset();
	ReturnToOwnSave();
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
	RestoreStartKits(Own->Data.Pool.StartKits, *GI->GetSubsystem<UTrialRunSubsystem>());
	RestorePortalBuys(Own->Data.Pool.PortalBuys, *GI->GetSubsystem<UTrialRunSubsystem>());
	AddPlayTime();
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
	// D-172, Q-408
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
	if (UCurrencyComponent *Wallet = FindLocalWallet(World))
	{
		ApplyWalletTo(Wallet);
	}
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
		// D-176
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (UTrialRunSubsystem *Settled = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>())
			{
				Settled->SettleRunAsQuit(/*bTravelIfAway=*/false);
			}
		}));
		return;
	}
	UPoolSubsystem *Pool = GetGameInstance()->GetSubsystem<UPoolSubsystem>();
	if (Pool && Run.bHasRun && Run.bHasRunLayer)
	{
		RestoreSavedRunLayer(Run, *Pool);
		Pool->CloseRun(EPoolRunEnding::Quit);
	}
	// D-176
	if (UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>())
	{
		PartySession->DismissRunMembers();
		PartySession->PullWheelPicksFromPool();
		PartySession->EmptyToLeader();  // D-291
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
	if (UPartySessionSubsystem *PartySession = GetGameInstance()->GetSubsystem<UPartySessionSubsystem>())
	{
		PartySession->DismissRunMembers();
		PartySession->ClearAllMemberVitals();
		PartySession->EmptyToLeader();  // D-291
	}
}

void USaveSubsystem::CaptureInto(UWorld *World)
{
	UGameInstance *GI = GetGameInstance();
	FWoRSaveData &Data = SaveGame->Data;
	AddPlayTime();
	const UTrialRunSubsystem *TrialRun = GI->GetSubsystem<UTrialRunSubsystem>();
	const bool bInRun = (TrialRun && TrialRun->IsRunActive()) || PendingRun.bHasRun;
	if (const UParty *Party = GI->GetSubsystem<UPartySessionSubsystem>()->GetLocalParty())
	{
		Data.Party = CaptureParty(Party, bInRun);
	}
	for (TObjectIterator<UInventoryComponent> It; It; ++It)
	{
		if (!It->IsTemplate() && It->GetWorld() == World)
		{
			It->PushCustomLoadoutsToPool();
		}
	}
	Data.Pool = CapturePool(*GI->GetSubsystem<UPoolSubsystem>());
	Data.Pool.StartKits = CaptureStartKits(*GI->GetSubsystem<UTrialRunSubsystem>());
	Data.Pool.PortalBuys = CapturePortalBuys(*GI->GetSubsystem<UTrialRunSubsystem>());
	const UCharacterFormSubsystem *Forms = GI->GetSubsystem<UCharacterFormSubsystem>();
	Data.Forms.Progress = Forms->GetProgressByName();
	Data.Forms.WornForm = Forms->GetWornFormName();
	Data.Forms.BaseForm = static_cast<uint8>(Forms->GetBaseForm());
	Data.Forms.CurrentOutfit = Forms->GetCurrentOutfit().ToSaved();
	Data.Journal = GI->GetSubsystem<UMemoryJournalSubsystem>()->Capture();
	Data.HiddenQuests = GI->GetSubsystem<UHiddenQuestSubsystem>()->Capture();
	Data.Curses = GI->GetSubsystem<UCurseSubsystem>()->Capture();
	Data.Counters = GI->GetSubsystem<UHiddenCounterSubsystem>()->Capture();
	Data.FieldUnlocks = GI->GetSubsystem<UFieldSkillUnlockSubsystem>()->Capture();
	Data.VoidMarket.Bought = GI->GetSubsystem<UVoidMarketSubsystem>()->Capture();
	const UCurrencyComponent *Wallet = FindLocalWallet(World);
	if (Wallet && WoRAuthority::HasAuthority(Wallet->GetOwner()))
	{
		BankWallet(Wallet);
	}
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
		WoRCheckpoint::SendToClients(World, SaveGame);
	}
	return bWritten;
}

bool USaveSubsystem::WriteSlot(bool bAsync)
{
	if (bPlayingHostCopy && !bWritesStopped)
	{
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

	// D-229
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
	const FSavedSettings KeptSettings = SaveGame ? SaveGame->Data.Settings : FSavedSettings();

	ResetGameInMemory(BaseForm);
	UPartySessionSubsystem *PartySession = GI->GetSubsystem<UPartySessionSubsystem>();
	FPartyMember Member = Leader;
	Member.bPlayerControlled = true;
	if (!Member.MemberId.IsValid())
	{
		Member.MemberId = FGuid::NewGuid();
	}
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
	RestoreStartKits(Fresh.Pool.StartKits, *GI->GetSubsystem<UTrialRunSubsystem>());
	RestorePortalBuys(Fresh.Pool.PortalBuys, *GI->GetSubsystem<UTrialRunSubsystem>());
	UCharacterFormSubsystem *Forms = GI->GetSubsystem<UCharacterFormSubsystem>();
	Forms->RestoreProgress(Fresh.Forms.Progress);
	Forms->RestoreWorn(NAME_None, BaseForm);
	Forms->RestoreOutfit(FOutfitSet::FromSaved(Fresh.Forms.CurrentOutfit));
	GI->GetSubsystem<UMemoryJournalSubsystem>()->Restore(Fresh.Journal);
	GI->GetSubsystem<UHiddenQuestSubsystem>()->Restore(Fresh.HiddenQuests);
	GI->GetSubsystem<UCurseSubsystem>()->Restore(Fresh.Curses);
	GI->GetSubsystem<UHiddenCounterSubsystem>()->Restore(Fresh.Counters);
	GI->GetSubsystem<UFieldSkillUnlockSubsystem>()->Restore(Fresh.FieldUnlocks);
	GI->GetSubsystem<UVoidMarketSubsystem>()->Restore(Fresh.VoidMarket.Bought);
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
		return false;  // D-060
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
	AddPlayTime();
	ResetGameInMemory(EPlayerBaseForm::Manny);
	ActiveSlot = Index;
	bWritesStopped = false;
	LoadForPlayer(Local);
	if (!SaveGame || SaveGame->GetSaveSlotName() != GetSlotName(Index))
	{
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

FSavedParty USaveSubsystem::CaptureParty(const UParty *Party, bool bKeepVitals)
{
	FSavedParty Saved;
	if (!Party)
	{
		return Saved;
	}
	Saved.bHasParty = true;
	FTextStringHelper::WriteToBuffer(Saved.DisplayNameExport, Party->DisplayName);  // S-101
	Saved.bLetAIFinish = Party->bLetAIFinish;
	TArray<FPartyMember> ToSave = Party->Members;
	const int32 Seated = ToSave.Num();
	ToSave.Append(Party->Bench);  // D-291
	for (int32 Index = 0; Index < ToSave.Num(); ++Index)
	{
		const FPartyMember &Member = ToSave[Index];
		if (Member.bRunOnly && !bKeepVitals)
		{
			continue;
		}
		FSavedPartyMember &Out = Saved.Members.AddDefaulted_GetRef();
		Out.bBenched = Index >= Seated;
		Out.CharacterData = FSavedAssetRef::Make(Member.CharacterData);
		Out.PawnClass = FSoftClassPath(Member.PawnClass.ToSoftObjectPath().ToString());
		Out.PreferredRow = Member.PreferredRow;
		Out.PreferredColumn = Member.PreferredColumn;
		Out.bPlayerControlled = Member.bPlayerControlled;
		Out.AISeatDifficulty = Member.AISeatDifficulty;
		Out.HeadStartMind = Member.HeadStartMind;
		Out.HeadStartBody = Member.HeadStartBody;
		Out.HeadStartSpirit = Member.HeadStartSpirit;
		Out.KeptMind = Member.KeptMind;  // D-237
		Out.KeptBody = Member.KeptBody;
		Out.KeptSpirit = Member.KeptSpirit;
		Out.bHasKeptLevels = Member.bHasKeptLevels;
		Out.bBrokenDarkness = Member.bBrokenDarkness;
		Out.bRunOnly = Member.bRunOnly;
		Out.RunWeapon = Member.RunWeapon;
		Out.RunRing = Member.RunRing;
		Out.MemberId = Member.MemberId;
		Out.bKeyedByMember = Member.bKeyedByMember;
		Out.GuardStyle = Member.GuardStyle;  // D-170
		Out.GuardWeaponId = Member.GuardWeaponId;
		Out.ParryElementPriority = Member.ParryElementPriority;  // D-170
		Out.Picks = Member.Picks;  // D-228
		Out.SpiritForm = Member.SpiritForm;  // D-238
		Out.SpiritBody = Member.SpiritBody;
		// D-221
		if (bKeepVitals)
		{
			Out.CurrentHP = Member.CurrentHP;
			Out.CurrentEP = Member.CurrentEP;
			Out.CarriedGear = FSavedCarriedGear::Make(Member.CarriedGear);
			Out.CarriedAbsorption = Member.CarriedAbsorption;
			Out.RunStrain = Member.RunStrain;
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
	// D-164
	for (const FApparelEntry &E : Pool.GetOwnedApparel())
	{
		FSavedOwnedItem &Item = Saved.Gear.Add_GetRef(SaveItem(E.Apparel.Get(), E, E.PersistentID));
		Item.Gear.Attached = E.AttachedItem;
		Item.Gear.EvolutionItem = FSavedAssetRef::Make(E.AttachedItem.Evolution.Item);
		Item.Gear.Attached.Evolution.Item = nullptr;
		Item.Gear.StatBonus = E.StatBonus;
		Item.Gear.ApparelBonusLine = E.BonusLine;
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
			Out.StoneStat = static_cast<uint8>(Stack.Key.StoneStat);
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
	for (const TPair<FName, FPoolPouch> &Pouch : Pool.GetPouches())
	{
		FSavedPouch &Out = Saved.Pouches.AddDefaulted_GetRef();
		Out.Character = Pouch.Key;
		Out.SlotCount = Pouch.Value.SlotCount;
		TArray<FCrystalId> StackIds;
		for (const TPair<FCrystalId, int32> &Stack : Pouch.Value.Stacks)
		{
			FSavedCrystalStack &OutStack = Out.Stacks.AddDefaulted_GetRef();
			OutStack.Type = static_cast<uint8>(Stack.Key.Type);
			OutStack.Tier = Stack.Key.Tier;
			OutStack.StoneStat = static_cast<uint8>(Stack.Key.StoneStat);
			OutStack.Count = Stack.Value;
			StackIds.Add(Stack.Key);
		}
		// D-250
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
	Saved.HubGear = Pool.GetHubGear().Array();
	for (const TPair<FGuid, FGuid> &Set : Pool.GetGearSets())
	{
		Saved.GearSets.Add({Set.Key, Set.Value});
	}
	Saved.BondedEvolutions = Pool.GetBondedEvolutions().Array();
	for (const TPair<FName, FClassDefaultKitIDs> &Kit : Pool.GetAllClassDefaultKits())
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
	for (const TPair<FName, FWornGear> &Record : Pool.GetAllWornGear())  // D-221
	{
		Saved.WornGear.Add(SaveWornGearRecord(Record.Key, Record.Value));
	}
	Saved.UpgradeMemory = Pool.GetUpgradeMemory();  // D-097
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
	SaveSkills(Pool.GetCharacterSkills(), Saved.CharacterSkills);
	SaveSkills(Pool.GetRunStartSkills(), Saved.RunStartSkills);
	Saved.OwnedInfusionLooks = Pool.GetOwnedInfusionLookPaths();
	for (const TPair<FName, FPoolLookPicks> &Character : Pool.GetAllInfusionLookPicks())
	{
		for (const EInfusionLookKind Place : {EInfusionLookKind::Weapon, EInfusionLookKind::Ring, EInfusionLookKind::Aura})  // D-279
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
	Saved.ItemsFound = TrialRun.GetRunItemsFound();
	Saved.RunSeconds = TrialRun.GetRunSeconds();
	for (const UMemoryData *Memory : TrialRun.GetRunMemories())
	{
		Saved.RunMemories.Add(FSavedAssetRef::Make(Memory));
	}
	Saved.RunGold = RunGold;
	Saved.Wipes = TrialRun.GetRunWipes();
	Saved.MainBossLosses = TrialRun.GetRunMainBossLosses();
	Saved.LastRestSpot = TrialRun.GetLastRestSpot();
	Saved.DroppedPrisms = TrialRun.GetDroppedPrisms();
	Saved.bDropHasSpot = TrialRun.GetDropSpot(Saved.DropSpot);
	Saved.TallyHubGold = TrialRun.GetRunTally().HubGold;
	Saved.TallyGearEssence = TrialRun.GetRunTally().GearEssence;
	Saved.TallySkillEssence = TrialRun.GetRunTally().SkillEssence;
	Saved.bTallyBossBeaten = TrialRun.IsRunBossBeaten();
	Saved.BeatenMiniBosses = TrialRun.GetBeatenMiniBosses();
	Saved.EncounterRevivals = TrialRun.GetEncounterRevivalCounts();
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
	// Q-314
	const UGameInstance *GI = TrialRun.GetGameInstance();
	const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	if (Pool && Pool->IsRunLayerActive())
	{
		Saved.bHasRunLayer = true;
		for (const TPair<FGuid, FPoolRunMark> &Mark : Pool->GetRunMarks())
		{
			Saved.RunMarks.Add(SaveRunMark(Mark.Key, Mark.Value));
		}
		Saved.bHasRunStartItems = true;
		for (const TPair<FCrystalId, int32> &Stack : Pool->GetRunStartItems())
		{
			FSavedCrystalStack &Out = Saved.RunStartItems.AddDefaulted_GetRef();
			Out.Type = static_cast<uint8>(Stack.Key.Type);
			Out.Tier = Stack.Key.Tier;
			Out.StoneStat = static_cast<uint8>(Stack.Key.StoneStat);
			Out.Count = Stack.Value;
		}
		for (const TPair<FName, FWornGear> &Start : Pool->GetRunStartWornGear())  // D-219
		{
			Saved.RunStartWornGear.Add(SaveWornGearRecord(Start.Key, Start.Value));
		}
		Saved.RunInnatePicks = Pool->GetRunInnatePicks().Array();  // D-288
		for (const TPair<FCrystalId, int32> &Supply : Pool->GetRunSupplyItems())  // Q-S6d
		{
			Saved.RunSupplyItems.Add(SaveCrystalStack(Supply.Key, Supply.Value));
		}
		for (const TPair<FName, TMap<FCrystalId, int32>> &Hold : Pool->GetRunHomeHold())  // D-297.2
		{
			FSavedHomeHold &SavedHold = Saved.RunHomeHold.AddDefaulted_GetRef();
			SavedHold.PouchKey = Hold.Key;
			for (const TPair<FCrystalId, int32> &Stack : Hold.Value)
			{
				SavedHold.Stacks.Add(SaveCrystalStack(Stack.Key, Stack.Value));
			}
		}
		for (const TPair<FName, TMap<FCrystalId, int32>> &Pull : Pool->GetRunStoragePull())  // S-73
		{
			FSavedHomeHold *SavedHold = Saved.RunHomeHold.FindByPredicate([&Pull](const FSavedHomeHold &Each) { return Each.PouchKey == Pull.Key; });
			if (!SavedHold)
			{
				SavedHold = &Saved.RunHomeHold.AddDefaulted_GetRef();
				SavedHold->PouchKey = Pull.Key;
			}
			for (const TPair<FCrystalId, int32> &Stack : Pull.Value)
			{
				SavedHold->FromStorage.Add(SaveCrystalStack(Stack.Key, Stack.Value));
			}
		}
	}
	return Saved;
}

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
	TrialRun.RestoreRunLosses(Saved.Wipes, Saved.MainBossLosses, Saved.LastRestSpot);
	TrialRun.RestoreRunStats(Saved.ItemsFound, Saved.RunSeconds);
	TrialRun.RestoreDrop(Saved.DroppedPrisms, Saved.bDropHasSpot, Saved.DropSpot);
	FRunPayout Tally;
	Tally.HubGold = Saved.TallyHubGold;
	Tally.GearEssence = Saved.TallyGearEssence;
	Tally.SkillEssence = Saved.TallySkillEssence;
	TrialRun.RestoreRunTally(Tally);
	if (Saved.bTallyBossBeaten)
	{
		TrialRun.MarkRunBossBeaten();
	}
	TrialRun.RestoreMiniBossRevivals(Saved.BeatenMiniBosses, Saved.EncounterRevivals);
	for (const FSavedRunLevels &Levels : Saved.RunLevels)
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
				TrialRun.AddRunOverCap(Key, Pillar);
			}
		};
		RestoreOverCap(EWorldPillar::Mind, Levels.OverMind);
		RestoreOverCap(EWorldPillar::Body, Levels.OverBody);
		RestoreOverCap(EWorldPillar::Spirit, Levels.OverSpirit);
		TrialRun.AddUnspentLevels(Key, Levels.Unspent);
	}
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
	if (Saved.bHasRunStartItems)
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
	Pool.RestoreRunStartWornGear(RestoreWornGearRecords(Saved.RunStartWornGear));  // D-219
	Pool.RestoreRunInnatePicks(TSet<FName>(Saved.RunInnatePicks));                // D-288
	TMap<FCrystalId, int32> Supply;
	for (const FSavedCrystalStack &Stack : Saved.RunSupplyItems)  // Q-S6d
	{
		FCrystalId Id;
		if (Stack.Count > 0 && RestoreCrystalId(Stack, Id))
		{
			Supply.FindOrAdd(Id) += Stack.Count;
		}
	}
	Pool.RestoreRunSupplyItems(Supply);
	TMap<FName, TMap<FCrystalId, int32>> HomeHold;  // D-297.2
	TMap<FName, TMap<FCrystalId, int32>> StoragePull;  // S-73
	const auto RestoreStacks = [](FName PouchKey, const TArray<FSavedCrystalStack> &Stacks, TMap<FName, TMap<FCrystalId, int32>> &Out)
	{
		for (const FSavedCrystalStack &Stack : Stacks)
		{
			FCrystalId Id;
			if (!PouchKey.IsNone() && Stack.Count > 0 && RestoreCrystalId(Stack, Id))
			{
				Out.FindOrAdd(PouchKey).FindOrAdd(Id) += Stack.Count;
			}
		}
	};
	for (const FSavedHomeHold &Hold : Saved.RunHomeHold)
	{
		RestoreStacks(Hold.PouchKey, Hold.Stacks, HomeHold);
		RestoreStacks(Hold.PouchKey, Hold.FromStorage, StoragePull);
	}
	Pool.RestoreRunHomeHold(HomeHold);
	Pool.RestoreRunStoragePull(StoragePull);
}

TArray<FSavedStartKit> USaveSubsystem::CaptureStartKits(const UTrialRunSubsystem &TrialRun)
{
	TArray<FSavedStartKit> Saved;
	for (const TPair<FName, FClassDefaultLoadout> &Kit : TrialRun.GetAllStartKits())
	{
		FSavedStartKit &Out = Saved.AddDefaulted_GetRef();
		Out.CharacterKey = Kit.Key;
		Out.ActiveIndex = Kit.Value.ActiveIndex;
		Out.InnateSpellPicks = SaveLoadoutRefs(ObjectPtrDecay(Kit.Value.InnateSpellPicks));
		for (const FClassDefaultPiece &Piece : Kit.Value.Pieces)
		{
			FSavedStartKitPiece &Place = Out.Pieces.AddDefaulted_GetRef();
			if (Piece.Piece)
			{
				Place.Piece = FSavedAssetRef::Make(Piece.Piece);
			}
			Place.SkillPicks = SaveLoadoutRefs(ObjectPtrDecay(Piece.SkillPicks));
			if (Piece.OffHand)  // S-33f step 2
			{
				Place.OffHand = FSavedAssetRef::Make(Piece.OffHand);
			}
			if (Piece.Crystal.Type != ECrystalType::None)
			{
				Place.Crystal = SaveCrystalStack(Piece.Crystal, 0);
			}
		}
		for (const FCrystalId &Item : Kit.Value.ItemPicks)  // Q-S6b
		{
			Out.ItemPicks.Add(SaveCrystalStack(Item, 0));
		}
	}
	return Saved;
}

void USaveSubsystem::RestoreStartKits(const TArray<FSavedStartKit> &Saved, UTrialRunSubsystem &TrialRun)
{
	TMap<FName, FClassDefaultLoadout> Kits;
	for (const FSavedStartKit &In : Saved)
	{
		FClassDefaultLoadout &Kit = Kits.Add(In.CharacterKey);
		Kit.ActiveIndex = In.Pieces.IsValidIndex(In.ActiveIndex) ? In.ActiveIndex : 0;
		Kit.InnateSpellPicks = RestoreLoadoutRefs<USpellData>(In.InnateSpellPicks);
		for (const FSavedStartKitPiece &Place : In.Pieces)
		{
			FClassDefaultPiece &Piece = Kit.Pieces.AddDefaulted_GetRef();
			Piece.Piece = Place.Piece.ResolveAs<UEquipmentDataBase>();
			Piece.SkillPicks = RestoreLoadoutRefs<UAbilityData>(Place.SkillPicks);
			Piece.OffHand = Place.OffHand.ResolveAs<UWeaponData>();  // S-33f step 2
			FCrystalId Crystal;
			Piece.Crystal = RestoreCrystalId(Place.Crystal, Crystal) ? Crystal : FCrystalId();
			UE_CLOG(Place.Piece.IsSet() && !Piece.Piece, LogWoR, Warning, TEXT("[Save] %s's Gate kit: a saved piece no longer loads; its place starts empty"),
					*In.CharacterKey.ToString());
		}
		for (const FSavedCrystalStack &Item : In.ItemPicks)  // Q-S6b
		{
			FCrystalId Id;
			if (RestoreCrystalId(Item, Id))
			{
				Kit.ItemPicks.AddUnique(Id);
			}
		}
	}
	TrialRun.RestoreStartKits(Kits);
	UE_LOG(LogWoR, Log, TEXT("[Save] Restored %d Gate starting kit(s) (D-288)"), Kits.Num());
}

TArray<FSavedPortalBuys> USaveSubsystem::CapturePortalBuys(const UTrialRunSubsystem &TrialRun)
{
	TArray<FSavedPortalBuys> Saved;
	for (const TPair<FName, FPortalBuys> &Buys : TrialRun.GetAllPortalBuys())
	{
		FSavedPortalBuys &Out = Saved.AddDefaulted_GetRef();
		Out.CharacterKey = Buys.Key;
		Out.Mind = Buys.Value.Mind;
		Out.Body = Buys.Value.Body;
		Out.Spirit = Buys.Value.Spirit;
		for (const UEquipmentDataBase *Piece : Buys.Value.Gear)
		{
			Out.Gear.Add(FSavedAssetRef::Make(Piece));
		}
	}
	return Saved;
}

void USaveSubsystem::RestorePortalBuys(const TArray<FSavedPortalBuys> &Saved, UTrialRunSubsystem &TrialRun)
{
	TMap<FName, FPortalBuys> All;
	for (const FSavedPortalBuys &In : Saved)
	{
		FPortalBuys &Buys = All.Add(In.CharacterKey);
		Buys.Mind = In.Mind;
		Buys.Body = In.Body;
		Buys.Spirit = In.Spirit;
		for (const FSavedAssetRef &Ref : In.Gear)
		{
			if (UEquipmentDataBase *Piece = Ref.ResolveAs<UEquipmentDataBase>())
			{
				Buys.Gear.Add(Piece);
			}
			else
			{
				UE_LOG(LogWoR, Warning, TEXT("[Save] %s's portal gear no longer loads; it is dropped"), *In.CharacterKey.ToString());
			}
		}
	}
	TrialRun.RestorePortalBuys(All);
}

namespace
{
	int32 SumKeptLevels(const FPartyMember &Member)
	{
		return Member.KeptMind + Member.KeptBody + Member.KeptSpirit;
	}

	/** S-93: a save from before S-92 can hold one companion benched twice under two ids; keep the one with more kept levels (a tie keeps the first). */
	void CollapseBenchDoubles(TArray<FPartyMember> &Bench)
	{
		const FString &DefaultName = GetDefault<UCharacterData>()->Name;
		for (int32 Keep = 0; Keep < Bench.Num(); ++Keep)
		{
			const UCharacterData *Data = Bench[Keep].CharacterData;
			if (!Data || Data->Name.IsEmpty() || Data->Name == DefaultName || Bench[Keep].bKeyedByMember)
			{
				continue;
			}
			for (int32 Other = Keep + 1; Other < Bench.Num();)
			{
				const FPartyMember &Double = Bench[Other];
				// S-97: one character twice is one data object, or a built one beside its asset; two assets sharing a name are two characters.
				// shortcut: built data keeps no link to its asset, so it joins the first same-name entry; store the asset path in the picks if two same-name assets ever both recruit
				const bool bSameCharacter = Double.CharacterData == Data || WoRPlayerBuild::IsBuilt(Data) || WoRPlayerBuild::IsBuilt(Double.CharacterData);
				if (Double.bKeyedByMember || !Double.CharacterData || Double.CharacterData->Name != Data->Name || !bSameCharacter)
				{
					++Other;
					continue;
				}
				const bool bKeepDouble = SumKeptLevels(Double) > SumKeptLevels(Bench[Keep]);
				const FPartyMember &Dropped = bKeepDouble ? Bench[Keep] : Double;
				// the pool keys gear, kits and portal buys by data path: a dropped key unlike the kept one leaves its pool entries unclaimed
				UE_LOG(LogWoR, Warning, TEXT("[Save] %s was on the bench twice: kept %s (pool key %s), dropped %s (pool key %s) (S-93)"), *Data->Name,
					   *(bKeepDouble ? Double : Bench[Keep]).MemberId.ToString(EGuidFormats::Short),
					   *UPoolSubsystem::GetCharacterKey(bKeepDouble ? Double : Bench[Keep]).ToString(),
					   *Dropped.MemberId.ToString(EGuidFormats::Short), *UPoolSubsystem::GetCharacterKey(Dropped).ToString());
				if (bKeepDouble)
				{
					Bench[Keep] = Double;
				}
				Bench.RemoveAt(Other);
			}
		}
	}
}

bool USaveSubsystem::RestoreParty(const FSavedParty &Saved, UPartySessionSubsystem &PartySession)
{
	TArray<FPartyMember> Members;
	TArray<FPartyMember> Bench;
	for (const FSavedPartyMember &In : Saved.Members)
	{
		FPartyMember Member;
		Member.Picks = In.Picks;  // D-228
		Member.SpiritForm = In.SpiritForm;  // D-238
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
		Member.HeadStartMind = In.HeadStartMind;
		Member.HeadStartBody = In.HeadStartBody;
		Member.HeadStartSpirit = In.HeadStartSpirit;
		Member.KeptMind = In.KeptMind;  // D-237
		Member.KeptBody = In.KeptBody;
		Member.KeptSpirit = In.KeptSpirit;
		Member.bHasKeptLevels = In.bHasKeptLevels;
		Member.bBrokenDarkness = In.bBrokenDarkness;
		Member.RunStrain = In.RunStrain;
		Member.bRunOnly = In.bRunOnly;
		Member.RunWeapon = In.RunWeapon;
		Member.RunRing = In.RunRing;
		Member.MemberId = In.MemberId;
		Member.bKeyedByMember = In.bKeyedByMember;
		Member.GuardStyle = In.GuardStyle;  // D-170
		Member.GuardWeaponId = In.GuardWeaponId;
		Member.ParryElementPriority = In.ParryElementPriority;  // D-170
		// D-221
		Member.CurrentHP = In.CurrentHP;
		Member.CurrentEP = In.CurrentEP;
		Member.CarriedGear = In.CarriedGear.Restore();
		Member.CarriedAbsorption = In.CarriedAbsorption;
		(In.bBenched ? Bench : Members).Add(Member);
	}
	CollapseBenchDoubles(Bench);
	FText DisplayName = Saved.DisplayName;
	if (!Saved.DisplayNameExport.IsEmpty() && !FTextStringHelper::ReadFromBuffer(*Saved.DisplayNameExport, DisplayName))
	{
		UE_LOG(LogWoR, Warning, TEXT("[Save] The party's saved name '%s' didn't read; it takes the default name"), *Saved.DisplayNameExport);
		DisplayName = FText::GetEmpty();
	}
	UParty *Restored = PartySession.RestoreLocalParty(DisplayName, Saved.bLetAIFinish, Members);
	if (Restored)
	{
		Restored->Bench = Bench;  // D-291
	}
	return Restored != nullptr;
}

void USaveSubsystem::ApplyWallet(const FSavedWallet &Saved, UCurrencyComponent *Wallet)
{
	if (!Wallet || !Saved.bHasWallet)
	{
		return;
	}
	// D-235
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
		else if (UApparelData *Apparel = Cast<UApparelData>(Asset))
		{
			FApparelEntry Entry = FApparelEntry::CreateFromApparel(Apparel);
			Entry.PersistentID = In.InstanceID;
			Entry.Tier = In.Tier;
			Entry.Quality = In.Quality;
			Entry.AttachedItem = In.Gear.Attached;
			Entry.AttachedItem.Evolution.Item = In.Gear.EvolutionItem.ResolveAs<UEvolutionItemData>();
			if (!Entry.AttachedItem.IsEmpty() && (!ApparelRules::CanSocket(Entry.AttachedItem) ||
												  (Entry.AttachedItem.IsEvolution() && !Entry.AttachedItem.Evolution.Item)))
			{
				UE_LOG(LogWoR, Warning, TEXT("[Save] apparel %s: its socket could not be restored - left empty"), *Apparel->GetName());
				Entry.AttachedItem = FRuntimeAttachedItem();
			}
			Entry.StatBonus = In.Gear.StatBonus;
			Entry.BonusLine = In.Gear.ApparelBonusLine;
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
		// D-142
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
	auto ReadStackId = [](const FSavedCrystalStack &Stack, FCrystalId &OutId)
	{
		if (Stack.Count <= 0 || !StaticEnum<ECrystalType>()->IsValidEnumValue(Stack.Type))
		{
			return false;
		}
		OutId = StatStone::Normalize(FCrystalId(static_cast<ECrystalType>(Stack.Type), Stack.Tier, static_cast<ESubStat>(Stack.StoneStat)));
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
		// D-250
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
	Pool.RestoreHubGear(TSet<FGuid>(Saved.HubGear));
	TMap<FGuid, FGuid> GearSets;
	for (const FSavedGearSet &Set : Saved.GearSets)
	{
		if (Pool.FindWeaponInPool(Set.MainHand) && Pool.FindWeaponInPool(Set.OffHand))
		{
			GearSets.Add(Set.MainHand, Set.OffHand);
		}
	}
	Pool.RestoreGearSets(GearSets);
	TSet<FGuid> Bonds;
	for (const FGuid &Bonded : Saved.BondedEvolutions)
	{
		if (Pool.FindEvolutionInPool(Bonded))
		{
			Bonds.Add(Bonded);
		}
	}
	Pool.RestoreEvolutionBonds(Bonds);
	TMap<FName, FClassDefaultKitIDs> Kits;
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
	// D-221
	const TMap<FName, FWornGear> WornGear = RestoreWornGearRecords(Saved.WornGear);
	Pool.RestoreWornGear(WornGear);
	UPartySessionSubsystem *PartySession = Pool.GetGameInstance() ? Pool.GetGameInstance()->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	if (PartySession && !WornGear.IsEmpty())
	{
		PartySession->PullWheelPicksFromPool();
	}
	Pool.RestoreUpgradeMemory(Saved.UpgradeMemory);  // D-097
	const auto RestoreSkills = [](const TArray<FSavedCharacterSkills> &From)
	{
		TMap<FName, FPoolSkills> CharacterSkills;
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
	Pool.RestoreRunStartSkills(RestoreSkills(Saved.RunStartSkills));
	Pool.RestoreCharacterSkills(RestoreSkills(Saved.CharacterSkills));
	TMap<FName, FPoolLookPicks> LookPicks;
	for (const FSavedInfusionLookPick &Pick : Saved.InfusionLookPicks)
	{
		if (!Saved.OwnedInfusionLooks.Contains(Pick.Look))
		{
			continue;
		}
		FPoolLookPicks &Mine = LookPicks.FindOrAdd(Pick.Character);
		if (Pick.Place == EInfusionLookKind::None)  // D-279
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
