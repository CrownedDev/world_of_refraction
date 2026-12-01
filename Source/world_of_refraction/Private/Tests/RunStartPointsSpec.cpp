// D-289: runs start at 1 / 1 / 1; the portal shop sells points and starter gear for the next run.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Hub/PortalShop.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Player/WoRPlayerState.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Trial/LevelDropPlacement.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr int32 RUN_START_TEST_ASSET_LEVEL = 3;
	constexpr int32 RUN_START_TEST_HEAD_START_MIND = 1;
	constexpr int32 RUN_START_TEST_SEED = 289;
	constexpr int32 RUN_START_TEST_RICH = 100000;
	constexpr int32 RUN_START_TEST_TRIES = 10;
}

BEGIN_DEFINE_SPEC(FRunStartPointsSpec, "WoR.Trial.RunStartPoints", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
TUniquePtr<FWoRTestWorld> TestWorld;
UTrialRunSubsystem *Run = nullptr;
UCharacterData *Member = nullptr;
UCharacterData *Absent = nullptr;

UCharacterData *AddMember(UParty *Party, const TCHAR *Name)
{
	UCharacterData *Data = FWoRTestWorld::NewCharacterData();
	Data->Name = Name;
	Data->WorldMindLevel = Data->WorldBodyLevel = Data->WorldSpiritLevel = RUN_START_TEST_ASSET_LEVEL;
	FPartyMember &PartyMember = Party->Members.AddDefaulted_GetRef();
	PartyMember.PawnClass = ACombatCharacter::StaticClass();
	PartyMember.CharacterData = Data;
	PartyMember.HeadStartMind = RUN_START_TEST_HEAD_START_MIND;
	return Data;
}
static FName KeyOf(const UCharacterData *Character) { return UPoolSubsystem::GetCharacterKey(Character); }
const FPartyMember &PartyOf(const UCharacterData *Character) const
{
	static const FPartyMember NoMember;
	const UPartySessionSubsystem *Session = TestWorld->GetSubsystem<UPartySessionSubsystem>();
	const UParty *Party = Session ? Session->GetLocalParty() : nullptr;
	const FPartyMember *Found = Party ? Party->Members.FindByPredicate([Character](const FPartyMember &M) { return M.CharacterData == Character; }) : nullptr;
	return Found ? *Found : NoMember;
}
void StartRun()
{
	Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_START_TEST_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
}
UCurrencyComponent *MakeWallet(int32 Gold)
{
	AWoRPlayerState *Player = TestWorld->GetWorld()->SpawnActor<AWoRPlayerState>();
	UCurrencyComponent *Wallet = Player ? Player->GetWallet() : nullptr;
	if (Wallet)
	{
		Wallet->Add(PortalShopRules::PRICE_CURRENCY, Gold);
	}
	return Wallet;
}
END_DEFINE_SPEC(FRunStartPointsSpec)

void FRunStartPointsSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world created"), TestWorld->Create());
		Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party))
		{
			return;
		}
		Party->Members.Empty();
		Member = AddMember(Party, TEXT("Spawned"));
		Absent = AddMember(Party, TEXT("Absent"));
		TestWorld->SpawnCombatant(Member);
	});

	AfterEach([this]()
	{
		Run = nullptr;
		Member = nullptr;
		Absent = nullptr;
		TestWorld.Reset();
	});

	It("starts every member's run at 1 / 1 / 1 plus its head start, whatever its asset says; outside a run the asset stays", [this]()
	{
		UCharacterDataComponent *Comp = WoRLevelDrops::FindSpawnedMember(TestWorld->GetWorld(), PartyOf(Member));
		if (!TestTrue(TEXT("setup"), Run && Comp))
		{
			return;
		}
		Comp->SeedWorldStats();
		TestEqual(TEXT("hub: the asset"), Comp->GetWorldStat(EWorldPillar::Body), RUN_START_TEST_ASSET_LEVEL);
		const UWorld *World = TestWorld->GetWorld();
		TestEqual(TEXT("hub, not in the level: the asset and head start"), WoRLevelDrops::GetLiveLevel(World, PartyOf(Absent), EWorldPillar::Mind),
				  RUN_START_TEST_ASSET_LEVEL + RUN_START_TEST_HEAD_START_MIND);

		StartRun();
		Comp->SeedWorldStats();
		TestEqual(TEXT("run: Mind 1"), Comp->GetWorldStat(EWorldPillar::Mind), RunStartRules::PILLAR_LEVEL);
		TestEqual(TEXT("run: Body 1"), Comp->GetWorldStat(EWorldPillar::Body), RunStartRules::PILLAR_LEVEL);
		TestEqual(TEXT("run: Spirit 1"), Comp->GetWorldStat(EWorldPillar::Spirit), RunStartRules::PILLAR_LEVEL);
		TestEqual(TEXT("run, not in the level: 1 plus the head start"), WoRLevelDrops::GetLiveLevel(World, PartyOf(Absent), EWorldPillar::Mind),
				  RunStartRules::PILLAR_LEVEL + RUN_START_TEST_HEAD_START_MIND);
		TestEqual(TEXT("run, not in the level: Body 1"), WoRLevelDrops::GetLiveLevel(World, PartyOf(Absent), EWorldPillar::Body), RunStartRules::PILLAR_LEVEL);
	});

	It("sells each hero one point for the next run, on the pillar picked, outside a run only", [this]()
	{
		UCurrencyComponent *Wallet = MakeWallet(0);
		UCharacterDataComponent *Comp = WoRLevelDrops::FindSpawnedMember(TestWorld->GetWorld(), PartyOf(Member));
		if (!TestTrue(TEXT("setup"), Run && Wallet && Comp))
		{
			return;
		}
		const int32 Price = WoRPortalShop::GetPointPrice(*Run, KeyOf(Member));
		TestEqual(TEXT("the point price's first step"), Price, WoRLevelDrops::GetPointPriceAfter(0));
		TestFalse(TEXT("no Gold: refused"), WoRPortalShop::TryBuyPoint(*Run, PartyOf(Member), EWorldPillar::Spirit, Wallet).IsEmpty());
		TestNull(TEXT("nothing bought"), Run->GetPortalBuys(KeyOf(Member)));

		Wallet->Add(PortalShopRules::PRICE_CURRENCY, RUN_START_TEST_RICH);
		int32 Bought = 0;
		for (int32 Try = 0; Try < RUN_START_TEST_TRIES; ++Try)
		{
			Bought += WoRPortalShop::TryBuyPoint(*Run, PartyOf(Member), EWorldPillar::Spirit, Wallet).IsEmpty() ? 1 : 0;
		}
		TestEqual(TEXT("one point per hero"), Bought, PortalShopRules::POINTS_PER_HERO);
		TestEqual(TEXT("its price paid once"), Wallet->GetBalance(PortalShopRules::PRICE_CURRENCY), RUN_START_TEST_RICH - Price);
		TestTrue(TEXT("another hero still has its own"), WoRPortalShop::TryBuyPoint(*Run, PartyOf(Absent), EWorldPillar::Body, Wallet).IsEmpty());

		StartRun();
		Comp->SeedWorldStats();
		TestEqual(TEXT("the run starts with it"), Comp->GetWorldStat(EWorldPillar::Spirit), RunStartRules::PILLAR_LEVEL + PortalShopRules::POINTS_PER_HERO);
		TestEqual(TEXT("only on the pillar picked"), Comp->GetWorldStat(EWorldPillar::Body), RunStartRules::PILLAR_LEVEL);
		const int32 Before = Wallet->GetBalance(PortalShopRules::PRICE_CURRENCY);
		TestFalse(TEXT("in a run: refused"), WoRPortalShop::TryBuyGear(*Run, PartyOf(Absent), nullptr, Wallet).IsEmpty());
		TestEqual(TEXT("and nothing paid"), Wallet->GetBalance(PortalShopRules::PRICE_CURRENCY), Before);
	});

	It("gives bought gear to the next run as run-only gear owned by its buyer", [this]()
	{
		UPoolSubsystem *Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		UCurrencyComponent *Wallet = MakeWallet(RUN_START_TEST_RICH);
		UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
		if (!TestTrue(TEXT("setup"), Run && Pool && Wallet && Weapon))
		{
			return;
		}
		// shortcut: the starter list is Content (DA_Loadout_ClassDefaults), so the spec checks only the no-piece refusal; the list itself is a PIE check.
		TestFalse(TEXT("no piece: refused"), WoRPortalShop::TryBuyGear(*Run, PartyOf(Member), nullptr, Wallet).IsEmpty());
		TestEqual(TEXT("and nothing paid"), Wallet->GetBalance(PortalShopRules::PRICE_CURRENCY), RUN_START_TEST_RICH);
		Run->EditPortalBuys(KeyOf(Member)).Gear.Add(Weapon);
		Pool->BeginRunLayer();
		Run->GivePortalGear(*Pool);
		const FWeaponInventoryEntry *Given = Pool->GetOwnedWeapons().FindByPredicate([Weapon](const FWeaponInventoryEntry &Entry) { return Entry.Weapon == Weapon; });
		if (!TestNotNull(TEXT("in the pool"), Given))
		{
			return;
		}
		TestTrue(TEXT("run-only"), Pool->IsRunOnly(Given->PersistentID));
		TestEqual(TEXT("owned by its buyer"), Pool->GetGearOwner(Given->PersistentID), KeyOf(Member));
		TestTrue(TEXT("given once"), Run->GetPortalBuys(KeyOf(Member))->Gear.IsEmpty());
	});

	It("takes bought gear away at the run's end even when worn, and keeps a worn find as hub gear (S-19, D-221)", [this]()
	{
		UPoolSubsystem *Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		UWeaponData *Bought = NewObject<UWeaponData>(GetTransientPackage());
		UWeaponData *Found = NewObject<UWeaponData>(GetTransientPackage());
		if (!TestTrue(TEXT("setup"), Run && Pool && Bought && Found))
		{
			return;
		}
		Run->EditPortalBuys(KeyOf(Member)).Gear.Add(Bought);
		Pool->BeginRunLayer();
		Run->GivePortalGear(*Pool);
		FWeaponInventoryEntry Find = FWeaponInventoryEntry::CreateFromWeapon(Found);
		Find.PersistentID = FGuid::NewGuid();
		Pool->UpdateWeapon(Find);
		Pool->MarkRunOnly(Find.PersistentID);
		const FWeaponInventoryEntry *Given = Pool->GetOwnedWeapons().FindByPredicate([Bought](const FWeaponInventoryEntry &Entry) { return Entry.Weapon == Bought; });
		if (!TestNotNull(TEXT("the bought piece is in the pool"), Given))
		{
			Pool->EndRunLayer();
			return;
		}
		const FGuid BoughtID = Given->PersistentID;
		TestTrue(TEXT("marked bought"), Pool->GetRunMarks().FindRef(BoughtID).bBought);
		TestFalse(TEXT("a find is not"), Pool->GetRunMarks().FindRef(Find.PersistentID).bBought);

		// An extract with both worn (CloseRun passes what is worn).
		const FPoolRunEndResult Result = Pool->EndRunLayer(/*bKeepUpgrades=*/true, /*bKeepRunSockets=*/true, {BoughtID, Find.PersistentID});
		TestFalse(TEXT("the bought piece is gone"), Pool->GetOwnedWeapons().ContainsByPredicate([BoughtID](const FWeaponInventoryEntry &Entry) { return Entry.PersistentID == BoughtID; }));
		TestTrue(TEXT("the worn find stays as hub gear"), Pool->IsHubGear(Find.PersistentID));
		TestEqual(TEXT("one dropped"), Result.Dropped, 1);
		TestEqual(TEXT("one kept"), Result.KeptAsHubGear, 1);
	});

	It("keeps the buys through a save", [this]()
	{
		if (!TestNotNull(TEXT("run"), Run))
		{
			return;
		}
		FPortalBuys &Buys = Run->EditPortalBuys(KeyOf(Member));
		Buys.Body = 2;
		Buys.Spirit = 1;
		const TArray<FSavedPortalBuys> Saved = USaveSubsystem::CapturePortalBuys(*Run);
		USaveSubsystem::RestorePortalBuys({}, *Run);
		TestTrue(TEXT("a load replaces them"), Run->GetAllPortalBuys().IsEmpty());
		USaveSubsystem::RestorePortalBuys(Saved, *Run);
		const FPortalBuys *Restored = Run->GetPortalBuys(KeyOf(Member));
		if (TestNotNull(TEXT("restored"), Restored))
		{
			TestEqual(TEXT("Body"), Restored->Body, 2);
			TestEqual(TEXT("Spirit"), Restored->Spirit, 1);
			TestEqual(TEXT("its run start"), Run->GetRunStartLevel(KeyOf(Member), EWorldPillar::Body), RunStartRules::PILLAR_LEVEL + 2);
		}
	});
}

#endif
