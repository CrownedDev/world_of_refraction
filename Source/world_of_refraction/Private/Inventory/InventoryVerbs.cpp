
#include "Inventory/InventoryVerbs.h"

#include "Character/CharacterData.h"
#include "Currency/EconomyService.h"
#include "Currency/EconomyYield.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GameFramework/Actor.h"
#include "Inventory/GearGive.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/ItemTier.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Currency/CurrencyTypes.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "InventoryVerbs"

namespace
{
	UPoolSubsystem *InventoryVerbsPoolOf(const UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	}

	UEconomyService *InventoryVerbsEconomyOf(const UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UEconomyService>() : nullptr;
	}

	// Q-321
	bool InventoryVerbsIsRunOnly(const UWorld *World, FName Key)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
		const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		const FPartyMember *Member = Party ? Party->Members.FindByPredicate([Key](const FPartyMember &M)
															  { return UPoolSubsystem::GetCharacterKey(M) == Key; })
										   : nullptr;
		return Member && Member->bRunOnly;
	}

	// TODO: gear names are FString assets; FText with B-127 (D-061).
	FText InventoryVerbsGearLabel(const FString &Name, EItemTier Tier)
	{
		return FText::Format(LOCTEXT("GearLabel", "{0} ({1})"), FText::FromString(Name), FText::FromString(TierHelpers::GetTierName(Tier)));
	}

	FText InventoryVerbsStackLabel(const FCrystalId &Id, int32 Count)
	{
		return FText::Format(LOCTEXT("StackLabel", "{0} x{1}"), FText::FromString(ItemIdentity::GetDisplayName(Id)), Count);
	}

	// D-115
	bool InventoryVerbsIsWeakerCopy(const UInventoryComponent *Inventory, const FGuid &GearID)
	{
		return Inventory && Inventory->FindDuplicateGear().ContainsByPredicate([&GearID](const FDuplicateGearPair &Pair) { return Pair.WeakerID == GearID; });
	}

	// S-35 (D-293.7): the member owns another piece of the same weapon or adapter
	bool InventoryVerbsHasOtherCopy(const UPoolSubsystem &Pool, FName Member, const FGuid &GearID)
	{
		const FWeaponInventoryEntry *Weapon = Pool.FindWeaponInPool(GearID);
		const FRingInventoryEntry *Adapter = Weapon ? nullptr : Pool.FindRingInPool(GearID);
		const auto IsOtherCopy = [&Pool, Member, &GearID](const UObject *Asset, const UObject *Same, const FGuid &ID)
		{ return Asset && Asset == Same && ID != GearID && Pool.GetGearOwner(ID) == Member; };
		return (Weapon && Pool.GetOwnedWeapons().ContainsByPredicate([&](const FWeaponInventoryEntry &Each) { return IsOtherCopy(Each.Weapon, Weapon->Weapon, Each.PersistentID); })) ||
			   (Adapter && Pool.GetOwnedRings().ContainsByPredicate([&](const FRingInventoryEntry &Each) { return IsOtherCopy(Each.Ring, Adapter->Ring, Each.PersistentID); }));
	}

	// S-35 (D-293.7, Q-S35): only a copy dropped in this run converts; the rest is the player's to keep or sell at a vendor (D-177)
	FText InventoryVerbsEssenceRefusal(UWorld *World, const UPoolSubsystem &Pool, FName Member, const WoRInventoryVerbs::FInventoryRow &Row)
	{
		if (!Row.IsGear() || Row.bInChest || !Pool.IsRunLayerActive() || !Pool.IsRunOnly(Row.GearID) || Pool.IsClassDefault(Row.GearID) ||
			Pool.IsHubGear(Row.GearID))
		{
			return LOCTEXT("EssenceRunDrops", "Only gear dropped in this run converts to Essence.");
		}
		if (!InventoryVerbsHasOtherCopy(Pool, Member, Row.GearID))
		{
			return LOCTEXT("EssenceCopies", "Only a copy of gear you already have converts to Essence.");
		}
		const UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
		if (!Inventory)
		{
			return LOCTEXT("NotHere", "That character isn't here to do it.");
		}
		// a worn copy is refused, not quietly taken off (D-016): the player unequips it first
		return Inventory->GetLoadoutsUsing(Row.GearID).IsEmpty() ? FText::GetEmpty() : LOCTEXT("StoreWorn", "Equipped. Unequip it first.");
	}

	int32 InventoryVerbsConvertGold(const UPoolSubsystem &Pool, const FGuid &GearID)
	{
		const FWeaponInventoryEntry *Weapon = Pool.FindWeaponInPool(GearID);
		const FRingInventoryEntry *Adapter = Weapon ? nullptr : Pool.FindRingInPool(GearID);
		return UEconomyService::GetDuplicateGoldForTier(Weapon ? Weapon->Tier : Adapter ? Adapter->Tier : EItemTier::F_Tier);
	}
}

namespace WoRInventoryVerbs
{
	const TArray<EInventoryVerb> &GetAllVerbs()
	{
		// D-177
		// S-35 (D-293.7): Convert to Essence for a run's dropped copies
		static const TArray<EInventoryVerb> Verbs = {EInventoryVerb::Give, EInventoryVerb::Store, EInventoryVerb::Take, EInventoryVerb::ConvertToEssence};
		return Verbs;
	}

	const TArray<EInventoryVerb> &GetShownVerbs()
	{
		static const TArray<EInventoryVerb> Verbs = {EInventoryVerb::Give};
		return Verbs;
	}

	TArray<FInventoryRow> GatherShownRows(const UWorld *World, FName Member)
	{
		return GatherRows(World, Member).FilterByPredicate([](const FInventoryRow &Row) { return !Row.bInChest; });
	}

	FText GetVerbName(const UObject *WorldContext, EInventoryVerb Verb)
	{
		return WoRGameNames::GetInventoryVerbName(Verb, UEconomyService::GetPlaceCurrency(WorldContext));
	}

	TArray<FInventoryRow> GatherRows(const UWorld *World, FName Member)
	{
		TArray<FInventoryRow> Rows;
		const UPoolSubsystem *Pool = InventoryVerbsPoolOf(World);
		if (!Pool || Member.IsNone())
		{
			return Rows;
		}
		for (const bool bInChest : {false, true})
		{
			const FName Side = bInChest ? UPoolSubsystem::GetChestKey() : Member;
			for (const FWeaponInventoryEntry &Weapon : Pool->GetOwnedWeapons())
			{
				if (Weapon.Weapon && Pool->GetGearOwner(Weapon.PersistentID) == Side)
				{
					FInventoryRow &Row = Rows.AddDefaulted_GetRef();
					Row.GearID = Weapon.PersistentID;
					Row.bInChest = bInChest;
					Row.Label = InventoryVerbsGearLabel(Weapon.Weapon->Name, Weapon.Tier);
				}
			}
			for (const FRingInventoryEntry &Adapter : Pool->GetOwnedRings())
			{
				if (Adapter.Ring && Pool->GetGearOwner(Adapter.PersistentID) == Side)
				{
					FInventoryRow &Row = Rows.AddDefaulted_GetRef();
					Row.GearID = Adapter.PersistentID;
					Row.bInChest = bInChest;
					Row.Label = InventoryVerbsGearLabel(Adapter.Ring->Name, Adapter.Tier);
				}
			}
			const auto AddStacks = [&Rows, bInChest](const TMap<FCrystalId, int32> &Stacks)
			{
				for (const TPair<FCrystalId, int32> &Stack : Stacks)
				{
					FInventoryRow &Row = Rows.AddDefaulted_GetRef();
					Row.Item = Stack.Key;
					Row.Count = Stack.Value;
					Row.bInChest = bInChest;
					Row.Label = InventoryVerbsStackLabel(Stack.Key, Stack.Value);
				}
			};
			if (bInChest)
			{
				AddStacks(Pool->GetFreeStoredCrystals());  // S-73: a pouch's items held at home for the run aren't storage's
				AddStacks(Pool->GetFreeStoredStones());  // S-77
			}
			else
			{
				AddStacks(Pool->GetCarriedItems(WoRGive::GetPouchKey(World, Member)));
			}
		}
		return Rows;
	}

	FText GetRefusal(UWorld *World, EInventoryVerb Verb, FName Member, FName Receiver, const FInventoryRow &Row)
	{
		const UPoolSubsystem *Pool = InventoryVerbsPoolOf(World);
		if (!Pool || Member.IsNone())
		{
			return LOCTEXT("NoStore", "No character's store to act on.");
		}
		if (Verb == EInventoryVerb::Dismantle || Verb == EInventoryVerb::Convert)
		{
			// OBSOLETE (B-445, D-177): the two verbs and their code below stay until the vendor path passes PIE (D-124 sweep).
			return LOCTEXT("AtAVendor", "That is done at a vendor now.");
		}
		if (Verb == EInventoryVerb::ConvertToEssence)
		{
			return InventoryVerbsEssenceRefusal(World, *Pool, Member, Row);
		}
		if (Row.bInChest != (Verb == EInventoryVerb::Take))
		{
			if (Row.bInChest)
			{
				return Verb == EInventoryVerb::Store ? LOCTEXT("AlreadyStored", "It's already in the chest.") : LOCTEXT("TakeFirst", "Take it from the chest first.");
			}
			return LOCTEXT("TakeIsForChest", "Only things in the chest can be taken.");
		}
		// Q-441, Q-347
		if (Verb != EInventoryVerb::Give && Pool->IsRunLayerActive())
		{
			return LOCTEXT("ChestAtHome", "The chest stays at home until the run ends.");
		}
		const UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
		const bool bPrimary = Row.IsGear() && Inventory && Inventory->IsPrimaryInAnyLoadout(Row.GearID);
		switch (Verb)
		{
		case EInventoryVerb::Give:
			if (Receiver.IsNone() || Receiver == Member)
			{
				return LOCTEXT("GiveSelf", "Choose another character to give to.");
			}
			if (Row.IsGear() && InventoryVerbsIsRunOnly(World, Receiver))
			{
				return LOCTEXT("GiveRecruit", "That character is only here for the run and can't own gear.");
			}
			if (bPrimary)
			{
				return LOCTEXT("GivePrimary", "Every loadout needs a weapon or adapter. Put another in first.");
			}
			return FText::GetEmpty();
		case EInventoryVerb::Store:
			if (Row.IsGear() && Inventory && !Inventory->GetLoadoutsUsing(Row.GearID).IsEmpty())
			{
				return LOCTEXT("StoreWorn", "Equipped. Unequip it first.");
			}
			return FText::GetEmpty();
		case EInventoryVerb::Take:
			if (!Row.IsGear() && Pool->GetCarryRoom(WoRGive::GetPouchKey(World, Member), Row.Item) <= 0)
			{
				return LOCTEXT("PouchFull", "No room in the pouch.");
			}
			return FText::GetEmpty();
		case EInventoryVerb::Dismantle:
		case EInventoryVerb::Convert:
		case EInventoryVerb::ConvertToEssence:
			break;
		}
		if (!Inventory)
		{
			return LOCTEXT("NotHere", "That character isn't here to do it.");
		}
		if (Verb == EInventoryVerb::Convert && (!Row.IsGear() || !InventoryVerbsIsWeakerCopy(Inventory, Row.GearID)))
		{
			return FText::Format(LOCTEXT("NotWeaker", "Only the weaker copy of a duplicate converts to {0}."),
								 WoRGameNames::GetCurrencyName(UEconomyService::GetPlaceCurrency(World)));
		}
		if (Row.IsGear() && Pool->IsHubGear(Row.GearID))  // D-221
		{
			return LOCTEXT("HubGear", "Gear kept from a run is just for the hub; it can't be sold or dismantled.");
		}
		if (Row.IsGear() && Pool->IsClassDefault(Row.GearID))  // D-221
		{
			return LOCTEXT("ClassDefault", "Starting gear can't be sold or dismantled.");
		}
		if (Row.IsGear() && Pool->IsRunLayerActive() && !Pool->IsRunOnly(Row.GearID))
		{
			return LOCTEXT("HomeOnRun", "Gear from home can't go during a run; it comes back when the run ends.");
		}
		if (bPrimary)
		{
			return LOCTEXT("PrimaryStays", "Every loadout needs a weapon or adapter. Put another in first.");
		}
		return FText::GetEmpty();
	}

	TArray<EInventoryVerb> GetVerbsFor(UWorld *World, FName Member, FName Receiver, const FInventoryRow &Row)
	{
		return GetAllVerbs().FilterByPredicate([&](EInventoryVerb Verb) { return GetRefusal(World, Verb, Member, Receiver, Row).IsEmpty(); });
	}

	int32 GetConvertEssence(const UWorld *World, const FInventoryRow &Row)
	{
		const UPoolSubsystem *Pool = InventoryVerbsPoolOf(World);
		const FWeaponInventoryEntry *Weapon = Pool && Row.IsGear() ? Pool->FindWeaponInPool(Row.GearID) : nullptr;
		const FRingInventoryEntry *Adapter = Pool && Row.IsGear() && !Weapon ? Pool->FindRingInPool(Row.GearID) : nullptr;
		return Weapon || Adapter ? EconomyYield::GetLevelingEssenceYieldForTier(Weapon ? Weapon->Tier : Adapter->Tier) : 0;
	}

	FText GetConfirmText(UWorld *World, EInventoryVerb Verb, FName Member, const FInventoryRow &Row)
	{
		const UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
		const UPoolSubsystem *Pool = InventoryVerbsPoolOf(World);
		if (!Inventory || !Pool || !Row.IsGear())
		{
			return FText::GetEmpty();
		}
		if (Verb == EInventoryVerb::Dismantle)
		{
			// D-016
			return UEconomyService::GetDismantleWarning(Inventory->GetOwner(), Row.GearID);
		}
		if (Verb == EInventoryVerb::Convert)
		{
			// D-016
			const FText Convert = FText::Format(LOCTEXT("ConfirmConvert", "Convert {0} to {1} {2}?"), Row.Label, InventoryVerbsConvertGold(*Pool, Row.GearID),
												WoRGameNames::GetCurrencyName(UEconomyService::GetPlaceCurrency(World)));
			const FText Worn = UEconomyService::GetDismantleWarning(Inventory->GetOwner(), Row.GearID);
			return Worn.IsEmpty() ? Convert : FText::Format(LOCTEXT("ConfirmConvertWorn", "{0} {1}"), Worn, Convert);
		}
		return FText::GetEmpty();
	}

	FText Run(UWorld *World, EInventoryVerb Verb, FName Member, FName Receiver, const FInventoryRow &Row, int32 Count)
	{
		const FText Refusal = GetRefusal(World, Verb, Member, Receiver, Row);
		if (!Refusal.IsEmpty())
		{
			return Refusal;
		}
		UPoolSubsystem *Pool = InventoryVerbsPoolOf(World);
		const int32 Moving = FMath::Clamp(Count, 1, FMath::Max(1, Row.Count));
		switch (Verb)
		{
		case EInventoryVerb::Give:
			return Row.IsGear() ? WoRGive::TryGiveGear(World, Member, Receiver, Row.GearID)
								: WoRGive::TryGiveCarried(World, Member, Receiver, Row.Item, Moving);
		case EInventoryVerb::Store:
			if (Row.IsGear())
			{
				return WoRGive::TryPutInChest(World, Member, Row.GearID);
			}
			return Pool->MoveToStorage(WoRGive::GetPouchKey(World, Member), Row.Item, Moving) ? FText::GetEmpty() : LOCTEXT("StoreFailed", "Couldn't store that.");
		case EInventoryVerb::Take:
			if (Row.IsGear())
			{
				return WoRGive::TryTakeFromChest(World, Member, Row.GearID);
			}
			return Pool->MoveToCarried(WoRGive::GetPouchKey(World, Member), Row.Item, Moving) ? FText::GetEmpty() : LOCTEXT("PouchFull", "No room in the pouch.");
		case EInventoryVerb::Dismantle:
		case EInventoryVerb::Convert:
		case EInventoryVerb::ConvertToEssence:  // S-35: a piece's dismantle below (Gear essence, D-225)
			break;
		}

		UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
		UEconomyService *Economy = InventoryVerbsEconomyOf(World);
		AActor *Owner = Inventory ? Inventory->GetOwner() : nullptr;
		if (!Owner || !Economy)
		{
			return LOCTEXT("NotHere", "That character isn't here to do it.");
		}
		bool bDone = false;
		if (Verb == EInventoryVerb::Convert)
		{
			bDone = Economy->ResolveDuplicate(Owner, Row.GearID, /*bConvertToGold=*/true);
		}
		else if (!Row.IsGear())
		{
			bDone = Economy->DismantleCrystal(Owner, Row.Item, Moving);
		}
		else
		{
			bDone = Pool->FindRingInPool(Row.GearID) ? Economy->DismantleRing(Owner, Row.GearID) : Economy->DismantleWeapon(Owner, Row.GearID);
		}
		return bDone ? FText::GetEmpty() : FText::Format(LOCTEXT("VerbFailed", "Couldn't {0} {1}."), GetVerbName(World, Verb), Row.Label);
	}

	FString GetRowsString(UWorld *World, FName Member, FName Receiver)
	{
		FString Out = FString::Printf(TEXT("[Inventory] %s's store and the chest:"), *Member.ToString());
		for (const FInventoryRow &Row : GatherRows(World, Member))
		{
			TArray<FString> Names;
			for (const EInventoryVerb Verb : GetVerbsFor(World, Member, Receiver, Row))
			{
				Names.Add(GetVerbName(World, Verb).ToString());
			}
			Out += FString::Printf(TEXT("\n  %s%s: %s"), Row.bInChest ? TEXT("chest ") : TEXT(""), *Row.Label.ToString(),
								   *FString::Join(Names, TEXT(", ")));
		}
		return Out;
	}
}

#undef LOCTEXT_NAMESPACE
