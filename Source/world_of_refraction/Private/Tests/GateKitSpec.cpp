// D-288

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Combat/Actions/ActionStructs.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/LoadoutConstants.h"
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
		TestEqual(TEXT("Generic rows: weapon, two skills and + Add item"), WoRGateKit::GetRowLines(ECharacterClass::Generic, Generic).Num(), 1 + StartKitRules::GENERIC_SKILLS + 1);
		TestEqual(TEXT("Refractor rows: three spells and + Add item (D-297.6)"), WoRGateKit::GetRowCount(ECharacterClass::Caster, FStartKitPick()), StartKitRules::REFRACTOR_SPELLS + 1);
	});

	It("adds, steps and removes items from the starter list; a member takes no kind twice (Q-S6b)", [this]()
	{
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId Sapphire(ECrystalType::Sapphire, EItemTier::F_Tier);
		List.Items = {Garnet, Sapphire};
		FStartKitPick Pick = WoRGateKit::MakeDefaultPick(ECharacterClass::Resonator, List);
		TestTrue(TEXT("no items until picked"), Pick.Items.IsEmpty());
		const int32 AddRow = StartKitRules::RESONATOR_ADAPTERS;
		WoRGateKit::StepRow(Pick, ECharacterClass::Resonator, List, AddRow, 1);
		TestTrue(TEXT("+ Add item takes the first"), Pick.Items == TArray<FCrystalId>({Garnet}));
		TestEqual(TEXT("a new + Add item row"), WoRGateKit::GetRowCount(ECharacterClass::Resonator, Pick), AddRow + 2);
		WoRGateKit::StepRow(Pick, ECharacterClass::Resonator, List, AddRow + 1, 1);
		TestTrue(TEXT("the second row skips the kind the first holds"), Pick.Items == TArray<FCrystalId>({Garnet, Sapphire}));
		WoRGateKit::StepRow(Pick, ECharacterClass::Resonator, List, AddRow, 1);
		TestTrue(TEXT("stepping past the last choice removes the row"), Pick.Items == TArray<FCrystalId>({Sapphire}));
		const FStartKitPick Back = WoRGateKit::PickFromKit(UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Resonator, Pick));
		TestTrue(TEXT("the kit keeps the items"), Back.Items == Pick.Items);
		TestTrue(TEXT("a Refractor's kit takes the picked items too, and no free Energy Potion (D-297.3, D-297.6)"),
				 UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Caster, Pick).ItemPicks == Pick.Items);
		TestEqual(TEXT("2 item slots (D-297.1)"), StartKitRules::STARTER_ITEM_KINDS, 2);
		TestTrue(TEXT("caps by tier: F 3, fewer above, S 1"), StartKitRules::GetStartItemCap(EItemTier::F_Tier) == 3 &&
				 StartKitRules::GetStartItemCap(EItemTier::E_Tier) < 3 && StartKitRules::GetStartItemCap(EItemTier::S_Tier) == 1);
	});

	It("gives a Broken Darkness member 2 absorbable element crystals from the starter list (D-289)", [this]()
	{
		const FCrystalId Quartz(ECrystalType::Quartz, EItemTier::F_Tier);
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId Iolite(ECrystalType::Iolite, EItemTier::F_Tier);
		const FCrystalId Sapphire(ECrystalType::Sapphire, EItemTier::F_Tier);
		List.Items = {Quartz, Garnet, Iolite, Sapphire};
		TestTrue(TEXT("None and Reality skipped, the first two element crystals taken"),
				 WoRGateKit::PickBrokenDarknessCrystals(List) == TArray<FCrystalId>{Garnet, Sapphire});
		List.Items = {Iolite, Garnet};
		TestTrue(TEXT("one element crystal on the list: it is taken twice"),
				 WoRGateKit::PickBrokenDarknessCrystals(List) == TArray<FCrystalId>{Garnet, Garnet});
		List.Items = {Quartz, Iolite};
		TestTrue(TEXT("no element crystal on the list: none"), WoRGateKit::PickBrokenDarknessCrystals(List).IsEmpty());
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
			FStartKitPick Pick = WoRGateKit::MakeDefaultPick(Class, List);
			Pick.ExtraCells = LoadoutConstants::LOADOUT_TOTAL_BUDGET - StartKitRules::GATE_BASE_CELLS;  // D-306: every rank bought, so the whole pick fits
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

	It("S-53: an item row notes an action cost above one, the fight menu's own (FAction::GetActionCost)", [this]()
	{
		FStartKitPick Pick = WoRGateKit::MakeDefaultPick(ECharacterClass::Generic, List);
		Pick.Items = {FCrystalId(ECrystalType::Garnet, EItemTier::F_Tier), FCrystalId(ECrystalType::Garnet, EItemTier::S_Tier)};
		FAction FightUse;
		FightUse.ActionType = EActionType::Item;
		FightUse.ItemData = Pick.Items[1];
		const FString Needs = FString::Printf(TEXT("needs %d actions"), FightUse.GetActionCost());
		FString OneAction;
		FString Costly;
		for (const FText &Line : WoRGateKit::GetRowLines(ECharacterClass::Generic, Pick))
		{
			const FString Text = Line.ToString();
			OneAction = Text.StartsWith(TEXT("Item 1")) ? Text : OneAction;
			Costly = Text.StartsWith(TEXT("Item 2")) ? Text : Costly;
		}
		TestFalse(FString::Printf(TEXT("an F-tier item has no note (%s)"), *OneAction), OneAction.IsEmpty() || OneAction.Contains(TEXT("needs")));
		TestTrue(FString::Printf(TEXT("an S-tier item notes the fight's cost (%s)"), *Costly), FightUse.GetActionCost() > 1 && Costly.EndsWith(Needs));
	});
}

#endif
