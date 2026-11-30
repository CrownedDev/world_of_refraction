// D-288

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Trial/GateKitModel.h"

namespace
{
	constexpr int32 GATE_KIT_TEST_SPELLS = 4;
}

BEGIN_DEFINE_SPEC(FGateKitSpec, "WoR.UI.GateKit", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FClassStarterList List;
	UWeaponData *Sword = nullptr;
	UWeaponData *Axe = nullptr;
	TArray<UAbilityData *> SwordSkills;
	UAbilityData *AxeSkill = nullptr;

	UAbilityData *NewSkill(EWeaponType Type)
	{
		UAbilityData *Skill = NewObject<UAbilityData>(GetTransientPackage());
		Skill->RequiredWeaponType = Type;
		return Skill;
	}
END_DEFINE_SPEC(FGateKitSpec)

void FGateKitSpec::Define()
{
	BeforeEach([this]()
	{
		List = FClassStarterList();
		Sword = NewObject<UWeaponData>(GetTransientPackage());
		Sword->WeaponType = EWeaponType::Sword;
		Axe = NewObject<UWeaponData>(GetTransientPackage());
		Axe->WeaponType = EWeaponType::Axe;
		List.Weapons = {Sword, Axe};
		SwordSkills = {NewSkill(EWeaponType::Sword), NewSkill(EWeaponType::Sword), NewSkill(EWeaponType::Sword)};
		AxeSkill = NewSkill(EWeaponType::Axe);
		List.Abilities.Append(SwordSkills);
		List.Abilities.Add(AxeSkill);
		List.Adapters = {NewObject<URingData>(GetTransientPackage()), NewObject<URingData>(GetTransientPackage())};
		for (int32 Index = 0; Index < GATE_KIT_TEST_SPELLS; ++Index)
		{
			List.Spells.Add(NewObject<USpellData>(GetTransientPackage()));
		}
	});

	It("starts each class on the first choices of its rows", [this]()
	{
		const FStartKitPick Generic = WoRGateKit::MakeDefaultPick(ECharacterClass::Generic, List);
		TestTrue(TEXT("the first weapon"), Generic.Weapon == Sword);
		TestTrue(TEXT("its first two skills"), Generic.Skills.Num() == StartKitRules::GENERIC_SKILLS && Generic.Skills[0] == SwordSkills[0] && Generic.Skills[1] == SwordSkills[1]);
		TestEqual(TEXT("Resonator: two rings"), WoRGateKit::MakeDefaultPick(ECharacterClass::Resonator, List).Adapters.Num(), StartKitRules::RESONATOR_ADAPTERS);
		TestEqual(TEXT("Refractor: three spells"), WoRGateKit::MakeDefaultPick(ECharacterClass::Caster, List).Spells.Num(), StartKitRules::REFRACTOR_SPELLS);
		TestEqual(TEXT("Generic rows: weapon and two skills"), WoRGateKit::GetRowLines(ECharacterClass::Generic, Generic).Num(), 1 + StartKitRules::GENERIC_SKILLS);
	});

	It("steps a skill to the next free one and wraps", [this]()
	{
		FStartKitPick Pick = WoRGateKit::MakeDefaultPick(ECharacterClass::Generic, List);
		WoRGateKit::StepRow(Pick, ECharacterClass::Generic, List, 1, 1);
		TestTrue(TEXT("skips the one in the other row"), Pick.Skills[0] == SwordSkills[2]);
		WoRGateKit::StepRow(Pick, ECharacterClass::Generic, List, 1, 1);
		TestTrue(TEXT("wraps to the start"), Pick.Skills[0] == SwordSkills[0]);
		WoRGateKit::StepRow(Pick, ECharacterClass::Generic, List, 1, -1);
		TestTrue(TEXT("back steps back"), Pick.Skills[0] == SwordSkills[2]);
	});

	It("keeps only the skills a new weapon can slot", [this]()
	{
		FStartKitPick Pick = WoRGateKit::MakeDefaultPick(ECharacterClass::Generic, List);
		WoRGateKit::StepRow(Pick, ECharacterClass::Generic, List, 0, 1);
		TestTrue(TEXT("the axe"), Pick.Weapon == Axe);
		TestTrue(TEXT("only the axe skill"), Pick.Skills.Num() == 1 && Pick.Skills[0] == AxeSkill);
	});

	It("reads a saved kit back as the same picks", [this]()
	{
		for (const ECharacterClass Class : {ECharacterClass::Generic, ECharacterClass::Resonator, ECharacterClass::Caster})
		{
			const FStartKitPick Pick = WoRGateKit::MakeDefaultPick(Class, List);
			const FStartKitPick Back = WoRGateKit::PickFromKit(UClassDefaultLoadoutData::MakeStartKit(Class, Pick));
			TestTrue(FString::Printf(TEXT("%d: the same picks"), static_cast<int32>(Class)),
					 Back.Weapon == Pick.Weapon && Back.Skills == Pick.Skills && Back.Adapters == Pick.Adapters && Back.Spells == Pick.Spells);
		}
	});

	It("saves a member's kit on the trial run", [this]()
	{
		FWoRTestWorld TestWorld;
		if (!TestTrue(TEXT("world"), TestWorld.Create())) return;
		UTrialRunSubsystem *TrialRun = TestWorld.GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("trial run"), TrialRun)) return;
		const FGateKitMember Member{TEXT("GateKitTester"), FText::GetEmpty(), ECharacterClass::Generic};
		WoRGateKit::Save(TrialRun->GetGameInstance(), Member, WoRGateKit::MakeDefaultPick(ECharacterClass::Generic, List));
		const FClassDefaultLoadout *Kit = TrialRun->GetStartKit(Member.Key);
		TestTrue(TEXT("saved with its weapon"), Kit && Kit->Pieces.Num() == 1 && Kit->Pieces[0].Piece == Sword);
	});
}

#endif
