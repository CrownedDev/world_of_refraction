// S-78 (roadmap G5): apparel from the trial's pool drops, owned like a found weapon, with its D-208 bonus line, kept per ER-65f

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Misc/AutomationTest.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialDrops.h"
#include "Trial/TrialLoot.h"
#include "Trial/TrialPoolLook.h"
#include "WoRTestWorld.h"

BEGIN_DEFINE_SPEC(FApparelDropSpec, "WoR.Trial.ApparelDrop", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr EItemTier DROP_TIER = EItemTier::D_Tier;
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	UApparelData *Coat = nullptr;
	UCharacterData *Data = nullptr;
	AActor *Actor = nullptr;

	// the newest owned piece of the coat's asset, if the drop gave one
	const FApparelEntry *DropCoat()
	{
		FTrialDrop Drop;
		Drop.Item = Coat;
		Drop.Tier = DROP_TIER;
		if (!TrialDrops::Grant(Actor, Drop))
		{
			return nullptr;
		}
		const TArray<FApparelEntry> &Owned = Pool->GetOwnedApparel();
		return Owned.Num() > 0 && Owned.Last().Apparel == Coat ? &Owned.Last() : nullptr;
	}
END_DEFINE_SPEC(FApparelDropSpec)

void FApparelDropSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		Coat = NewObject<UApparelData>(GetTransientPackage());
		Coat->Name = TEXT("Drop coat");
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party) || !TestNotNull(TEXT("Pool"), Pool)) return;
		Data = FWoRTestWorld::NewCharacterData();
		Data->Name = TEXT("Apparel finder");
		Party->Members.Empty();
		FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
		Member.PawnClass = ACombatCharacter::StaticClass();
		Member.CharacterData = Data;
		Actor = TestWorld->SpawnCombatant(Data);
		if (!TestNotNull(TEXT("Actor"), Actor)) return;
		FWoRTestWorld::AddComponent<UCrystalInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UEvolutionInventoryComponent>(Actor);
		UInventoryComponent *Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<ULoadoutComponent>(Actor);
		Inventory->DrawSharedGear();
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		Coat = nullptr;
		Data = nullptr;
		Actor = nullptr;
		TestWorld.Reset();
	});

	It("can drop from a trial's pool", [this]()
	{
		TestTrue(TEXT("a drop or a chest can give apparel"), TrialLoot::CanGrant(Coat));
		const FTrialDrop Drop{Coat, FCrystalId(), DROP_TIER, false};
		TestTrue(TEXT("its drop line names a piece"), TrialDrops::MakeView(Drop).bIsPiece);
	});

	It("goes to the finder at the drop's tier with its rolled bonus line", [this]()
	{
		if (!Pool || !Actor) return;
		const FApparelEntry *Found = DropCoat();
		if (!TestNotNull(TEXT("the coat is owned"), Found)) return;
		TestEqual(TEXT("at the drop's tier"), Found->Tier, DROP_TIER);
		TestTrue(TEXT("its bonus line is rolled (CL-50d)"), Found->BonusLine.IsSet());
		TestEqual(TEXT("the finder owns it"), Pool->GetGearOwner(Found->PersistentID), UPoolSubsystem::GetCharacterKey(Data));
	});

	It("in a run is a run find: kept as hub gear when worn at the end, gone when not (ER-65f)", [this]()
	{
		if (!Pool || !Actor) return;
		Pool->BeginRunLayer();
		const FApparelEntry *Worn = DropCoat();
		if (!TestNotNull(TEXT("the worn coat"), Worn)) return;
		const FGuid WornID = Worn->PersistentID;
		const FApparelEntry *Unworn = DropCoat();
		if (!TestNotNull(TEXT("the unworn coat"), Unworn)) return;
		const FGuid UnwornID = Unworn->PersistentID;
		TestTrue(TEXT("a run find is run-only"), Pool->IsRunOnly(WornID) && Pool->IsRunOnly(UnwornID));
		Pool->EndRunLayer(/*bKeepUpgrades=*/true, /*bKeepRunSockets=*/true, {WornID});
		TestNotNull(TEXT("the worn coat stays"), Pool->FindApparelInPool(WornID));
		TestTrue(TEXT("as hub gear"), Pool->IsHubGear(WornID));
		TestNull(TEXT("the unworn coat goes"), Pool->FindApparelInPool(UnwornID));
	});

	It("goes at a kept run's real end when nobody wears it, and at a quit", [this]()
	{
		if (!Pool || !Actor) return;
		for (const EPoolRunEnding Ending : {EPoolRunEnding::Kept, EPoolRunEnding::Quit})
		{
			Pool->BeginRunLayer();
			const FApparelEntry *Found = DropCoat();
			if (!TestNotNull(TEXT("the coat"), Found)) return;
			const FGuid ID = Found->PersistentID;
			Pool->CloseRun(Ending);
			TestNull(TEXT("an unworn find goes (ER-65f, ER-65b)"), Pool->FindApparelInPool(ID));
		}
	});

	It("outside a run stays", [this]()
	{
		if (!Pool || !Actor) return;
		const FApparelEntry *Found = DropCoat();
		if (!TestNotNull(TEXT("the coat"), Found)) return;
		const FGuid ID = Found->PersistentID;
		Pool->BeginRunLayer();
		Pool->EndRunLayer();
		TestNotNull(TEXT("still owned"), Pool->FindApparelInPool(ID));
	});
}

#endif
