// Q-348b

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/Mechanics/TurnStartEnergy.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"

namespace
{
	constexpr float BD_PERSIST_TEST_STRAIN = 30.0f;
}

BEGIN_DEFINE_SPEC(FBrokenDarknessPersistSpec, "WoR.Combat.BrokenDarknessPersists", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
TUniquePtr<FWoRTestWorld> TestWorld;
UPartySessionSubsystem *PartySession = nullptr;
UCharacterData *Member = nullptr;

UBrokenDarknessManager *SpawnWithManager(UCharacterData *Data)
{
	UWorld *World = TestWorld->GetWorld();
	AActor *Actor = World ? World->SpawnActor<AActor>() : nullptr;
	if (!Actor)
	{
		return nullptr;
	}
	UBrokenDarknessManager *Manager = NewObject<UBrokenDarknessManager>(Actor);
	Actor->AddInstanceComponent(Manager);
	UCharacterDataComponent *CharComp = NewObject<UCharacterDataComponent>(Actor);
	CharComp->CharacterData = Data;
	Actor->AddInstanceComponent(CharComp);
	CharComp->RegisterComponent();
	Manager->RegisterComponent();
	return Manager;
}
END_DEFINE_SPEC(FBrokenDarknessPersistSpec)

void FBrokenDarknessPersistSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world created"), TestWorld->Create());
		PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party))
		{
			return;
		}
		Party->Members.Empty();
		Member = FWoRTestWorld::NewCharacterData();
		Member->Name = TEXT("Broken");
		FPartyMember &PartyMember = Party->Members.AddDefaulted_GetRef();
		PartyMember.PawnClass = ACombatCharacter::StaticClass();
		PartyMember.CharacterData = Member;
	});

	AfterEach([this]()
	{
		PartySession = nullptr;
		Member = nullptr;
		TestWorld.Reset();
	});

	It("a member that broke spawns in Broken Darkness", [this]()
	{
		if (!TestTrue(TEXT("setup"), PartySession && Member)) return;
		PartySession->SetMemberBrokenDarkness(0, true, 0.0f);
		AActor *Pawn = TestWorld->SpawnCombatant(Member);
		const UCharacterDataComponent *Comp = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestNotNull(TEXT("spawned"), Comp)) return;
		TestTrue(TEXT("still Broken Darkness"), Comp->IsBrokenDarkness());
	});

	It("the manager stays flipped after its own BeginPlay (review)", [this]()
	{
		if (!TestTrue(TEXT("setup"), PartySession && Member)) return;
		PartySession->SetMemberBrokenDarkness(0, true, 0.0f);
		const UBrokenDarknessManager *Manager = SpawnWithManager(Member);
		if (!TestNotNull(TEXT("manager"), Manager)) return;
		TestTrue(TEXT("transformed"), Manager->IsTransformed());
	});

	It("Q-S99: a run's start EP is Darkness EP: its pool is Darkness and Darkness is castable", [this]()
	{
		if (!TestTrue(TEXT("setup"), PartySession && Member)) return;
		PartySession->SetMemberBrokenDarkness(0, true, 0.0f);
		UBrokenDarknessManager *Manager = SpawnWithManager(Member);
		if (!TestNotNull(TEXT("manager"), Manager)) return;
		AActor *Owner = Manager->GetOwner();
		TestTrue(TEXT("its pool is Darkness"), Manager->GetActivePool() == ESpellElement::Darkness);
		TestTrue(TEXT("Darkness is castable"),
				 UBrokenDarknessManager::IsElementCastable(Owner, Owner->FindComponentByClass<UCharacterDataComponent>(), Manager, ESpellElement::Darkness));
	});

	It("the run's strain survives the manager's BeginPlay (review)", [this]()
	{
		if (!TestTrue(TEXT("setup"), PartySession && Member)) return;
		PartySession->SetMemberBrokenDarkness(0, false, BD_PERSIST_TEST_STRAIN);
		const UBrokenDarknessManager *Manager = SpawnWithManager(Member);
		if (!TestNotNull(TEXT("manager"), Manager)) return;
		TestFalse(TEXT("not transformed"), Manager->IsTransformed());
		TestEqual(TEXT("its run strain"), Manager->GetAccruedStrain(), BD_PERSIST_TEST_STRAIN);
	});

	It("a member that never broke spawns as itself", [this]()
	{
		if (!TestNotNull(TEXT("setup"), Member)) return;
		AActor *Pawn = TestWorld->SpawnCombatant(Member);
		const UCharacterDataComponent *Comp = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestNotNull(TEXT("spawned"), Comp)) return;
		TestFalse(TEXT("not Broken Darkness"), Comp->IsBrokenDarkness());
	});

	It("banks the state and strain; the run's end clears only the strain", [this]()
	{
		if (!TestNotNull(TEXT("setup"), PartySession)) return;
		TestTrue(TEXT("banked"), PartySession->SetMemberBrokenDarkness(0, true, BD_PERSIST_TEST_STRAIN));
		TestFalse(TEXT("an invalid slot"), PartySession->SetMemberBrokenDarkness(5, true, 0.0f));
		const FPartyMember &Record = PartySession->GetLocalParty()->Members[0];
		TestTrue(TEXT("in Broken Darkness"), Record.bBrokenDarkness);
		TestEqual(TEXT("its strain"), Record.RunStrain, BD_PERSIST_TEST_STRAIN);
		PartySession->ClearAllMemberVitals();
		TestEqual(TEXT("the run's end clears the strain"), PartySession->GetLocalParty()->Members[0].RunStrain, 0.0f);
		TestTrue(TEXT("but not Broken Darkness"), PartySession->GetLocalParty()->Members[0].bBrokenDarkness);
		PartySession->SetMemberBrokenDarkness(0, false, 0.0f);
		TestFalse(TEXT("a revert is banked too"), PartySession->GetLocalParty()->Members[0].bBrokenDarkness);
	});

	It("S-100: its EP carries into the next fight and through a rest and a revive; the run's start and end clear it", [this]()
	{
		if (!TestTrue(TEXT("setup"), PartySession && Member)) return;
		PartySession->SetMemberBrokenDarkness(0, true, 0.0f);
		AActor *First = TestWorld->SpawnCombatant(Member);
		const UCharacterDataComponent *FirstComp = First ? First->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestNotNull(TEXT("spawned"), FirstComp) || !TestTrue(TEXT("has an EP pool"), FirstComp->MaxEP > 1)) return;
		TestEqual(TEXT("no run, no market: it starts at 0 EP"), FirstComp->CurrentEP, 0);
		const int32 Kept = FirstComp->MaxEP / 2;
		const int32 MaxHP = FirstComp->MaxHP;

		PartySession->SetMemberVitals(0, MaxHP / 2, Kept);
		const AActor *Next = TestWorld->SpawnCombatant(Member);
		const UCharacterDataComponent *NextComp = Next ? Next->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestNotNull(TEXT("next fight"), NextComp)) return;
		TestEqual(TEXT("the next fight starts on the EP the last one left"), NextComp->CurrentEP, Kept);

		PartySession->RestMembersWhere([](const FPartyMember &) { return true; });
		TestEqual(TEXT("a rest keeps its EP"), PartySession->GetLocalParty()->Members[0].CurrentEP, Kept);
		const AActor *Rested = TestWorld->SpawnCombatant(Member);
		const UCharacterDataComponent *RestedComp = Rested ? Rested->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestNotNull(TEXT("after the rest"), RestedComp)) return;
		TestEqual(TEXT("the rest refills HP"), RestedComp->CurrentHP, RestedComp->MaxHP);
		TestEqual(TEXT("but not EP"), RestedComp->CurrentEP, Kept);

		PartySession->SetMemberVitals(0, 0, Kept);
		TestEqual(TEXT("a revive"), PartySession->ReviveFallenMembers(), 1);
		TestEqual(TEXT("a revive keeps its EP too"), PartySession->GetLocalParty()->Members[0].CurrentEP, Kept);

		PartySession->SetAllMembersFull();
		TestEqual(TEXT("a run's start clears it"), PartySession->GetLocalParty()->Members[0].CurrentEP, PartyConstants::NO_CARRIED_VITALS);
		PartySession->SetMemberVitals(0, MaxHP, Kept);
		PartySession->ClearAllMemberVitals();
		TestEqual(TEXT("a run's end clears it"), PartySession->GetLocalParty()->Members[0].CurrentEP, PartyConstants::NO_CARRIED_VITALS);

		UCharacterData *Recruit = FWoRTestWorld::NewCharacterData();
		Recruit->bBrokenDarknessInnate = true;
		if (!TestTrue(TEXT("a Broken Darkness recruit joins"), PartySession->InviteRunMember(ACombatCharacter::StaticClass(), Recruit))) return;
		TestEqual(TEXT("a mid-run recruit starts at 0 EP, not the run-start share"), PartySession->GetLocalParty()->Members.Last().CurrentEP, 0);
	});

	It("S-100: items and effects give it EP, its turn start gives none, and a gain never pulls an overload down", [this]()
	{
		if (!TestTrue(TEXT("setup"), PartySession && Member)) return;
		PartySession->SetMemberBrokenDarkness(0, true, 0.0f);
		AActor *Pawn = TestWorld->SpawnCombatant(Member);
		UCharacterDataComponent *Comp = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestNotNull(TEXT("spawned"), Comp) || !TestTrue(TEXT("has an EP pool"), Comp->MaxEP > 1)) return;
		TestEqual(TEXT("starts empty"), Comp->CurrentEP, 0);
		Comp->ServerGainEnergy(1);
		TestEqual(TEXT("an item's or effect's EP lands"), Comp->CurrentEP, 1);
		TestEqual(TEXT("no turn-start refill"), TurnStartEnergy::Apply(Pawn), 0);
		TestEqual(TEXT("EP unchanged by the turn start"), Comp->CurrentEP, 1);
		Comp->ServerGainEnergy(Comp->MaxEP * 2);
		TestEqual(TEXT("a normal gain stops at Max EP"), Comp->CurrentEP, Comp->MaxEP);
		const int32 Overloaded = Comp->MaxEP + 1;
		Comp->ServerGainBrokenDarknessEnergy(1, Overloaded);
		Comp->ServerGainEnergy(1);
		TestEqual(TEXT("an overload stays"), Comp->CurrentEP, Overloaded);
	});
}

#endif
