// DefensePromptSpec.cpp
// B-661: the defend prompt. The window is the shield icon (the icon table's DefendPrompt, by default the shield
// effect's texture) with no text and no key hint; the outcome reads "Guard!" / "Dodge!", or "Missed" on a failure;
// with no icon set the window says "DEFEND!".

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Blueprint/UserWidget.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Engine/Texture2D.h"
#include "UI/Combat/DefensePromptWidget.h"
#include "UI/WoRIconTable.h"

BEGIN_DEFINE_SPEC(FDefensePromptSpec, "WoR.UI.DefensePrompt", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UWoRIconTable *Table = nullptr;
	UTexture2D *Shield = nullptr;

	UDefensePromptWidget *MakePrompt()
	{
		UDefensePromptWidget *Prompt = CreateWidget<UDefensePromptWidget>(TestWorld->GetWorld(), UDefensePromptWidget::StaticClass());
		if (Prompt)
		{
			Prompt->TakeWidget(); // the native tree: the plate, the shield, the text
		}
		return Prompt;
	}

	static FDefenseResult Outcome(bool bSuccess, EDefenseType Type)
	{
		FDefenseResult Result;
		Result.bSuccess = bSuccess;
		Result.DefenseType = Type;
		return Result;
	}
END_DEFINE_SPEC(FDefensePromptSpec)

void FDefensePromptSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Table = NewObject<UWoRIconTable>(GetTransientPackage());
		Shield = NewObject<UTexture2D>(GetTransientPackage());
	});
	AfterEach([this]()
	{
		WoRIcons::SetActiveForTests(nullptr);
		Table = nullptr;
		Shield = nullptr;
		TestWorld.Reset();
	});

	It("a new icon table points the defend prompt at the shield effect's texture", [this]()
	{
		TestTrue(FString::Printf(TEXT("T_Icon_Effect_Shield (%s)"), *Table->DefendPrompt.ToString()), Table->DefendPrompt.ToString().Contains(TEXT("T_Icon_Effect_Shield")));
		TestNotNull(TEXT("... and that texture loads (B-486's import)"), Table->GetDefendPrompt());
	});

	It("shows the shield and no text in the window; Guard! / Dodge! on a success and Missed on a failure", [this]()
	{
		Table->DefendPrompt = Shield;
		WoRIcons::SetActiveForTests(Table);
		UDefensePromptWidget *Prompt = MakePrompt();
		if (!TestNotNull(TEXT("the prompt"), Prompt)) return;

		Prompt->ShowCue(nullptr, 1.0f);
		TestFalse(TEXT("the cue is words, not the shield"), Prompt->IsShowingIcon());
		TestFalse(TEXT("... it says get ready"), Prompt->GetShownText().IsEmpty());

		Prompt->ShowPrompt(nullptr, 1.0f, 1.0f);
		TestTrue(TEXT("the window shows the shield"), Prompt->IsShowingIcon());
		TestTrue(FString::Printf(TEXT("... and no text, no key hint (%s)"), *Prompt->GetShownText().ToString()), Prompt->GetShownText().IsEmpty());

		Prompt->HidePrompt(Outcome(false, EDefenseType::None));
		TestFalse(TEXT("the outcome hides the shield"), Prompt->IsShowingIcon());
		TestEqual(TEXT("a failed defense reads Missed"), Prompt->GetShownText().ToString(), FString(TEXT("Missed")));

		Prompt->ShowPrompt(nullptr, 1.0f, 1.0f);
		Prompt->HidePrompt(Outcome(true, EDefenseType::Block));
		TestEqual(TEXT("a guard reads Guard!"), Prompt->GetShownText().ToString(), FString(TEXT("Guard!")));
		Prompt->ShowPrompt(nullptr, 1.0f, 1.0f);
		Prompt->HidePrompt(Outcome(true, EDefenseType::Dodge));
		TestEqual(TEXT("a dodge reads Dodge!"), Prompt->GetShownText().ToString(), FString(TEXT("Dodge!")));
	});

	It("with no icon set the window says DEFEND!, with no key hint", [this]()
	{
		Table->DefendPrompt.Reset();
		WoRIcons::SetActiveForTests(Table);
		UDefensePromptWidget *Prompt = MakePrompt();
		if (!TestNotNull(TEXT("the prompt"), Prompt)) return;
		Prompt->ShowPrompt(nullptr, 1.0f, 1.0f);
		TestFalse(TEXT("no shield"), Prompt->IsShowingIcon());
		TestEqual(TEXT("the word alone"), Prompt->GetShownText().ToString(), FString(TEXT("DEFEND!")));
	});
}

#endif
