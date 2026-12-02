// D-131, D-116, Q-321, Q-314b

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryVerbs.h"
#include "Loadout/LoadoutComponent.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "WoRGameNames.h"

namespace
{
	constexpr int32 VERBS_PARTY_SIZE = 2;
	constexpr int32 VERBS_MEMBER = 0;
	constexpr int32 VERBS_RECEIVER = 1;
	constexpr int32 VERBS_GEM_COUNT = 3;
	constexpr int32 VERBS_ONE = 1;
	const FCrystalId VERBS_GEM(ECrystalType::Garnet, EItemTier::F_Tier);
}

BEGIN_DEFINE_SPEC(FInventoryVerbsSpec, "WoR.Inventory.Verbs", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	UWeaponData *Sword = nullptr;
	UWeaponData *Dagger = nullptr;
	TArray<UCharacterData *> Members;
	TArray<UInventoryComponent *> Inventories;

	FName KeyOf(int32 Index) const { return UPoolSubsystem::GetCharacterKey(Members[Index]); }
	UWorld *World() const { return Inventories[VERBS_MEMBER]->GetWorld(); }

	UInventoryComponent *SpawnMember(int32 Index)
	{
		AActor *Actor = TestWorld->SpawnCombatant(Members[Index]);
		if (!Actor)
		{
			return nullptr;
		}
		FWoRTestWorld::AddComponent<UCrystalInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UEvolutionInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UCurrencyComponent>(Actor);
		UInventoryComponent *Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<ULoadoutComponent>(Actor);
		Inventory->AddWeapon(Sword);
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon.WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(Sword);
		Inventory->SavedLoadouts = {Loadout};
		Inventory->ActiveLoadoutIndex = 0;
		Inventory->LinkLoadoutsToOwned();
		Inventory->DrawSharedGear();
		return Inventory;
	}

	TOptional<WoRInventoryVerbs::FInventoryRow> FindRow(const FGuid &GearID, const FCrystalId &Item, bool bInChest) const
	{
		for (const WoRInventoryVerbs::FInventoryRow &Row : WoRInventoryVerbs::GatherRows(World(), KeyOf(VERBS_MEMBER)))
		{
			const bool bMatch = GearID.IsValid() ? Row.GearID == GearID : (!Row.IsGear() && Row.Item == Item);
			if (bMatch && Row.bInChest == bInChest)
			{
				return Row;
			}
		}
		return {};
	}

	TOptional<WoRInventoryVerbs::FInventoryRow> GearRow(const FGuid &GearID, bool bInChest = false) const
	{
		return FindRow(GearID, FCrystalId(), bInChest);
	}

	FGuid AddDagger()
	{
		Inventories[VERBS_MEMBER]->AddWeapon(Dagger);
		const FWeaponInventoryEntry *Entry =
			Inventories[VERBS_MEMBER]->Weapons.FindByPredicate([this](const FWeaponInventoryEntry &E) { return E.Weapon == Dagger; });
		return Entry ? Entry->PersistentID : FGuid();
	}

	TArray<EInventoryVerb> VerbsOf(const WoRInventoryVerbs::FInventoryRow &Row) const
	{
		return WoRInventoryVerbs::GetVerbsFor(World(), KeyOf(VERBS_MEMBER), KeyOf(VERBS_RECEIVER), Row);
	}

	FGuid SwordID() const
	{
		const FWeaponInventoryEntry *Entry =
			Inventories[VERBS_MEMBER]->Weapons.FindByPredicate([this](const FWeaponInventoryEntry &E) { return E.Weapon == Sword; });
		return Entry ? Entry->PersistentID : FGuid();
	}

	FText RunOn(EInventoryVerb Verb, const WoRInventoryVerbs::FInventoryRow &Row, int32 Count = VERBS_ONE)
	{
		return WoRInventoryVerbs::Run(World(), Verb, KeyOf(VERBS_MEMBER), KeyOf(VERBS_RECEIVER), Row, Count);
	}
END_DEFINE_SPEC(FInventoryVerbsSpec)

void FInventoryVerbsSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		Sword = NewObject<UWeaponData>(GetTransientPackage());
		Sword->Name = TEXT("Verbs sword");
		Dagger = NewObject<UWeaponData>(GetTransientPackage());
		Dagger->Name = TEXT("Verbs dagger");
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party) || !TestNotNull(TEXT("Pool"), Pool)) return;
		Party->Members.Empty();
		for (int32 Index = 0; Index < VERBS_PARTY_SIZE; ++Index)
		{
			UCharacterData *Data = FWoRTestWorld::NewCharacterData();
			Data->Name = FString::Printf(TEXT("Verbs member %d"), Index);
			FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
			Member.PawnClass = ACombatCharacter::StaticClass();
			Member.CharacterData = Data;
			Members.Add(Data);
		}
		for (int32 Index = 0; Index < VERBS_PARTY_SIZE; ++Index)
		{
			Inventories.Add(SpawnMember(Index));
		}
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		Sword = nullptr;
		Dagger = nullptr;
		Members.Empty();
		Inventories.Empty();
		TestWorld.Reset();
	});

	It("lists the verbs each row allows", [this]()
	{
		if (!Pool || Inventories.Num() < VERBS_PARTY_SIZE || Inventories.Contains(nullptr)) return;
		const FGuid DaggerID = AddDagger();
		const TOptional<WoRInventoryVerbs::FInventoryRow> Own = GearRow(DaggerID);
		if (!TestTrue(TEXT("the dagger is listed as the member's"), Own.IsSet())) return;
		const TArray<EInventoryVerb> Verbs = VerbsOf(Own.GetValue());
		TestTrue(TEXT("own gear: Give, Store"), Verbs.Contains(EInventoryVerb::Give) && Verbs.Contains(EInventoryVerb::Store));
		TestFalse(TEXT("own gear: no Take"), Verbs.Contains(EInventoryVerb::Take));
		// D-177
		TestFalse(TEXT("no Dismantle in the inventory"), Verbs.Contains(EInventoryVerb::Dismantle));
		TestFalse(TEXT("no Convert in the inventory"), Verbs.Contains(EInventoryVerb::Convert));
		TestFalse(TEXT("Dismantle is refused here, with where it went"), RunOn(EInventoryVerb::Dismantle, Own.GetValue()).IsEmpty());
		TestNotNull(TEXT("and the dagger is still owned"), Pool->FindWeaponInPool(DaggerID));
		TestFalse(TEXT("a verb that doesn't apply is refused"), RunOn(EInventoryVerb::Take, Own.GetValue()).IsEmpty());
		TestTrue(TEXT("and changes nothing"), Pool->GetGearOwner(DaggerID) == KeyOf(VERBS_MEMBER));
	});

	It("S-35: Convert to Essence takes a copy dropped in this run for Dormant Essence; never home gear or a lone find", [this]()
	{
		if (!Pool || Inventories.Num() < VERBS_PARTY_SIZE || Inventories.Contains(nullptr)) return;
		UInventoryComponent *Inventory = Inventories[VERBS_MEMBER];
		const FGuid HomeSword = SwordID();
		Inventory->AddWeapon(Sword);
		const FWeaponInventoryEntry *Copy = Inventory->Weapons.FindByPredicate([HomeSword, this](const FWeaponInventoryEntry &E) { return E.Weapon == Sword && E.PersistentID != HomeSword; });
		const FGuid DaggerID = AddDagger();
		if (!TestNotNull(TEXT("a second sword"), Copy)) return;
		const FGuid CopyID = Copy->PersistentID;
		const TOptional<WoRInventoryVerbs::FInventoryRow> CopyRow = GearRow(CopyID);
		if (!TestTrue(TEXT("listed"), CopyRow.IsSet())) return;
		TestFalse(TEXT("at home nothing converts to Essence"), VerbsOf(CopyRow.GetValue()).Contains(EInventoryVerb::ConvertToEssence));

		Pool->BeginRunLayer();
		TestFalse(TEXT("a home copy doesn't, even on a run"), VerbsOf(CopyRow.GetValue()).Contains(EInventoryVerb::ConvertToEssence));
		TestTrue(TEXT("the copy and the dagger are run finds"), Pool->MarkRunOnly(CopyID) && Pool->MarkRunOnly(DaggerID));
		TestTrue(TEXT("the run's copy converts"), VerbsOf(CopyRow.GetValue()).Contains(EInventoryVerb::ConvertToEssence));
		const TOptional<WoRInventoryVerbs::FInventoryRow> DaggerRow = GearRow(DaggerID);
		TestTrue(TEXT("a lone find isn't a copy, with the reason"), DaggerRow.IsSet() && !VerbsOf(DaggerRow.GetValue()).Contains(EInventoryVerb::ConvertToEssence) &&
				 !WoRInventoryVerbs::GetRefusal(World(), EInventoryVerb::ConvertToEssence, KeyOf(VERBS_MEMBER), NAME_None, DaggerRow.GetValue()).IsEmpty());
		const TOptional<WoRInventoryVerbs::FInventoryRow> HomeRow = GearRow(HomeSword);
		TestTrue(TEXT("the worn home sword stays"), HomeRow.IsSet() && !VerbsOf(HomeRow.GetValue()).Contains(EInventoryVerb::ConvertToEssence));

		const UCurrencyComponent *Wallet = Inventory->GetOwner()->FindComponentByClass<UCurrencyComponent>();
		const int32 Essence = WoRInventoryVerbs::GetConvertEssence(World(), CopyRow.GetValue());
		const int32 Before = Wallet ? Wallet->GetBalance(ECurrencyType::GearEssence) : 0;
		TestTrue(TEXT("converted"), Essence > 0 && RunOn(EInventoryVerb::ConvertToEssence, CopyRow.GetValue()).IsEmpty());
		TestNull(TEXT("the copy is gone"), Pool->FindWeaponInPool(CopyID));
		TestTrue(TEXT("its tier's Dormant Essence is paid"), Wallet && Wallet->GetBalance(ECurrencyType::GearEssence) - Before == Essence);
		TestNotNull(TEXT("the home sword is kept"), Pool->FindWeaponInPool(HomeSword));
	});

	It("Give moves the piece to the receiver", [this]()
	{
		if (!Pool || Inventories.Num() < VERBS_PARTY_SIZE || Inventories.Contains(nullptr)) return;
		const FGuid DaggerID = AddDagger();
		const TOptional<WoRInventoryVerbs::FInventoryRow> Own = GearRow(DaggerID);
		if (!TestTrue(TEXT("listed"), Own.IsSet())) return;
		TestTrue(TEXT("given"), RunOn(EInventoryVerb::Give, Own.GetValue()).IsEmpty());
		TestTrue(TEXT("the receiver owns it"), Pool->GetGearOwner(DaggerID) == KeyOf(VERBS_RECEIVER));
		TestFalse(TEXT("no longer listed as the member's"), GearRow(DaggerID).IsSet());
	});

	It("Store puts gear in the chest and Take brings it back", [this]()
	{
		if (!Pool || Inventories.Num() < VERBS_PARTY_SIZE || Inventories.Contains(nullptr)) return;
		const FGuid DaggerID = AddDagger();
		const TOptional<WoRInventoryVerbs::FInventoryRow> Own = GearRow(DaggerID);
		if (!TestTrue(TEXT("listed"), Own.IsSet())) return;
		TestTrue(TEXT("stored"), RunOn(EInventoryVerb::Store, Own.GetValue()).IsEmpty());
		TestTrue(TEXT("in the chest"), Pool->IsInChest(DaggerID));
		const TOptional<WoRInventoryVerbs::FInventoryRow> InChest = GearRow(DaggerID, /*bInChest=*/true);
		if (!TestTrue(TEXT("listed under the chest"), InChest.IsSet())) return;
		const TArray<EInventoryVerb> TakeOnly = {EInventoryVerb::Take};
		TestTrue(TEXT("chest gear: Take only"), VerbsOf(InChest.GetValue()) == TakeOnly);
		TestTrue(TEXT("taken"), RunOn(EInventoryVerb::Take, InChest.GetValue()).IsEmpty());
		TestTrue(TEXT("the member's again"), Pool->GetGearOwner(DaggerID) == KeyOf(VERBS_MEMBER));
	});

	It("Store and Take move a pouch stack to and from storage", [this]()
	{
		if (!Pool || Inventories.Num() < VERBS_PARTY_SIZE || Inventories.Contains(nullptr)) return;
		Pool->CarryOrStore(KeyOf(VERBS_MEMBER), VERBS_GEM, VERBS_GEM_COUNT);
		const int32 StoredBefore = Pool->GetStoredCount(VERBS_GEM);
		const TOptional<WoRInventoryVerbs::FInventoryRow> Stack = FindRow(FGuid(), VERBS_GEM, false);
		if (!TestTrue(TEXT("the pouch stack is listed"), Stack.IsSet())) return;
		TestTrue(TEXT("whole stack stored"), RunOn(EInventoryVerb::Store, Stack.GetValue(), VERBS_GEM_COUNT).IsEmpty());
		TestEqual(TEXT("none carried"), Pool->GetCarriedCount(KeyOf(VERBS_MEMBER), VERBS_GEM), 0);
		TestEqual(TEXT("all stored"), Pool->GetStoredCount(VERBS_GEM), StoredBefore + VERBS_GEM_COUNT);
		const TOptional<WoRInventoryVerbs::FInventoryRow> Stored = FindRow(FGuid(), VERBS_GEM, true);
		if (!TestTrue(TEXT("the stored stack is listed"), Stored.IsSet())) return;
		TestTrue(TEXT("one taken"), RunOn(EInventoryVerb::Take, Stored.GetValue()).IsEmpty());
		TestEqual(TEXT("one carried"), Pool->GetCarriedCount(KeyOf(VERBS_MEMBER), VERBS_GEM), VERBS_ONE);
	});

	It("refuses Store and Give on the worn primary, with the reason", [this]()
	{
		if (!Pool || Inventories.Num() < VERBS_PARTY_SIZE || Inventories.Contains(nullptr)) return;
		const TOptional<WoRInventoryVerbs::FInventoryRow> Primary = GearRow(SwordID());
		if (!TestTrue(TEXT("the worn sword is listed"), Primary.IsSet())) return;
		const TArray<EInventoryVerb> Verbs = VerbsOf(Primary.GetValue());
		TestFalse(TEXT("worn gear: no Store"), Verbs.Contains(EInventoryVerb::Store));
		TestFalse(TEXT("a primary: no Give (D-116)"), Verbs.Contains(EInventoryVerb::Give));
		TestFalse(TEXT("a primary: no Dismantle"), Verbs.Contains(EInventoryVerb::Dismantle));
		TestFalse(TEXT("Store refused with a reason"), RunOn(EInventoryVerb::Store, Primary.GetValue()).IsEmpty());
		TestFalse(TEXT("Give refused with a reason"), RunOn(EInventoryVerb::Give, Primary.GetValue()).IsEmpty());
		TestFalse(TEXT("not in the chest"), Pool->IsInChest(SwordID()));
		TestTrue(TEXT("still the member's"), Pool->GetGearOwner(SwordID()) == KeyOf(VERBS_MEMBER));
	});

	It("refuses to give gear to a run-only member", [this]()
	{
		if (!Pool || Inventories.Num() < VERBS_PARTY_SIZE || Inventories.Contains(nullptr)) return;
		UParty *Party = TestWorld->GetSubsystem<UPartySessionSubsystem>()->GetLocalParty();
		if (!TestNotNull(TEXT("Party"), Party)) return;
		Party->Members[VERBS_RECEIVER].bRunOnly = true;
		const FGuid DaggerID = AddDagger();
		const TOptional<WoRInventoryVerbs::FInventoryRow> Own = GearRow(DaggerID);
		if (!TestTrue(TEXT("listed"), Own.IsSet())) return;
		TestFalse(TEXT("no Give to a recruit"), VerbsOf(Own.GetValue()).Contains(EInventoryVerb::Give));
		TestFalse(TEXT("refused with a reason"), RunOn(EInventoryVerb::Give, Own.GetValue()).IsEmpty());
		TestTrue(TEXT("still the member's"), Pool->GetGearOwner(DaggerID) == KeyOf(VERBS_MEMBER));
	});

}

#endif
