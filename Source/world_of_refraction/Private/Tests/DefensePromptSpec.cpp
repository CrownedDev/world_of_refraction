
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "UObject/StrongObjectPtr.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Engine/Texture2D.h"
#include "UI/Combat/DefensePromptWidget.h"
#include "UI/WoRIconTable.h"

// FTestWorldWrapper::TickTestWorld's default step.
constexpr float DEFENSE_PROMPT_TEST_FRAME_SECONDS = 0.01f;

BEGIN_DEFINE_SPEC(FDefensePromptSpec, "WoR.UI.DefensePrompt", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UWoRIconTable *Table = nullptr;
	UTexture2D *Shield = nullptr;
	/** S-107 watch item: one full-suite run crashed (null access) in this spec and never again. Its objects were held only
	 *  by raw pointers across world ticks; held here so a garbage collection mid-test can't take them. */
	TArray<TStrongObjectPtr<UObject>> Held;

	UDefensePromptWidget *MakePrompt()
	{
		UDefensePromptWidget *Prompt = CreateWidget<UDefensePromptWidget>(TestWorld->GetWorld(), UDefensePromptWidget::StaticClass());
		if (Prompt)
		{
			Held.Emplace(Prompt);
			Prompt->TakeWidget();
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
		Held.Emplace(Table);
		Held.Emplace(Shield);
	});
	AfterEach([this]()
	{
		WoRIcons::SetActiveForTests(nullptr);
		Table = nullptr;
		Shield = nullptr;
		Held.Reset();
		TestWorld.Reset();
	});

	It("a new icon table points the defend prompt at the shield effect's texture", [this]()
	{
		TestTrue(FString::Printf(TEXT("T_Icon_Effect_Shield (%s)"), *Table->DefendPrompt.ToString()), Table->DefendPrompt.ToString().Contains(TEXT("T_Icon_Effect_Shield")));
		TestNotNull(TEXT("... and that texture loads (B-486's import)"), Table->GetDefendPrompt());
	});

	It("shows the shield only from each impact's cue to the impact (S-17); Guard! / Dodge! on a success and Missed on a failure", [this]()
	{
		Table->DefendPrompt = Shield;
		WoRIcons::SetActiveForTests(Table);
		UDefensePromptWidget *Prompt = MakePrompt();
		if (!TestNotNull(TEXT("the prompt"), Prompt)) return;

		Prompt->ShowPrompt(nullptr, 1.0f, 1.0f);
		TestFalse(TEXT("the window alone shows no shield"), Prompt->IsShowingIcon());
		TestTrue(TEXT("... and no text"), Prompt->GetShownText().IsEmpty());

		const float Lead = DefenseCueRules::DEFENSE_ICON_LEAD_SECONDS;
		Prompt->ShowCue(nullptr, Lead);
		TestTrue(TEXT("an impact's cue shows the shield"), Prompt->IsShowingIcon());
		TestTrue(FString::Printf(TEXT("... and no text, no key hint (%s)"), *Prompt->GetShownText().ToString()), Prompt->GetShownText().IsEmpty());
		const UBorder *Plate = Prompt->WidgetTree ? Cast<UBorder>(Prompt->WidgetTree->FindWidget(TEXT("IconPlate"))) : nullptr;
		TestTrue(TEXT("... on no black square (S-17)"), Plate && Plate->GetBrushColor().A == 0.0f);
		const int32 LeadFrames = FMath::CeilToInt(Lead / DEFENSE_PROMPT_TEST_FRAME_SECONDS);
		TestWorld->Tick(LeadFrames / 2);
		TestTrue(TEXT("still up before the impact"), Prompt->GetVisibility() != ESlateVisibility::Collapsed);
		TestWorld->Tick(LeadFrames);
		TestTrue(TEXT("gone at the impact"), Prompt->GetVisibility() == ESlateVisibility::Collapsed);
		Prompt->ShowCue(nullptr, Lead);
		TestTrue(TEXT("the next impact flashes it again"), Prompt->IsShowingIcon() && Prompt->GetVisibility() != ESlateVisibility::Collapsed);
		Prompt->ShowCue(nullptr, 0.0f);
		TestTrue(TEXT("a cue at the impact itself changes nothing"), Prompt->IsShowingIcon());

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

	It("S-118b: a party defender's window close shows no word: the old Late / Missed / Guard! label is retired (each hit shows its own)", [this]()
	{
		AActor *Hero = TestWorld->SpawnCombatant(NewObject<UCharacterData>(GetTransientPackage()), /*bAIControlled=*/true);  // a pawn
		UCharacterDataComponent *HeroData = Hero ? Hero->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		UDefensePromptWidget *Prompt = MakePrompt();
		if (!TestNotNull(TEXT("a pawn hero"), HeroData) || !TestNotNull(TEXT("the prompt"), Prompt))
		{
			return;
		}
		HeroData->bPlayerDriven = true;
		FDefenseResult LatePress = Outcome(false, EDefenseType::None);
		LatePress.bWasInWindow = true;
		for (const FDefenseResult &Close : {LatePress, Outcome(false, EDefenseType::None), Outcome(true, EDefenseType::Block)})
		{
			Prompt->ShowCue(Hero, 1.0f);
			const FString BeforeClose = Prompt->GetShownText().ToString();
			Prompt->HandleDefenseWindowClosed(Hero, Close);
			TestTrue(TEXT("hidden at the close"), Prompt->GetVisibility() == ESlateVisibility::Collapsed);
			TestEqual(TEXT("no close word: the text is the cue's, untouched"), Prompt->GetShownText().ToString(), BeforeClose);
			Prompt->HidePrompt(Close);  // the retired path still sets a word: proof the check above can fail
			TestNotEqual(TEXT("HidePrompt would have set one"), Prompt->GetShownText().ToString(), BeforeClose);
		}
	});

	It("S-93: the close's word for a press whose hit landed reads Late; no press reads Missed", [this]()
	{
		FDefenseResult LateShown = Outcome(false, EDefenseType::None);
		LateShown.bWasInWindow = true;

		UDefensePromptWidget *Prompt = MakePrompt();
		if (!TestNotNull(TEXT("the prompt"), Prompt)) return;
		Prompt->HidePrompt(LateShown);
		TestEqual(TEXT("a press that came too late reads Late"), Prompt->GetShownText().ToString(), FString(TEXT("Late")));
		Prompt->HidePrompt(Outcome(false, EDefenseType::None));
		TestEqual(TEXT("no press still reads Missed"), Prompt->GetShownText().ToString(), FString(TEXT("Missed")));
	});

	It("with no icon set the cue says DEFEND!, with no key hint", [this]()
	{
		Table->DefendPrompt.Reset();
		WoRIcons::SetActiveForTests(Table);
		UDefensePromptWidget *Prompt = MakePrompt();
		if (!TestNotNull(TEXT("the prompt"), Prompt)) return;
		Prompt->ShowCue(nullptr, DefenseCueRules::DEFENSE_ICON_LEAD_SECONDS);
		TestFalse(TEXT("no shield"), Prompt->IsShowingIcon());
		TestEqual(TEXT("the word alone"), Prompt->GetShownText().ToString(), FString(TEXT("DEFEND!")));
	});

	It("times each cue so a press made on seeing it lands at the impact (S-17)", [this]()
	{
		const float Lead = DefenseCueRules::DEFENSE_ICON_LEAD_SECONDS;
		TestEqual(TEXT("an impact 1 s away cues at 1 s minus the lead"), DefenseCueRules::GetCueDelay(1.0f), 1.0f - Lead, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("... and shows for the lead"), DefenseCueRules::GetCueSeconds(1.0f), Lead, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("a nearer impact cues now"), DefenseCueRules::GetCueDelay(Lead * 0.5f), 0.0f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("... until it lands"), DefenseCueRules::GetCueSeconds(Lead * 0.5f), Lead * 0.5f, KINDA_SMALL_NUMBER);
	});
}

#endif
