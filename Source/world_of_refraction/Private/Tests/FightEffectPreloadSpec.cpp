
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/Presentation/FightEffectPreload.h"
#include "Combat/Presentation/ImpactVisualDefaults.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "NiagaraSystem.h"
#include "Skills/Definitions/AbilityData.h"

namespace
{
	TSoftObjectPtr<UNiagaraSystem> FakeSystem(const TCHAR *Name)
	{
		return TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(FString::Printf(TEXT("/Game/Tests/%s.%s"), Name, Name)));
	}
}

BEGIN_DEFINE_SPEC(FFightEffectPreloadSpec, "WoR.Combat.FightEffects", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFightEffectPreloadSpec)

void FFightEffectPreloadSpec::Define()
{
	It("gathers each skill's VFX and trails and the shared defaults, each once, skipping empties", [this]()
	{
		UAbilityData *Strike = NewObject<UAbilityData>(GetTransientPackage());
		FSkillVFXEntry Muzzle;
		Muzzle.VFX = FakeSystem(TEXT("NS_Muzzle"));
		FSkillVFXEntry Empty;
		Strike->VFXArray = {Muzzle, Empty};
		FSkillCastEntry Bolt;
		Bolt.Trail = FakeSystem(TEXT("NS_Trail"));
		Strike->CastArray = {Bolt};

		UAbilityData *Echo = NewObject<UAbilityData>(GetTransientPackage());
		Echo->VFXArray = {Muzzle};

		UImpactVisualDefaults *Defaults = NewObject<UImpactVisualDefaults>(GetTransientPackage());
		Defaults->ElementHitVFX.Add(ESpellElement::Fire, FakeSystem(TEXT("NS_FireHit")));
		Defaults->ElementHitVFX.Add(ESpellElement::Water, FakeSystem(TEXT("NS_FireHit")));
		Defaults->GenericHitVFX = FakeSystem(TEXT("NS_Hit"));
		Defaults->AdapterCastVFX.Add(EAdapterForm::Ring, FakeSystem(TEXT("NS_RingCast")));
		Defaults->WeaponTrailVFX = FakeSystem(TEXT("NS_Swing"));
		Defaults->RawInfusionGlowVFX = FakeSystem(TEXT("NS_RawGlow"));

		const TArray<FSoftObjectPath> Paths = WoRFightEffects::GatherPaths({Strike, nullptr, Echo}, Defaults);
		TestEqual(WoRFightEffects::GetPathsString(Paths), Paths.Num(), 7);
		for (const TCHAR *Name : {TEXT("NS_Muzzle"), TEXT("NS_Trail"), TEXT("NS_FireHit"), TEXT("NS_Hit"), TEXT("NS_RingCast"), TEXT("NS_Swing"), TEXT("NS_RawGlow")})
		{
			TestTrue(Name, Paths.ContainsByPredicate([Name](const FSoftObjectPath &Path) { return Path.GetAssetName() == Name; }));
		}
		TestEqual(TEXT("no defaults: the skills alone"), WoRFightEffects::GatherPaths({Strike}, nullptr).Num(), 2);
	});

	It("loads nothing when there is nothing to load", [this]()
	{
		TestFalse(TEXT("no handle"), WoRFightEffects::Preload({}).IsValid());
		TestFalse(TEXT("no battle preload handle"), WoRFightEffects::PreloadBattle({}).IsValid());
		TestEqual(TEXT("no map: no assets"), WoRFightEffects::GatherLevelAssets(TSoftObjectPtr<UWorld>()).Num(), 0);
	});

	It("gathers a map's referenced assets, never the map itself (S-7b)", [this]()
	{
		const TSoftObjectPtr<UWorld> Map(FSoftObjectPath(TEXT("/Engine/Maps/Templates/Template_Default.Template_Default")));
		const TArray<FSoftObjectPath> Paths = WoRFightEffects::GatherLevelAssets(Map);
		TestTrue(WoRFightEffects::GetPathsString(Paths), Paths.Num() > 0);
		TestFalse(TEXT("the map's own package is left out"), Paths.ContainsByPredicate([&Map](const FSoftObjectPath &Path)
		{
			return Path.GetLongPackageName() == Map.GetLongPackageName();
		}));
	});
}

#endif
