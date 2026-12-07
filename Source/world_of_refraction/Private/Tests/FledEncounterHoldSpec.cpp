// S-83c

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Combat/Encounter/EncounterComponent.h"
#include "Components/SphereComponent.h"
#include "Trial/TrialRunSubsystem.h"

BEGIN_DEFINE_SPEC(FFledEncounterHoldSpec, "WoR.Trial.FledHold", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FFledEncounterHoldSpec)

void FFledEncounterHoldSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
	});

	AfterEach([this]() { TestWorld.Reset(); });

	It("holds a fled encounter's walk-in until the player steps out of its reach, then lets it start a fight again", [this]()
	{
		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		AActor *Camp = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData(), /*bAIControlled=*/true);
		UCharacterData *PlayerData = FWoRTestWorld::NewCharacterData();
		PlayerData->Origin = ECharacterOrigin::Player;
		AActor *Player = TestWorld->SpawnCombatant(PlayerData);
		if (!TestTrue(TEXT("trial run, camp and player"), TrialRun && Camp && Player)) return;
		UEncounterComponent *Encounter = FWoRTestWorld::AddComponent<UEncounterComponent>(Camp);
		USphereComponent *Reach = FWoRTestWorld::AddComponent<USphereComponent>(Camp);
		const FName Id = Encounter->GetEncounterId();

		TrialRun->SetPendingEncounterSources({Id});
		TrialRun->MarkPendingEncountersFled();
		TestTrue(TEXT("fleeing holds its walk-in"), TrialRun->IsWalkInHeld(Id));
		Encounter->HandleOverlap(Reach, Player, nullptr, INDEX_NONE, false, FHitResult());
		TestFalse(TEXT("back in its reach after the reload: no fight"), Encounter->bTriggered);
		Encounter->HandleEndOverlap(Reach, Player, nullptr, INDEX_NONE);
		TestFalse(TEXT("stepping out lets it start a fight again"), TrialRun->IsWalkInHeld(Id));

		TrialRun->MarkPendingEncountersFled();
		Encounter->ReleaseFledHoldIfOutside();
		TestFalse(TEXT("a fled encounter the player isn't in once the map is up holds nothing back"), TrialRun->IsWalkInHeld(Id));
	});
}

#endif
