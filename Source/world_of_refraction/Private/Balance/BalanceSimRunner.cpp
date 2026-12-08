
#include "Balance/BalanceSimRunner.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/IConsoleManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Balance/BalanceArchetypes.h"
#include "Balance/BalanceSimRecorder.h"
#include "Character/PlayerBuild.h"
#include "Combat/CombatControl.h"
#include "Combat/Boss/BossData.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Encounter/EnemyZone.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GAS/WoREffectMirrorComponent.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialRunSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SkillCastEntry.h"
#include "Skills/Definitions/SpellData.h"
#include "Tests/WoRTestWorld.h"
#include "Trial/EnemyKitRoll.h"
#include "Trial/TrialGate.h"
#include "Combat/Tier/CombatTier.h"
#include "WoRLog.h"

namespace
{
	const TCHAR *SIM_CVAR_INSTANT_IMPACTS = TEXT("wor.Combat.InstantImpacts");
	const TCHAR *SIM_CVAR_THINK_DELAY = TEXT("wor.AI.ThinkDelayScale");
	const TCHAR *SIM_CVAR_BATTLE_SEED = TEXT("wor.Battle.Seed");

	constexpr int32 SIM_ATTACK_HIT_COUNT = 1;
	constexpr EAIDifficulty SIM_PARTY_AI_DIFFICULTY = EAIDifficulty::Hard;
	constexpr ECrystalType SIM_ADAPTER_GEM_TYPE = ECrystalType::Garnet;
	constexpr int32 SIM_ADAPTER_GEM_DURABILITY = 5;
	constexpr int32 SIM_SETTLE_FRAMES = 2;

	IConsoleVariable *SimCVar(const TCHAR *Name)
	{
		return IConsoleManager::Get().FindConsoleVariable(Name);
	}

	EConsoleVariableFlags SimPriority(const IConsoleVariable *CVar)
	{
		const uint32 Current = static_cast<uint32>(CVar->GetFlags()) & ECVF_SetByMask;
		return static_cast<EConsoleVariableFlags>(FMath::Max<uint32>(Current, ECVF_SetByCode));
	}

	EBalanceFightOutcome OutcomeOf(ECombatState State)
	{
		switch (State)
		{
		case ECombatState::Victory:
			return EBalanceFightOutcome::PartyWon;
		case ECombatState::Defeat:
			return EBalanceFightOutcome::EnemiesWon;
		case ECombatState::Draw:
			return EBalanceFightOutcome::Draw;
		default:
			return EBalanceFightOutcome::Stalled;
		}
	}
}

FBalanceSimRunner::FBalanceSimRunner() = default;

FBalanceSimRunner::~FBalanceSimRunner()
{
	End();
}

bool FBalanceSimRunner::Begin()
{
	if (bRunning)
	{
		return true;
	}
	TestWorld = MakeUnique<FWoRTestWorld>();
	if (!TestWorld->Create())
	{
		TestWorld.Reset();
		return false;
	}
	Orchestrator = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
	// D-045
	if (UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>())
	{
		PartySession->RestoreLocalParty(FText::FromString(TEXT("Balance sim")), /*bLetAIFinish=*/true, {FPartyMember()});
	}
	bSavedUseGAS = UWoREffectMirrorComponent::ReadsFromGAS();
	Recorder.Reset(NewObject<UBalanceSimRecorder>());
	Recorder->Listen(TestWorld->GetSubsystem<UActionExecutor>(), Orchestrator, TestWorld->GetSubsystem<UTurnManager>(),
					 TestWorld->GetSubsystem<UStatusBuildupManager>());

	if (IConsoleVariable *CVar = SimCVar(SIM_CVAR_INSTANT_IMPACTS))
	{
		SavedInstantImpacts = CVar->GetInt();
		CVar->Set(1, SimPriority(CVar));
	}
	if (IConsoleVariable *CVar = SimCVar(SIM_CVAR_THINK_DELAY))
	{
		SavedThinkDelayScale = CVar->GetFloat();
		CVar->Set(0.0f, SimPriority(CVar));
	}
	if (IConsoleVariable *CVar = SimCVar(SIM_CVAR_BATTLE_SEED))
	{
		SavedBattleSeed = CVar->GetInt();
	}
	SavedLogTemp = LogTemp.GetVerbosity();
	SavedLogCombat = LogWoRCombat.GetVerbosity();
	SavedLogEffects = LogWoREffects.GetVerbosity();
	SavedLogAI = LogWoRAI.GetVerbosity();
	LogTemp.SetVerbosity(ELogVerbosity::Warning);
	LogWoRCombat.SetVerbosity(ELogVerbosity::Warning);
	LogWoREffects.SetVerbosity(ELogVerbosity::Warning);
	LogWoRAI.SetVerbosity(ELogVerbosity::Warning);
	bRunning = true;
	return true;
}

void FBalanceSimRunner::End()
{
	if (!bRunning)
	{
		return;
	}
	if (Orchestrator && Orchestrator->GetCombatState() == ECombatState::InProgress)
	{
		Orchestrator->ForceEndCombat();
	}
	ClearFight();
	if (IConsoleVariable *CVar = SimCVar(SIM_CVAR_INSTANT_IMPACTS))
	{
		CVar->Set(SavedInstantImpacts, SimPriority(CVar));
	}
	if (IConsoleVariable *CVar = SimCVar(SIM_CVAR_THINK_DELAY))
	{
		CVar->Set(SavedThinkDelayScale, SimPriority(CVar));
	}
	if (IConsoleVariable *CVar = SimCVar(SIM_CVAR_BATTLE_SEED))
	{
		CVar->Set(SavedBattleSeed, SimPriority(CVar));
	}
	UWoREffectMirrorComponent::SetReadsFromGAS(bSavedUseGAS);
	LogTemp.SetVerbosity(SavedLogTemp);
	LogWoRCombat.SetVerbosity(SavedLogCombat);
	LogWoREffects.SetVerbosity(SavedLogEffects);
	LogWoRAI.SetVerbosity(SavedLogAI);
	Recorder.Reset();
	Orchestrator = nullptr;
	TestWorld.Reset();
	bRunning = false;
}

void FBalanceSimRunner::SetUseGAS(bool bEnabled)
{
	bUseGAS = bEnabled;
}

FBalanceFightRecord FBalanceSimRunner::RunFight(const FBalanceMatchup &Matchup, int32 Seed)
{
	FBalanceFightRecord Failed;
	Failed.MatchupId = Matchup.Id;
	Failed.Seed = Seed;
	Failed.bGAS = bUseGAS;
	const FBalanceArchetype *EnemyArchetype = BalanceArchetypes::Find(Matchup.Enemy);
	UCharacterData *EnemyData = Matchup.EnemyAsset.IsEmpty() ? nullptr : LoadObject<UCharacterData>(nullptr, *Matchup.EnemyAsset);
	if (!bRunning || !Orchestrator || (!EnemyArchetype && !EnemyData))
	{
		UE_LOG(LogWoR, Error, TEXT("[BalanceSim] %s: not running, or no enemy archetype %s / enemy asset '%s'"), *Matchup.Id.ToString(),
			   *Matchup.Enemy.ToString(), *Matchup.EnemyAsset);
		return Failed;
	}

	TArray<AActor *> Party;
	for (const FName Id : Matchup.Party)
	{
		const FBalanceArchetype *Archetype = BalanceArchetypes::Find(Id);
		if (AActor *Member = Archetype ? SpawnArchetype(*Archetype) : nullptr)
		{
			Party.Add(Member);
		}
	}
	// S-148: hub-built members sit in the session party (AI seats, keyed per member so two of one build wear their own gear)
	TArray<FPartyMember> Seats;
	for (const FPlayerPicks &Picks : Matchup.PartyPicks)
	{
		FPartyMember &Seat = Seats.AddDefaulted_GetRef();
		Seat.CharacterData = WoRPlayerBuild::Build(Picks, TestWorld->GetWorld()->GetGameInstance());
		Seat.MemberId = FGuid::NewGuid();
		Seat.bKeyedByMember = true;
		Seat.bPlayerControlled = false;
		Seat.bAISeat = true;
	}
	UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
	if (UParty *SessionParty = PartySession ? PartySession->GetLocalParty() : nullptr)
	{
		SessionParty->Members = Seats.IsEmpty() ? TArray<FPartyMember>{FPartyMember()} : Seats;  // an archetype fight gets Begin's empty seat back
	}
	UPoolSubsystem *Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
	UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
	if (Pool && TrialRun && !Seats.IsEmpty())
	{
		Pool->BeginRunLayer();  // S-148: each joins as a run recruit does (D-239): its class kit and the kit's skills for the run (Q-S83)
		for (const FPartyMember &Seat : Seats)
		{
			UE_CLOG(!TrialRun->StartRecruitOnKit(Seat.CharacterData, UPoolSubsystem::GetCharacterKey(Seat)), LogWoR, Warning,
					TEXT("[BalanceSim] %s did not start on its class kit"), *GetNameSafe(Seat.CharacterData));
		}
	}
	for (const FPartyMember &Seat : Seats)
	{
		if (AActor *Member = Seat.CharacterData ? SpawnRealEnemy(Seat.CharacterData, /*bRollKit=*/false, Seed, Seat.MemberId) : nullptr)  // spawns any real character data
		{
			FightAssets.Emplace(Seat.CharacterData);
			Party.Add(Member);
		}
	}
	TArray<AActor *> Enemies;
	for (int32 Index = 0; Index < Matchup.EnemyCount; ++Index)
	{
		if (AActor *Enemy = EnemyData ? SpawnRealEnemy(EnemyData, Matchup.bRollKit, Seed + Index) : SpawnArchetype(*EnemyArchetype))
		{
			ApplyEnemyStrength(Enemy, Matchup, Enemies.IsEmpty());
			Enemies.Add(Enemy);
		}
	}
	for (const FString &Asset : Matchup.MoreEnemyAssets)  // S-134
	{
		UCharacterData *More = LoadObject<UCharacterData>(nullptr, *Asset);
		if (AActor *Enemy = More ? SpawnRealEnemy(More, Matchup.bRollKit, Seed + Enemies.Num()) : nullptr)
		{
			ApplyEnemyStrength(Enemy, Matchup, Enemies.IsEmpty());
			Enemies.Add(Enemy);
		}
	}
	if (Party.Num() != Matchup.Party.Num() + Matchup.PartyPicks.Num() || Enemies.Num() != Matchup.EnemyCount + Matchup.MoreEnemyAssets.Num())
	{
		UE_LOG(LogWoR, Error, TEXT("[BalanceSim] %s: combatants failed to spawn"), *Matchup.Id.ToString());
		ClearFight();
		return Failed;
	}

	if (IConsoleVariable *CVar = SimCVar(SIM_CVAR_BATTLE_SEED))
	{
		CVar->Set(Seed, SimPriority(CVar));
	}
	UWoREffectMirrorComponent::SetReadsFromGAS(bUseGAS);
	Recorder->Begin(Matchup.Id, Seed, Party);
	Orchestrator->SetEncounterRank(Matchup.Rank);
	for (AActor *Member : Party)
	{
		CombatControl::SetAISeatDifficulty(Member, SIM_PARTY_AI_DIFFICULTY);
	}
	Orchestrator->StartCombat(Party, Enemies, Matchup.Difficulty);

	TArray<UCharacterDataComponent *> EnemyStats;  // S-134: each enemy's EP over the fight
	for (AActor *Enemy : Enemies)
	{
		EnemyStats.Add(Enemy->FindComponentByClass<UCharacterDataComponent>());
	}
	TArray<int32> LowestEP;
	TArray<int32> LastHP;
	TArray<int32> Healed;
	for (const UCharacterDataComponent *Stats : EnemyStats)
	{
		LowestEP.Add(Stats ? Stats->CurrentEP : 0);
		LastHP.Add(Stats ? Stats->CurrentHP : 0);
		Healed.Add(0);
		Recorder->Record.EnemyMaxHP.Add(Stats ? Stats->MaxHP : 0);  // S-148: at the start, as the rank and tier health effects end with the enemy's death
	}
	for (const AActor *Member : Party)
	{
		const UCharacterDataComponent *Stats = Member->FindComponentByClass<UCharacterDataComponent>();
		Recorder->Record.PartyMaxHP.Add(Stats ? Stats->MaxHP : 0);
	}

	int32 Ticks = 0;
	const int32 TickCap = (EnemyData || !Matchup.MoreEnemyAssets.IsEmpty()) ? REAL_ENEMY_FIGHT_TICK_CAP : FIGHT_TICK_CAP;
	while (!Recorder->FinalState.IsSet() && Orchestrator->GetCombatState() == ECombatState::InProgress && Ticks < TickCap)
	{
		TestWorld->Tick();
		++Ticks;
		for (int32 Index = 0; Index < EnemyStats.Num(); ++Index)
		{
			if (EnemyStats[Index])
			{
				LowestEP[Index] = FMath::Min(LowestEP[Index], EnemyStats[Index]->CurrentEP);
				Healed[Index] += FMath::Max(0, EnemyStats[Index]->CurrentHP - LastHP[Index]);  // S-148
				LastHP[Index] = EnemyStats[Index]->CurrentHP;
			}
		}
	}
	FBalanceFightRecord Record = Recorder->Record;
	for (int32 Index = 0; Index < EnemyStats.Num(); ++Index)
	{
		Record.EnemyMaxEP.Add(EnemyStats[Index] ? EnemyStats[Index]->MaxEP : 0);
		Record.EnemyLowestEP.Add(LowestEP[Index]);
		Record.EnemyEndEP.Add(EnemyStats[Index] ? EnemyStats[Index]->CurrentEP : 0);
		Record.EnemyCombatTiers.Add(WoRCombatTier::GetCombatTier(EnemyStats[Index] ? EnemyStats[Index]->GetOwner() : nullptr));  // S-143
		Record.EnemyHealed.Add(Healed[Index]);  // S-148
	}
	Record.bGAS = bUseGAS;
	Record.Ticks = Ticks;
	Record.Outcome = OutcomeOf(Recorder->FinalState.Get(Orchestrator->GetCombatState()));
	if (Record.Outcome == EBalanceFightOutcome::Stalled && Orchestrator->GetCombatState() == ECombatState::InProgress)
	{
		const UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		UE_LOG(LogWoR, Error, TEXT("[BalanceSim] stalled: %s (replay with wor.Battle.Seed %d); last action: %s; turn of %s, waiting on an async action %d; executor: %s"),
			   *Record.ToString(), Seed, *Recorder->LastAction, *GetNameSafe(Orchestrator->GetCurrentActor()), Orchestrator->IsWaitingForAsyncAction(),
			   Executor ? *Executor->GetWaitString(Orchestrator->GetCurrentActor()) : TEXT("none"));
		Orchestrator->ForceEndCombat();
	}
	TestWorld->Tick(SIM_SETTLE_FRAMES);
	ClearFight();
	return Record;
}

TArray<FBalanceFightRecord> FBalanceSimRunner::RunMatchup(const FBalanceMatchup &Matchup, int32 Fights, int32 BaseSeed)
{
	TArray<FBalanceFightRecord> Records;
	for (int32 Index = 0; Index < Fights; ++Index)
	{
		Records.Add(RunFight(Matchup, BaseSeed + Index));
	}
	UE_LOG(LogWoR, Display, TEXT("[BalanceSim] %s"), *FBalanceAggregate::From(Records).ToString());
	return Records;
}

AActor *FBalanceSimRunner::SpawnArchetype(const FBalanceArchetype &Archetype)
{
	UCharacterData *Data = FWoRTestWorld::NewCharacterData();
	Data->Name = Archetype.Id.ToString();
	Data->CharacterClass = Archetype.Class;
	Data->WorldMindLevel = Archetype.Mind;
	Data->WorldBodyLevel = Archetype.Body;
	Data->WorldSpiritLevel = Archetype.Spirit;
	Data->RawDamage = Archetype.RawDamage;
	Data->Defense = Archetype.Defense;
	Data->MaxHealth = Archetype.MaxHealth;
	Data->Luck = Archetype.Luck;
	Data->SpellDamage = Archetype.SpellDamage;
	Data->EnemyTier = Archetype.WeaponTier;
	if (Archetype.Class == ECharacterClass::Caster)
	{
		Data->InnateElement = Archetype.SpellElement;
	}

	UAbilityData *Attack = NewObject<UAbilityData>(GetTransientPackage());
	Attack->Name = FString::Printf(TEXT("%s attack"), *Data->Name);
	Attack->bIsAttack = true;
	Attack->BaseDamage = Archetype.AttackBase;
	Attack->HitCount = SIM_ATTACK_HIT_COUNT;
	Attack->Tier = Archetype.WeaponTier;
	Attack->PhysicalDamageType = EPhysicalDamageType::Slash;
	Attack->StatusBuildup = Archetype.StatusBuildup;

	UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
	Weapon->Tier = Archetype.WeaponTier;
	Weapon->Power = Archetype.WeaponPower;
	FPillarScaling Scaling;
	Scaling.Pillar = Archetype.ScalingPillar;
	Scaling.Tier = Archetype.ScalingTier;
	Weapon->StatScaling.Add(Scaling);
	switch (Archetype.ScalingPillar)
	{
	case EWorldPillar::Mind:
		Weapon->Requirements.RequiredWorldMind = Archetype.RequiredLevel;
		break;
	case EWorldPillar::Body:
		Weapon->Requirements.RequiredWorldBody = Archetype.RequiredLevel;
		break;
	case EWorldPillar::Spirit:
		Weapon->Requirements.RequiredWorldSpirit = Archetype.RequiredLevel;
		break;
	}
	Weapon->WeaponAttack = Attack;
	FightAssets.Emplace(Data);
	FightAssets.Emplace(Attack);
	FightAssets.Emplace(Weapon);

	ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data, Weapon, /*bAIControlled=*/true);
	AActor *Actor = Loadout ? Loadout->GetOwner() : nullptr;
	if (Actor)
	{
		FightActors.Add(Actor);
		FWoRTestWorld::AddEffectMirror(Actor);
	}
	UInventoryComponent *Inventory = Actor ? Actor->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory || !Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
	{
		return Actor;
	}
	Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.WeaponEntry.Tier = Archetype.WeaponTier;
	FWeaponInventoryEntry Owned;
	Owned.Weapon = Weapon;
	Owned.Tier = Archetype.WeaponTier;
	Inventory->Weapons.Add(Owned);
	if (Archetype.AbilityBase > 0)
	{
		UAbilityData *Ability = NewObject<UAbilityData>(GetTransientPackage());
		Ability->Name = FString::Printf(TEXT("%s ability"), *Data->Name);
		Ability->BaseDamage = Archetype.AbilityBase;
		Ability->HitCount = SIM_ATTACK_HIT_COUNT;
		Ability->Tier = Archetype.WeaponTier;
		Ability->PhysicalDamageType = EPhysicalDamageType::Slash;
		Ability->StatusBuildup = Archetype.StatusBuildup;
		Ability->RequiredWeaponType = Weapon->WeaponType;
		FightAssets.Emplace(Ability);
		Inventory->LearnAbility(Ability);
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.AssignedAbilities.Add(Ability);
		Loadout->NotifyActiveWeaponChanged();
	}
	if (Archetype.SpellBase > 0)
	{
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->Name = FString::Printf(TEXT("%s spell"), *Data->Name);
		Spell->BaseDamage = Archetype.SpellBase;
		Spell->Tier = Archetype.WeaponTier;
		Spell->Element = Archetype.SpellElement;
		Spell->DeliveryType = ESpellDeliveryType::Instant;
		Spell->StatusBuildup = Archetype.StatusBuildup;
		FSkillCastEntry &Cast = Spell->CastArray.AddDefaulted_GetRef();
		Cast.DeliveryType = ESpellDeliveryType::Instant;
		FightAssets.Emplace(Spell);
		Inventory->LearnSpell(Spell);
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		if (Archetype.Class == ECharacterClass::Caster)
		{
			Active.InnateSpells.Add(Spell);
		}
		else
		{
			URingData *Adapter = NewObject<URingData>(GetTransientPackage());
			Adapter->Tier = Archetype.WeaponTier;
			FightAssets.Emplace(Adapter);
			FRingInventoryEntry OwnedAdapter = FRingInventoryEntry::CreateFromRing(Adapter);
			OwnedAdapter.AttachedItem.Kind = EAttachedItemKind::Crystal;
			OwnedAdapter.AttachedItem.Crystal = FCrystalAttachment(FCrystalId(SIM_ADAPTER_GEM_TYPE, Archetype.WeaponTier), SIM_ADAPTER_GEM_DURABILITY);
			OwnedAdapter.AssignedSpells.Add(Spell);
			Inventory->Rings.Add(OwnedAdapter);
			FRingLoadoutEntry Slot;
			Slot.RingEntry = OwnedAdapter;
			Active.RingLoadout.Add(Slot);
			Active.ActiveRingIndex = 0;
		}
		Loadout->NotifyActiveWeaponChanged();
	}
	return Actor;
}

AActor *FBalanceSimRunner::SpawnRealEnemy(UCharacterData *Data, bool bRollKit, int32 Seed, const FGuid &PartyMemberId)
{
	// S-91: as BattleGameMode does, less the rolled kit and the fight-start boss triggers
	ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data, nullptr, /*bAIControlled=*/true);
	AActor *Actor = Loadout ? Loadout->GetOwner() : nullptr;
	if (!Actor)
	{
		return nullptr;
	}
	FightActors.Add(Actor);
	FWoRTestWorld::AddEffectMirror(Actor);
	if (UInventoryComponent *Owned = Actor->FindComponentByClass<UInventoryComponent>())
	{
		if (bRollKit)  // S-134: its always-has kit, as BattleGameMode rolls it (no trial pool headless)
		{
			FEnemyKitRollInput Input;
			Input.Seed = Seed;
			const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Data, Input);
			if (Kit.HasGear())
			{
				Owned->SetRolledKit(Kit);
			}
		}
		Owned->InitializeFromCharacterData(Data);  // its authored Inventory asset: weapon, spells, loadouts
		UCharacterDataComponent *Seated = PartyMemberId.IsValid() ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (Seated)  // S-148: as UCharacterDataComponent does for a party member (D-020, D-223)
		{
			Seated->PartyMemberId = PartyMemberId;
		}
		UE_CLOG(PartyMemberId.IsValid() && !(Seated && Owned->DrawSharedGear()), LogWoR, Warning, TEXT("[BalanceSim] %s drew no gear from the pool"), *Data->GetName());
		Loadout->InitializeFromCharacterData(Data, Owned);
		Loadout->NotifyActiveWeaponChanged();
	}
	if (!bRegistryScanned)
	{
		FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get().SearchAllAssets(/*bSynchronousSearch=*/true);  // FindFor reads it; headless has not scanned
		bRegistryScanned = true;
	}
	if (UBossData *Boss = UBossData::FindFor(Data))
	{
		FWoRTestWorld::AddComponent<UBossPhaseComponent>(Actor)->Setup(Boss);
	}
	const UInventoryComponent *Inventory = Actor->FindComponentByClass<UInventoryComponent>();
	const FCombatLoadout *Active = Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)
									   ? &Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex]
									   : nullptr;
	UE_LOG(LogWoR, Display, TEXT("[BalanceSim] real enemy %s: boss data %s, weapon %s, innate spells %d, rings %d"), *Data->GetName(),
		   Actor->FindComponentByClass<UBossPhaseComponent>() ? TEXT("yes") : TEXT("none"),
		   Active ? *GetNameSafe(Active->PrimaryWeapon.WeaponEntry.Weapon) : TEXT("none"), Active ? Active->InnateSpells.Num() : 0,
		   Active ? Active->RingLoadout.Num() : 0);
	return Actor;
}

void FBalanceSimRunner::ApplyEnemyStrength(AActor *Enemy, const FBalanceMatchup &Matchup, bool bFirstEnemy)
{
	// D-120
	const float Strength = TrialGate::GetEnemyStrengthMultiplier(Matchup.TrialDifficulty);
	const float Health = TrialGate::GetEnemyHealthMultiplier(Matchup.TrialDifficulty);
	TrialGate::ApplyEnemyStrength(Enemy, Health, Strength);
	const int32 OwnTier = TierHelpers::GetTierValue(WoRCombatTier::GetCombatTier(Enemy));
	const int32 TierSteps = FMath::Max(0, TierHelpers::GetTierValue(Matchup.EnemyMinTier) - OwnTier);  // S-143
	TrialGate::ApplyEnemyRankHealth(Enemy, Health, bFirstEnemy || !Matchup.bRankOnFirstOnly ? Matchup.Rank : EEncounterRank::Normal, TierSteps);
}

void FBalanceSimRunner::ClearFight()
{
	for (AActor *Actor : FightActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	FightActors.Reset();
	FightAssets.Reset();
	if (UPoolSubsystem *Pool = TestWorld ? TestWorld->GetSubsystem<UPoolSubsystem>() : nullptr)
	{
		Pool->DiscardRunLayer();  // S-148: a Spirit fight's run kit ends with the fight
	}
}

#endif
