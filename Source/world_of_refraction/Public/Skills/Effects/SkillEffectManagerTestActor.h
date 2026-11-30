// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkillEffectManagerTestActor.generated.h"

class USkillEffectManager;
class UCharacterDataComponent;

/**
 * ASkillEffectManagerTestActor
 *
 * Automated test suite for SkillEffectManager.
 * Place in level and use context menu to run tests.
 *
 * Test Coverage:
 * - Effect application (new, stack, refresh)
 * - Effect removal (by ID, type, category)
 * - Turn processing (start, end, duration tick)
 * - Conditional triggers (HP threshold, events)
 * - Stacking rules (max stacks, refresh behavior)
 * - Query functions (counts, has effect, stat totals)
 *
 * OBSOLETE (B-350, D-140): a legacy test actor; delete in the editor step of docs/PIE/B-350.md, not blind.
 *  Content/Testing/BP_Test_StatusEffectManager may subclass it (DefaultEngine.ini redirects StatusEffectManagerTestActor here); WoR.Effects.* specs plus WoR.Effects.Removal cover its cases. */
UCLASS()
class WORLD_OF_REFRACTION_API ASkillEffectManagerTestActor : public AActor
{
	GENERATED_BODY()

public:
	ASkillEffectManagerTestActor();

	virtual void BeginPlay() override;

	/** Run all tests */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests")
	void RunAllTests();

	/** Auto-run tests on BeginPlay */
	UPROPERTY(EditAnywhere, Category = "Skill Effect Tests")
	bool bAutoRunTests = false;

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_ApplyEffect();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_StackingBehavior();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_DurationRefresh();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_RemoveByID();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_RemoveByType();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_RemoveAllBuffs();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_RemoveAllDebuffs();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_StartOfTurnProcessing();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_EndOfTurnProcessing();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_DOTDamage();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_DurationExpiration();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_ConditionalTrigger();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_PermanentEffects();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_StatModifierQuery();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_SourceTracking();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_PhysicalDamageEffects();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Skill Effect Tests|Individual")
	void Test_SpeedBuffTurnManagerNotification();

private:

	USkillEffectManager *GetSkillEffectManager();

	AActor *CreateTestActor(const FString &Name, int32 HP = 100, int32 EP = 50);

	void CleanupTestActors();

	int32 TestsPassed = 0;
	int32 TestsFailed = 0;

	int32 TestActorCounter = 0;

	/** Spawned test actors for cleanup */
	UPROPERTY()
	TArray<AActor *> SpawnedTestActors;

	void LogTestResult(const FString &TestName, bool bPassed, const FString &Details = TEXT(""));

	bool AssertTrue(bool Condition, const FString &Message);
	bool AssertEqual(int32 Expected, int32 Actual, const FString &Message);
	bool AssertEqualFloat(float Expected, float Actual, const FString &Message, float Tolerance = 0.01f);
};