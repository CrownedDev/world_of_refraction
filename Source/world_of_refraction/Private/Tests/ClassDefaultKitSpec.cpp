// D-221

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/GearGive.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/LoadoutRules.h"
#include "Loadout/WornGear.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Save/SaveSubsystem.h"
#include "Loadout/WeaponSetRules.h"

namespace
{
	const FName CLASS_KIT_KEY(TEXT("ClassKitTester"));
	const FName CLASS_KIT_OTHER_KEY(TEXT("ClassKitOther"));
}

BEGIN_DEFINE_SPEC(FClassDefaultKitSpec, "WoR.Pool.ClassDefaultKit", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	UWeaponData *Sword = nullptr;
	UWeaponData *Axe = nullptr;
	URingData *Ring = nullptr;
	UApparelData *Coat = nullptr;
	FClassDefaultLoadout Kit;
END_DEFINE_SPEC(FClassDefaultKitSpec)

void FClassDefaultKitSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("world"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		Sword = NewObject<UWeaponData>(GetTransientPackage());
		Axe = NewObject<UWeaponData>(GetTransientPackage());
		Ring = NewObject<URingData>(GetTransientPackage());
		Coat = NewObject<UApparelData>(GetTransientPackage());
		Kit = FClassDefaultLoadout();
		Kit.Pieces.AddDefaulted_GetRef().Piece = Sword;
		Kit.Pieces.AddDefaulted();
		Kit.Pieces.AddDefaulted_GetRef().Piece = Ring;
		Kit.Apparel.Add(Coat);
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		TestWorld.Reset();
	});

	It("mints each authored piece once, owned by the character", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const FClassDefaultKitIDs First = Pool->MintClassDefaultKit(CLASS_KIT_KEY, Kit);
		TestEqual(TEXT("one ID per place"), First.Pieces.Num(), 3);
		TestNotNull(TEXT("the sword is owned"), Pool->FindWeaponInPool(First.Pieces[0]));
		TestFalse(TEXT("the empty place mints nothing"), First.Pieces[1].IsValid());
		TestNotNull(TEXT("the adapter is owned"), Pool->FindRingInPool(First.Pieces[2]));
		TestTrue(TEXT("the apparel is owned"), First.Apparel.Num() == 1 && Pool->FindApparelInPool(First.Apparel[0]) != nullptr);
		TestEqual(TEXT("the character owns it"), Pool->GetGearOwner(First.Pieces[0]), CLASS_KIT_KEY);
		TestTrue(TEXT("a kit piece"), Pool->IsClassDefault(First.Pieces[0]) && Pool->IsClassDefault(First.Apparel[0]));

		const int32 WeaponsBefore = Pool->GetOwnedWeapons().Num();
		const FClassDefaultKitIDs Second = Pool->MintClassDefaultKit(CLASS_KIT_KEY, Kit);
		TestTrue(TEXT("the same pieces again"), Second.Pieces == First.Pieces && Second.Apparel == First.Apparel);
		TestEqual(TEXT("nothing piles up"), Pool->GetOwnedWeapons().Num(), WeaponsBefore);
	});

	It("replaces a changed place's piece and takes out a removed place's", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const FClassDefaultKitIDs First = Pool->MintClassDefaultKit(CLASS_KIT_KEY, Kit);
		Kit.Pieces[0].Piece = Axe;
		Kit.Pieces.SetNum(1);
		const FClassDefaultKitIDs Second = Pool->MintClassDefaultKit(CLASS_KIT_KEY, Kit);
		TestNull(TEXT("the old sword left the store"), Pool->FindWeaponInPool(First.Pieces[0]));
		const FWeaponInventoryEntry *New = Pool->FindWeaponInPool(Second.Pieces[0]);
		TestTrue(TEXT("the axe is minted"), New && New->Weapon == Axe);
		TestNull(TEXT("the removed adapter left the store"), Pool->FindRingInPool(First.Pieces[2]));
		TestFalse(TEXT("and is no kit piece"), Pool->IsClassDefault(First.Pieces[2]));
	});

	It("S-33i: puts kit apparel back to its asset's F tier at the run-start reset, the same as the starter weapon (D-304)", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		Coat->Tier = EItemTier::F_Tier;
		const FGuid CoatID = Pool->MintClassDefaultKit(CLASS_KIT_KEY, Kit).Apparel[0];
		const FApparelEntry *Minted = Pool->FindApparelInPool(CoatID);
		if (!TestNotNull(TEXT("the coat is owned"), Minted)) return;
		TestEqual(TEXT("minted at F"), Minted->Tier, EItemTier::F_Tier);
		TestEqual(TEXT("the character owns it"), Pool->GetGearOwner(CoatID), CLASS_KIT_KEY);
		const FApparelBonusLine Line = Minted->BonusLine;

		FApparelEntry Raised = *Minted;
		Raised.Tier = EItemTier::C_Tier;
		TestTrue(TEXT("raised in the pool"), Pool->UpdateApparel(Raised));
		Pool->ResetClassDefaultKit(CLASS_KIT_KEY, Kit);
		const FApparelEntry *Reset = Pool->FindApparelInPool(CoatID);
		if (!TestNotNull(TEXT("the same coat"), Reset)) return;
		TestEqual(TEXT("back to F"), Reset->Tier, EItemTier::F_Tier);
		TestTrue(TEXT("its bonus line stays"), Reset->BonusLine == Line);
		TestEqual(TEXT("still the character's"), Pool->GetGearOwner(CoatID), CLASS_KIT_KEY);

		FApparelEntry Unknown = *Reset;
		Unknown.PersistentID = FGuid::NewGuid();
		TestFalse(TEXT("an update never adds a piece"), Pool->UpdateApparel(Unknown));
	});

	It("refuses to give a kit piece or put it in the chest", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const FGuid SwordID = Pool->MintClassDefaultKit(CLASS_KIT_KEY, Kit).Pieces[0];
		TestFalse(TEXT("not given"), WoRGive::TryGiveGear(TestWorld->GetWorld(), CLASS_KIT_KEY, CLASS_KIT_OTHER_KEY, SwordID).IsEmpty());
		TestFalse(TEXT("not put in the chest"), WoRGive::TryPutInChest(TestWorld->GetWorld(), CLASS_KIT_KEY, SwordID).IsEmpty());
		TestEqual(TEXT("still the character's"), Pool->GetGearOwner(SwordID), CLASS_KIT_KEY);
	});

	It("saves each character's kit", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const FClassDefaultKitIDs Minted = Pool->MintClassDefaultKit(CLASS_KIT_KEY, Kit);
		const FSavedPool Saved = USaveSubsystem::CapturePool(*Pool);
		Pool->RestoreClassDefaultKits({});
		TestFalse(TEXT("cleared"), Pool->IsClassDefault(Minted.Pieces[0]));
		USaveSubsystem::RestorePool(Saved, *Pool);
		const FClassDefaultKitIDs *Loaded = Pool->GetClassDefaultKit(CLASS_KIT_KEY);
		TestTrue(TEXT("back after a load"), Loaded && Loaded->Pieces == Minted.Pieces && Loaded->Apparel == Minted.Apparel);
	});

	It("S-33f step 2: puts a Generic set's paired off hand and fitting crystal in its start kit, and keeps them over the class kit (D-293.1)", [this]()
	{
		UWeaponData *Sword = NewObject<UWeaponData>(GetTransientPackage());
		Sword->WeaponType = EWeaponType::Sword;
		Sword->Handling = EWeaponHandling::SingleOrDual;
		Sword->AcceptedCrystalType = ECrystalType::Garnet;
		UWeaponData *Axe = NewObject<UWeaponData>(GetTransientPackage());
		Axe->WeaponType = EWeaponType::Axe;
		Axe->Handling = EWeaponHandling::SingleOrDual;
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId Sapphire(ECrystalType::Sapphire, EItemTier::F_Tier);
		TestTrue(TEXT("a sword pairs with a sword"), UClassDefaultLoadoutData::CanPairStartOffHand(ECharacterClass::Generic, Sword, Sword));
		TestFalse(TEXT("not with an axe"), UClassDefaultLoadoutData::CanPairStartOffHand(ECharacterClass::Generic, Sword, Axe));
		TestFalse(TEXT("only a Generic dual wields"), UClassDefaultLoadoutData::CanPairStartOffHand(ECharacterClass::Resonator, Sword, Sword));
		TestTrue(TEXT("the sword's socket takes a garnet"), UClassDefaultLoadoutData::CanSocketStartCrystal(Sword, Garnet));
		TestFalse(TEXT("not a sapphire"), UClassDefaultLoadoutData::CanSocketStartCrystal(Sword, Sapphire));

		FStartKitPick Pick;
		Pick.Weapon = Sword;
		Pick.OffHand = Sword;
		Pick.Crystal = Garnet;
		const FClassDefaultLoadout Kit = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick);
		if (!TestTrue(TEXT("the weapon set"), Kit.Pieces.IsValidIndex(WornGearLayout::PRIMARY_INDEX)))
		{
			return;
		}
		const FClassDefaultPiece &Main = Kit.Pieces[WornGearLayout::PRIMARY_INDEX];
		TestTrue(TEXT("its off hand and its garnet"), Main.OffHand == Sword && Main.Crystal == Garnet);
		Pick.OffHand = Axe;
		Pick.Crystal = Sapphire;
		const FClassDefaultLoadout RefusedKit = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick);
		const FClassDefaultPiece &Refused = RefusedKit.Pieces[WornGearLayout::PRIMARY_INDEX];
		TestTrue(TEXT("a pair or gem the rules refuse is left out"), Refused.OffHand == nullptr && Refused.Crystal.Type == ECrystalType::None);

		FClassDefaultLoadout ClassKit;
		ClassKit.Pieces.SetNum(WornGearLayout::PRIMARY_INDEX + 1);
		ClassKit.Pieces[WornGearLayout::PRIMARY_INDEX].Piece = Sword;
		ClassKit.Pieces[WornGearLayout::PRIMARY_INDEX].Crystal = FCrystalId(ECrystalType::Garnet, EItemTier::E_Tier);
		const FClassDefaultLoadout Applied = UClassDefaultLoadoutData::ApplyStartKit(&ClassKit, Kit);
		TestTrue(TEXT("the Gate's off hand and crystal win over the class kit's"), Applied.Pieces[WornGearLayout::PRIMARY_INDEX].OffHand == Sword &&
				 Applied.Pieces[WornGearLayout::PRIMARY_INDEX].Crystal == Garnet);
		Pick.OffHand = nullptr;
		Pick.Crystal = FCrystalId();
		const FClassDefaultLoadout Bare = UClassDefaultLoadoutData::ApplyStartKit(&ClassKit, UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick));
		TestTrue(TEXT("with none picked, the class kit's crystal stays"), Bare.Pieces[WornGearLayout::PRIMARY_INDEX].Crystal == ClassKit.Pieces[WornGearLayout::PRIMARY_INDEX].Crystal);
	});

	It("S-33f step 3: a start set's skill places are the whole set's, as the loadout counts them (D-293.1 point 3, D-211, Q-098)", [this]()
	{
		UWeaponData *Sword = NewObject<UWeaponData>(GetTransientPackage());
		Sword->WeaponType = EWeaponType::Sword;
		Sword->Handling = EWeaponHandling::SingleOrDual;
		Sword->Tier = EItemTier::F_Tier;
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const ESpellElement GemElement = ItemIdentity::GetElement(Garnet);
		const auto MakeSkill = [](ESpellElement Element, EWeaponWieldMode Mode)
		{
			UAbilityData *Skill = NewObject<UAbilityData>(GetTransientPackage());
			Skill->RequiredWeaponType = EWeaponType::Sword;
			Skill->Element = Element;
			Skill->RequiredWieldMode = Mode;
			return Skill;
		};
		UAbilityData *Slash = MakeSkill(ESpellElement::Generic, EWeaponWieldMode::Single);
		UAbilityData *GemSkill = MakeSkill(GemElement, EWeaponWieldMode::Single);
		UAbilityData *OtherElement = MakeSkill(GemElement == ESpellElement::Water ? ESpellElement::Fire : ESpellElement::Water, EWeaponWieldMode::Single);
		UAbilityData *DualOnly = MakeSkill(ESpellElement::Generic, EWeaponWieldMode::Dual);

		FStartKitPick Pick;
		Pick.Weapon = Sword;
		// D-305: an F starting set has at least the floor's places (D-175 gives an F weapon one)
		const int32 Alone = FMath::Max(CrystalEffectTable::SlotsForContainerTier(EItemTier::F_Tier), WeaponSetRules::STARTER_SET_MIN_SKILL_SLOTS);
		TestEqual(TEXT("an F sword alone: its tier's places, at least the starting floor"), UClassDefaultLoadoutData::GetStartSetSkillSlots(Pick), Alone);
		TestFalse(TEXT("a dual skill needs the pair"), UClassDefaultLoadoutData::CanStartSetHoldSkill(Pick, 0, DualOnly));
		Pick.Crystal = Garnet;
		const int32 WithGem = UClassDefaultLoadoutData::GetStartSetSkillSlots(Pick);
		TestEqual(TEXT("its gem adds the gem's places"), WithGem, Alone + CrystalEffectTable::GetAttachmentSlotsForTier(Garnet));
		TestTrue(TEXT("a gem place takes the gem's element"), UClassDefaultLoadoutData::CanStartSetHoldSkill(Pick, Alone, GemSkill));
		TestTrue(TEXT("or no element"), UClassDefaultLoadoutData::CanStartSetHoldSkill(Pick, Alone, Slash));
		TestFalse(TEXT("not another element"), UClassDefaultLoadoutData::CanStartSetHoldSkill(Pick, Alone, OtherElement));
		Pick.OffHand = Sword;
		TestTrue(TEXT("the pair takes a dual skill"), UClassDefaultLoadoutData::CanStartSetHoldSkill(Pick, 0, DualOnly));

		Pick.OffHand = nullptr;
		Pick.Skills = {OtherElement, Slash, GemSkill, DualOnly};
		const TArray<TObjectPtr<UAbilityData>> Fitted = UClassDefaultLoadoutData::FitStartSetSkills(Pick);
		TestTrue(TEXT("fitted in order: each in the next place that takes it, up to the places"),
				 Fitted.Num() == WithGem && WithGem == Alone + 1 && Fitted[0] == OtherElement && Fitted[1] == Slash && Fitted[Alone] == GemSkill);
		const FClassDefaultLoadout Kit = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick);
		TestTrue(TEXT("the kit keeps the fitted skills"), Kit.Pieces[WornGearLayout::PRIMARY_INDEX].SkillPicks == Fitted);
	});

	It("makes each class's starting loadout from its Gate picks, cut to its counts (D-288)", [this]()
	{
		FStartKitPick Pick;
		Pick.Weapon = NewObject<UWeaponData>(GetTransientPackage());
		for (int32 Index = 0; Index <= StartKitRules::REFRACTOR_SPELLS; ++Index)
		{
			Pick.Adapters.Add(NewObject<URingData>(GetTransientPackage()));
			Pick.Skills.Add(NewObject<UAbilityData>(GetTransientPackage()));
			Pick.Spells.Add(NewObject<USpellData>(GetTransientPackage()));
		}

		// D-293.1: cells buy starting gear: the weapon, then rings, within the class's limits and cells (D-287 costs);
		// D-306: every Starting Cells rank bought, so the Gate has the class's full budget and only its limits cut
		Pick.ExtraCells = LoadoutConstants::LOADOUT_TOTAL_BUDGET - StartKitRules::GATE_BASE_CELLS;
		const FLoadoutClassLimits GenericLimits = LoadoutClassTable::Get(ECharacterClass::Generic);
		const FClassDefaultLoadout Generic = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick);
		if (TestEqual(TEXT("Generic: its weapon, then one ring (its adapter limit)"), Generic.Pieces.Num(), WornGearLayout::FIRST_ADAPTER_INDEX + GenericLimits.MaxAdapters))
		{
			TestTrue(TEXT("the picked weapon"), Generic.Pieces[WornGearLayout::PRIMARY_INDEX].Piece == Pick.Weapon);
			TestEqual(TEXT("two skills, slotted on it"), Generic.Pieces[WornGearLayout::PRIMARY_INDEX].SkillPicks.Num(), StartKitRules::GENERIC_SKILLS);
			TestTrue(TEXT("its first ring"), Generic.Pieces[WornGearLayout::FIRST_ADAPTER_INDEX].Piece == Pick.Adapters[0]);
			TestEqual(TEXT("the weapon in hand"), Generic.ActiveIndex, WornGearLayout::PRIMARY_INDEX);
		}
		TestTrue(TEXT("no innate spells"), Generic.InnateSpellPicks.IsEmpty());

		const FLoadoutClassLimits ResonatorLimits = LoadoutClassTable::Get(ECharacterClass::Resonator);
		const int32 RingsForCellsLeft = (ResonatorLimits.Budget - ResonatorLimits.WeaponCost) / ResonatorLimits.AdapterCost;
		const FClassDefaultLoadout Resonator = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Resonator, Pick);
		if (TestEqual(TEXT("Resonator: the weapon, then rings while the cells last"), Resonator.Pieces.Num(), WornGearLayout::FIRST_ADAPTER_INDEX + RingsForCellsLeft))
		{
			TestTrue(TEXT("the weapon"), Resonator.Pieces[WornGearLayout::PRIMARY_INDEX].Piece == Pick.Weapon);
			TestTrue(TEXT("its first ring"), Resonator.Pieces[WornGearLayout::FIRST_ADAPTER_INDEX].Piece == Pick.Adapters[0]);
			TestEqual(TEXT("a ring in hand"), Resonator.ActiveIndex, WornGearLayout::FIRST_ADAPTER_INDEX);
		}
		FStartKitPick RingsOnly;
		RingsOnly.Adapters = Pick.Adapters;
		RingsOnly.ExtraCells = Pick.ExtraCells;
		TestEqual(TEXT("rings alone: one per cell, up to the Resonator's limit"), UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Resonator, RingsOnly).Pieces.Num(),
				  WornGearLayout::FIRST_ADAPTER_INDEX + FMath::Min(Pick.Adapters.Num(), FMath::Min(ResonatorLimits.MaxAdapters, ResonatorLimits.Budget / ResonatorLimits.AdapterCost)));

		const FClassDefaultLoadout Refractor = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Caster, Pick);
		TestTrue(TEXT("Refractor: no gear"), Refractor.Pieces.IsEmpty());
		TestEqual(TEXT("three spells for its innate places"), Refractor.InnateSpellPicks.Num(), StartKitRules::REFRACTOR_SPELLS);
		TestTrue(TEXT("in pick order"), Refractor.InnateSpellPicks[0] == Pick.Spells[0]);
	});
}

#endif
