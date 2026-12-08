
#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"
#include "Balance/BalanceSimTypes.h"

class ACombatOrchestrator;
class FWoRTestWorld;
class UBalanceSimRecorder;
class UCharacterData;

class FBalanceSimRunner
{
public:
	static constexpr int32 FIGHT_TICK_CAP = 6000;
	/** S-91: a real enemy's skills wait out their presentation timers (no meshes or montages headless), up to 8s an action. */
	static constexpr int32 REAL_ENEMY_FIGHT_TICK_CAP = 200000;

	FBalanceSimRunner();
	~FBalanceSimRunner();

	bool Begin();

	void End();

	void SetUseGAS(bool bEnabled);
	bool UsesGAS() const { return bUseGAS; }

	FBalanceFightRecord RunFight(const FBalanceMatchup &Matchup, int32 Seed);

	TArray<FBalanceFightRecord> RunMatchup(const FBalanceMatchup &Matchup, int32 Fights, int32 BaseSeed);

private:
	AActor *SpawnArchetype(const FBalanceArchetype &Archetype);
	/** S-148: a valid PartyMemberId seats it as that session-party member, which draws its starting gear from the pool as in the hub. */
	AActor *SpawnRealEnemy(UCharacterData *Data, bool bRollKit, int32 Seed, const FGuid &PartyMemberId = FGuid());
	void ApplyEnemyStrength(AActor *Enemy, const FBalanceMatchup &Matchup, bool bFirstEnemy);
	void ClearFight();

	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
	TStrongObjectPtr<UBalanceSimRecorder> Recorder;
	TArray<TStrongObjectPtr<UObject>> FightAssets;
	TArray<AActor *> FightActors;

	bool bUseGAS = false;
	bool bSavedUseGAS = false;
	int32 SavedInstantImpacts = 0;
	float SavedThinkDelayScale = 1.0f;
	int32 SavedBattleSeed = 0;
	ELogVerbosity::Type SavedLogTemp = ELogVerbosity::Log;
	ELogVerbosity::Type SavedLogCombat = ELogVerbosity::Log;
	ELogVerbosity::Type SavedLogEffects = ELogVerbosity::Log;
	ELogVerbosity::Type SavedLogAI = ELogVerbosity::Log;
	bool bRunning = false;
	bool bRegistryScanned = false;
};

#endif
