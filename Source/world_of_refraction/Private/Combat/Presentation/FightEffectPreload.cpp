// FightEffectPreload.cpp

#include "Combat/Presentation/FightEffectPreload.h"

#include "Combat/Presentation/ImpactVisualDefaults.h"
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

	void AddPath(TArray<FSoftObjectPath> &Paths, const TSoftObjectPtr<UNiagaraSystem> &System)
	{
		if (!System.IsNull())
		{
			Paths.AddUnique(System.ToSoftObjectPath());
		}
	}

	/** A default infusion look's effects at each place and both levels (the data asset is small: loaded here). */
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

	/** In the editor a system can still be compiling when it loads: its first spawn would wait for that. */
	int32 WarmLoaded(const TArray<FSoftObjectPath> &Paths)
	{
		int32 Warmed = 0;
		for (const FSoftObjectPath &Path : Paths)
		{
			UNiagaraSystem *System = Cast<UNiagaraSystem>(Path.ResolveObject());
			if (!System)
			{
				continue;
			}
#if WITH_EDITORONLY_DATA
			if (System->HasOutstandingCompilationRequests())
			{
				System->WaitForCompilationComplete(/*bIncludingGPUShaders=*/false, /*bShowProgress=*/false);
			}
#endif
			System->PrecacheAssetPSOs(); // launched by PostLoad already; a no-op then
			++Warmed;
		}
		return Warmed;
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
		// The infusion glows and default looks (Raw II's first cast waited on its effect: the 2026-11-30 assessment).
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
		const int32 Warmed = WarmLoaded(Paths);
		UE_LOG(LogWoR, Log, TEXT("[FightEffects] %d of %d effect(s) loaded and warmed in %.0f ms"), Warmed, Paths.Num(),
			   (FPlatformTime::Seconds() - StartSeconds) * MILLISECONDS_PER_SECOND);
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
