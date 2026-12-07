// D-291, S-23

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/PlayerBuild.h"
#include "Character/CombatCharacter.h"
#include "Hub/PortalShop.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Save/WoRSaveTypes.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr int32 EMPTY_SPEC_SEED = 291;
	constexpr int32 EMPTY_SPEC_KEPT_BODY = 2;
	constexpr int32 EMPTY_SPEC_BOUGHT_MIND = 1;

	// S-97: a recruit's data built from its picks (WoRPlayerBuild::IsBuilt), the only object that stands in for another of its name
	UCharacterData *NewBuiltData(const FString &Name)
	{
		const FName ObjectName = MakeUniqueObjectName(GetTransientPackage(), UCharacterData::StaticClass(), FName(WoRPlayerBuild::BUILT_NAME));
		UCharacterData *Data = NewObject<UCharacterData>(GetTransientPackage(), ObjectName);
		Data->Name = Name;
		return Data;
	}
}

BEGIN_DEFINE_SPEC(FPartyEmptiesInHubSpec, "WoR.Party.EmptiesInHub", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPartySessionSubsystem *PartySession = nullptr;
	UTrialRunSubsystem *Run = nullptr;
	UParty *Party = nullptr;
	UCharacterData *Leader = nullptr;
	UCharacterData *Companion = nullptr;
	UCharacterData *Second = nullptr;

	FPartyMember &AddMember(UCharacterData *Data)
	{
		FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
		Member.PawnClass = ACombatCharacter::StaticClass();
		Member.CharacterData = Data;
		Member.MemberId = FGuid::NewGuid();
		return Member;
	}

	bool InviteAgain(UCharacterData *Data)
	{
		return PartySession->InviteMemberWithData(ACombatCharacter::StaticClass(), Data);
	}
END_DEFINE_SPEC(FPartyEmptiesInHubSpec)

void FPartyEmptiesInHubSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world"), TestWorld->Create());
		PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestTrue(TEXT("party and run"), Party && Run)) return;
		Leader = FWoRTestWorld::NewCharacterData();
		Companion = FWoRTestWorld::NewCharacterData();
		Second = FWoRTestWorld::NewCharacterData();
		AddMember(Leader);
		AddMember(Companion).KeptBody = EMPTY_SPEC_KEPT_BODY;
		AddMember(Second);
	});

	AfterEach([this]()
	{
		PartySession = nullptr;
		Run = nullptr;
		Party = nullptr;
		TestWorld.Reset();
	});

	It("leaves only the leader in the party at a run's end, the companions on the bench", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), EMPTY_SPEC_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		Run->SettleRunAsQuit(/*bTravelIfAway=*/false);
		TestEqual(TEXT("one member"), Party->Members.Num(), 1);
		TestTrue(TEXT("the leader stays"), Party->Members.Num() == 1 && Party->Members[0].CharacterData == Leader);
		TestEqual(TEXT("two on the bench"), Party->Bench.Num(), 2);
	});

	It("drops a run-only recruit instead of benching it", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		AddMember(FWoRTestWorld::NewCharacterData()).bRunOnly = true;
		PartySession->DismissRunMembers();
		PartySession->EmptyToLeader();
		TestEqual(TEXT("the recruit is not benched"), Party->Bench.Num(), 2);
	});

	It("brings a picked-again companion back as it was", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		const FGuid CompanionId = Party->Members[1].MemberId;
		PartySession->EmptyToLeader();
		if (!TestTrue(TEXT("invited again"), InviteAgain(Companion))) return;
		const FPartyMember &Back = Party->Members.Last();
		TestTrue(TEXT("same member, same kept levels"), Back.CharacterData == Companion && Back.MemberId == CompanionId && Back.KeptBody == EMPTY_SPEC_KEPT_BODY);
		TestEqual(TEXT("off the bench"), Party->Bench.Num(), 1);
	});

	It("S-92: brings a companion back off the bench when it comes as another data object of the same name, not as a second member", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		Companion->Name = TEXT("Lord");
		const FGuid CompanionId = Party->Members[1].MemberId;
		PartySession->EmptyToLeader();
		UCharacterData *OtherAsset = FWoRTestWorld::NewCharacterData();
		OtherAsset->Name = Companion->Name;
		TestTrue(TEXT("S-97: another asset of the same name is another character"), InviteAgain(OtherAsset) && Party->Members.Last().MemberId != CompanionId && Party->Bench.Num() == 2);
		PartySession->DismissMember(Party->Members.Num() - 1);
		UCharacterData *SameNameBuilt = NewBuiltData(Companion->Name);
		if (!TestTrue(TEXT("invited again"), InviteAgain(SameNameBuilt))) return;
		TestTrue(TEXT("the same member, its kept levels"), Party->Members.Last().MemberId == CompanionId && Party->Members.Last().KeptBody == EMPTY_SPEC_KEPT_BODY);
		PartySession->EmptyToLeader();
		TestEqual(TEXT("benched again: Second, the other asset and the Lord, three on the bench, not four"), Party->Bench.Num(), 3);
		UCharacterData *Unnamed = FWoRTestWorld::NewCharacterData();
		TestEqual(TEXT("precondition: both keep the default name"), Unnamed->Name, Second->Name);
		TestTrue(TEXT("a default-named character takes no other default-named entry"), InviteAgain(Unnamed) && Party->Members.Last().MemberId != CompanionId && Party->Bench.Num() == 3);
	});

	It("benches a companion dismissed in the hub", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		TestTrue(TEXT("dismissed"), PartySession->DismissMember(1));
		TestTrue(TEXT("on the bench with its levels"), Party->Bench.Num() == 1 && Party->Bench[0].KeptBody == EMPTY_SPEC_KEPT_BODY);
	});

	It("S-90: a member benched twice (still on the bench and in the party) has one bench entry; the print shows its id", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		const FGuid CompanionId = Party->Members[1].MemberId;
		Party->Bench.Add(Party->Members[1]);
		AddExpectedError(TEXT("already on the bench"), EAutomationExpectedErrorFlags::Contains, 1);
		PartySession->EmptyToLeader();
		TestEqual(TEXT("two on the bench, not three"), Party->Bench.Num(), 2);
		TestTrue(TEXT("the print names the id"), PartySession->GetPartyStateString().Contains(CompanionId.ToString(EGuidFormats::Short)));
	});

	It("saves the bench apart from the party", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		PartySession->EmptyToLeader();
		const FSavedParty Saved = USaveSubsystem::CaptureParty(Party, /*bKeepVitals=*/false);
		PartySession->ForgetLocalParty();
		if (!TestTrue(TEXT("restored"), USaveSubsystem::RestoreParty(Saved, *PartySession))) return;
		const UParty *Restored = PartySession->GetLocalParty();
		TestTrue(TEXT("leader in the party, two on the bench"), Restored && Restored->Members.Num() == 1 && Restored->Bench.Num() == 2);
		TestTrue(TEXT("kept levels through the save"), Restored && Restored->Bench.ContainsByPredicate([](const FPartyMember &Benched) { return Benched.KeptBody == EMPTY_SPEC_KEPT_BODY; }));
	});

	It("S-93: a save holding one companion benched twice loads it once, the entry with more kept levels; a copy and a default name stay", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		Companion->Name = TEXT("Lord");
		PartySession->EmptyToLeader();
		const int32 LordIndex = Party->Bench.IndexOfByPredicate([this](const FPartyMember &Benched) { return Benched.CharacterData == Companion; });
		const int32 SecondIndex = Party->Bench.IndexOfByPredicate([this](const FPartyMember &Benched) { return Benched.CharacterData == Second; });
		if (!TestTrue(TEXT("both benched"), LordIndex != INDEX_NONE && SecondIndex != INDEX_NONE)) return;
		FPartyMember Double = Party->Bench[LordIndex];
		Double.CharacterData = NewBuiltData(Companion->Name);
		Double.MemberId = FGuid::NewGuid();
		Double.KeptBody = EMPTY_SPEC_KEPT_BODY + 1;
		const FGuid DoubleId = Double.MemberId;
		Party->Bench.Add(Double);
		FPartyMember Copy = Double;
		Copy.MemberId = FGuid::NewGuid();
		Copy.bKeyedByMember = true;
		Party->Bench.Add(Copy);
		FPartyMember DefaultNamed = Party->Bench[SecondIndex];
		DefaultNamed.CharacterData = FWoRTestWorld::NewCharacterData();
		DefaultNamed.MemberId = FGuid::NewGuid();
		Party->Bench.Add(DefaultNamed);
		FPartyMember OtherAsset = Party->Bench[LordIndex];
		OtherAsset.CharacterData = FWoRTestWorld::NewCharacterData();
		OtherAsset.CharacterData->Name = Companion->Name;
		OtherAsset.MemberId = FGuid::NewGuid();
		const FGuid OtherAssetId = OtherAsset.MemberId;
		Party->Bench.Add(OtherAsset);
		const FSavedParty Saved = USaveSubsystem::CaptureParty(Party, /*bKeepVitals=*/false);
		PartySession->ForgetLocalParty();
		AddExpectedError(TEXT("was on the bench twice"), EAutomationExpectedErrorFlags::Contains, 1);
		if (!TestTrue(TEXT("restored"), USaveSubsystem::RestoreParty(Saved, *PartySession))) return;
		const UParty *Restored = PartySession->GetLocalParty();
		if (!TestNotNull(TEXT("restored party"), Restored)) return;
		TestEqual(TEXT("one Lord, the copy, two default-named, S-97 the other asset named Lord: five on the bench, not six"), Restored->Bench.Num(), 5);
		TestTrue(TEXT("S-97: the other asset of the same name stays"), Restored->Bench.ContainsByPredicate([OtherAssetId](const FPartyMember &Benched) { return Benched.MemberId == OtherAssetId; }));
		TestTrue(TEXT("the Lord kept is the one with more kept levels, in the first entry's place"), Restored->Bench.IsValidIndex(LordIndex) && Restored->Bench[LordIndex].MemberId == DoubleId && Restored->Bench[LordIndex].KeptBody == EMPTY_SPEC_KEPT_BODY + 1);
	});

	It("keeps a benched companion's portal buys for its next run", [this]()
	{
		if (!TestNotNull(TEXT("party"), Party)) return;
		const FName CompanionKey = UPoolSubsystem::GetCharacterKey(Party->Members[1]);
		const FName LeaderKey = UPoolSubsystem::GetCharacterKey(Party->Members[0]);
		PartySession->DismissMember(1);
		Run->EditPortalBuys(CompanionKey).Mind = EMPTY_SPEC_BOUGHT_MIND;
		Run->EditPortalBuys(LeaderKey).Mind = EMPTY_SPEC_BOUGHT_MIND;
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), EMPTY_SPEC_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		Run->SettleRunAsQuit(/*bTravelIfAway=*/false);
		TestNull(TEXT("the leader ran: its buys are spent"), Run->GetPortalBuys(LeaderKey));
		const FPortalBuys *Waiting = Run->GetPortalBuys(CompanionKey);
		TestTrue(TEXT("the benched companion's buys wait"), Waiting && Waiting->Mind == EMPTY_SPEC_BOUGHT_MIND);
	});
}

#endif
