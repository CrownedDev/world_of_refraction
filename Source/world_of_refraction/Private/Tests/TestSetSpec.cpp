// TestSetSpec.cpp
// B-634: the current test set (Config/DefaultGame.ini). Every name finds its asset; a Generic wears the three infusion
// sources through the loadout screen's own drafts and checks (CL-03, CL-23c, the budget), each a different element; the
// home shops get their slice.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Debug/Inventory/TestSetDebug.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/FEvolutionInventoryEntry.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutRules.h"
#include "Save/SaveSubsystem.h"
#include "WoRTestWorld.h"

namespace
{
	FRuntimeAttachedItem TestSetCrystal(const FCrystalId &Id)
	{
		FRuntimeAttachedItem Attached;
		Attached.Kind = EAttachedItemKind::Crystal;
		Attached.Crystal = FCrystalAttachment(Id, ItemIdentity::GetMaxDurability(Id));
		return Attached;
	}

	/** The Generic's four pieces as wor.Debug.TestSet leaves them: every piece at the set's tier, the crystals and the stone from the list. */
	struct FTestSetGenericKit
	{
		UEvolutionItemData *Gale = nullptr;
		FEvolutionInventoryEntry Evolution;
		FWeaponInventoryEntry Weapon;
		FWeaponInventoryEntry OffHand;
		FRingInventoryEntry Adapter;
	};

	bool MakeGenericKit(const UWoRTestSet &Set, FTestSetGenericKit &Kit)
	{
		Kit.Gale = Cast<UEvolutionItemData>(WoRTestSet::FindAsset(UEvolutionItemData::StaticClass(), Set.GenericEvolution));
		UWeaponData *Sword = Cast<UWeaponData>(WoRTestSet::FindAsset(UWeaponData::StaticClass(), Set.GenericWeapon));
		UWeaponData *Shield = Cast<UWeaponData>(WoRTestSet::FindAsset(UWeaponData::StaticClass(), Set.GenericOffHand));
		URingData *Ring = Cast<URingData>(WoRTestSet::FindAsset(URingData::StaticClass(), Set.GenericAdapter));
		if (!Kit.Gale || !Sword || !Shield || !Ring)
		{
			return false;
		}
		Kit.Evolution = FEvolutionInventoryEntry(Kit.Gale);
		Kit.Evolution.Tier = Set.GearTier;
		Kit.Weapon = FWeaponInventoryEntry::CreateFromWeapon(Sword);
		Kit.Weapon.Tier = Set.GearTier;
		Kit.Weapon.AttachedItem = TestSetCrystal(Set.GenericWeaponCrystal);
		Kit.Weapon.StoneSocket.Kind = EAttachedItemKind::AugmentStone;
		Kit.Weapon.StoneSocket.Crystal = FCrystalAttachment(Set.GenericWeaponStone, 0);
		Kit.OffHand = FWeaponInventoryEntry::CreateFromWeapon(Shield);
		Kit.OffHand.Tier = Set.GearTier;
		Kit.Adapter = FRingInventoryEntry::CreateFromRing(Ring);
		Kit.Adapter.Tier = Set.GearTier;
		Kit.Adapter.AttachedItem = TestSetCrystal(Set.GenericAdapterCrystal);
		return true;
	}
}

BEGIN_DEFINE_SPEC(FTestSetSpec, "WoR.Debug.TestSet", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FTestSetSpec)

void FTestSetSpec::Define()
{
	It("finds an asset for every name of the current test set", [this]()
	{
		for (const FString &Missing : WoRTestSet::FindUnresolvedNames(*GetDefault<UWoRTestSet>()))
		{
			AddError(FString::Printf(TEXT("not found (or more than one): %s"), *Missing));
		}
	});

	It("dresses a Generic in three sources of three elements: the evolution primary, sword and shield, the adapter", [this]()
	{
		const UWoRTestSet &Set = *GetDefault<UWoRTestSet>();
		FTestSetGenericKit Kit;
		if (!TestTrue(TEXT("the Generic's four pieces found"), MakeGenericKit(Set, Kit)))
		{
			return;
		}
		UEvolutionItemData *Gale = Kit.Gale;
		UWeaponData *Sword = Kit.Weapon.Weapon;
		const FEvolutionInventoryEntry &Evolution = Kit.Evolution;
		const FWeaponInventoryEntry &Weapon = Kit.Weapon;
		const FWeaponInventoryEntry &OffHand = Kit.OffHand;
		const FRingInventoryEntry &Adapter = Kit.Adapter;
		TestEqual(TEXT("the set's gear tier is S (Crown)"), Set.GearTier, EItemTier::S_Tier);

		const TSet<ESpellElement> Elements = {Gale->GetAssociatedElement(), CrystalTypeHelpers::GetElement(Set.GenericWeaponCrystal.Type),
											  CrystalTypeHelpers::GetElement(Set.GenericAdapterCrystal.Type)};
		TestEqual(TEXT("three different elements, so the three sources can be told apart"), Elements.Num(), 3);

		// From a loadout that already holds a weapon primary (the first entry is replaced, never left empty: D-116).
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon.WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(Sword);
		FText Refusal;
		if (!TestTrue(TEXT("the loadout rules take the kit"), WoRTestSet::WearGenericKit(Loadout, Evolution, Weapon, OffHand, Adapter, Refusal)))
		{
			AddError(FString::Printf(TEXT("refused: %s"), *Refusal.ToString()));
			return;
		}
		TestEqual(TEXT("the evolution is the primary"), Loadout.PrimarySlotType, EPrimarySlotType::Evolution);
		TestEqual(TEXT("... the owned one"), Loadout.PrimaryEvolutionInstance, Evolution.InstanceID);
		TestTrue(TEXT("the sword is the second weapon"), Loadout.SecondarySlotType == ESecondarySlotType::Weapon &&
															 Loadout.SecondaryWeapon.WeaponEntry.PersistentID == Weapon.PersistentID);
		TestEqual(TEXT("... with the shield in the off hand"), Loadout.SecondaryWeapon.OffHandEntry.PersistentID, OffHand.PersistentID);
		TestTrue(TEXT("... and its crystal"), Loadout.SecondaryWeapon.WeaponEntry.AttachedItem.IsCrystal() &&
												  Loadout.SecondaryWeapon.WeaponEntry.AttachedItem.Crystal.Id == Set.GenericWeaponCrystal);
		TestTrue(TEXT("... and its stone (the budget's fifth cell)"), Loadout.SecondaryWeapon.WeaponEntry.StoneSocket.Crystal.Id == Set.GenericWeaponStone);
		TestEqual(TEXT("... at S"), Loadout.SecondaryWeapon.WeaponEntry.Tier, EItemTier::S_Tier);
		TestTrue(TEXT("the adapter, with its crystal, in the adapter list"),
				 Loadout.RingLoadout.ContainsByPredicate([&Adapter, &Set](const FRingLoadoutEntry &Entry)
														 { return Entry.RingEntry.PersistentID == Adapter.PersistentID && Entry.RingEntry.AttachedItem.IsCrystal() &&
																  Entry.RingEntry.AttachedItem.Crystal.Id == Set.GenericAdapterCrystal; }));
		for (const FString &Reason : FLoadoutRules::ToReasons(FLoadoutRules::CollectClassLimitFindings(Loadout, ECharacterClass::Generic)))
		{
			AddError(FString::Printf(TEXT("a class limit refuses the kit: %s"), *Reason));
		}

		FCombatLoadout Empty;
		TestTrue(TEXT("an empty loadout takes it too"), WoRTestSet::WearGenericKit(Empty, Evolution, Weapon, OffHand, Adapter, Refusal));
	});

	It("B-640b (D-280): the applied set breaks no tier cap (its S crystals are all in sockets)", [this]()
	{
		const UWoRTestSet &Set = *GetDefault<UWoRTestSet>();
		FTestSetGenericKit Kit;
		if (!TestTrue(TEXT("the Generic's four pieces found"), MakeGenericKit(Set, Kit)))
		{
			return;
		}
		FCombatLoadout Loadout;
		FText Refusal;
		if (!TestTrue(FString::Printf(TEXT("the kit goes on (%s)"), *Refusal.ToString()),
					  WoRTestSet::WearGenericKit(Loadout, Kit.Evolution, Kit.Weapon, Kit.OffHand, Kit.Adapter, Refusal)))
		{
			return;
		}
		FLoadoutRuleContext Generic;
		Generic.CharacterClass = ECharacterClass::Generic;
		for (const FInvalidSlotFinding &Finding : FLoadoutRules::CollectFindings(Loadout, Generic))
		{
			if (Finding.SlotType == ELoadoutSlotType::EquippedSTierCrystal || Finding.SlotType == ELoadoutSlotType::UtilityCrystalTierCap)
			{
				AddError(FString::Printf(TEXT("a tier cap is broken: %s"), *Finding.Reason));
			}
		}
		TestEqual(TEXT("no S gem used as an item"), FLoadoutRules::CountEquippedSTierCrystals(Loadout, ECharacterClass::Generic), 0);
	});

	It("B-642 (Crown): gives the pieces loose: a socketed copy is not used again, and the sockets' crystals and stone go in the pouch", [this]()
	{
		const UWoRTestSet &Set = *GetDefault<UWoRTestSet>();
		const FRuntimeAttachedItem Empty;
		const FRuntimeAttachedItem Gem = TestSetCrystal(Set.GenericWeaponCrystal);
		TestTrue(TEXT("both sockets empty: loose, used again"), WoRTestSet::IsLoose(Empty, Empty));
		TestFalse(TEXT("a crystal in: not loose, a fresh copy is given"), WoRTestSet::IsLoose(Gem, Empty));
		FRuntimeAttachedItem Stone;
		Stone.Kind = EAttachedItemKind::AugmentStone;
		Stone.Crystal = FCrystalAttachment(Set.GenericWeaponStone, 0);
		TestFalse(TEXT("a stone in: not loose"), WoRTestSet::IsLoose(Empty, Stone));
		const TArray<FCrystalId> Loose = WoRTestSet::GetLooseSocketCrystals(Set);
		for (const FCrystalId &Crystal : {Set.GenericWeaponCrystal, Set.GenericWeaponStone, Set.GenericAdapterCrystal})
		{
			TestEqual(TEXT("each socket's crystal or stone goes in the pouch, a None one not"), Loose.Contains(Crystal), Crystal.Type != ECrystalType::None);
		}
	});

	It("B-642 (Crown): takes a pre-built Garrick's gear off: the class kit's weapon in the first entry (D-116), nothing of the set worn", [this]()
	{
		const UWoRTestSet &Set = *GetDefault<UWoRTestSet>();
		FTestSetGenericKit Kit;
		if (!TestTrue(TEXT("the Generic's four pieces found"), MakeGenericKit(Set, Kit))) return;
		FCombatLoadout Loadout;
		FText Refusal;
		if (!TestTrue(TEXT("the old pre-built kit"), WoRTestSet::WearGenericKit(Loadout, Kit.Evolution, Kit.Weapon, Kit.OffHand, Kit.Adapter, Refusal))) return;
		const FWeaponInventoryEntry ClassWeapon = FWeaponInventoryEntry::CreateFromWeapon(Kit.Weapon.Weapon); // the class kit's own copy
		if (!TestTrue(FString::Printf(TEXT("it comes off (%s)"), *Refusal.ToString()), WoRTestSet::TakeOffAll(Loadout, ECharacterClass::Generic, ClassWeapon, Refusal))) return;
		TestTrue(TEXT("the first entry holds the class kit's weapon"), Loadout.PrimarySlotType == EPrimarySlotType::Weapon &&
																 Loadout.PrimaryWeapon.WeaponEntry.PersistentID == ClassWeapon.PersistentID);
		TestFalse(TEXT("no evolution worn"), Loadout.PrimaryEvolutionInstance.IsValid());
		TestFalse(TEXT("no second weapon"), Loadout.SecondaryWeapon.IsValid());
		TestFalse(TEXT("no adapter worn"), Loadout.RingLoadout.ContainsByPredicate([&Kit](const FRingLoadoutEntry &Entry) { return Entry.RingEntry.PersistentID == Kit.Adapter.PersistentID; }));
	});

	It("stocks each home shop with its slice", [this]()
	{
		const UWoRTestSet &Set = *GetDefault<UWoRTestSet>();
		TestEqual(TEXT("the Blacksmith: the weapons"), WoRTestSet::GetStock(Set, EMerchantType::Blacksmith).Num(), Set.Weapons.Num());
		TestEqual(TEXT("the Jeweler: the adapters"), WoRTestSet::GetStock(Set, EMerchantType::Jeweler).Num(), Set.Adapters.Num());
		TestEqual(TEXT("the Combat Master: the abilities"), WoRTestSet::GetStock(Set, EMerchantType::CombatMaster).Num(), Set.Abilities.Num());
		TestEqual(TEXT("the Spell Shop: the spells"), WoRTestSet::GetStock(Set, EMerchantType::SpellShop).Num(), Set.Spells.Num());
		const int32 Gems = Set.Items.FilterByPredicate([](const FWoRTestSetItem &Item) { return CrystalTypeHelpers::IsGemType(Item.Crystal.Type); }).Num();
		const TArray<FMerchantStockEntry> Spiritualist = WoRTestSet::GetStock(Set, EMerchantType::Spiritualist);
		TestEqual(TEXT("the Spiritualist: the evolutions and the gems"), Spiritualist.Num(), Set.Evolutions.Num() + Gems);
		TestTrue(TEXT("... a gem line with its count"), Spiritualist.ContainsByPredicate([](const FMerchantStockEntry &Line) { return Line.IsCrystalEntry() && Line.Count > 0; }));
		TestTrue(TEXT("the loadout vendor keeps its own stock"), WoRTestSet::GetStock(Set, EMerchantType::LoadoutVendor).IsEmpty());
	});

	It("fingerprints the list: the same list the same, any edit another (B-639)", [this]()
	{
		const UWoRTestSet &Set = *GetDefault<UWoRTestSet>();
		UWoRTestSet *Copy = DuplicateObject<UWoRTestSet>(&Set, GetTransientPackage());
		const FString Fingerprint = WoRTestSet::GetFingerprint(Set);
		TestFalse(TEXT("a fingerprint"), Fingerprint.IsEmpty());
		TestEqual(TEXT("a copy of the list: the same"), WoRTestSet::GetFingerprint(*Copy), Fingerprint);
		Copy->Weapons.Add(TEXT("DA_SpecAddedWeapon"));
		TestNotEqual(TEXT("a name added: another"), WoRTestSet::GetFingerprint(*Copy), Fingerprint);
		Copy->Weapons.Pop();
		Copy->GenericWeaponCrystal.Tier = Copy->GenericWeaponCrystal.Tier == EItemTier::F_Tier ? EItemTier::E_Tier : EItemTier::F_Tier;
		TestNotEqual(TEXT("a tier changed: another"), WoRTestSet::GetFingerprint(*Copy), Fingerprint);
	});

	It("never applies itself outside the hub (B-639)", [this]()
	{
		FWoRTestWorld TestWorld;
		if (!TestTrue(TEXT("test world"), TestWorld.Create())) return;
		const USaveSubsystem *Save = TestWorld.GetSubsystem<USaveSubsystem>();
		const FString Before = Save ? Save->GetAppliedTestSet() : FString();
		TestFalse(TEXT("not the hub: not applied"), WoRTestSet::ApplyIfChanged(TestWorld.GetWorld()));
		TestEqual(TEXT("nothing recorded"), Save ? Save->GetAppliedTestSet() : FString(), Before);
		TestFalse(TEXT("no world: not applied"), WoRTestSet::ApplyIfChanged(nullptr));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
