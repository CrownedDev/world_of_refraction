
#include "Combat/Presentation/FightEffectPreload.h"

#include "Combat/Presentation/ImpactVisualDefaults.h"
#include "Containers/Ticker.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "HAL/PlatformTime.h"
#include "Infusion/InfusionLook.h"
#include "Infusion/InfusionLookData.h"
#include "NiagaraSystem.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "WoRLog.h"

namespace
{
	constexpr double MILLISECONDS_PER_SECOND = 1000.0;

	constexpr double SLOW_WARM_MS = 50.0;

	void AddPath(TArray<FSoftObjectPath> &Paths, const TSoftObjectPtr<UNiagaraSystem> &System)
	{
		if (!System.IsNull())
		{
			Paths.AddUnique(System.ToSoftObjectPath());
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
		TArray<TWeakObjectPtr<UNiagaraSystem>> Systems;
		int32 Next = 0;
		int32 Requested = 0;
		double StartSeconds = 0.0;
	};

	void WarmOne(UNiagaraSystem &System)
	{
		const double StartSeconds = FPlatformTime::Seconds();
#if WITH_EDITORONLY_DATA
		if (System.HasOutstandingCompilationRequests())
		{
			System.PollForCompilationComplete(/*bFlushRequestCompile=*/true);
		}
#endif
		System.PrecacheAssetPSOs();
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

	void LogWarmed(const FWarmQueue &Queue)
	{
		UE_LOG(LogWoR, Log, TEXT("[FightEffects] %d of %d effect(s) loaded and warmed in %.0f ms; still compiling in the background: %s"),
			   Queue.Systems.Num(), Queue.Requested, (FPlatformTime::Seconds() - Queue.StartSeconds) * MILLISECONDS_PER_SECOND, *GetStillCompiling(Queue));
	}

	void WarmLoaded(const TArray<FSoftObjectPath> &Paths, double StartSeconds)
	{
		const TSharedRef<FWarmQueue> Queue = MakeShared<FWarmQueue>();
		Queue->Requested = Paths.Num();
		Queue->StartSeconds = StartSeconds;
		for (const FSoftObjectPath &Path : Paths)
		{
			if (UNiagaraSystem *System = Cast<UNiagaraSystem>(Path.ResolveObject()))
			{
				Queue->Systems.Add(System);
			}
		}
#if WITH_EDITORONLY_DATA
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Queue](float)
		{
			while (Queue->Systems.IsValidIndex(Queue->Next))
			{
				if (UNiagaraSystem *System = Queue->Systems[Queue->Next++].Get())
				{
					WarmOne(*System);
					return true;
				}
			}
			LogWarmed(*Queue);
			return false;
		}));
#else
		for (const TWeakObjectPtr<UNiagaraSystem> &System : Queue->Systems)
		{
			if (UNiagaraSystem *Loaded = System.Get())
			{
				WarmOne(*Loaded);
			}
		}
		LogWarmed(*Queue);
#endif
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

TSharedPtr<FStreamableHandle> WoRFightEffects::Preload(const TArray<FSoftObjectPath> &Paths)
{
	if (Paths.IsEmpty() || !UAssetManager::IsInitialized())
	{
		return nullptr;
	}
	const double StartSeconds = FPlatformTime::Seconds();
	return UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate::CreateLambda([Paths, StartSeconds]()
	{
		WarmLoaded(Paths, StartSeconds);
	}));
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
