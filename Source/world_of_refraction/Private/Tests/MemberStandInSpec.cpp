// S-61

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Inventory/GearGive.h"
#include "Inventory/InventoryComponent.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Player/WoRGameModeBase.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/LevelDropPlacement.h"

namespace
{
	constexpr int32 STAND_IN_PARTY_SIZE = 3;
	constexpr int32 STAND_IN_COMPANIONS = STAND_IN_PARTY_SIZE - 1;
}

BEGIN_DEFINE_SPEC(FMemberStandInSpec, "WoR.Party.MemberStandIns", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UParty *Party = nullptr;
	TArray<TObjectPtr<ACombatCharacter>> StandIns;

	UInventoryComponent *FindPage(int32 Slot) const
	{
		return WoRGive::FindMemberInventory(TestWorld->GetWorld(), UPoolSubsystem::GetCharacterKey(Party->Members[Slot]));
	}
END_DEFINE_SPEC(FMemberStandInSpec)

void FMemberStandInSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party)) return;
		Party->Members.Empty();
		for (int32 Index = 0; Index < STAND_IN_PARTY_SIZE; ++Index)
		{
			UCharacterData *Data = FWoRTestWorld::NewCharacterData();
			Data->Name = FString::Printf(TEXT("Stand-in member %d"), Index);
			FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
			Member.PawnClass = ACombatCharacter::StaticClass();
			Member.CharacterData = Data;
			Member.MemberId = FGuid::NewGuid();
		}
	});

	AfterEach([this]()
	{
		StandIns.Empty();
		Party = nullptr;
		TestWorld.Reset();
	});

	It("S-61: each member but the leader gets a hidden stand-in, so its menu page finds its inventory", [this]()
	{
		if (!Party) return;
		TestNull(TEXT("Before: a companion's page finds nothing (This character isn't here.)"), FindPage(1));
		AWoRGameModeBase::SyncMemberStandIns(*TestWorld->GetWorld(), StandIns);
		TestEqual(TEXT("One stand-in per companion"), StandIns.Num(), STAND_IN_COMPANIONS);
		TestNull(TEXT("The leader gets none: its own pawn stands for it"), FindPage(0));
		for (int32 Slot = 1; Slot < STAND_IN_PARTY_SIZE; ++Slot)
		{
			const UInventoryComponent *Inventory = FindPage(Slot);
			if (!TestNotNull(FString::Printf(TEXT("Companion %d's page finds its inventory"), Slot), Inventory)) continue;
			const AActor *StandIn = Inventory->GetOwner();
			TestTrue(TEXT("The stand-in is hidden"), StandIn->IsHidden());
			TestFalse(TEXT("The stand-in blocks nothing"), StandIn->GetActorEnableCollision());
			TestNull(TEXT("No AI drives it"), Cast<APawn>(StandIn)->GetController());
		}
	});

	It("S-61: syncing again adds no second stand-in", [this]()
	{
		if (!Party) return;
		AWoRGameModeBase::SyncMemberStandIns(*TestWorld->GetWorld(), StandIns);
		AWoRGameModeBase::SyncMemberStandIns(*TestWorld->GetWorld(), StandIns);
		TestEqual(TEXT("Still one per companion"), StandIns.Num(), STAND_IN_COMPANIONS);
	});

	It("S-63: a look-alike of a companion (a hub recruit, no member id) doesn't take its place", [this]()
	{
		if (!Party) return;
		AActor *LookAlike = TestWorld->SpawnCombatant(Party->Members[1].CharacterData);
		if (!TestNotNull(TEXT("Look-alike spawned"), LookAlike)) return;
		FWoRTestWorld::AddComponent<UInventoryComponent>(LookAlike);
		TestNotNull(TEXT("Before: the page falls back to the look-alike"), FindPage(1));
		AWoRGameModeBase::SyncMemberStandIns(*TestWorld->GetWorld(), StandIns);
		TestEqual(TEXT("Still one stand-in per companion"), StandIns.Num(), STAND_IN_COMPANIONS);
		const UInventoryComponent *Page = FindPage(1);
		TestTrue(TEXT("The page finds the stand-in, not the look-alike"), Page && Page->GetOwner() != LookAlike);
		const UCharacterDataComponent *Body = WoRLevelDrops::FindSpawnedMember(TestWorld->GetWorld(), Party->Members[1]);
		TestTrue(TEXT("S-64: its live levels (budget, stat print) read the stand-in too"), Body && Body->GetOwner() != LookAlike);
	});

	It("S-61: a member who leaves the party loses its stand-in", [this]()
	{
		if (!Party) return;
		AWoRGameModeBase::SyncMemberStandIns(*TestWorld->GetWorld(), StandIns);
		const FPartyMember Leaving = Party->Members.Last();
		Party->Members.RemoveAt(Party->Members.Num() - 1);
		AWoRGameModeBase::SyncMemberStandIns(*TestWorld->GetWorld(), StandIns);
		TestEqual(TEXT("One stand-in left"), StandIns.Num(), STAND_IN_COMPANIONS - 1);
		TestNull(TEXT("The leaver's page finds nothing"), WoRGive::FindMemberInventory(TestWorld->GetWorld(), UPoolSubsystem::GetCharacterKey(Leaving)));
		TestNotNull(TEXT("The one who stayed still has its page"), FindPage(1));
	});
}

#endif
