#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Blueprint/UserWidget.h"
#include "UI/Menus/LoadoutV6ScreenWidget.h"
#include "WoRTestWorld.h"

BEGIN_DEFINE_SPEC(FLoadoutV6ScreenSpec, "WoR.UI.LoadoutV6Screen", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FLoadoutV6ScreenSpec)

void FLoadoutV6ScreenSpec::Define()
{
	It("S-58 step 2: v2 stays the menus' Equipment page until the switch is on", [this]()
	{
		TestFalse(TEXT("wor.UI.LoadoutV6 is off by default"), ULoadoutV6ScreenWidget::IsOn());
	});

	It("S-58 step 2: with no party it shows nothing to land on, Set active says why, and Back closes it", [this]()
	{
		FWoRTestWorld TestWorld;
		if (!TestTrue(TEXT("world"), TestWorld.Create()))
		{
			return;
		}
		ULoadoutV6ScreenWidget *Screen = CreateWidget<ULoadoutV6ScreenWidget>(TestWorld.GetWorld(), ULoadoutV6ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen))
		{
			return;
		}
		Screen->ActivateWidget();
		Screen->Load(NAME_None);
		TestFalse(TEXT("no pages"), Screen->GetPages().bFound);
		TestTrue(TEXT("no rows"), Screen->GetRows().IsEmpty());
		TestEqual(TEXT("no row lit"), Screen->GetRow(), static_cast<int32>(INDEX_NONE));
		Screen->MoveRow(1);
		Screen->MoveMember(1);
		TestEqual(TEXT("still none"), Screen->GetRow(), static_cast<int32>(INDEX_NONE));
		Screen->PressSelect();
		TestFalse(TEXT("S-58 step 3: no entry, no gear view"), Screen->IsInGear());
		Screen->MoveGearTab(1);
		Screen->MoveGearTile(1, 1);
		Screen->PressEquip();
		TestTrue(TEXT("the gear keys do nothing outside it"), !Screen->IsInGear() && Screen->GetGearTiles().IsEmpty() && Screen->GetGearTabs().IsEmpty());
		// S-58 step 4: the innate skills view with no member is empty; its keys do nothing, Back leaves it
		Screen->OpenSkills(WoRLoadoutV6Skills::INNATE_ENTRY);
		TestTrue(TEXT("the skills view opens empty"), Screen->IsInSkills() && Screen->GetSkillsView().Tiles.IsEmpty() && !Screen->IsInGear());
		Screen->MoveSkillTab(1);
		Screen->MoveSkillTile(1, 1);
		Screen->PressPut();
		TestEqual(TEXT("nothing lit"), Screen->GetSkillTile(), 0);
		Screen->LeaveSkills();
		TestFalse(TEXT("Back leaves it"), Screen->IsInSkills());
		Screen->PressSetActive();
		TestFalse(TEXT("Set active says why"), Screen->GetMessage().IsEmpty());
		Screen->DeactivateWidget();
		TestFalse(TEXT("closed"), Screen->IsActivated());
	});
}

#endif
