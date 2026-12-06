// D-221

#include "Pool/PoolSubsystem.h"

#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/GearSockets.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Engine/GameInstance.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Inventory/InventoryData.h"
#include "Loadout/Entries/FApparelEntry.h"
#include "Skills/Definitions/AbilityData.h"
#include "WoRLog.h"

namespace
{
	const UObject *StoredKitAsset(const UPoolSubsystem &Pool, const FGuid &ID)
	{
		if (const FWeaponInventoryEntry *Weapon = Pool.FindWeaponInPool(ID))
		{
			return Weapon->Weapon;
		}
		if (const FRingInventoryEntry *Ring = Pool.FindRingInPool(ID))
		{
			return Ring->Ring;
		}
		const FApparelEntry *Apparel = Pool.FindApparelInPool(ID);
		return Apparel ? Apparel->Apparel.Get() : nullptr;
	}

	// shortcut: a fusion in a kit socket is cleared, not returned; return it if fusions reach kit pieces.
	int32 FreeKitSocket(UPoolSubsystem &Pool, const FGuid &ID, const FRuntimeAttachedItem &Socket)
	{
		if (!Socket.IsCrystal() && !Socket.IsAugmentStone())
		{
			return 0;
		}
		Pool.CarryOrStore(Pool.GetGearOwner(ID), Socket.Crystal.Id, 1);
		return 1;
	}

	void RemoveKitPiece(UPoolSubsystem &Pool, const FGuid &ID)
	{
		if (const FWeaponInventoryEntry *Weapon = Pool.FindWeaponInPool(ID))
		{
			const FRuntimeAttachedItem Stone = Weapon->StoneSocket;
			FreeKitSocket(Pool, ID, Weapon->AttachedItem);
			FreeKitSocket(Pool, ID, Stone);
		}
		else if (const FRingInventoryEntry *Ring = Pool.FindRingInPool(ID))
		{
			const FRuntimeAttachedItem Stone = Ring->StoneSocket;
			FreeKitSocket(Pool, ID, Ring->AttachedItem);
			FreeKitSocket(Pool, ID, Stone);
		}
		else if (const FApparelEntry *Apparel = Pool.FindApparelInPool(ID))
		{
			FreeKitSocket(Pool, ID, Apparel->AttachedItem);
		}
		Pool.RemoveGear(ID);
	}

	// D-288: the Void Market's tier upgrades, on every mint and run-start reset
	EItemTier KitTier(const UPoolSubsystem &Pool, const UObject *Asset, EItemTier AssetTier)
	{
		const UGameInstance *GI = Pool.GetGameInstance();
		const UVoidMarketSubsystem *Market = GI ? GI->GetSubsystem<UVoidMarketSubsystem>() : nullptr;
		return Market ? TierHelpers::GetTierFromValue(TierHelpers::GetTierValue(AssetTier) + Market->GetStarterTierBonus(Asset)) : AssetTier;
	}

	// D-224
	FWeaponInventoryEntry MakeKitWeapon(const UPoolSubsystem &Pool, UWeaponData *Weapon, const FGuid &ID)
	{
		FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(Weapon);
		Entry.PersistentID = ID;
		Entry.AttachedItem = FRuntimeAttachedItem();
		Entry.StoneSocket = FRuntimeAttachedItem();
		Entry.Tier = KitTier(Pool, Weapon, Entry.Tier);
		Entry.bGateStarter = true;  // D-305
		return Entry;
	}

	FRingInventoryEntry MakeKitRing(const UPoolSubsystem &Pool, URingData *Ring, const FGuid &ID)
	{
		FRingInventoryEntry Entry = FRingInventoryEntry::CreateFromRing(Ring);
		Entry.Tier = KitTier(Pool, Ring, Entry.Tier);
		Entry.PersistentID = ID;
		Entry.AttachedItem = FRuntimeAttachedItem();
		Entry.StoneSocket = FRuntimeAttachedItem();
		return Entry;
	}

	int32 ResetKitPiece(UPoolSubsystem &Pool, const FGuid &ID)
	{
		int32 Freed = 0;
		if (const FWeaponInventoryEntry *Weapon = Pool.FindWeaponInPool(ID))
		{
			FWeaponInventoryEntry Reset = MakeKitWeapon(Pool, Weapon->Weapon, ID);
			Reset.InstanceID = Weapon->InstanceID;
			const FRuntimeAttachedItem Attached = Weapon->AttachedItem, Stone = Weapon->StoneSocket;
			Freed = FreeKitSocket(Pool, ID, Attached) + FreeKitSocket(Pool, ID, Stone);
			Pool.UpdateWeapon(Reset);
		}
		else if (const FRingInventoryEntry *Ring = Pool.FindRingInPool(ID))
		{
			FRingInventoryEntry Reset = MakeKitRing(Pool, Ring->Ring, ID);
			Reset.InstanceID = Ring->InstanceID;
			const FRuntimeAttachedItem Attached = Ring->AttachedItem, Stone = Ring->StoneSocket;
			Freed = FreeKitSocket(Pool, ID, Attached) + FreeKitSocket(Pool, ID, Stone);
			Pool.UpdateRing(Reset);
		}
		return Freed;
	}

	FGuid MintKitPiece(UPoolSubsystem &Pool, UEquipmentDataBase *Asset, FName CharacterKey)
	{
		if (UWeaponData *Weapon = Cast<UWeaponData>(Asset))
		{
			const FWeaponInventoryEntry Entry = MakeKitWeapon(Pool, Weapon, FGuid::NewGuid());
			Pool.SetGearOwner(Entry.PersistentID, CharacterKey);
			Pool.UpdateWeapon(Entry);
			return Entry.PersistentID;
		}
		if (URingData *Ring = Cast<URingData>(Asset))
		{
			const FRingInventoryEntry Entry = MakeKitRing(Pool, Ring, FGuid::NewGuid());
			Pool.SetGearOwner(Entry.PersistentID, CharacterKey);
			Pool.UpdateRing(Entry);
			return Entry.PersistentID;
		}
		if (Asset)
		{
			UE_LOG(LogWoRLoadout, Warning, TEXT("[ClassDefaults] %s is not a weapon or an adapter: its place stays empty"), *Asset->GetName());
		}
		return FGuid();
	}

	// D-231
	void SocketStartingCrystal(UPoolSubsystem &Pool, const FGuid &ID, const FClassDefaultPiece &Place)
	{
		const FCrystalId &Crystal = Place.Crystal;
		if (Crystal.Type == ECrystalType::None)
		{
			return;
		}
		if (!CrystalTypeHelpers::IsGemType(Crystal.Type))
		{
			UE_LOG(LogWoRLoadout, Warning, TEXT("[StartingGear] %s is not a gem: the socket stays empty"), *UEnum::GetValueAsString(Crystal.Type));
			return;
		}
		FRuntimeAttachedItem Gem;
		Gem.Kind = EAttachedItemKind::Crystal;
		Gem.Crystal = FCrystalAttachment(Crystal, ItemIdentity::GetMaxDurability(Crystal));
		const FWeaponInventoryEntry *FoundWeapon = Pool.FindWeaponInPool(ID);
		const FRingInventoryEntry *FoundRing = FoundWeapon ? nullptr : Pool.FindRingInPool(ID);
		const UEquipmentDataBase *Asset = FoundWeapon ? static_cast<const UEquipmentDataBase *>(FoundWeapon->Weapon)
													  : (FoundRing ? static_cast<const UEquipmentDataBase *>(FoundRing->Ring) : nullptr);
		if (Asset && !GearSockets::AcceptsCrystal(Asset->AcceptedCrystalType, Crystal.Type))  // D-231
		{
			UE_LOG(LogWoRLoadout, Warning, TEXT("[StartingGear] %s takes only %s, not %s: the socket stays empty"), *Asset->GetName(),
				   *UEnum::GetValueAsString(Asset->AcceptedCrystalType), *UEnum::GetValueAsString(Crystal.Type));
			return;
		}
		if (const FWeaponInventoryEntry *Weapon = FoundWeapon)
		{
			FWeaponInventoryEntry Socketed = *Weapon;
			Socketed.AttachedItem = Gem;
			Socketed.bPrebuilt = true;
			Socketed.bCrystalRemovable = Place.bCrystalRemovable;
			Pool.UpdateWeapon(Socketed);
		}
		else if (const FRingInventoryEntry *Ring = FoundRing)
		{
			FRingInventoryEntry Socketed = *Ring;
			Socketed.AttachedItem = Gem;
			Socketed.bPrebuilt = true;
			Socketed.bCrystalRemovable = Place.bCrystalRemovable;
			Pool.UpdateRing(Socketed);
		}
	}

	void FillWornPieces(const UPoolSubsystem &Pool, FWornGear &Worn, const FClassDefaultLoadout &Gear, const FClassDefaultKitIDs &IDs)
	{
		Worn.Apparel = IDs.Apparel.FilterByPredicate([](const FGuid &ID) { return ID.IsValid(); });
		if (!Gear.Pieces.ContainsByPredicate([](const FClassDefaultPiece &Piece) { return Piece.Piece != nullptr; }))
		{
			return;  // S-28 (ER-65j): a kit with no gear (a Refractor's spells-only kit) leaves the gear places as worn, its ring with them
		}
		Worn.Equipment.Reset();
		Worn.Equipment.SetNum(FMath::Max(IDs.Pieces.Num(), WornGearLayout::FIRST_ADAPTER_INDEX));
		for (int32 Index = 0; Index < IDs.Pieces.Num(); ++Index)
		{
			FLoadoutSlot &Slot = Worn.Equipment[Index];
			Slot.GearID = IDs.Pieces[Index];
			Slot.OffHandID = IDs.OffHands.IsValidIndex(Index) ? IDs.OffHands[Index] : FGuid();
			if (Gear.Pieces.IsValidIndex(Index))
			{
				Slot.AssignedAbilities.Append(Gear.Pieces[Index].SkillPicks);  // D-224
			}
			if (const FWeaponInventoryEntry *Weapon = Pool.FindWeaponInPool(Slot.GearID))
			{
				Slot.Gear = FGearInstance::FromWeaponEntry(*Weapon);
			}
			else if (const FRingInventoryEntry *Ring = Pool.FindRingInPool(Slot.GearID))
			{
				Slot.Gear = FGearInstance::FromRingEntry(*Ring);
			}
		}
		Worn.ActiveGearID = IDs.Pieces.IsValidIndex(Gear.ActiveIndex) ? IDs.Pieces[Gear.ActiveIndex] : FGuid();
	}

	FGuid MintKitApparel(UPoolSubsystem &Pool, UApparelData *Apparel, FName CharacterKey)
	{
		if (!Apparel)
		{
			return FGuid();
		}
		FApparelEntry Entry = FApparelEntry::CreateFromApparel(Apparel);
		Entry.AttachedItem = FRuntimeAttachedItem();
		Entry.Tier = KitTier(Pool, Apparel, Entry.Tier);  // S-33i: as the starter weapon (MakeKitWeapon)
		return Pool.AddApparelToPool(Entry, CharacterKey);
	}

	int32 ReconcileKitPlaces(UPoolSubsystem &Pool, TArray<FGuid> &IDs, int32 NumPlaces, TFunctionRef<const UObject *(int32)> AuthoredAt,
							 TFunctionRef<FGuid(int32)> MintAt)
	{
		for (int32 Index = NumPlaces; Index < IDs.Num(); ++Index)
		{
			if (IDs[Index].IsValid())
			{
				RemoveKitPiece(Pool, IDs[Index]);
			}
		}
		IDs.SetNum(NumPlaces);
		int32 Minted = 0;
		for (int32 Index = 0; Index < NumPlaces; ++Index)
		{
			const UObject *Authored = AuthoredAt(Index);
			if (IDs[Index].IsValid() && Authored && StoredKitAsset(Pool, IDs[Index]) == Authored)
			{
				continue;
			}
			if (IDs[Index].IsValid())
			{
				RemoveKitPiece(Pool, IDs[Index]);
			}
			IDs[Index] = Authored ? MintAt(Index) : FGuid();
			Minted += IDs[Index].IsValid() ? 1 : 0;
		}
		return Minted;
	}
}

const FClassDefaultKitIDs &UPoolSubsystem::MintClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit)
{
	FClassDefaultKitIDs IDs = ClassDefaultKits.FindRef(CharacterKey);
	const int32 Places = Kit.Pieces.Num();
	int32 Minted = ReconcileKitPlaces(*this, IDs.Pieces, Places, [&Kit](int32 I) -> const UObject * { return Kit.Pieces[I].Piece; },
									  [this, &Kit, CharacterKey](int32 I) { return MintKitPiece(*this, Kit.Pieces[I].Piece, CharacterKey); });
	Minted += ReconcileKitPlaces(*this, IDs.OffHands, Places, [&Kit](int32 I) -> const UObject * { return Kit.Pieces[I].OffHand; },
								 [this, &Kit, CharacterKey](int32 I) { return MintKitPiece(*this, Kit.Pieces[I].OffHand, CharacterKey); });
	Minted += ReconcileKitPlaces(*this, IDs.Apparel, Kit.Apparel.Num(), [&Kit](int32 I) -> const UObject * { return Kit.Apparel[I]; },
								 [this, &Kit, CharacterKey](int32 I) { return MintKitApparel(*this, Kit.Apparel[I], CharacterKey); });
	if (Minted > 0)
	{
		UE_LOG(LogWoRLoadout, Log, TEXT("[ClassDefaults] %s: minted %d kit piece(s) (D-221)"), *CharacterKey.ToString(), Minted);
	}
	return ClassDefaultKits.Add(CharacterKey, MoveTemp(IDs));
}

void UPoolSubsystem::ResetClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit)
{
	const FClassDefaultKitIDs IDs = MintClassDefaultKit(CharacterKey, Kit);
	int32 Freed = 0;
	for (int32 Index = 0; Index < IDs.Pieces.Num() && Kit.Pieces.IsValidIndex(Index); ++Index)
	{
		Freed += ResetKitPiece(*this, IDs.Pieces[Index]);
		Freed += IDs.OffHands.IsValidIndex(Index) ? ResetKitPiece(*this, IDs.OffHands[Index]) : 0;
	}
	// Q-S33 point 10: the set's gem is the member's own, from its pouch else home storage, taken once every socket is freed;
	// the run's end gives it back (FreeClassDefaultKitSockets)
	for (int32 Index = 0; Index < IDs.Pieces.Num() && Kit.Pieces.IsValidIndex(Index); ++Index)
	{
		const FCrystalId &Gem = Kit.Pieces[Index].Crystal;
		const FWeaponInventoryEntry *Weapon = Gem.Type != ECrystalType::None ? FindWeaponInPool(IDs.Pieces[Index]) : nullptr;
		if (!Weapon || !Weapon->Weapon)
		{
			continue;
		}
		const bool bFits = CrystalTypeHelpers::IsGemType(Gem.Type) && GearSockets::AcceptsCrystal(Weapon->Weapon->AcceptedCrystalType, Gem.Type);
		if (bFits && (TakeCarried(CharacterKey, Gem, 1) > 0 || TakeStored(Gem, 1) > 0))
		{
			FWeaponInventoryEntry Socketed = *Weapon;
			Socketed.AttachedItem.Kind = EAttachedItemKind::Crystal;
			Socketed.AttachedItem.Crystal = FCrystalAttachment(Gem, ItemIdentity::GetMaxDurability(Gem));
			UpdateWeapon(Socketed);
			UE_LOG(LogWoRLoadout, Log, TEXT("[ClassDefaults] %s: its own %s socketed in its kit weapon"), *CharacterKey.ToString(), *ItemIdentity::GetDisplayName(Gem));
		}
		else
		{
			UE_LOG(LogWoRLoadout, Warning, TEXT("[ClassDefaults] %s owns no %s its kit weapon takes: the socket stays empty"), *CharacterKey.ToString(),
				   *ItemIdentity::GetDisplayName(Gem));
		}
	}
	// S-33i (D-304): kit apparel goes back to its asset's tier (plus the Void Market's) like the starter weapon; its socket is freed
	// (the crystal goes to storage, AttachToApparel); its rolled bonus line stays
	for (const FGuid &ID : IDs.Apparel)
	{
		const FApparelEntry *Apparel = FindApparelInPool(ID);
		if (!Apparel || !Apparel->Apparel)
		{
			continue;
		}
		if (!Apparel->AttachedItem.IsEmpty())
		{
			Freed += AttachToApparel(ID, FRuntimeAttachedItem()) ? 1 : 0;
			Apparel = FindApparelInPool(ID);
			if (!Apparel)
			{
				continue;
			}
		}
		FApparelEntry Reset = *Apparel;
		Reset.Tier = KitTier(*this, Reset.Apparel, FApparelEntry::CreateFromApparel(Reset.Apparel).Tier);
		UpdateApparel(Reset);
	}
	UE_LOG(LogWoRLoadout, Log, TEXT("[ClassDefaults] %s: kit reset to its authored state, %d socketed item(s) back to the inventory (D-221)"),
		   *CharacterKey.ToString(), Freed);
}

int32 UPoolSubsystem::FreeClassDefaultKitSockets(const TSet<FGuid> &RunPieces)
{
	int32 Freed = 0;
	for (const TPair<FName, FClassDefaultKitIDs> &Kit : ClassDefaultKits)
	{
		for (const TArray<FGuid> *Places : {&Kit.Value.Pieces, &Kit.Value.OffHands})
		{
			for (const FGuid &ID : *Places)
			{
				if (!RunPieces.Contains(ID))
				{
					continue;
				}
				if (const FWeaponInventoryEntry *Weapon = FindWeaponInPool(ID))
				{
					FWeaponInventoryEntry Emptied = *Weapon;
					const int32 Back = FreeKitSocket(*this, ID, Emptied.AttachedItem) + FreeKitSocket(*this, ID, Emptied.StoneSocket);
					Emptied.AttachedItem = FRuntimeAttachedItem();
					Emptied.StoneSocket = FRuntimeAttachedItem();
					if (Back > 0)
					{
						UpdateWeapon(Emptied);
					}
					Freed += Back;
				}
				else if (const FRingInventoryEntry *Ring = FindRingInPool(ID))
				{
					FRingInventoryEntry Emptied = *Ring;
					const int32 Back = FreeKitSocket(*this, ID, Emptied.AttachedItem) + FreeKitSocket(*this, ID, Emptied.StoneSocket);
					Emptied.AttachedItem = FRuntimeAttachedItem();
					Emptied.StoneSocket = FRuntimeAttachedItem();
					if (Back > 0)
					{
						UpdateRing(Emptied);
					}
					Freed += Back;
				}
			}
		}
	}
	UE_CLOG(Freed > 0, LogWoRLoadout, Log, TEXT("[ClassDefaults] run end: %d kit socket item(s) back to their owners (Q-S33 point 10)"), Freed);
	return Freed;
}

TArray<FGuid> UPoolSubsystem::WearClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit)
{
	const FClassDefaultKitIDs *IDs = ClassDefaultKits.Find(CharacterKey);
	if (!IDs)
	{
		UE_LOG(LogWoRLoadout, Warning, TEXT("[ClassDefaults] %s has no minted kit: nothing worn"), *CharacterKey.ToString());
		return {};
	}
	FWornGear Worn = WornGear.FindRef(CharacterKey);
	FillWornPieces(*this, Worn, Kit, *IDs);
	// D-288
	if (!Kit.InnateSpellPicks.IsEmpty())
	{
		Worn.InnateSpells = Kit.InnateSpellPicks;
		RunInnatePicks.Add(CharacterKey);
	}
	// D-297: the kit's ItemPicks are brought from the inventory at run start (HoldHomeItems), no longer given as run supply here.
	SetWornGear(CharacterKey, Worn);
	SetWheelPick(CharacterKey, FWheelPick());
	UE_LOG(LogWoRLoadout, Log, TEXT("[ClassDefaults] %s wears its class kit (D-221): %d piece(s), the wheel pick cleared"),
		   *CharacterKey.ToString(), Worn.GetPieceIDs().Num());
	return Worn.GetPieceIDs();
}

TArray<FGuid> UPoolSubsystem::WearStartingGear(FName CharacterKey, const FClassDefaultLoadout &Gear, UEvolutionItemData *Evolution,
											   FWornGear Worn)
{
	FClassDefaultKitIDs IDs;
	for (const FClassDefaultPiece &Piece : Gear.Pieces)
	{
		const FGuid ID = MintKitPiece(*this, Piece.Piece, CharacterKey);
		SocketStartingCrystal(*this, ID, Piece);
		IDs.Pieces.Add(ID);
		IDs.OffHands.Add(MintKitPiece(*this, Piece.OffHand, CharacterKey));
	}
	for (UApparelData *Apparel : Gear.Apparel)
	{
		IDs.Apparel.Add(MintKitApparel(*this, Apparel, CharacterKey));
	}
	FillWornPieces(*this, Worn, Gear, IDs);
	if (Evolution)
	{
		FEvolutionInventoryEntry Owned(Evolution);
		Owned.Tier = Evolution->Tier;
		SetGearOwner(Owned.InstanceID, CharacterKey);
		AddEvolutionToPool(Owned);
		Worn.EvolutionID = Owned.InstanceID;
	}
	SetWornGear(CharacterKey, Worn);
	UE_LOG(LogWoRLoadout, Log, TEXT("[StartingGear] %s minted and wears its starting gear (D-223): %d piece(s)%s"), *CharacterKey.ToString(),
		   Worn.GetPieceIDs().Num(), Evolution ? TEXT(", its evolution in the seat") : TEXT(""));
	return Worn.GetPieceIDs();
}

bool UPoolSubsystem::SeedStartingGear(FName CharacterKey, const UInventoryData *Start, FWornGear Innate)
{
	if (CharacterKey.IsNone() || !Start || Start->StartingGear.Pieces.IsEmpty() || GetWornGear(CharacterKey))
	{
		return false;
	}
	WearStartingGear(CharacterKey, Start->StartingGear, Start->StartingEvolution, MoveTemp(Innate));
	return true;
}

bool UPoolSubsystem::IsClassDefault(const FGuid &GearID) const
{
	for (const TPair<FName, FClassDefaultKitIDs> &Pair : ClassDefaultKits)
	{
		if (Pair.Value.Contains(GearID))
		{
			return true;
		}
	}
	return false;
}

FString UPoolSubsystem::GetClassDefaultKitsString() const
{
	FString Out = FString::Printf(TEXT("[ClassDefaults] %d character(s) with a minted kit"), ClassDefaultKits.Num());
	TArray<FGuid> Worn;
	const auto Line = [this, &Worn](const TCHAR *Label, const TArray<FGuid> &IDs)
	{
		FString Lines;
		for (int32 Index = 0; Index < IDs.Num(); ++Index)
		{
			if (IDs[Index].IsValid())
			{
				const UObject *Asset = StoredKitAsset(*this, IDs[Index]);
				Lines += FString::Printf(TEXT("\n    %s [%d] %s %s%s%s"), Label, Index, *GetNameSafe(Asset), *IDs[Index].ToString(),
										 Asset ? TEXT("") : TEXT(" (MISSING from the store)"), Worn.Contains(IDs[Index]) ? TEXT(" (worn now)") : TEXT(""));
			}
		}
		return Lines;
	};
	for (const TPair<FName, FClassDefaultKitIDs> &Pair : ClassDefaultKits)
	{
		const FWornGear *Record = WornGear.Find(Pair.Key);
		Worn = Record ? Record->GetPieceIDs() : TArray<FGuid>();
		Out += FString::Printf(TEXT("\n  %s"), *Pair.Key.ToString());
		Out += Line(TEXT("piece"), Pair.Value.Pieces) + Line(TEXT("off hand"), Pair.Value.OffHands) + Line(TEXT("apparel"), Pair.Value.Apparel);
	}
	return Out;
}
