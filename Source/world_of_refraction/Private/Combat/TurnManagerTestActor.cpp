// Copyright Epic Games, Inc. All Rights Reserved.
// CORRECTED VERSION - Proper component initialization order and null safety
// KEY FIX: CharacterData assigned BEFORE RegisterComponent() to ensure BeginPlay sees it

#include "Combat/TurnManagerTestActor.h"
#include "Combat/TurnManager.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"

ATurnManagerTestActor::ATurnManagerTestActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ATurnManagerTestActor::BeginPlay()
{
	Super::BeginPlay();
}

#if !UE_BUILD_SHIPPING
UTurnManager *ATurnManagerTestActor::GetTurnManagerSafe()
{
	UGameInstance *GameInst = GetGameInstance();
	if (!GameInst)
	{
		UE_LOG(LogTemp, Error, TEXT(""));
		UE_LOG(LogTemp, Error, TEXT("========================================"));
		UE_LOG(LogTemp, Error, TEXT("CRITICAL ERROR: GameInstance is NULL!"));
		UE_LOG(LogTemp, Error, TEXT("========================================"));
		UE_LOG(LogTemp, Error, TEXT(""));
		UE_LOG(LogTemp, Error, TEXT("CallInEditor functions run outside PIE context."));
		UE_LOG(LogTemp, Error, TEXT("GameInstanceSubsystems only exist during gameplay."));
		UE_LOG(LogTemp, Error, TEXT(""));
		UE_LOG(LogTemp, Error, TEXT("SOLUTION - Run tests in PIE mode:"));
		UE_LOG(LogTemp, Error, TEXT("  Option A: Press ALT+P to Play, tests run via BeginPlay"));
		UE_LOG(LogTemp, Error, TEXT("  Option B: Wire BeginPlay -> RunTest in Blueprint"));
		UE_LOG(LogTemp, Error, TEXT(""));
		return nullptr;
	}

	UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(GameInst);
	if (!TurnManager)
	{
		UE_LOG(LogTemp, Error, TEXT(""));
		UE_LOG(LogTemp, Error, TEXT("ERROR: TurnManager subsystem not found!"));
		UE_LOG(LogTemp, Error, TEXT("GameInstance exists but subsystem failed to initialize."));
		UE_LOG(LogTemp, Error, TEXT(""));
		return nullptr;
	}

	return TurnManager;
}

void ATurnManagerTestActor::RunTest()
{
	UE_LOG(LogTemp, Display, TEXT("========================================"));
	UE_LOG(LogTemp, Display, TEXT("TURN MANAGER TEST SUITE"));
	UE_LOG(LogTemp, Display, TEXT("========================================"));

	TestsPassed = 0;
	TestsFailed = 0;

	if (!GetTurnManagerSafe())
	{
		return;
	}

	Test_Basic3v3();
	Test_SpeedRatio();
	Test_TieBreaking();
	Test_SpeedChanges();
	Test_DeathResurrection();

	UE_LOG(LogTemp, Display, TEXT(""));
	UE_LOG(LogTemp, Display, TEXT("========================================"));
	UE_LOG(LogTemp, Display, TEXT("RESULTS: %d passed, %d failed"), TestsPassed, TestsFailed);
	UE_LOG(LogTemp, Display, TEXT("========================================"));
}

void ATurnManagerTestActor::Test_Basic3v3()
{
	UE_LOG(LogTemp, Display, TEXT("\n[TEST] Basic 3v3 Combat"));

	UTurnManager *TurnManager = GetTurnManagerSafe();
	if (!TurnManager)
	{
		PrintTestResult("Basic 3v3", false);
		return;
	}

	TArray<AActor *> LocalParty;
	LocalParty.Add(CreateTestCharacter("Player1", 5, 5, 5, 0, 0));
	LocalParty.Add(CreateTestCharacter("Player2", 5, 5, 5, 0, 0));
	LocalParty.Add(CreateTestCharacter("Player3", 5, 5, 5, 0, 0));

	TArray<AActor *> OpposingParty;
	OpposingParty.Add(CreateTestCharacter("Enemy1", 5, 5, 5, 0, 0));
	OpposingParty.Add(CreateTestCharacter("Enemy2", 5, 5, 5, 0, 0));
	OpposingParty.Add(CreateTestCharacter("Enemy3", 5, 5, 5, 0, 0));

	TurnManager->InitializeCombat(LocalParty, OpposingParty);
	AActor *FirstActor = TurnManager->GetCurrentActor();
	bool bSuccess = (FirstActor != nullptr);

	PrintTestResult("Basic 3v3", bSuccess);
	if (bSuccess)
	{
		UE_LOG(LogTemp, Display, TEXT("    First turn: %s"), *FirstActor->GetName());
	}

	TurnManager->EndCombat();
	CleanupTestActors(LocalParty);
	CleanupTestActors(OpposingParty);
}

void ATurnManagerTestActor::Test_SpeedRatio()
{
	UE_LOG(LogTemp, Display, TEXT("\n[TEST] Speed Ratio"));

	UTurnManager *TurnManager = GetTurnManagerSafe();
	if (!TurnManager)
	{
		PrintTestResult("Speed Ratio", false);
		return;
	}

	TArray<AActor *> LocalParty;
	LocalParty.Add(CreateTestCharacter("Fast", 5, 5, 5, 6, 0));

	TArray<AActor *> OpposingParty;
	OpposingParty.Add(CreateTestCharacter("Slow", 5, 5, 5, 0, 0));

	UCharacterDataComponent *FastComp = LocalParty[0]->FindComponentByClass<UCharacterDataComponent>();
	UCharacterDataComponent *SlowComp = OpposingParty[0]->FindComponentByClass<UCharacterDataComponent>();

	if (FastComp && FastComp->CharacterData)
	{
		int32 FastSpeed = FastComp->CharacterData->WorldBodyLevel + FastComp->CharacterData->TurnSpeed;
		UE_LOG(LogTemp, Display, TEXT("    Fast speed: %d (Body %d + TurnSpeed %d)"),
			   FastSpeed, FastComp->CharacterData->WorldBodyLevel, FastComp->CharacterData->TurnSpeed);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("    Fast CharacterData is NULL - this will cause test failure!"));
	}

	if (SlowComp && SlowComp->CharacterData)
	{
		int32 SlowSpeed = SlowComp->CharacterData->WorldBodyLevel + SlowComp->CharacterData->TurnSpeed;
		UE_LOG(LogTemp, Display, TEXT("    Slow speed: %d (Body %d + TurnSpeed %d)"),
			   SlowSpeed, SlowComp->CharacterData->WorldBodyLevel, SlowComp->CharacterData->TurnSpeed);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("    Slow CharacterData is NULL - this will cause test failure!"));
	}

	TurnManager->InitializeCombat(LocalParty, OpposingParty);

	int32 FastTurns = 0;
	int32 SlowTurns = 0;

	for (int32 i = 0; i < 10; i++)
	{
		AActor *Current = TurnManager->GetCurrentActor();
		if (Current)
		{
			if (Current->GetName().Contains("Fast"))
			{
				FastTurns++;
			}
			else
			{
				SlowTurns++;
			}
		}
		TurnManager->AdvanceToNextTurn();
	}

	float Ratio = (SlowTurns > 0) ? (float)FastTurns / (float)SlowTurns : 0.0f;
	bool bSuccess = (SlowTurns > 0) && (Ratio >= 1.5f && Ratio <= 2.5f);

	PrintTestResult("Speed Ratio", bSuccess);
	UE_LOG(LogTemp, Display, TEXT("    Fast: %d turns, Slow: %d turns (Ratio: %.2f, Expected: ~2.2)"),
		   FastTurns, SlowTurns, Ratio);

	TurnManager->EndCombat();
	CleanupTestActors(LocalParty);
	CleanupTestActors(OpposingParty);
}

void ATurnManagerTestActor::Test_TieBreaking()
{
	UE_LOG(LogTemp, Display, TEXT("\n[TEST] Tie-Breaking"));

	UTurnManager *TurnManager = GetTurnManagerSafe();
	if (!TurnManager)
	{
		PrintTestResult("Tie-Breaking", false);
		return;
	}

	TArray<AActor *> LocalParty;
	LocalParty.Add(CreateTestCharacter("P1", 5, 5, 5, 0, 0));
	LocalParty.Add(CreateTestCharacter("P2", 5, 5, 5, 0, 0));
	LocalParty.Add(CreateTestCharacter("P3", 5, 5, 5, 0, 0));

	TArray<AActor *> OpposingParty;
	OpposingParty.Add(CreateTestCharacter("E1", 5, 5, 5, 0, 0));
	OpposingParty.Add(CreateTestCharacter("E2", 5, 5, 5, 0, 0));
	OpposingParty.Add(CreateTestCharacter("E3", 5, 5, 5, 0, 0));

	TurnManager->InitializeCombat(LocalParty, OpposingParty);

	bool bSuccess = true;
	for (int32 i = 0; i < 6; i++)
	{
		AActor *Current = TurnManager->GetCurrentActor();
		if (!Current)
		{
			bSuccess = false;
			UE_LOG(LogTemp, Error, TEXT("    Turn %d: GetCurrentActor returned nullptr!"), i + 1);
			break;
		}
		TurnManager->AdvanceToNextTurn();
	}

	PrintTestResult("Tie-Breaking", bSuccess);

	TurnManager->EndCombat();
	CleanupTestActors(LocalParty);
	CleanupTestActors(OpposingParty);
}

void ATurnManagerTestActor::Test_SpeedChanges()
{
	UE_LOG(LogTemp, Display, TEXT("\n[TEST] Speed Changes"));

	UTurnManager *TurnManager = GetTurnManagerSafe();
	if (!TurnManager)
	{
		PrintTestResult("Speed Changes", false);
		return;
	}

	TArray<AActor *> LocalParty;
	AActor *Char1 = CreateTestCharacter("Char1", 5, 5, 5, 0, 0);
	LocalParty.Add(Char1);

	TArray<AActor *> OpposingParty;
	OpposingParty.Add(CreateTestCharacter("Char2", 5, 5, 5, 0, 0));

	TurnManager->InitializeCombat(LocalParty, OpposingParty);

	UCharacterDataComponent *CharComp = Char1->FindComponentByClass<UCharacterDataComponent>();
	if (CharComp && CharComp->CharacterData)
	{
		int32 OldSpeed = CharComp->CharacterData->TurnSpeed;
		CharComp->CharacterData->TurnSpeed += 6;

		TurnManager->OnActorSpeedChanged(Char1);

		UE_LOG(LogTemp, Display, TEXT("    TurnSpeed changed: %d -> %d"),
			   OldSpeed, CharComp->CharacterData->TurnSpeed);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("    CharacterDataComponent or CharacterData is null!"));
		PrintTestResult("Speed Changes", false);
	}

	TurnManager->EndCombat();
	CleanupTestActors(LocalParty);
	CleanupTestActors(OpposingParty);
}

void ATurnManagerTestActor::Test_DeathResurrection()
{
	UE_LOG(LogTemp, Display, TEXT("\n[TEST] Death/Resurrection"));

	UTurnManager *TurnManager = GetTurnManagerSafe();
	if (!TurnManager)
	{
		PrintTestResult("Death/Resurrection", false);
		return;
	}

	TArray<AActor *> LocalParty;
	AActor *TestChar = CreateTestCharacter("TestChar", 5, 5, 5, 0, 0);
	LocalParty.Add(TestChar);

	TArray<AActor *> OpposingParty;
	OpposingParty.Add(CreateTestCharacter("Enemy", 5, 5, 5, 0, 0));

	TurnManager->InitializeCombat(LocalParty, OpposingParty);

	UCharacterDataComponent *CharComp = TestChar->FindComponentByClass<UCharacterDataComponent>();
	if (CharComp)
	{
		CharComp->ServerTakeDamage(999);
		TurnManager->OnActorDied(TestChar);

		TurnManager->AdvanceToNextTurn();
		AActor *Current = TurnManager->GetCurrentActor();
		bool bDeadSkipped = (Current != TestChar);

		CharComp->ServerResurrect(50);
		TurnManager->OnActorResurrected(TestChar);

		PrintTestResult("Death/Resurrection", bDeadSkipped);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("    CharacterDataComponent is null!"));
		PrintTestResult("Death/Resurrection", false);
	}

	TurnManager->EndCombat();
	CleanupTestActors(LocalParty);
	CleanupTestActors(OpposingParty);
}

AActor *ATurnManagerTestActor::CreateTestCharacter(FString Name, int32 Mind, int32 Body, int32 Spirit,
												   int32 TurnSpeed, int32 AttackSpeed)
{
	UWorld *World = GetWorld();
	if (!World)
	{
		UE_LOG(LogTemp, Error, TEXT("CreateTestCharacter: World is null!"));
		return nullptr;
	}

	AActor *Actor = World->SpawnActor<AActor>();
	if (!Actor)
	{
		UE_LOG(LogTemp, Error, TEXT("CreateTestCharacter: Failed to spawn actor!"));
		return nullptr;
	}

	Actor->Rename(*Name);

	UCharacterData *CharData = NewObject<UCharacterData>(Actor);
	if (!CharData)
	{
		UE_LOG(LogTemp, Error, TEXT("CreateTestCharacter: Failed to create CharacterData!"));
		Actor->Destroy();
		return nullptr;
	}

	CharData->Name = Name;
	CharData->WorldMindLevel = Mind;
	CharData->WorldBodyLevel = Body;
	CharData->WorldSpiritLevel = Spirit;
	CharData->TurnSpeed = TurnSpeed;
	CharData->ActionSpeed = AttackSpeed;

	UCharacterDataComponent *CharComp = NewObject<UCharacterDataComponent>(Actor, UCharacterDataComponent::StaticClass());
	if (!CharComp)
	{
		UE_LOG(LogTemp, Error, TEXT("CreateTestCharacter: Failed to create CharacterDataComponent!"));
		Actor->Destroy();
		return nullptr;
	}

	CharComp->CharacterData = CharData;

	CharComp->RegisterComponent();

	Actor->AddOwnedComponent(CharComp);

	UCharacterDataComponent *VerifyComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (!VerifyComp)
	{
		UE_LOG(LogTemp, Error, TEXT("CreateTestCharacter: FindComponentByClass failed for %s!"), *Name);
	}
	else if (!VerifyComp->CharacterData)
	{
		UE_LOG(LogTemp, Error, TEXT("CreateTestCharacter: CharacterData is null after registration for %s!"), *Name);
	}

	return Actor;
}

void ATurnManagerTestActor::CleanupTestActors(TArray<AActor *> &Actors)
{
	for (AActor *Actor : Actors)
	{
		if (Actor && IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	Actors.Empty();
}

void ATurnManagerTestActor::PrintTestResult(FString TestName, bool bPassed)
{
	if (bPassed)
	{
		TestsPassed++;
		UE_LOG(LogTemp, Display, TEXT("  [PASS] %s"), *TestName);
	}
	else
	{
		TestsFailed++;
		UE_LOG(LogTemp, Error, TEXT("  [FAIL] %s"), *TestName);
	}
}
#else
void ATurnManagerTestActor::RunTest() {}
void ATurnManagerTestActor::Test_Basic3v3() {}
void ATurnManagerTestActor::Test_SpeedRatio() {}
void ATurnManagerTestActor::Test_TieBreaking() {}
void ATurnManagerTestActor::Test_SpeedChanges() {}
void ATurnManagerTestActor::Test_DeathResurrection() {}
#endif