// S-33 step 2: the Gate Starting equipment v5 overview widget

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Blueprint/UserWidget.h"
#include "UI/Trial/GateKitV5Widget.h"
#include "WoRTestWorld.h"

BEGIN_DEFINE_SPEC(FGateKitV5ScreenSpec, "WoR.UI.GateKitV5Screen", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FGateKitV5ScreenSpec)

void FGateKitV5ScreenSpec::Define()
{
	It("keeps the old row page as the Gate's page until the switch is on", [this]()
	{
		TestFalse(TEXT("wor.UI.GateKitV5 is off by default"), UGateKitV5Widget::IsOn());
	});

	It("with no party shows no rows, its keys do nothing, the saved line says not set, and Back closes it", [this]()
	{
		FWoRTestWorld TestWorld;
		if (!TestTrue(TEXT("world"), TestWorld.Create()))
		{
			return;
		}
		UGateKitV5Widget *Screen = CreateWidget<UGateKitV5Widget>(TestWorld.GetWorld(), UGateKitV5Widget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen))
		{
			return;
		}
		Screen->ActivateWidget();
		Screen->Load();
		TestTrue(TEXT("no rows"), Screen->GetRows().IsEmpty());
		TestEqual(TEXT("no row lit"), Screen->GetRow(), static_cast<int32>(INDEX_NONE));
		TestFalse(TEXT("not set"), Screen->IsSet());
		Screen->MoveRow(1);
		Screen->MoveMember(1);
		Screen->PressSelect();
		TestEqual(TEXT("still none lit"), Screen->GetRow(), static_cast<int32>(INDEX_NONE));
		TestEqual(TEXT("still the first member"), Screen->GetMemberIndex(), 0);
		// S-33 step 3: A on no entry opens no gear view, and the gear view's keys do nothing outside it
		TestFalse(TEXT("not in the gear view"), Screen->IsInGear());
		Screen->MoveGearTab(1);
		Screen->MoveGearTile(1, 1);
		Screen->PressPut();
		Screen->FlipSkills();
		TestFalse(TEXT("still not in the gear view"), Screen->IsInGear());
		TestFalse(TEXT("nor the skills view (S-33 step 4)"), Screen->IsInSkills());
		TestFalse(TEXT("nor the item picker (S-33 step 5)"), Screen->IsInItems());
		TestTrue(TEXT("no slot tabs"), Screen->GetGearTabs().IsEmpty());
		TestTrue(TEXT("no pieces"), Screen->GetGearTiles().IsEmpty());
		TestTrue(TEXT("no weapon picked"), Screen->GetPick().Weapon == nullptr);
		Screen->DeactivateWidget();
		TestFalse(TEXT("closed"), Screen->IsActivated());
	});
}

#endif
