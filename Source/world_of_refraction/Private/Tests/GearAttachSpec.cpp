
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/FAttachedItem.h"
#include "Misc/DataValidation.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "InventoryChangeRecorder.h"
#include "Loadout/LoadoutComponent.h"
#include "Pool/PoolSubsystem.h"

namespace
{
	template <class TComponent>
	TComponent *GearTestAddComponent(AActor *Actor)
	{
		TComponent *Component = NewObject<TComponent>(Actor);
		Actor->AddInstanceComponent(Component);
		Component->RegisterComponent();
		return Component;
	}

	const FCrystalId GEAR_TEST_GEM(ECrystalType::Garnet, EItemTier::F_Tier);
	const FCrystalId GEAR_TEST_OTHER_GEM(ECrystalType::Sapphire, EItemTier::F_Tier);
	const FCrystalId GEAR_TEST_STAT_STONE(ECrystalType::DamageStone, EItemTier::F_Tier);
	const FCrystalId GEAR_TEST_OTHER_STONE(ECrystalType::MaxHPStone, EItemTier::F_Tier);
	const FCrystalId GEAR_TEST_HEALING_STONE(ECrystalType::HealingStone, EItemTier::F_Tier);
	constexpr int32 GEAR_TEST_STACK = 3;
	constexpr int32 GEAR_TEST_EVO_MAX_DURABILITY = 100;
	constexpr int32 GEAR_TEST_EVO_AFTER_REMOVAL = 90;
	constexpr int32 GEAR_TEST_EVO_LOW_DURABILITY = 5;

	FFusionId GearTestFusion(const FCrystalId &HalfA, const FCrystalId &HalfB)
	{
		FFusionId Fusion;
		Fusion.HalfA = HalfA;
		Fusion.HalfB = HalfB;
		return Fusion;
	}
}

BEGIN_DEFINE_SPEC(FGearAttachSpec, "WoR.Inventory.GearAttach",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
TUniquePtr<FWoRTestWorld> TestWorld;
AActor *Owner = nullptr;
UInventoryComponent *Inventory = nullptr;
UCrystalInventoryComponent *Crystals = nullptr;
UEvolutionInventoryComponent *Evolutions = nullptr;
FGuid WeaponId;
FGuid RingId;

FGuid AddEvolution()
{
	UEvolutionItemData *Item = NewObject<UEvolutionItemData>(GetTransientPackage());
	Item->MaxDurability = GEAR_TEST_EVO_MAX_DURABILITY;
	TestTrue(TEXT("evolution added"), Evolutions->AddInstance(Item));
	return Evolutions->Entries.Num() > 0 ? Evolutions->Entries.Last().InstanceID : FGuid();
}

const FEvolutionInventoryEntry *FindEvolution(const FGuid &Id) const
{
	return Evolutions->Entries.FindByPredicate([&Id](const FEvolutionInventoryEntry &E) { return E.InstanceID == Id; });
}
END_DEFINE_SPEC(FGearAttachSpec)

void FGearAttachSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world created"), TestWorld->Create());
		Owner = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		Crystals = GearTestAddComponent<UCrystalInventoryComponent>(Owner);
		Evolutions = GearTestAddComponent<UEvolutionInventoryComponent>(Owner);
		GearTestAddComponent<UCurrencyComponent>(Owner);
		Inventory = GearTestAddComponent<UInventoryComponent>(Owner);
		GearTestAddComponent<ULoadoutComponent>(Owner);

		TestTrue(TEXT("weapon added"), Inventory->AddWeapon(NewObject<UWeaponData>(GetTransientPackage())));
		TestTrue(TEXT("ring added"), Inventory->AddRing(NewObject<URingData>(GetTransientPackage())));
		WeaponId = Inventory->Weapons.Num() > 0 ? Inventory->Weapons[0].PersistentID : FGuid();
		RingId = Inventory->Rings.Num() > 0 ? Inventory->Rings[0].PersistentID : FGuid();
		for (const FCrystalId &Id : {GEAR_TEST_GEM, GEAR_TEST_OTHER_GEM, GEAR_TEST_STAT_STONE, GEAR_TEST_OTHER_STONE})
		{
			TestTrue(TEXT("crystals added"), Inventory->AddCrystal(Id, GEAR_TEST_STACK));
		}
	});

	AfterEach([this]()
	{
		TestWorld.Reset();
	});

	Describe("crystal attach", [this]()
	{
		It("sockets a gem on a weapon and a ring, debiting one each", [this]()
		{
			TestTrue(TEXT("weapon attach"), Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_GEM));
			TestTrue(TEXT("ring attach"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_GEM));
			TestTrue(TEXT("weapon holds a crystal"), Inventory->Weapons[0].AttachedItem.IsCrystal());
			TestTrue(TEXT("ring holds a crystal"), Inventory->Rings[0].AttachedItem.IsCrystal());
			TestTrue(TEXT("ring crystal id"), Inventory->Rings[0].AttachedItem.Crystal.Id == GEAR_TEST_GEM);
			TestTrue(TEXT("gem starts with durability"), Inventory->Weapons[0].AttachedItem.Crystal.CurrentDurability > 0);
			TestEqual(TEXT("two gems debited"), Crystals->GetCount(GEAR_TEST_GEM), GEAR_TEST_STACK - 2);
		});

		It("D-231 point 5 (B-540): a ring set to one crystal type refuses another gem, debiting nothing, and takes its own", [this]()
		{
			Inventory->Rings[0].Ring->AcceptedCrystalType = GEAR_TEST_GEM.Type;
			TestFalse(TEXT("the other gem is refused"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_OTHER_GEM));
			TestTrue(TEXT("nothing socketed"), Inventory->Rings[0].AttachedItem.IsEmpty());
			TestEqual(TEXT("nothing debited"), Crystals->GetCount(GEAR_TEST_OTHER_GEM), GEAR_TEST_STACK);
			TestTrue(TEXT("a stone is not limited"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_STAT_STONE));
			TestTrue(TEXT("its own type goes in"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_GEM));
		});

		It("sockets a stone on a weapon as an augment stone, in the stone socket (B-351)", [this]()
		{
			TestTrue(TEXT("weapon attach"), Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_STAT_STONE));
			TestTrue(TEXT("augment stone"), Inventory->Weapons[0].StoneSocket.IsAugmentStone());
			TestTrue(TEXT("element socket left empty"), Inventory->Weapons[0].AttachedItem.IsEmpty());
			TestEqual(TEXT("stone never wears"), Inventory->Weapons[0].StoneSocket.Crystal.CurrentDurability, 0);
			TestEqual(TEXT("stone debited"), Crystals->GetCount(GEAR_TEST_STAT_STONE), GEAR_TEST_STACK - 1);
		});

		It("Q-S68: a consume-only stone (the Healing Stone) goes in no weapon or ring socket, debiting nothing", [this]()
		{
			TestTrue(TEXT("healing stones carried"), Inventory->AddCrystal(GEAR_TEST_HEALING_STONE, GEAR_TEST_STACK));
			TestFalse(TEXT("the weapon refuses it"), Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_HEALING_STONE));
			TestFalse(TEXT("the ring refuses it"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_HEALING_STONE));
			TestTrue(TEXT("both stone sockets stay empty"), Inventory->Weapons[0].StoneSocket.IsEmpty() && Inventory->Rings[0].StoneSocket.IsEmpty());
			TestEqual(TEXT("nothing debited"), Crystals->GetCount(GEAR_TEST_HEALING_STONE), GEAR_TEST_STACK);
			TestTrue(TEXT("a stat stone still goes in"), Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_STAT_STONE));
		});

		It("sockets a stone on a ring too: D-141 gives every adapter a stone socket (B-351)", [this]()
		{
			TestTrue(TEXT("ring attach"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_STAT_STONE));
			TestTrue(TEXT("in the ring's stone socket"), Inventory->Rings[0].StoneSocket.IsAugmentStone());
			TestEqual(TEXT("stone debited"), Crystals->GetCount(GEAR_TEST_STAT_STONE), GEAR_TEST_STACK - 1);
		});

		It("refuses an occupied slot, an unknown gear id and an unowned crystal", [this]()
		{
			const FCrystalId Unowned(ECrystalType::Citrine, EItemTier::F_Tier);
			TestTrue(TEXT("first weapon attach"), Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_GEM));
			TestTrue(TEXT("first ring attach"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_GEM));
			TestFalse(TEXT("occupied weapon"), Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_GEM));
			TestFalse(TEXT("occupied ring"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_GEM));
			TestEqual(TEXT("only the first two debited"), Crystals->GetCount(GEAR_TEST_GEM), GEAR_TEST_STACK - 2);
			TestFalse(TEXT("unknown weapon"), Inventory->AttachCrystalToWeapon(FGuid::NewGuid(), GEAR_TEST_GEM));
			TestFalse(TEXT("unknown ring"), Inventory->AttachCrystalToRing(FGuid::NewGuid(), GEAR_TEST_GEM));

			TestTrue(TEXT("weapon emptied"), Inventory->RemoveCrystalFromWeapon(0));
			TestTrue(TEXT("ring emptied"), Inventory->RemoveCrystalFromRing(0));
			TestFalse(TEXT("unowned on weapon"), Inventory->AttachCrystalToWeapon(WeaponId, Unowned));
			TestFalse(TEXT("unowned on ring"), Inventory->AttachCrystalToRing(RingId, Unowned));
			TestTrue(TEXT("weapon stays empty"), Inventory->Weapons[0].AttachedItem.IsEmpty());
			TestTrue(TEXT("ring stays empty"), Inventory->Rings[0].AttachedItem.IsEmpty());
		});
	});

	Describe("fusion attach (retired, B-352 / D-141)", [this]()
	{
		It("fuses nothing on a weapon or a ring and debits no half", [this]()
		{
			const FFusionId Elemental = GearTestFusion(GEAR_TEST_STAT_STONE, GEAR_TEST_GEM);
			const FFusionId Augmented = GearTestFusion(GEAR_TEST_STAT_STONE, GEAR_TEST_OTHER_STONE);
			TestFalse(TEXT("weapon refuses an elemental fusion"), Inventory->AttachFusionToWeapon(WeaponId, Elemental));
			TestFalse(TEXT("ring refuses an elemental fusion"), Inventory->AttachFusionToRing(RingId, Elemental));
			TestFalse(TEXT("weapon refuses an augmented fusion"), Inventory->AttachFusionToWeapon(WeaponId, Augmented));
			TestTrue(TEXT("weapon still empty"), Inventory->Weapons[0].AttachedItem.IsEmpty());
			TestTrue(TEXT("ring still empty"), Inventory->Rings[0].AttachedItem.IsEmpty());
			TestEqual(TEXT("no stone debited"), Crystals->GetCount(GEAR_TEST_STAT_STONE), GEAR_TEST_STACK);
			TestEqual(TEXT("no gem debited"), Crystals->GetCount(GEAR_TEST_GEM), GEAR_TEST_STACK);
			TestEqual(TEXT("no second stone debited"), Crystals->GetCount(GEAR_TEST_OTHER_STONE), GEAR_TEST_STACK);
		});

		It("leaves the socket empty for an authored fusion (nothing bought with one)", [this]()
		{
			FAttachedItem Authored;
			Authored.Kind = EAttachedItemKind::Fusion;
			Authored.FusionHalfAType = GEAR_TEST_STAT_STONE.Type;
			Authored.FusionHalfBType = GEAR_TEST_GEM.Type;
			TestTrue(TEXT("empty socket"), FRuntimeAttachedItem::FromAttachedItem(Authored).IsEmpty());

			UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Weapon->AttachedItem = Authored;
			TestFalse(TEXT("an authored fusion is no crystal"), Weapon->HasCrystal());
			TestTrue(TEXT("and has no element"), Weapon->GetCrystalElement() == ESpellElement::None);
#if WITH_EDITOR
			FDataValidationContext Context;
			TestTrue(TEXT("data validation flags it"), Weapon->IsDataValid(Context) == EDataValidationResult::Invalid);
#endif
		});
	});

	Describe("evolution attach and remove", [this]()
	{
		It("references an owned evolution on a weapon and a ring, one slot each", [this]()
		{
			const FGuid WeaponEvo = AddEvolution();
			const FGuid RingEvo = AddEvolution();
			TestTrue(TEXT("weapon attach"), Inventory->AttachEvolutionToWeapon(WeaponId, WeaponEvo));
			TestTrue(TEXT("ring attach"), Inventory->AttachEvolutionToRing(RingId, RingEvo));
			TestTrue(TEXT("weapon references the entry"), Inventory->Weapons[0].AttachedItem.Evolution.InstanceID == WeaponEvo);
			TestTrue(TEXT("ring references the entry"), Inventory->Rings[0].AttachedItem.Evolution.InstanceID == RingEvo);
			TestEqual(TEXT("entries stay owned"), Evolutions->Entries.Num(), 2);
		});

		It("refuses an evolution already slotted, an unknown one and an occupied slot", [this]()
		{
			const FGuid Evo = AddEvolution();
			TestTrue(TEXT("weapon attach"), Inventory->AttachEvolutionToWeapon(WeaponId, Evo));
			TestFalse(TEXT("same evo on the ring"), Inventory->AttachEvolutionToRing(RingId, Evo));
			TestFalse(TEXT("unknown evo"), Inventory->AttachEvolutionToRing(RingId, FGuid::NewGuid()));
			TestTrue(TEXT("ring still empty"), Inventory->Rings[0].AttachedItem.IsEmpty());

			const FGuid Second = AddEvolution();
			TestTrue(TEXT("ring gem"), Inventory->AttachCrystalToRing(RingId, GEAR_TEST_GEM));
			TestFalse(TEXT("occupied weapon"), Inventory->AttachEvolutionToWeapon(WeaponId, Second));
			TestFalse(TEXT("occupied ring"), Inventory->AttachEvolutionToRing(RingId, Second));
			TestFalse(TEXT("unknown weapon"), Inventory->AttachEvolutionToWeapon(FGuid::NewGuid(), Second));
		});

		It("B-656 (D-285): never bonds an evolution on a weapon or a ring; each comes off as before", [this]()
		{
			const FGuid WeaponEvo = AddEvolution();
			const FGuid RingEvo = AddEvolution();
			TestTrue(TEXT("both attach"), Inventory->AttachEvolutionToWeapon(WeaponId, WeaponEvo) && Inventory->AttachEvolutionToRing(RingId, RingEvo));
			const UPoolSubsystem *Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
			if (!TestNotNull(TEXT("Pool"), Pool)) return;
			TestFalse(TEXT("neither is bonded"), Pool->IsEvolutionBonded(WeaponEvo) || Pool->IsEvolutionBonded(RingEvo));
			TestTrue(TEXT("both come off"), Inventory->RemoveEvolutionFromWeapon(WeaponId) && Inventory->RemoveEvolutionFromRing(RingId));
		});

		It("returns a removed evolution to inventory with 10% wear", [this]()
		{
			const FGuid WeaponEvo = AddEvolution();
			const FGuid RingEvo = AddEvolution();
			Inventory->AttachEvolutionToWeapon(WeaponId, WeaponEvo);
			Inventory->AttachEvolutionToRing(RingId, RingEvo);
			TestTrue(TEXT("weapon remove"), Inventory->RemoveEvolutionFromWeapon(WeaponId));
			TestTrue(TEXT("ring remove"), Inventory->RemoveEvolutionFromRing(RingId));
			TestTrue(TEXT("weapon emptied"), Inventory->Weapons[0].AttachedItem.IsEmpty());
			TestTrue(TEXT("ring emptied"), Inventory->Rings[0].AttachedItem.IsEmpty());
			const FEvolutionInventoryEntry *WeaponEntry = FindEvolution(WeaponEvo);
			const FEvolutionInventoryEntry *RingEntry = FindEvolution(RingEvo);
			if (TestNotNull(TEXT("weapon evo kept"), WeaponEntry) && TestNotNull(TEXT("ring evo kept"), RingEntry))
			{
				TestEqual(TEXT("weapon evo worn"), WeaponEntry->CurrentDurability, GEAR_TEST_EVO_AFTER_REMOVAL);
				TestEqual(TEXT("ring evo worn"), RingEntry->CurrentDurability, GEAR_TEST_EVO_AFTER_REMOVAL);
			}
			TestFalse(TEXT("weapon has nothing left to remove"), Inventory->RemoveEvolutionFromWeapon(WeaponId));
			TestFalse(TEXT("ring has nothing left to remove"), Inventory->RemoveEvolutionFromRing(RingId));
		});

		It("returns an evolution the removal wear breaks to the inventory, broken (Q-159)", [this]()
		{
			const FGuid WeaponEvo = AddEvolution();
			const FGuid RingEvo = AddEvolution();
			Inventory->AttachEvolutionToWeapon(WeaponId, WeaponEvo);
			Inventory->AttachEvolutionToRing(RingId, RingEvo);
			Inventory->Weapons[0].AttachedItem.Evolution.CurrentDurability = GEAR_TEST_EVO_LOW_DURABILITY;
			Inventory->Rings[0].AttachedItem.Evolution.CurrentDurability = GEAR_TEST_EVO_LOW_DURABILITY;
			TestTrue(TEXT("weapon remove"), Inventory->RemoveEvolutionFromWeapon(WeaponId));
			TestTrue(TEXT("ring remove"), Inventory->RemoveEvolutionFromRing(RingId));
			const FEvolutionInventoryEntry *WeaponEntry = FindEvolution(WeaponEvo);
			const FEvolutionInventoryEntry *RingEntry = FindEvolution(RingEvo);
			if (TestNotNull(TEXT("weapon evo kept"), WeaponEntry) && TestNotNull(TEXT("ring evo kept"), RingEntry))
			{
				TestEqual(TEXT("weapon evo at 0"), WeaponEntry->CurrentDurability, 0);
				TestEqual(TEXT("ring evo at 0"), RingEntry->CurrentDurability, 0);
			}
		});

		It("refuses to remove an authored-locked evolution and keeps it", [this]()
		{
			FRuntimeAttachedItem Locked;
			Locked.Kind = EAttachedItemKind::Evolution;
			Locked.Evolution.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
			Inventory->Weapons[0].AttachedItem = Locked;
			TestFalse(TEXT("remove refused"), Inventory->RemoveEvolutionFromWeapon(WeaponId));
			TestTrue(TEXT("evolution kept"), Inventory->Weapons[0].AttachedItem.IsEvolution());
		});

		It("refuses removal from an unknown gear id", [this]()
		{
			TestFalse(TEXT("unknown weapon"), Inventory->RemoveEvolutionFromWeapon(FGuid::NewGuid()));
			TestFalse(TEXT("unknown ring"), Inventory->RemoveEvolutionFromRing(FGuid::NewGuid()));
		});
	});

	Describe("change signal", [this]()
	{
		It("fires one Equipped per attach, one Removed per removal and nothing on a refusal", [this]()
		{
			UInventoryChangeRecorder *Recorder = NewObject<UInventoryChangeRecorder>();
			Recorder->Listen(Inventory);
			const FGuid Evo = AddEvolution();
			Recorder->Changes.Reset();

			Inventory->AttachCrystalToWeapon(FGuid::NewGuid(), GEAR_TEST_GEM);
			Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_GEM);
			Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_GEM);
			Inventory->RemoveCrystalFromWeapon(0);
			Inventory->RemoveCrystalFromWeapon(0);
			Inventory->AttachFusionToRing(RingId, GearTestFusion(GEAR_TEST_STAT_STONE, GEAR_TEST_GEM));
			Inventory->RemoveCrystalFromRing(0);
			Inventory->AttachEvolutionToWeapon(WeaponId, Evo);
			Inventory->RemoveEvolutionFromWeapon(WeaponId);

			const TArray<EInventoryChangeType> Expected = {
				EInventoryChangeType::Equipped, EInventoryChangeType::Removed,
				EInventoryChangeType::Equipped, EInventoryChangeType::Removed};
			TestTrue(TEXT("change sequence"), Recorder->Changes == Expected);
			TestEqual(TEXT("change count"), Recorder->Changes.Num(), Expected.Num());
		});
	});

	Describe("crystal remove by index", [this]()
	{
		It("empties a filled slot and reports an empty or invalid one", [this]()
		{
			TestFalse(TEXT("empty weapon"), Inventory->RemoveCrystalFromWeapon(0));
			TestFalse(TEXT("empty ring"), Inventory->RemoveCrystalFromRing(0));
			TestFalse(TEXT("bad weapon index"), Inventory->RemoveCrystalFromWeapon(1));
			TestFalse(TEXT("bad ring index"), Inventory->RemoveCrystalFromRing(-1));

			Inventory->AttachCrystalToWeapon(WeaponId, GEAR_TEST_GEM);
			Inventory->AttachCrystalToRing(RingId, GEAR_TEST_GEM);
			TestTrue(TEXT("weapon removed"), Inventory->RemoveCrystalFromWeapon(0));
			TestTrue(TEXT("ring removed"), Inventory->RemoveCrystalFromRing(0));
			TestTrue(TEXT("weapon empty"), Inventory->Weapons[0].AttachedItem.IsEmpty());
			TestTrue(TEXT("ring empty"), Inventory->Rings[0].AttachedItem.IsEmpty());
			TestEqual(TEXT("socketed crystals are destroyed, not returned"), Crystals->GetCount(GEAR_TEST_GEM), GEAR_TEST_STACK - 2);
		});
	});
}

#endif
