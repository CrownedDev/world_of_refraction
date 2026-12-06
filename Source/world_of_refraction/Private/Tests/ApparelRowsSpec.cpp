// S-33i-b (S-33i PIE check 8): an apparel piece shows its own HP and Defence, not only its rolled bonus line

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/Entries/FApparelEntry.h"
#include "UI/Menus/InventoryScreenModel.h"
#include "UI/Menus/LoadoutScreenModel.h"

BEGIN_DEFINE_SPEC(FApparelRowsSpec, "WoR.UI.ApparelRows", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FApparelRowsSpec)

namespace
{
	constexpr int32 APPAREL_ROWS_HP = 3;
	constexpr int32 APPAREL_ROWS_DEFENCE = 2;

	bool HasDetail(const TArray<FLoadoutScreenDetail> &Details, const TCHAR *Label, const TCHAR *Value)
	{
		return Details.ContainsByPredicate([Label, Value](const FLoadoutScreenDetail &Detail)
										   { return Detail.Label.ToString() == Label && Detail.Value.ToString() == Value; });
	}
}

void FApparelRowsSpec::Define()
{
	It("lists the piece's Max HP and Defence on the Equipment row and the inventory tile", [this]()
	{
		UApparelData *Garb = NewObject<UApparelData>(GetTransientPackage());
		Garb->BaseStatBonus.BonusMaxHP = APPAREL_ROWS_HP;
		Garb->BaseStatBonus.BonusDefense = APPAREL_ROWS_DEFENCE;
		FApparelEntry Entry = FApparelEntry::CreateFromApparel(Garb);
		Entry.PersistentID = FGuid::NewGuid();

		const FLoadoutScreenRow Row = WoRLoadoutScreen::BuildApparelRow(Entry);
		TestTrue(TEXT("Equipment row: Max HP +3"), HasDetail(Row.Details, TEXT("Max HP"), TEXT("+3")));
		TestTrue(TEXT("Equipment row: Defence +2"), HasDetail(Row.Details, TEXT("Defence"), TEXT("+2")));

		const UInventoryComponent *Inventory = NewObject<UInventoryComponent>(GetTransientPackage());
		const FInventoryScreenTile Tile = WoRInventoryScreen::BuildApparelTile(Entry, *Inventory);
		TestTrue(TEXT("inventory tile: Max HP +3"), HasDetail(Tile.Details, TEXT("Max HP"), TEXT("+3")));
		TestTrue(TEXT("inventory tile: Defence +2"), HasDetail(Tile.Details, TEXT("Defence"), TEXT("+2")));
	});

	It("leaves a line out when the piece has none of it", [this]()
	{
		UApparelData *Plain = NewObject<UApparelData>(GetTransientPackage());
		const FLoadoutScreenRow Row = WoRLoadoutScreen::BuildApparelRow(FApparelEntry::CreateFromApparel(Plain));
		TestFalse(TEXT("no Max HP line"), Row.Details.ContainsByPredicate([](const FLoadoutScreenDetail &Detail) { return Detail.Label.ToString() == TEXT("Max HP"); }));
	});
}

#endif
