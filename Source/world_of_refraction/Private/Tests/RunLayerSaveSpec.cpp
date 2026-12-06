// Q-314, D-097

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Memory/MemoryData.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Save/WoRSaveGame.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr int32 RUN_SAVE_SEED = 4321;
	constexpr int32 RUN_SAVE_VARIATION = 0;
	constexpr int32 RUN_SAVE_HOME_DURABILITY = 10;
	constexpr int32 RUN_SAVE_WORN_DURABILITY = 3;
	constexpr EItemTier RUN_SAVE_FOUND_TIER = EItemTier::C_Tier;
	constexpr EItemTier RUN_SAVE_REMEMBERED_TIER = EItemTier::B_Tier;
	constexpr int32 RUN_SAVE_FOUND_ITEMS = 2;
	const FCrystalId RUN_SAVE_GEM(ECrystalType::Garnet, EItemTier::F_Tier);

	FWeaponInventoryEntry RunSaveEntry(UWeaponData *Weapon, int32 GemDurability)
	{
		FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(Weapon);
		Entry.PersistentID = FGuid::NewGuid();
		if (GemDurability > 0)
		{
			Entry.AttachedItem.Kind = EAttachedItemKind::Crystal;
			Entry.AttachedItem.Crystal = FCrystalAttachment(RUN_SAVE_GEM, GemDurability);
		}
		return Entry;
	}

	UWoRSaveGame *RunSaveRoundTrip(UWoRSaveGame *Save)
	{
		TArray<uint8> Bytes;
		if (!UGameplayStatics::SaveGameToMemory(Save, Bytes))
		{
			return nullptr;
		}
		UWoRSaveGame *Loaded = Cast<UWoRSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (Loaded)
		{
			Loaded->InitializeSaveGame(nullptr, USaveSubsystem::SLOT_NAME, true);
		}
		return Loaded;
	}
}

BEGIN_DEFINE_SPEC(FRunLayerSaveSpec, "WoR.Save.RunLayer",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FRunLayerSaveSpec)

void FRunLayerSaveSpec::Define()
{
	It("resumes a saved run with its found gear still run-only, its home gear's home state and the upgrade memory", [this]()
	{
		FWoRTestWorld Before;
		FWoRTestWorld After;
		if (!TestTrue(TEXT("Worlds"), Before.Create() && After.Create())) return;
		UPoolSubsystem *Pool = Before.GetSubsystem<UPoolSubsystem>();
		UPoolSubsystem *PoolAfter = After.GetSubsystem<UPoolSubsystem>();
		UTrialRunSubsystem *Running = Before.GetSubsystem<UTrialRunSubsystem>();
		UTrialRunSubsystem *Resumed = After.GetSubsystem<UTrialRunSubsystem>();
		if (!TestTrue(TEXT("Subsystems"), Pool && PoolAfter && Running && Resumed)) return;

		UWeaponData *Sword = NewObject<UWeaponData>(GetTransientPackage());
		UWeaponData *Dagger = NewObject<UWeaponData>(GetTransientPackage());
		UWeaponData *Axe = NewObject<UWeaponData>(GetTransientPackage());
		UTrialData *Trial = NewObject<UTrialData>(GetTransientPackage());

		TMap<FName, EItemTier> Memory;
		Memory.Add(UPoolSubsystem::GetDefinitionKey(Axe), RUN_SAVE_REMEMBERED_TIER);
		Pool->RestoreUpgradeMemory(Memory);
		FWeaponInventoryEntry Home = RunSaveEntry(Sword, RUN_SAVE_HOME_DURABILITY);
		Pool->UpdateWeapon(Home);
		Running->RestoreRun(Trial, RUN_SAVE_SEED, RUN_SAVE_VARIATION, ETrialDifficulty::Medium, {}, {}, {});
		if (!TestTrue(TEXT("The run layer is open"), Pool->IsRunLayerActive())) return;
		TestTrue(TEXT("The home sword goes on the run"), Pool->TakeOnRun(Home.PersistentID));
		Home.AttachedItem.Crystal.CurrentDurability = RUN_SAVE_WORN_DURABILITY;
		Pool->UpdateWeapon(Home);
		FWeaponInventoryEntry Found = RunSaveEntry(Dagger, 0);
		Found.Tier = RUN_SAVE_FOUND_TIER;
		Pool->UpdateWeapon(Found);
		TestTrue(TEXT("The dagger is a run find"), Pool->MarkRunOnly(Found.PersistentID));
		const FCrystalId FoundItem(ECrystalType::Emerald, EItemTier::D_Tier);
		Pool->AddCrystalToPool(FoundItem, RUN_SAVE_FOUND_ITEMS);

		UWoRSaveGame *Save = NewObject<UWoRSaveGame>();
		Save->HandlePreSave();
		Save->Data.Pool = USaveSubsystem::CapturePool(*Pool);
		Save->Data.Run = USaveSubsystem::CaptureRun(*Running, 0);
		TestTrue(TEXT("The layer is saved with the run"), Save->Data.Run.bHasRunLayer && Save->Data.Run.RunMarks.Num() == 2);
		UWoRSaveGame *Loaded = RunSaveRoundTrip(Save);
		if (!TestNotNull(TEXT("Loaded"), Loaded)) return;

		USaveSubsystem::RestorePool(Loaded->Data.Pool, *PoolAfter);
		TestTrue(TEXT("Run restored"), USaveSubsystem::RestoreRun(Loaded->Data.Run, *Resumed));
		TestTrue(TEXT("The layer is open again"), PoolAfter->IsRunLayerActive());
		TestTrue(TEXT("The dagger is still a run find"), PoolAfter->IsRunOnly(Found.PersistentID));
		TestTrue(TEXT("The sword is still on the run"), PoolAfter->IsOnRun(Home.PersistentID));
		EItemTier Remembered = EItemTier::F_Tier;
		TestTrue(TEXT("The memory survived"), PoolAfter->FindRememberedTier(Axe, Remembered) && Remembered == RUN_SAVE_REMEMBERED_TIER);
		TestTrue(TEXT("The run's start counts are saved (B-439b)"), Loaded->Data.Run.bHasRunStartItems);
		TestEqual(TEXT("The item found before the save is in the store"), PoolAfter->GetStoredCount(FoundItem), RUN_SAVE_FOUND_ITEMS);
		TestEqual(TEXT("A quit after the resume still takes it"), PoolAfter->TakeRunFoundItems(), RUN_SAVE_FOUND_ITEMS);
		TestEqual(TEXT("It is gone"), PoolAfter->GetStoredCount(FoundItem), 0);

		PoolAfter->EndRunLayer();
		TestNull(TEXT("The dagger is gone at run end"), PoolAfter->FindWeaponInPool(Found.PersistentID));
		const FWeaponInventoryEntry *Back = PoolAfter->FindWeaponInPool(Home.PersistentID);
		TestTrue(TEXT("The sword is home with its gem as it left"),
				 Back && Back->AttachedItem.GetCurrentDurability() == RUN_SAVE_HOME_DURABILITY);
		TestTrue(TEXT("The dagger's tier is remembered"), PoolAfter->FindRememberedTier(Dagger, Remembered) && Remembered == RUN_SAVE_FOUND_TIER);
	});

	It("D-297.2: a saved run's home hold comes back on load, and the run's end puts it back in the pouch", [this]()
	{
		FWoRTestWorld World;
		if (!TestTrue(TEXT("World"), World.Create())) return;
		UPoolSubsystem *Pool = World.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const FName Owner = TEXT("HoldTester");
		const FCrystalId Gem(ECrystalType::Garnet, EItemTier::F_Tier);
		const int32 Held = 4;
		Pool->CarryOrStore(Owner, Gem, Held);
		Pool->BeginRunLayer();
		Pool->HoldHomeItems(Owner, {});
		if (!TestEqual(TEXT("all held at home"), Pool->GetStoredCount(Gem), Held)) return;

		FSavedRun Saved;
		FSavedHomeHold &SavedHold = Saved.RunHomeHold.AddDefaulted_GetRef();
		SavedHold.PouchKey = Owner;
		FSavedCrystalStack &Stack = SavedHold.Stacks.AddDefaulted_GetRef();
		Stack.Type = static_cast<uint8>(Gem.Type);
		Stack.Tier = Gem.Tier;
		Stack.Count = Held;
		Pool->DiscardRunLayer();
		TestTrue(TEXT("a discard forgets the hold, the items stay in storage"), Pool->GetRunHomeHold().IsEmpty() && Pool->GetStoredCount(Gem) == Held);
		USaveSubsystem::RestoreSavedRunLayer(Saved, *Pool);
		TestEqual(TEXT("the load brings the hold back"), Pool->GetRunHomeHold().FindRef(Owner).FindRef(Gem), Held);
		Pool->EndRunLayer();
		TestEqual(TEXT("the end puts it back in the pouch"), Pool->GetCarriedCount(Owner, Gem), Held);
		TestEqual(TEXT("storage empty"), Pool->GetStoredCount(Gem), 0);
	});

	It("S-71 (D-297.1): a pick the pouch can't fill comes from home storage, never from another member's hold", [this]()
	{
		FWoRTestWorld World;
		if (!TestTrue(TEXT("World"), World.Create())) return;
		UPoolSubsystem *Pool = World.GetSubsystem<UPoolSubsystem>();
		const UVoidMarketSubsystem *Market = World.GetSubsystem<UVoidMarketSubsystem>();
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const FName Picker = TEXT("StoragePicker");
		const FName Other = TEXT("StorageOther");
		const FCrystalId Gem(ECrystalType::Garnet, EItemTier::F_Tier);
		const int32 Cap = StartKitRules::GetStartItemCap(Gem.Tier) + (Market ? Market->GetExtraItemSupply() : 0);
		const int32 OtherHeld = 2;
		Pool->CarryOrStore(Picker, Gem, Cap + 1);
		if (!TestTrue(TEXT("the picker carries 1, the rest in storage"), Pool->MoveToStorage(Picker, Gem, Cap))) return;
		Pool->CarryOrStore(Other, Gem, OtherHeld);
		Pool->BeginRunLayer();
		Pool->HoldHomeItems(Other, {});
		TestEqual(TEXT("the other member's garnets wait at home"), Pool->GetStoredCount(Gem), Cap + OtherHeld);
		Pool->HoldHomeItems(Picker, {Gem});
		TestEqual(TEXT("the picker brings its cap: 1 from the pouch, the rest from storage"), Pool->GetCarriedCount(Picker, Gem), Cap);
		TestEqual(TEXT("storage keeps the other's hold and the picker's leftover"), Pool->GetStoredCount(Gem), OtherHeld + 1);
		Pool->EndRunLayer();
		TestEqual(TEXT("the other's hold goes back to it"), Pool->GetCarriedCount(Other, Gem), OtherHeld);
	});

	It("S-73: brings at most the F cap of 3 from storage, the unused go back to storage at the run end, held items aren't listed as storage, and a save keeps it", [this]()
	{
		FWoRTestWorld World;
		if (!TestTrue(TEXT("World"), World.Create())) return;
		UPoolSubsystem *Pool = World.GetSubsystem<UPoolSubsystem>();
		const UVoidMarketSubsystem *Market = World.GetSubsystem<UVoidMarketSubsystem>();
		UTrialRunSubsystem *TrialRun = World.GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("Pool"), Pool) || !TestNotNull(TEXT("Trial run"), TrialRun)) return;
		const FName Picker = TEXT("StorageCapPicker");
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId Emerald(ECrystalType::Emerald, EItemTier::F_Tier);
		TestEqual(TEXT("the F cap is 3"), StartKitRules::GetStartItemCap(EItemTier::F_Tier), 3);
		const int32 Cap = StartKitRules::GetStartItemCap(Garnet.Tier) + (Market ? Market->GetExtraItemSupply() : 0);
		const int32 StoredGarnets = Cap + 2;
		const int32 StoredEmeralds = 15;
		const int32 PouchEmeralds = 5;
		Pool->CarryOrStore(Picker, Garnet, StoredGarnets);
		Pool->CarryOrStore(Picker, Emerald, StoredEmeralds);
		if (!TestTrue(TEXT("garnets and emeralds in storage"), Pool->MoveToStorage(Picker, Garnet, StoredGarnets) && Pool->MoveToStorage(Picker, Emerald, StoredEmeralds))) return;
		Pool->CarryOrStore(Picker, Emerald, PouchEmeralds);
		// a running trial, so CaptureRun saves the layer (as the first spec here)
		TrialRun->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_SAVE_SEED, RUN_SAVE_VARIATION, ETrialDifficulty::Medium, {}, {}, {});
		if (!TestTrue(TEXT("the run layer is open"), Pool->IsRunLayerActive())) return;
		Pool->HoldHomeItems(Picker, {Garnet});
		TestEqual(TEXT("brings the cap from storage, no more"), Pool->GetCarriedCount(Picker, Garnet), Cap);
		TestEqual(TEXT("the rest stays in storage"), Pool->GetStoredCount(Garnet), StoredGarnets - Cap);
		TestEqual(TEXT("the pouch's emeralds wait in storage"), Pool->GetStoredCount(Emerald), StoredEmeralds + PouchEmeralds);
		TestEqual(TEXT("but the storage list shows only storage's own"), Pool->GetFreeStoredCrystals().FindRef(Emerald), StoredEmeralds);

		const FSavedRun Saved = USaveSubsystem::CaptureRun(*TrialRun, 0);
		const FSavedHomeHold *SavedHold = Saved.RunHomeHold.FindByPredicate([&Picker](const FSavedHomeHold &Hold) { return Hold.PouchKey == Picker; });
		TestTrue(TEXT("the save keeps what came from storage"), SavedHold && SavedHold->FromStorage.Num() == 1 && SavedHold->FromStorage[0].Count == Cap);
		Pool->DiscardRunLayer();
		TestTrue(TEXT("a discard forgets it"), Pool->GetRunStoragePull().IsEmpty());
		USaveSubsystem::RestoreSavedRunLayer(Saved, *Pool);
		TestEqual(TEXT("the load brings it back"), Pool->GetRunStoragePull().FindRef(Picker).FindRef(Garnet), Cap);

		TestEqual(TEXT("one garnet used in the run"), Pool->TakeCarried(Picker, Garnet, 1), 1);
		Pool->EndRunLayer();
		TestEqual(TEXT("the unused garnets go back to storage"), Pool->GetStoredCount(Garnet), StoredGarnets - 1);
		TestEqual(TEXT("not into the pouch"), Pool->GetCarriedCount(Picker, Garnet), 0);
		TestEqual(TEXT("the held emeralds go back to the pouch"), Pool->GetCarriedCount(Picker, Emerald), PouchEmeralds);
		TestEqual(TEXT("storage keeps its own emeralds"), Pool->GetStoredCount(Emerald), StoredEmeralds);
	});

	It("S-77: a pouch's potions held at home for the run aren't listed as storage's either", [this]()
	{
		FWoRTestWorld World;
		if (!TestTrue(TEXT("World"), World.Create())) return;
		UPoolSubsystem *Pool = World.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const FName Picker = TEXT("StonePicker");
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId Potion(ECrystalType::HealthPotion, EItemTier::F_Tier);
		const int32 StoredPotions = 21;
		const int32 PouchPotions = 1;
		Pool->CarryOrStore(Picker, Potion, StoredPotions);
		if (!TestTrue(TEXT("potions in storage"), Pool->MoveToStorage(Picker, Potion, StoredPotions))) return;
		Pool->CarryOrStore(Picker, Potion, PouchPotions);
		Pool->BeginRunLayer();
		Pool->HoldHomeItems(Picker, {Garnet});
		TestEqual(TEXT("the pouch's potion waits in storage"), Pool->GetStoredCount(Potion), StoredPotions + PouchPotions);
		TestEqual(TEXT("but the storage list shows only storage's own"), Pool->GetFreeStoredStones().FindRef(Potion), StoredPotions);
		Pool->DiscardRunLayer();
	});

	It("saves no run layer when none is open", [this]()
	{
		FWoRTestWorld World;
		if (!TestTrue(TEXT("World"), World.Create())) return;
		UTrialRunSubsystem *TrialRun = World.GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("Trial run"), TrialRun)) return;
		const FSavedRun Saved = USaveSubsystem::CaptureRun(*TrialRun, 0);
		TestFalse(TEXT("No layer"), Saved.bHasRunLayer);
		TestEqual(TEXT("No marks"), Saved.RunMarks.Num(), 0);
	});
}

#endif
