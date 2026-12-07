
#include "Combat/Presentation/FightEffectPreload.h"

#include "Combat/Presentation/ImpactVisualDefaults.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Character/CosmeticsData.h"
#include "Combat/Boss/BossData.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Combat/CombatNotify.h"
#include "UObject/UnrealType.h"
#include "LevelSequence.h"
#include "Skills/Definitions/SkillSFXEntry.h"
#include "Sound/SoundBase.h"
#include "Containers/Ticker.h"
#include "Engine/AssetManager.h"
#include "Engine/Level.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/PackageName.h"
#include "Infusion/InfusionLook.h"
#include "Infusion/InfusionLookData.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "WoRLog.h"

namespace
{
	constexpr double MILLISECONDS_PER_SECOND = 1000.0;

	constexpr double SLOW_WARM_MS = 50.0;

	// S-7d: the longest a warm step waits for a calm frame and the last compile; a slow machine still finishes
	constexpr double MAX_WARM_WAIT_SECONDS = 2.0;

	// S-90: far below any arena, so the warm-up spawn is never seen
	const FVector WARM_SPAWN_LOCATION(0.0, 0.0, -100000.0);

	void AddPath(TArray<FSoftObjectPath> &Paths, const TSoftObjectPtr<UNiagaraSystem> &System)
	{
		if (!System.IsNull())
		{
			Paths.AddUnique(System.ToSoftObjectPath());
		}
	}

	template <typename T>
	void AddSoft(TArray<FSoftObjectPath> &Paths, const TSoftObjectPtr<T> &Soft)
	{
		if (!Soft.IsNull())
		{
			Paths.AddUnique(Soft.ToSoftObjectPath());
		}
	}

	// S-92: a montage's notify effects (a CombatNotify's telegraph, a Niagara notify's system); the arm tell's first spawn held 189 ms
	void AddMontageEffects(TArray<FSoftObjectPath> &Paths, const UAnimMontage *Montage)
	{
		if (!Montage)
		{
			return;
		}
		for (const FAnimNotifyEvent &Event : Montage->Notifies)
		{
			const UObject *Notify = Event.Notify ? static_cast<const UObject *>(Event.Notify.Get()) : static_cast<const UObject *>(Event.NotifyStateClass.Get());
			if (const UCombatNotify *Combat = Cast<UCombatNotify>(Notify))
			{
				AddPath(Paths, Combat->Telegraph.VFX);
				continue;
			}
			for (TFieldIterator<FObjectPropertyBase> It(Notify ? Notify->GetClass() : nullptr); It; ++It)
			{
				if (!It->PropertyClass || !It->PropertyClass->IsChildOf(UNiagaraSystem::StaticClass()))
				{
					continue;
				}
				const FSoftObjectProperty *Soft = CastField<FSoftObjectProperty>(*It);
				const FSoftObjectPath Path = Soft ? Soft->GetPropertyValue_InContainer(Notify).ToSoftObjectPath()
												  : FSoftObjectPath(It->GetObjectPropertyValue_InContainer(Notify));
				if (Path.IsValid())
				{
					Paths.AddUnique(Path);
				}
			}
		}
	}

	void AddLook(TArray<FSoftObjectPath> &Paths, const TSoftObjectPtr<UInfusionLookData> &LookRef)
	{
		const UInfusionLookData *Look = LookRef.IsNull() ? nullptr : LookRef.LoadSynchronous();
		if (!Look)
		{
			return;
		}
		for (const EInfusionLookKind Kind : {EInfusionLookKind::Weapon, EInfusionLookKind::Ring, EInfusionLookKind::Aura})
		{
			const FInfusionLookPlace Place = Look->GetPlace(Kind);
			AddPath(Paths, Place.Effect);
			AddPath(Paths, Place.LevelTwoEffect);
		}
	}

	struct FWarmQueue
	{
		const TCHAR *Label = TEXT("");
		bool bWatchFrames = false;
		bool bLoaded = false;
		TArray<FSoftObjectPath> Paths;
		TWeakPtr<FStreamableHandle> Handle;
		TArray<TWeakObjectPtr<UNiagaraSystem>> Systems;
		int32 Next = 0;
		TWeakObjectPtr<UNiagaraSystem> InFlight;
		double StartSeconds = 0.0;
		double LastTickSeconds = 0.0;
		double LastWarmSeconds = 0.0;
		TFunction<void()> OnDone;
		TWeakObjectPtr<UWorld> World;
	};

	/** S-90: one spawn out of sight sets the system up (its first real use held the frame 60-120 ms in the boss rerun). */
	void SpawnOutOfSight(UNiagaraSystem &System, UWorld &World)
	{
		if (World.bIsTearingDown || World.GetNetMode() == NM_DedicatedServer)
		{
			return;
		}
		if (UNiagaraComponent *Warm = UNiagaraFunctionLibrary::SpawnSystemAtLocation(&World, &System, WARM_SPAWN_LOCATION, FRotator::ZeroRotator,
																					   FVector::OneVector, /*bAutoDestroy=*/true, /*bAutoActivate=*/true,
																					   ENCPoolMethod::None, /*bPreCullCheck=*/false))
		{
			Warm->Deactivate();
		}
	}

	void WarmOne(UNiagaraSystem &System, UWorld *World)
	{
		const double StartSeconds = FPlatformTime::Seconds();
#if WITH_EDITORONLY_DATA
		if (System.HasOutstandingCompilationRequests())
		{
			System.PollForCompilationComplete(/*bFlushRequestCompile=*/true);
		}
#endif
		System.PrecacheAssetPSOs();
		if (World)
		{
			SpawnOutOfSight(System, *World);
		}
		const double TookMs = (FPlatformTime::Seconds() - StartSeconds) * MILLISECONDS_PER_SECOND;
		if (TookMs > SLOW_WARM_MS)
		{
			UE_LOG(LogWoR, Log, TEXT("[FightEffects] warming %s held the frame %.0f ms"), *System.GetName(), TookMs);
		}
	}

	FString GetStillCompiling(const FWarmQueue &Queue)
	{
		TArray<FString> Names;
#if WITH_EDITORONLY_DATA
		for (const TWeakObjectPtr<UNiagaraSystem> &System : Queue.Systems)
		{
			if (System.IsValid() && System->HasOutstandingCompilationRequests())
			{
				Names.Add(System->GetName());
			}
		}
#endif
		return Names.IsEmpty() ? TEXT("none") : FString::Join(Names, TEXT(", "));
	}

	/** S-7d: in the editor each warm requests a Niagara compile whose results land on later frames (cooked builds compile
	 *  nothing, NiagaraSystem.cpp RequestCompile); wait for a calm frame and the last compile before the next. */
	bool ShouldWaitToWarm(const FWarmQueue &Queue, double Now, double FrameMs)
	{
		if (Now - Queue.LastWarmSeconds > MAX_WARM_WAIT_SECONDS)
		{
			return false;
		}
		if (FrameMs > SLOW_WARM_MS)
		{
			return true;
		}
#if WITH_EDITORONLY_DATA
		return Queue.InFlight.IsValid() && Queue.InFlight->HasOutstandingCompilationRequests();
#else
		return false;
#endif
	}

	void LogWarmed(const FWarmQueue &Queue)
	{
		UE_LOG(LogWoR, Log, TEXT("[FightEffects] %s: %d asset(s) loaded and %d effect(s) warmed in %.0f ms; still compiling in the background: %s"),
			   Queue.Label, Queue.Paths.Num(), Queue.Systems.Num(),
			   (FPlatformTime::Seconds() - Queue.StartSeconds) * MILLISECONDS_PER_SECOND, *GetStillCompiling(Queue));
	}

	void TakeLoaded(FWarmQueue &Queue)
	{
		for (const FSoftObjectPath &Path : Queue.Paths)
		{
			if (UNiagaraSystem *System = Cast<UNiagaraSystem>(Path.ResolveObject()))
			{
				Queue.Systems.Add(System);
			}
		}
		Queue.bLoaded = true;
		Queue.LastWarmSeconds = FPlatformTime::Seconds();
	}

	bool StepQueueOnce(FWarmQueue &Queue)
	{
		const double Now = FPlatformTime::Seconds();
		const double FrameMs = (Now - Queue.LastTickSeconds) * MILLISECONDS_PER_SECOND;
		Queue.LastTickSeconds = Now;
		if (Queue.bWatchFrames && FrameMs > SLOW_WARM_MS)
		{
			UE_LOG(LogWoR, Log, TEXT("[FightEffects] %s: a %.0f ms frame while %s"), Queue.Label, FrameMs,
				   Queue.bLoaded ? TEXT("warming") : TEXT("loading"));
		}
		if (!Queue.bLoaded)
		{
			const TSharedPtr<FStreamableHandle> Handle = Queue.Handle.Pin();
			if (Handle && !Handle->WasCanceled())
			{
				return true;
			}
			UE_LOG(LogWoR, Log, TEXT("[FightEffects] %s: released before it finished loading"), Queue.Label);
			return false;
		}
		// the fight-start preload needs its effects now; only the trial walk trades speed for smooth frames
		if (Queue.bWatchFrames && Queue.Systems.IsValidIndex(Queue.Next) && ShouldWaitToWarm(Queue, Now, FrameMs))
		{
			return true;
		}
		while (Queue.Systems.IsValidIndex(Queue.Next))
		{
			if (UNiagaraSystem *System = Queue.Systems[Queue.Next++].Get())
			{
				WarmOne(*System, Queue.World.Get());
				Queue.InFlight = System;
				Queue.LastWarmSeconds = FPlatformTime::Seconds();
				return true;
			}
		}
		LogWarmed(Queue);
		return false;
	}

	/** One step a frame, from the request on: waits for the load, then warms one Niagara system at a time (S-7b, S-7d); OnDone
	 *  runs once when it stops, warmed or released (S-7c). */
	bool StepQueue(FWarmQueue &Queue)
	{
		if (StepQueueOnce(Queue))
		{
			return true;
		}
		if (Queue.OnDone)
		{
			TFunction<void()> Done = MoveTemp(Queue.OnDone);
			Done();
		}
		return false;
	}

	TSharedPtr<FStreamableHandle> LoadAndWarm(const TArray<FSoftObjectPath> &Paths, const TCHAR *Label, bool bWatchFrames,
											  TFunction<void()> OnDone = nullptr, UWorld *World = nullptr)
	{
		if (Paths.IsEmpty() || !UAssetManager::IsInitialized())
		{
			return nullptr;
		}
		const TSharedRef<FWarmQueue> Queue = MakeShared<FWarmQueue>();
		Queue->Label = Label;
		Queue->World = World;
		Queue->bWatchFrames = bWatchFrames;
		Queue->Paths = Paths;
		Queue->StartSeconds = Queue->LastTickSeconds = FPlatformTime::Seconds();
		Queue->OnDone = MoveTemp(OnDone);
		TSharedPtr<FStreamableHandle> Handle =
			UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate::CreateLambda([Queue]() { TakeLoaded(*Queue); }));
		Queue->Handle = Handle;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Queue](float) { return StepQueue(*Queue); }));
		return Handle;
	}
}

TArray<FSoftObjectPath> WoRFightEffects::GatherPaths(const TArray<USkillDataBase *> &Skills, const UImpactVisualDefaults *Defaults)
{
	TArray<FSoftObjectPath> Paths;
	for (const USkillDataBase *Skill : Skills)
	{
		if (!Skill)
		{
			continue;
		}
		for (const FSkillVFXEntry &Entry : Skill->VFXArray)
		{
			AddPath(Paths, Entry.VFX);
		}
		for (const FSkillCastEntry &Entry : Skill->CastArray)
		{
			AddPath(Paths, Entry.Trail);
		}
		// S-87: sounds and camera shots loaded on their first play held the frame
		for (const FSkillSFXEntry &Entry : Skill->SFXArray)
		{
			AddSoft(Paths, Entry.Sound);
		}
		AddSoft(Paths, Skill->CameraSequence);
		for (const UAnimMontage *Montage : {Skill->RitualCastMontage, Skill->ApproachMontage, Skill->SkillMontage, Skill->ReturnMontage})
		{
			AddMontageEffects(Paths, Montage);
		}
	}
	if (Defaults)
	{
		for (const TPair<ESpellElement, TSoftObjectPtr<UNiagaraSystem>> &Row : Defaults->ElementHitVFX)
		{
			AddPath(Paths, Row.Value);
		}
		AddPath(Paths, Defaults->GenericHitVFX);
		for (const TPair<EAdapterForm, TSoftObjectPtr<UNiagaraSystem>> &Row : Defaults->AdapterCastVFX)
		{
			AddPath(Paths, Row.Value);
		}
		AddPath(Paths, Defaults->WeaponTrailVFX);
		for (const TPair<ESpellElement, TSoftObjectPtr<UNiagaraSystem>> &Row : Defaults->ElementInfusionGlowVFX)
		{
			AddPath(Paths, Row.Value);
		}
		AddPath(Paths, Defaults->PhysicalInfusionGlowVFX);
		AddPath(Paths, Defaults->RawInfusionGlowVFX);
		AddPath(Paths, Defaults->IceInfusionGlowVFX);
		for (const TPair<ESpellElement, TSoftObjectPtr<UInfusionLookData>> &Row : Defaults->DefaultInfusionLooks)
		{
			AddLook(Paths, Row.Value);
		}
		AddLook(Paths, Defaults->DefaultIceInfusionLook);
		AddLook(Paths, Defaults->DefaultRawInfusionLook);
	}
	return Paths;
}

TArray<FSoftObjectPath> WoRFightEffects::GatherFighterPaths(const UCosmeticsData *Cosmetics, const UBossData *Boss)
{
	TArray<FSoftObjectPath> Paths;
	if (Cosmetics)
	{
		AddPath(Paths, Cosmetics->PerfectGuardFlashVFX);
		AddSoft(Paths, Cosmetics->PerfectGuardSound);
		AddPath(Paths, Cosmetics->GuardSparkVFX);
		AddPath(Paths, Cosmetics->WeaponGuardParryEffectVFX);
		AddPath(Paths, Cosmetics->UnarmedGuardParryEffectVFX);
		AddPath(Paths, Cosmetics->DodgeWhiffVFX);
	}
	if (Boss)
	{
		AddSoft(Paths, Boss->OpeningSequence);
		for (const FBossPhase &Phase : Boss->GetPhasesToUse())
		{
			AddSoft(Paths, Phase.CinematicSequence);
			TArray<USkillDataBase *> Added(Phase.AddedSkills);
			for (const FSoftObjectPath &Path : GatherPaths(Added, nullptr))
			{
				Paths.AddUnique(Path);
			}
		}
	}
	return Paths;
}

TSharedPtr<FStreamableHandle> WoRFightEffects::Preload(const TArray<FSoftObjectPath> &Paths, UWorld *World)
{
	return LoadAndWarm(Paths, TEXT("fight start"), /*bWatchFrames=*/false, nullptr, World);
}

TArray<FSoftObjectPath> WoRFightEffects::GatherLevelAssets(const TSoftObjectPtr<UWorld> &Level)
{
	TArray<FSoftObjectPath> Paths;
	if (Level.IsNull())
	{
		return Paths;
	}
	const IAssetRegistry &Registry = IAssetRegistry::GetChecked();
	const FString LevelPackage = Level.GetLongPackageName();
	TArray<FName> Roots = {FName(*LevelPackage)};
#if WITH_EDITOR
	// a One File Per Actor map keeps its actors (and what they reference) in their own packages; the cook folds them
	// into the map package, so a packaged game needs only the map as its root
	const FString ExternalActors = ULevel::GetExternalActorsPath(LevelPackage);
	TArray<FAssetData> ActorAssets;
	Registry.GetAssetsByPath(FName(*ExternalActors), ActorAssets, /*bRecursive=*/true, /*bIncludeOnlyOnDiskAssets=*/true);
	for (const FAssetData &Actor : ActorAssets)
	{
		Roots.AddUnique(Actor.PackageName);
	}
#endif
	TArray<FName> Packages;
	for (const FName Root : Roots)
	{
		TArray<FName> Dependencies;
		Registry.GetDependencies(Root, Dependencies, UE::AssetRegistry::EDependencyCategory::Package,
								UE::AssetRegistry::EDependencyQuery::Hard | UE::AssetRegistry::EDependencyQuery::Game);
		for (const FName Dependency : Dependencies)
		{
			if (!Roots.Contains(Dependency))
			{
				Packages.AddUnique(Dependency);
			}
		}
	}
	for (const FName Package : Packages)
	{
		if (FPackageName::IsScriptPackage(Package.ToString()))
		{
			continue;
		}
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPackageName(Package, Assets);
		for (const FAssetData &Asset : Assets)
		{
			// a held UWorld outlives its map and trips the engine's world-leak check on the next travel
			if (!Asset.IsInstanceOf(UWorld::StaticClass()))
			{
				Paths.AddUnique(Asset.GetSoftObjectPath());
			}
		}
	}
	return Paths;
}

TSharedPtr<FStreamableHandle> WoRFightEffects::PreloadBattle(const TArray<FSoftObjectPath> &Paths, TFunction<void()> OnDone)
{
	return LoadAndWarm(Paths, TEXT("battle preload"), /*bWatchFrames=*/true, MoveTemp(OnDone));
}

FString WoRFightEffects::GetPathsString(const TArray<FSoftObjectPath> &Paths)
{
	FString Out = FString::Printf(TEXT("[FightEffects] %d effect(s)"), Paths.Num());
	for (const FSoftObjectPath &Path : Paths)
	{
		Out += TEXT("\n  ") + Path.ToString();
	}
	return Out;
}
