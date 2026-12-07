// Q-190

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Components/BoxComponent.h"
#include "Memory/MemoryData.h"
#include "Memory/MemoryFragment.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	const FName MEMORY_TEST_ASSET_NAME(TEXT("Memory_SpecTest"));
	const FName MEMORY_TEST_FRAGMENT_PROPERTY(TEXT("Memory"));
	constexpr double MEMORY_TEST_MIN_REACH = 100.0;
}

BEGIN_DEFINE_SPEC(FMemoryFragmentSpec, "WoR.Memory.Fragment",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;

	static UMemoryData *NewMemory()
	{
		return NewObject<UMemoryData>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(),
															 UMemoryData::StaticClass(), MEMORY_TEST_ASSET_NAME));
	}

	AMemoryFragment *SpawnFragment(UMemoryData *Memory)
	{
		AMemoryFragment *Fragment = TestWorld->GetWorld()->SpawnActor<AMemoryFragment>(FVector::ZeroVector, FRotator::ZeroRotator);
		const FObjectPropertyBase *Property = CastField<FObjectPropertyBase>(
			AMemoryFragment::StaticClass()->FindPropertyByName(MEMORY_TEST_FRAGMENT_PROPERTY));
		if (Fragment && Property)
		{
			Property->SetObjectPropertyValue_InContainer(Fragment, Memory);
		}
		return Fragment;
	}

	AMemoryFragment *SpawnFragmentOnLoad(UMemoryData *Memory)
	{
		AMemoryFragment *Fragment = TestWorld->GetWorld()->SpawnActorDeferred<AMemoryFragment>(
			AMemoryFragment::StaticClass(), FTransform::Identity);
		const FObjectPropertyBase *Property = CastField<FObjectPropertyBase>(
			AMemoryFragment::StaticClass()->FindPropertyByName(MEMORY_TEST_FRAGMENT_PROPERTY));
		if (Fragment && Property)
		{
			Property->SetObjectPropertyValue_InContainer(Fragment, Memory);
			Fragment->FinishSpawning(FTransform::Identity);
		}
		return Fragment;
	}
END_DEFINE_SPEC(FMemoryFragmentSpec)

void FMemoryFragmentSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
	});

	AfterEach([this]()
	{
		TestWorld.Reset();
	});

	It("is picked up from its trigger's full reach, not only at its small centre (S-86)", [this]()
	{
		const AMemoryFragment *Fragment = SpawnFragment(NewMemory());
		if (!TestNotNull(TEXT("fragment"), Fragment)) return;
		const UBoxComponent *Trigger = Fragment->FindComponentByClass<UBoxComponent>();
		if (!TestNotNull(TEXT("trigger"), Trigger)) return;
		TestTrue(TEXT("the trigger keeps its full reach"), Trigger->GetScaledBoxExtent().X >= MEMORY_TEST_MIN_REACH &&
															   Trigger->GetScaledBoxExtent().Y >= MEMORY_TEST_MIN_REACH);
	});

	It("runs deep for one character, minor for another, and means nothing to the rest", [this]()
	{
		UMemoryData *Memory = NewMemory();
		UCharacterData *Lord = FWoRTestWorld::NewCharacterData();
		UCharacterData *Other = FWoRTestWorld::NewCharacterData();
		UCharacterData *Stranger = FWoRTestWorld::NewCharacterData();
		Memory->CharacterDepth.Add(Lord, EMemoryDepth::Deep);
		Memory->CharacterDepth.Add(Other, EMemoryDepth::Minor);
		TestEqual(TEXT("Deep for its lord"), Memory->GetDepthFor(Lord), EMemoryDepth::Deep);
		TestEqual(TEXT("Minor for another"), Memory->GetDepthFor(Other), EMemoryDepth::Minor);
		TestEqual(TEXT("None for the rest"), Memory->GetDepthFor(Stranger), EMemoryDepth::None);
		TestEqual(TEXT("No id: the asset's name"), Memory->GetMemoryId(), Memory->GetFName());
		TestTrue(TEXT("Debug string lists the depth"), Memory->GetMemoryString().Contains(TEXT("Deep for")));
	});

	It("adds its memory to the run and the journal once, then is gone", [this]()
	{
		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		UMemoryJournalSubsystem *Journal = TestWorld->GetSubsystem<UMemoryJournalSubsystem>();
		UMemoryData *Memory = NewMemory();
		AMemoryFragment *Fragment = SpawnFragment(Memory);
		if (!TestTrue(TEXT("Spawned"), TrialRun && Journal && Fragment && Fragment->GetMemory() == Memory)) return;

		Fragment->Interact(nullptr);
		TestTrue(TEXT("In the run"), TrialRun->GetRunMemories().Contains(Memory));
		TestTrue(TEXT("In the journal"), Journal->HasMemory(Memory));
		TestTrue(TEXT("Gone from the map"), Fragment->IsHidden());
		TestFalse(TEXT("Out of reach"), Fragment->GetActorEnableCollision());

		Fragment->Interact(nullptr);
		TestEqual(TEXT("Once in the run"), TrialRun->GetRunMemories().Num(), 1);
		TestEqual(TEXT("Once in the journal"), Journal->GetMemories().Num(), 1);
		TestFalse(TEXT("The journal refuses a repeat"), Journal->RecordMemory(Memory, EMemorySource::Fragment));
	});

	It("stays gone when the level reloads after it was taken this run", [this]()
	{
		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		AMemoryFragment *Fragment = TestWorld->GetWorld()->SpawnActorDeferred<AMemoryFragment>(
			AMemoryFragment::StaticClass(), FTransform::Identity);
		if (!TestTrue(TEXT("Spawned"), TrialRun && Fragment)) return;
		TrialRun->RecordFound(Fragment->GetFeatureId(), FText::GetEmpty());
		Fragment->FinishSpawning(FTransform::Identity);
		TestTrue(TEXT("Hidden"), Fragment->IsHidden());
		TestFalse(TEXT("Out of reach"), Fragment->GetActorEnableCollision());
	});

	It("doesn't appear in a later run once its memory is in the journal", [this]()
	{
		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		UMemoryData *Memory = NewMemory();
		AMemoryFragment *FirstRun = SpawnFragment(Memory);
		if (!TestTrue(TEXT("Spawned"), TrialRun && FirstRun)) return;
		FirstRun->Interact(nullptr);

		AMemoryFragment *LaterRun = SpawnFragmentOnLoad(Memory);
		if (!TestNotNull(TEXT("Spawned again"), LaterRun)) return;
		TestFalse(TEXT("Not found in this run"), TrialRun->HasFound(LaterRun->GetFeatureId()));
		TestTrue(TEXT("Taken"), LaterRun->IsTaken());
		TestTrue(TEXT("Not on the map"), LaterRun->IsHidden());
		TestFalse(TEXT("Out of reach"), LaterRun->GetActorEnableCollision());

		LaterRun->Interact(nullptr);
		TestEqual(TEXT("Not granted again"), TrialRun->GetRunMemories().Num(), 1);
		TestFalse(TEXT("Not recorded as found"), TrialRun->HasFound(LaterRun->GetFeatureId()));
	});

	It("stays on the map when its memory's unlock conditions aren't met", [this]()
	{
		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		UMemoryData *Memory = NewMemory();
		FMemoryCondition NotHere;
		NotHere.Kind = EMemoryConditionKind::Character;
		NotHere.Character = FWoRTestWorld::NewCharacterData();
		Memory->UnlockConditions.Add(NotHere);
		AMemoryFragment *Fragment = SpawnFragment(Memory);
		if (!TestTrue(TEXT("Spawned"), TrialRun && Fragment)) return;

		Fragment->Interact(nullptr);
		TestEqual(TEXT("No memory collected"), TrialRun->GetRunMemories().Num(), 0);
		TestFalse(TEXT("Not recorded as found"), TrialRun->HasFound(Fragment->GetFeatureId()));
		TestFalse(TEXT("Still on the map"), Fragment->IsHidden());
	});

	It("picks up nothing when no memory is set", [this]()
	{
		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		AMemoryFragment *Fragment = SpawnFragment(nullptr);
		if (!TestTrue(TEXT("Spawned"), TrialRun && Fragment)) return;
		Fragment->Interact(nullptr);
		TestEqual(TEXT("No memory collected"), TrialRun->GetRunMemories().Num(), 0);
		TestFalse(TEXT("Still on the map"), Fragment->IsHidden());
	});
}

#endif
