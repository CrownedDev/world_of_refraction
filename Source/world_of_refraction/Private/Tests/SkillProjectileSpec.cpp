// D-140

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "ProjectileEventRecorder.h"
#include "Combat/Projectile/SkillProjectile.h"
#include "Skills/Definitions/SkillVFXEntry.h"
#include "Skills/Definitions/SpellData.h"
#include "Components/SceneComponent.h"

namespace
{
	constexpr float PROJECTILE_TEST_RANGE = 1000.0f;
	constexpr float PROJECTILE_TEST_DODGE_STEP = 500.0f;
	constexpr float PROJECTILE_TEST_IMPACT_RADIUS = 1.0f;
	constexpr float PROJECTILE_TEST_VISUAL_SCALE = 1.0f;
	constexpr int32 PROJECTILE_TEST_DAMAGE = 50;
	constexpr int32 PROJECTILE_TEST_MAX_FRAMES = 300;
	constexpr int32 PROJECTILE_TEST_IDLE_FRAMES = 5;
}

BEGIN_DEFINE_SPEC(FSkillProjectileSpec, "WoR.Combat.SkillProjectile", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	AActor *Caster = nullptr;
	AActor *Target = nullptr;
	ASkillProjectile *Projectile = nullptr;
	UProjectileEventRecorder *Recorder = nullptr;

	AActor *SpawnAt(const FVector &Location)
	{
		AActor *Actor = TestWorld->GetWorld()->SpawnActor<AActor>();
		if (Actor)
		{
			USceneComponent *Root = NewObject<USceneComponent>(Actor);
			Actor->SetRootComponent(Root);
			Root->RegisterComponent();
			Actor->SetActorLocation(Location);
		}
		return Actor;
	}

	void FlyToTarget()
	{
		for (int32 Frame = 0; Frame < PROJECTILE_TEST_MAX_FRAMES && !Projectile->HasImpacted(); ++Frame)
		{
			TestWorld->Tick();
		}
	}
END_DEFINE_SPEC(FSkillProjectileSpec)

void FSkillProjectileSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		UWorld *World = TestWorld->GetWorld();
		if (!World) return;
		Caster = SpawnAt(FVector::ZeroVector);
		Target = SpawnAt(FVector(PROJECTILE_TEST_RANGE, 0.0f, 0.0f));
		Projectile = World->SpawnActor<ASkillProjectile>();
		Recorder = NewObject<UProjectileEventRecorder>(GetTransientPackage());
		if (Recorder)
		{
			Recorder->AddToRoot();
		}
		if (!TestTrue(TEXT("Spawned"), Caster && Target && Projectile && Recorder)) return;
		Projectile->InitializeProjectile(nullptr, Caster, Target, PROJECTILE_TEST_IMPACT_RADIUS, PROJECTILE_TEST_VISUAL_SCALE,
										 PROJECTILE_TEST_DAMAGE, ESpellElement::None);
		Recorder->Listen(Projectile);
	});

	AfterEach([this]()
	{
		if (Recorder)
		{
			Recorder->RemoveFromRoot();
		}
		Caster = Target = nullptr;
		Projectile = nullptr;
		Recorder = nullptr;
		TestWorld.Reset();
	});

	It("S-112: leaves from the skill's cast-flash socket, else the right hand, else the caster's centre", [this]()
	{
		const FName CastHand(TEXT("hand_l"));
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		FSkillVFXEntry &Muzzle = Spell->VFXArray.AddDefaulted_GetRef();
		Muzzle.Role = EVFXRole::Muzzle;
		Muzzle.Attach = EVFXAttach::CasterSocket;
		Muzzle.SocketName = CastHand;
		const auto Has = [](std::initializer_list<FName> Sockets)
		{
			const TArray<FName> On(Sockets);
			return [On](FName Name) { return On.Contains(Name); };
		};
		const FName Hand = ASkillProjectile::DEFAULT_LAUNCH_SOCKET;
		TestEqual(TEXT("the cast flash's socket"), ASkillProjectile::ChooseLaunchSocket(Spell, Has({CastHand, Hand})), CastHand);
		TestEqual(TEXT("its socket missing on this mesh: the right hand"), ASkillProjectile::ChooseLaunchSocket(Spell, Has({Hand})), Hand);
		TestEqual(TEXT("no hand either: the centre"), ASkillProjectile::ChooseLaunchSocket(Spell, Has({})), NAME_None);
		TestEqual(TEXT("no skill: the right hand"), ASkillProjectile::ChooseLaunchSocket(nullptr, Has({CastHand, Hand})), Hand);
		Muzzle.Attach = EVFXAttach::Caster;
		TestEqual(TEXT("a flash not on a socket: the right hand"), ASkillProjectile::ChooseLaunchSocket(Spell, Has({CastHand, Hand})), Hand);
		if (Caster)
		{
			TestTrue(TEXT("an actor with no mesh: its centre, as before"), ASkillProjectile::GetLaunchOrigin(Caster, Spell).Equals(Caster->GetActorLocation()));
		}
	});

	It("starts at the caster, as a projectile, aimed at the target", [this]()
	{
		if (!Projectile) return;
		TestEqual(TEXT("delivery"), Projectile->GetDeliveryType(), ESpellDeliveryType::Projectile);
		TestTrue(TEXT("at the caster"), Projectile->GetActorLocation().Equals(Caster->GetActorLocation()));
		TestEqual(TEXT("target"), Projectile->GetTarget(), Target);
		TestEqual(TEXT("caster"), Projectile->GetCaster(), Caster);
	});

	It("does not move before Launch", [this]()
	{
		if (!Projectile) return;
		TestWorld->Tick(PROJECTILE_TEST_IDLE_FRAMES);
		TestFalse(TEXT("no impact"), Projectile->HasImpacted());
		TestTrue(TEXT("still at the caster"), Projectile->GetActorLocation().Equals(Caster->GetActorLocation()));
	});

	It("reaches a target that stayed put and reports an impact with its damage", [this]()
	{
		if (!Projectile) return;
		Projectile->Launch();
		FlyToTarget();
		TestTrue(TEXT("resolved"), Projectile->HasImpacted());
		TestEqual(TEXT("one impact"), Recorder->Impacts, 1);
		TestEqual(TEXT("no dodge"), Recorder->Dodges, 0);
		TestEqual(TEXT("its damage"), Recorder->LastDamage, PROJECTILE_TEST_DAMAGE);
		TestEqual(TEXT("on the target"), Recorder->LastTarget, Target);
	});

	It("still hits a target that moved out of the impact radius (Q-S89: no move-dodge in fixed-position combat)", [this]()
	{
		if (!Projectile) return;
		Projectile->Launch();
		Target->SetActorLocation(FVector(PROJECTILE_TEST_RANGE, PROJECTILE_TEST_DODGE_STEP, 0.0f));
		FlyToTarget();
		TestTrue(TEXT("resolved"), Projectile->HasImpacted());
		TestEqual(TEXT("no dodge"), Recorder->Dodges, 0);
		TestEqual(TEXT("one impact"), Recorder->Impacts, 1);
	});
}

#endif
