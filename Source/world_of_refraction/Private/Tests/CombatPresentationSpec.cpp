
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/CombatPresentationComponent.h"
#include "Animation/AnimMontage.h"
#include "Combat/Projectile/SkillProjectile.h"
#include "Components/SphereComponent.h"
#include "UI/Combat/Battle/DamageNumberView.h"
#include "WoRTestWorld.h"

BEGIN_DEFINE_SPEC(FCombatPresentationSpec, "WoR.Net.Presentation", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UCombatPresentationComponent *Presentation = nullptr;
END_DEFINE_SPEC(FCombatPresentationSpec)

void FCombatPresentationSpec::Define()
{
	It("sends only from a server, and plays a received montage only off the server", [this]()
	{
		TestTrue(TEXT("listen server sends"), CombatPresentation::SendsFromHere(NM_ListenServer));
		TestTrue(TEXT("dedicated server sends"), CombatPresentation::SendsFromHere(NM_DedicatedServer));
		TestFalse(TEXT("standalone: no one to send to"), CombatPresentation::SendsFromHere(NM_Standalone));
		TestFalse(TEXT("a client never sends"), CombatPresentation::SendsFromHere(NM_Client));
		TestTrue(TEXT("a client plays it"), CombatPresentation::PlaysReceivedMontage(false));
		TestFalse(TEXT("the server already played it"), CombatPresentation::PlaysReceivedMontage(true));
	});

	Describe("standalone", [this]()
	{
		BeforeEach([this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			TestTrue(TEXT("world"), TestWorld->Create());
			AActor *Owner = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<AActor>() : nullptr;
			Presentation = Owner ? NewObject<UCombatPresentationComponent>(Owner) : nullptr;
			if (Presentation)
			{
				Presentation->RegisterComponent();
			}
		});
		AfterEach([this]()
		{
			Presentation = nullptr;
			TestWorld.Reset();
		});

		It("still shows a hit on this machine", [this]()
		{
			if (!TestNotNull(TEXT("setup"), Presentation))
			{
				return;
			}
			Presentation->SendHit(42, true, 1.0f, EWoRDamageType::Slash);
			TestTrue(TEXT("one hit shown, a crit"), Presentation->GetDebugString().Contains(TEXT("1 hit(s) shown, last 42 (crit)")));
		});

		It("carries the element multiplier on a hit, and shows a heal apart from hits (B-391b)", [this]()
		{
			if (!TestNotNull(TEXT("setup"), Presentation))
			{
				return;
			}
			constexpr float WeakMultiplier = 1.5f;
			Presentation->SendHit(30, false, WeakMultiplier, EWoRDamageType::Fire);
			Presentation->SendHeal(12);
			const FString Debug = Presentation->GetDebugString();
			TestTrue(TEXT("the multiplier rides with the hit"), Debug.Contains(TEXT("last 30 x1.50")));
			TestTrue(TEXT("one hit, one heal"), Debug.Contains(TEXT("1 hit(s) shown")) && Debug.Contains(TEXT("1 heal(s) shown")));
		});

		It("shows a missed projectile as a Dodged word, not a silent 0, also over a Broken Darkness target (S-89)", [this]()
		{
			if (!TestNotNull(TEXT("setup"), Presentation))
			{
				return;
			}
			Presentation->SendDodge();
			const FString Debug = Presentation->GetDebugString();
			TestTrue(TEXT("one dodge shown, no hit"), Debug.Contains(TEXT("1 dodge(s) shown")) && Debug.Contains(TEXT("0 hit(s) shown")));
			FCombatHitShown Dodge;
			Dodge.bDodged = true;
			TestTrue(TEXT("the HUD shows it"), DamageNumberView::ShouldShow(Dodge));
			TestFalse(TEXT("not as a Negated 0 over a Broken Darkness target"), DamageNumberView::IsNegatedHit(Dodge, true));
			TestEqual(TEXT("the word"), DamageNumberView::MakeStyle(Dodge, false).Text.ToString(), FString(TEXT("Dodged")));
			TestFalse(TEXT("a plain 0 hit still shows nothing"), DamageNumberView::ShouldShow(FCombatHitShown()));
		});

		It("sets up a projectile as a cosmetic copy of the server's launch (B-231b)", [this]()
		{
			UWorld *World = TestWorld->GetWorld();
			AActor *Caster = World ? World->SpawnActor<AActor>() : nullptr;
			AActor *Target = World ? World->SpawnActor<AActor>() : nullptr;
			ASkillProjectile *Copy = World ? World->SpawnActor<ASkillProjectile>() : nullptr;
			if (!TestTrue(TEXT("setup"), Caster && Target && Copy))
			{
				return;
			}
			FCosmeticProjectileLaunch Launch;
			Launch.ProjectileClass = ASkillProjectile::StaticClass();
			Launch.Target = Target;
			Launch.TargetLocation = FVector(1000.0f, 0.0f, 0.0f);
			Launch.Speed = 900.0f;
			Launch.Element = ESpellElement::Water;
			Copy->InitializeCosmetic(Caster, Launch);
			TestTrue(TEXT("a copy"), Copy->IsCosmeticOnly());
			TestTrue(TEXT("its target"), Copy->GetTarget() == Target);
			TestTrue(TEXT("from the caster"), Copy->GetActorLocation().Equals(Caster->GetActorLocation(), 1.0f));
			// S-112: the copy leaves from where the server's projectile left (the casting hand)
			const FVector Hand(40.0f, 25.0f, 130.0f);
			FCosmeticProjectileLaunch FromHand = Launch;
			FromHand.Origin = Hand;
			FromHand.bHasOrigin = true;
			ASkillProjectile *HandCopy = World->SpawnActor<ASkillProjectile>();
			if (TestNotNull(TEXT("S-112 setup"), HandCopy))
			{
				HandCopy->InitializeCosmetic(Caster, FromHand);
				TestTrue(TEXT("S-112: the copy starts at the server's hand"), HandCopy->GetActorLocation().Equals(Hand, 1.0f));
				TestTrue(TEXT("S-112: and passes it on"), HandCopy->MakeCosmeticLaunch().Origin.Equals(Hand, 1.0f));
			}
			const USphereComponent *HitBox = Copy->FindComponentByClass<USphereComponent>();
			TestTrue(TEXT("touches nothing"), HitBox && HitBox->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			const FCosmeticProjectileLaunch Back = Copy->MakeCosmeticLaunch();
			TestTrue(TEXT("the server's fixed spot"), Back.TargetLocation.Equals(Launch.TargetLocation));
			TestEqual(TEXT("the speed"), Back.Speed, Launch.Speed);
			TestTrue(TEXT("the element"), Back.Element == ESpellElement::Water);
		});

		It("sends no VFX standalone, and spawns nothing without a system (B-231c)", [this]()
		{
			if (!TestNotNull(TEXT("setup"), Presentation))
			{
				return;
			}
			FCosmeticVFX VFX;
			Presentation->SendVFX(VFX);
			TestTrue(TEXT("nothing sent"), Presentation->GetDebugString().Contains(TEXT("VFX 0 sent")));
			TestNull(TEXT("no system: nothing spawned"), Presentation->SpawnLocally(VFX));
		});

		It("sends no montage (no clients)", [this]()
		{
			if (!TestNotNull(TEXT("setup"), Presentation))
			{
				return;
			}
			Presentation->SendMontage(NewObject<UAnimMontage>(GetTransientPackage()), 1.0f);
			TestTrue(TEXT("nothing sent"), Presentation->GetDebugString().Contains(TEXT("(0 sent, 0 received)")));
		});
	});
}

#endif
