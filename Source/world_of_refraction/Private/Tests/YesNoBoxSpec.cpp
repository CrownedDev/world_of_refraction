// YesNoBoxSpec.cpp
// B-660: the shared Yes / No box: No lit first, Left / Right move, Confirm answers once, Back is No, every key is the
// box's while it is open. The screens' own asks are in their specs.

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Blueprint/UserWidget.h"
#include "InputCoreTypes.h"
#include "UI/Menus/YesNoBox.h"

BEGIN_DEFINE_SPEC(FYesNoBoxSpec, "WoR.UI.YesNoBox", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FYesNoBoxSpec)

void FYesNoBoxSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
	});
	AfterEach([this]() { TestWorld.Reset(); });

	It("opens on No; a confirm there answers No once; Left / Right and Yes answer Yes; Back is No; closed, keys are the screen's", [this]()
	{
		UWoRYesNoBox *Box = CreateWidget<UWoRYesNoBox>(TestWorld->GetWorld(), UWoRYesNoBox::StaticClass());
		if (!TestNotNull(TEXT("the box"), Box))
		{
			return;
		}
		int32 Yes = 0;
		int32 No = 0;
		const auto Count = [&Yes, &No](bool bYes) { bYes ? ++Yes : ++No; };
		const FText Question = FText::FromString(TEXT("Sell the sword?"));

		TestFalse(TEXT("closed: a key is the screen's"), Box->HandleKey(EKeys::Enter));
		Box->Ask(Question, Count);
		TestTrue(TEXT("open, with the ask's text"), Box->IsOpen() && Box->GetQuestion().EqualTo(Question));
		TestFalse(TEXT("No is lit first"), Box->IsYesLit());
		TestTrue(TEXT("an unrelated key is swallowed while open"), Box->HandleKey(EKeys::X));
		TestTrue(TEXT("and does nothing"), Box->IsOpen() && Yes == 0 && No == 0);
		TestTrue(TEXT("Confirm on No"), Box->HandleKey(EKeys::Enter));
		TestTrue(TEXT("answers No, once, and closes"), No == 1 && Yes == 0 && !Box->IsOpen());
		TestFalse(TEXT("a second confirm is the screen's again"), Box->HandleKey(EKeys::Enter));
		TestEqual(TEXT("still one answer"), No + Yes, 1);

		Box->Ask(Question, Count);
		TestTrue(TEXT("Right lights Yes"), Box->HandleKey(EKeys::Right) && Box->IsYesLit());
		TestTrue(TEXT("Left lights No again"), Box->HandleKey(EKeys::Gamepad_DPad_Left) && !Box->IsYesLit());
		Box->HandleKey(EKeys::Gamepad_DPad_Right);
		TestTrue(TEXT("A on Yes"), Box->HandleKey(EKeys::Gamepad_FaceButton_Bottom));
		TestTrue(TEXT("answers Yes"), Yes == 1 && !Box->IsOpen());

		Box->Ask(Question, Count);
		Box->Move();
		TestTrue(TEXT("B is No, even on Yes"), Box->HandleKey(EKeys::Gamepad_FaceButton_Right) && No == 2 && Yes == 1);

		Box->Ask(Question, Count);
		Box->Close();
		TestTrue(TEXT("closed by the screen: no answer"), !Box->IsOpen() && No == 2 && Yes == 1);
		Box->Choose(true);
		TestEqual(TEXT("a click on a closed box does nothing"), Yes, 1);

		// An answer may ask again (the next row's question): the box is closed when the answer runs.
		Box->Ask(Question, [Box, &Yes](bool bYes)
		{
			Yes += bYes ? 1 : 0;
			Box->Ask(FText::FromString(TEXT("And the next?")), nullptr);
		});
		Box->Choose(true);
		TestTrue(TEXT("asked again from the answer"), Yes == 2 && Box->IsOpen() && !Box->IsYesLit());
		TestTrue(TEXT("wor.UI shows it"), Box->GetBoxString().Contains(TEXT("And the next?")));
	});
}
