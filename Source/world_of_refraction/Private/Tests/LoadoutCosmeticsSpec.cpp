// LoadoutCosmeticsSpec.cpp
// B-626c (Q-626c): the loadout screen's Cosmetics tab. One row per look key in the doc's order, each showing the look the
// character wears (Default until one is picked); a look is owned by the party once and covers weapon, body and hand;
// the pick is per character; a look not owned, or of another element, is refused.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Blueprint/UserWidget.h"
#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Infusion/InfusionLookData.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "UI/Menus/LoadoutCosmeticsModel.h"
#include "UI/Menus/LoadoutV2ScreenWidget.h"

namespace
{
	constexpr int32 COSMETICS_PARTY_SIZE = 2;
	constexpr int32 COSMETICS_LOOK_KEY_COUNT = 10;
	constexpr int32 COSMETICS_ICE_ROW = 4;
	const FName COSMETICS_FIRE(TEXT("Fire"));
}

BEGIN_DEFINE_SPEC(FLoadoutCosmeticsSpec, "WoR.UI.LoadoutCosmetics", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	TArray<UCharacterData *> Members;
	UInfusionLookData *FireLook = nullptr;
	UInfusionLookData *WaterLook = nullptr;

	FName KeyOf(int32 Index) const { return UPoolSubsystem::GetCharacterKey(Members[Index]); }
	bool IsReady() const { return Pool && Members.Num() == COSMETICS_PARTY_SIZE && FireLook && WaterLook; }

	UInfusionLookData *MakeLook(ESpellElement Element, const TCHAR *Name)
	{
		UInfusionLookData *Look = NewObject<UInfusionLookData>(GetTransientPackage(), Name);
		Look->Element = Element;
		Look->DisplayName = FText::FromString(Name);
		return Look;
	}
END_DEFINE_SPEC(FLoadoutCosmeticsSpec)

void FLoadoutCosmeticsSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party) || !TestNotNull(TEXT("Pool"), Pool)) return;
		Party->Members.Empty();
		for (int32 Index = 0; Index < COSMETICS_PARTY_SIZE; ++Index)
		{
			UCharacterData *Data = FWoRTestWorld::NewCharacterData();
			Data->Name = FString::Printf(TEXT("Cosmetics member %d"), Index);
			FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
			Member.PawnClass = ACombatCharacter::StaticClass();
			Member.CharacterData = Data;
			Members.Add(Data);
		}
		FireLook = MakeLook(ESpellElement::Fire, TEXT("DA_SpecFireLook"));
		WaterLook = MakeLook(ESpellElement::Water, TEXT("DA_SpecWaterLook"));
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		FireLook = nullptr;
		WaterLook = nullptr;
		Members.Empty();
		TestWorld.Reset();
	});

	It("lists every look key in order, each on Default, and owns a look once for the whole party", [this]()
	{
		if (!IsReady()) return;
		const TArray<FLoadoutCosmeticRow> Rows = WoRLoadoutCosmetics::BuildRows(*Pool, KeyOf(0));
		if (!TestEqual(TEXT("ten rows"), Rows.Num(), COSMETICS_LOOK_KEY_COUNT)) return;
		TestEqual(TEXT("Fire first"), Rows[0].LookKey, COSMETICS_FIRE);
		TestEqual(TEXT("Ice its own row, after Lightning"), Rows[COSMETICS_ICE_ROW].LookKey, FName(TEXT("Ice")));
		TestTrue(TEXT("every row on Default"), Rows.FindByPredicate([](const FLoadoutCosmeticRow &Row) { return !Row.Shown.EqualTo(WoRLoadoutCosmetics::GetLookName(nullptr)); }) == nullptr);

		TestTrue(TEXT("given"), Pool->GiveInfusionLook(FireLook));
		TestFalse(TEXT("given twice: already owned"), Pool->GiveInfusionLook(FireLook));
		TestEqual(TEXT("member 0 sees one Fire look"), WoRLoadoutCosmetics::BuildRows(*Pool, KeyOf(0))[0].OwnedCount, 1);
		TestEqual(TEXT("member 1 sees it too (party-wide)"), WoRLoadoutCosmetics::BuildRows(*Pool, KeyOf(1))[0].OwnedCount, 1);
	});

	It("picks per character from Default and the owned looks of that element, and refuses the rest", [this]()
	{
		if (!IsReady()) return;
		TArray<FLoadoutCosmeticChoice> Choices = WoRLoadoutCosmetics::BuildChoices(*Pool, KeyOf(0), COSMETICS_FIRE);
		TestTrue(TEXT("nothing owned: Default alone, worn"), Choices.Num() == 1 && Choices[0].Look.IsNull() && Choices[0].bPicked);
		TestFalse(TEXT("a look not owned is refused"), Pool->PickInfusionLook(KeyOf(0), COSMETICS_FIRE, FireLook));

		Pool->GiveInfusionLook(FireLook);
		Pool->GiveInfusionLook(WaterLook);
		Choices = WoRLoadoutCosmetics::BuildChoices(*Pool, KeyOf(0), COSMETICS_FIRE);
		if (!TestEqual(TEXT("Default and the Fire look (not Water's)"), Choices.Num(), 2)) return;
		TestTrue(TEXT("picked"), WoRLoadoutCosmetics::PickChoice(*Pool, KeyOf(0), COSMETICS_FIRE, Choices[1]));
		TestTrue(TEXT("member 0 wears it for Fire"), Pool->GetPickedInfusionLook(KeyOf(0), COSMETICS_FIRE) == FireLook);
		TestTrue(TEXT("the row shows it"), WoRLoadoutCosmetics::BuildRows(*Pool, KeyOf(0))[0].Shown.EqualTo(FireLook->DisplayName));
		TestTrue(TEXT("member 1 still on Default"), Pool->GetPickedInfusionLook(KeyOf(1), COSMETICS_FIRE) == nullptr);
		TestFalse(TEXT("another element's look refused for Fire"), Pool->PickInfusionLook(KeyOf(0), COSMETICS_FIRE, WaterLook));

		TestTrue(TEXT("Default puts it back"), WoRLoadoutCosmetics::PickChoice(*Pool, KeyOf(0), COSMETICS_FIRE, Choices[0]));
		TestTrue(TEXT("back on the default look"), Pool->GetPickedInfusionLook(KeyOf(0), COSMETICS_FIRE) == nullptr);
	});

	It("on the screen: the Cosmetics chip opens the rows, A lists the looks, A wears one, B goes back", [this]()
	{
		if (!IsReady()) return;
		Pool->GiveInfusionLook(FireLook);
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(TestWorld->GetWorld(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ClickTabChip(LoadoutV2Chip_Cosmetics);
		TestTrue(TEXT("the Cosmetics page"), Screen->GetTab() == ELoadoutV2Tab::Cosmetics && Screen->GetPageIndex() == LoadoutV2Chip_Cosmetics);
		if (!TestEqual(TEXT("its rows"), Screen->GetCosmeticRows().Num(), COSMETICS_LOOK_KEY_COUNT)) return;

		Screen->PressA();
		TestTrue(TEXT("A on Fire: its looks"), Screen->GetMode() == ELoadoutV2Mode::CosmeticChoices && Screen->GetCosmeticChoices().Num() == 2);
		Screen->PressBack();
		TestTrue(TEXT("B: back on the rows, nothing worn"), Screen->GetMode() == ELoadoutV2Mode::List && Pool->GetPickedInfusionLook(KeyOf(0), COSMETICS_FIRE) == nullptr);

		Screen->PressA();
		Screen->MoveSelection(1);
		Screen->PressA();
		TestTrue(TEXT("A on the Fire look: worn, back on the rows"),
				 Screen->GetMode() == ELoadoutV2Mode::List && Pool->GetPickedInfusionLook(KeyOf(0), COSMETICS_FIRE) == FireLook);
		TestTrue(TEXT("the row shows it"), Screen->GetCosmeticRows()[0].Shown.EqualTo(FireLook->DisplayName));

		Screen->SwitchTab(1);
		TestTrue(TEXT("RB from Cosmetics: round to the Inventory page"), Screen->IsOnInventoryPage());
		Screen->SwitchTab(-1);
		TestTrue(TEXT("LB from Inventory: Cosmetics, the last page"), Screen->GetTab() == ELoadoutV2Tab::Cosmetics);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
