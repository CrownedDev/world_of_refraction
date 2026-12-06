// S-76 (D-297.1): home storage is shared, so the Gate's picker and the run start split it in party order

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Pool/PoolSubsystem.h"
#include "UI/Trial/GateKitModel.h"
#include "UI/Trial/GateKitV5Model.h"

BEGIN_DEFINE_SPEC(FSharedStartItemsSpec, "WoR.Pool.SharedStartItems", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSharedStartItemsSpec)

void FSharedStartItemsSpec::Define()
{
	It("two members asking for 5 from a stock of 3 get 3 between them, the picker counting as the run start brings", [this]()
	{
		FWoRTestWorld World;
		if (!TestTrue(TEXT("world"), World.Create())) return;
		UPoolSubsystem *Pool = World.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("pool"), Pool)) return;
		const FName First = TEXT("SharedFirst");
		const FName Second = TEXT("SharedSecond");
		const FCrystalId Item(ECrystalType::Garnet, EItemTier::F_Tier);
		const int32 Cap = StartKitRules::GetStartItemCap(Item.Tier);
		const int32 InFirstPouch = 1;
		const int32 Stock = 3;
		Pool->CarryOrStore(First, Item, InFirstPouch + Stock);
		if (!TestTrue(TEXT("3 in home storage, 1 in the first member's pouch"), Pool->MoveToStorage(First, Item, Stock))) return;
		if (!TestEqual(TEXT("they ask for 5 from storage"), (Cap - InFirstPouch) + Cap, 5)) return;

		TArray<TPair<FName, TArray<FCrystalId>>> PartyPicks;
		PartyPicks.Emplace(First, TArray<FCrystalId>{Item});
		PartyPicks.Emplace(Second, TArray<FCrystalId>{Item});
		const int32 FirstShown = WoRGateKitV5::GetItemCount(Item, WoRGateKit::GetOwnedItems(*Pool, PartyPicks, First, 0));
		const int32 SecondShown = WoRGateKitV5::GetItemCount(Item, WoRGateKit::GetOwnedItems(*Pool, PartyPicks, Second, 0));
		TestEqual(TEXT("the first in party order brings its cap"), FirstShown, Cap);
		TestEqual(TEXT("the second is shown what storage has left"), SecondShown, InFirstPouch + Stock - Cap);

		Pool->BeginRunLayer();
		Pool->HoldHomeItems(First, {Item});
		Pool->HoldHomeItems(Second, {Item});
		TestEqual(TEXT("the run starts the first on what its picker showed"), Pool->GetCarriedCount(First, Item), FirstShown);
		TestEqual(TEXT("and the second"), Pool->GetCarriedCount(Second, Item), SecondShown);
		TestEqual(TEXT("storage gave its 3 and no more"), Pool->GetStoredCount(Item), 0);
		TestEqual(TEXT("3 from storage between them"), FirstShown - InFirstPouch + SecondShown, Stock);
		Pool->DiscardRunLayer();
	});

	It("counts the Void Market's extra items in the cap, as the run start brings them, and a kind picked twice once", [this]()
	{
		FWoRTestWorld World;
		if (!TestTrue(TEXT("world"), World.Create())) return;
		UPoolSubsystem *Pool = World.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("pool"), Pool)) return;
		const FName First = TEXT("ExtraFirst");
		const FName Second = TEXT("ExtraSecond");
		const FCrystalId Item(ECrystalType::Garnet, EItemTier::F_Tier);
		const int32 Extra = 1;
		const int32 Max = StartKitRules::GetStartItemCap(Item.Tier) + Extra;
		const int32 Stock = Max + 1;
		Pool->CarryOrStore(First, Item, Stock);
		if (!TestTrue(TEXT("all in home storage"), Pool->MoveToStorage(First, Item, Stock))) return;

		TArray<TPair<FName, TArray<FCrystalId>>> PartyPicks;
		PartyPicks.Emplace(First, TArray<FCrystalId>{Item, Item});
		PartyPicks.Emplace(Second, TArray<FCrystalId>{Item});
		TestEqual(TEXT("the max is the cap plus the extra"), WoRGateKitV5::GetItemMax(Item, Extra), Max);
		TestEqual(TEXT("the first brings the cap plus the extra"),
				  WoRGateKitV5::GetItemCount(Item, WoRGateKit::GetOwnedItems(*Pool, PartyPicks, First, Extra), Extra), Max);
		TestEqual(TEXT("its second pick of the same kind takes nothing more: the second gets the rest"),
				  WoRGateKitV5::GetItemCount(Item, WoRGateKit::GetOwnedItems(*Pool, PartyPicks, Second, Extra), Extra), Stock - Max);
	});

	It("a member alone owns its pouch and all of home storage", [this]()
	{
		FWoRTestWorld World;
		if (!TestTrue(TEXT("world"), World.Create())) return;
		UPoolSubsystem *Pool = World.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("pool"), Pool)) return;
		const FName Alone = TEXT("SharedAlone");
		const FCrystalId Item(ECrystalType::Garnet, EItemTier::F_Tier);
		const int32 Carried = 1;
		const int32 Stored = 1;
		Pool->CarryOrStore(Alone, Item, Carried + Stored);
		if (!TestTrue(TEXT("1 stored"), Pool->MoveToStorage(Alone, Item, Stored))) return;
		TArray<TPair<FName, TArray<FCrystalId>>> PartyPicks;
		PartyPicks.Emplace(Alone, TArray<FCrystalId>{Item});
		TestEqual(TEXT("pouch and storage"), WoRGateKit::GetOwnedItems(*Pool, PartyPicks, Alone, 0).FindRef(Item), Carried + Stored);
	});
}

#endif
