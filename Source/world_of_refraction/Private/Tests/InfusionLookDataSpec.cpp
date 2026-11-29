// InfusionLookDataSpec.cpp
// B-626c: an infusion look's places play Crown's rules (docs/Design/InfusionVisualDefaults.md): Level 2 is the same
// effect, Scale_All x1.6 and every Velocity_* x1.5 on the body, a weapon's own Level 2 values; Level 1 undoes it; the
// hand is the body version at x0.2 with its overrides; colours come from the effect palette.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Infusion/InfusionLookData.h"

namespace
{
	constexpr float LOOK_SPEC_TOLERANCE = 0.0001f;
	const FName SPEC_SCALE(TEXT("Scale_All"));
	const FName SPEC_VELOCITY(TEXT("Velocity_Sparks1"));
	const FName SPEC_UNLISTED_VELOCITY(TEXT("Velocity_Stone1"));
	const FName SPEC_LAYER(TEXT("Scale_Wave1"));
	const FName SPEC_RATE(TEXT("Rate1"));

	FInfusionLookPlace MakeBody()
	{
		FInfusionLookPlace Body;
		Body.Effect = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Spec/NS_SpecBody.NS_SpecBody")));
		Body.FloatParams = {{SPEC_SCALE, 1.0f}, {SPEC_VELOCITY, 2.0f}};
		Body.LevelTwoScale = InfusionLookDefaults::BODY_LEVEL_TWO_SCALE;
		Body.LevelTwoSpeed = InfusionLookDefaults::BODY_LEVEL_TWO_SPEED;
		return Body;
	}
}

BEGIN_DEFINE_SPEC(FInfusionLookDataSpec, "WoR.Presentation.InfusionLookData", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FInfusionLookDataSpec)

void FInfusionLookDataSpec::Define()
{
	It("plays the body bigger and faster at Level 2, the effect's own speeds too, and undoes it at Level 1", [this]()
	{
		const FInfusionLookPlace Body = MakeBody();
		const TMap<FName, float> EffectOwn = {{SPEC_UNLISTED_VELOCITY, 0.5f}, {SPEC_RATE, 100.0f}};
		const TMap<FName, float> Two = InfusionLook::ComputeFloatParams(Body, EffectOwn, 2);
		TestEqual(TEXT("Scale_All x1.6"), Two.FindRef(SPEC_SCALE), 1.6f, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("a listed Velocity_ x1.5"), Two.FindRef(SPEC_VELOCITY), 3.0f, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("the effect's own Velocity_ x1.5"), Two.FindRef(SPEC_UNLISTED_VELOCITY), 0.75f, LOOK_SPEC_TOLERANCE);
		TestFalse(TEXT("an unrelated parameter untouched"), Two.Contains(SPEC_RATE));

		const TMap<FName, float> One = InfusionLook::ComputeFloatParams(Body, EffectOwn, 1);
		TestEqual(TEXT("Level 1: Scale_All back"), One.FindRef(SPEC_SCALE), 1.0f, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("Level 1: the listed speed back"), One.FindRef(SPEC_VELOCITY), 2.0f, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("Level 1: the effect's own speed back"), One.FindRef(SPEC_UNLISTED_VELOCITY), 0.5f, LOOK_SPEC_TOLERANCE);
	});

	It("sets a weapon's own Level 2 values and puts them back at Level 1", [this]()
	{
		FInfusionLookPlace Weapon;
		Weapon.FloatParams = {{SPEC_RATE, 90.0f}};
		Weapon.LevelTwoFloatParams = {{SPEC_RATE, 270.0f}};
		TestEqual(TEXT("Level 2: Rate1 270"), InfusionLook::ComputeFloatParams(Weapon, {}, 2).FindRef(SPEC_RATE), 270.0f, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("Level 1: Rate1 90"), InfusionLook::ComputeFloatParams(Weapon, {}, 1).FindRef(SPEC_RATE), 90.0f, LOOK_SPEC_TOLERANCE);
		TestFalse(TEXT("no Scale_All set when the place has no size rule"), InfusionLook::ComputeFloatParams(Weapon, {}, 2).Contains(SPEC_SCALE));
	});

	It("builds the hand from the body at x0.2 with its overrides", [this]()
	{
		UInfusionLookData *Look = NewObject<UInfusionLookData>();
		Look->Body = MakeBody();
		Look->HandFloatParams = {{SPEC_LAYER, 0.0f}};
		const FInfusionLookPlace Hand = Look->GetPlace(EInfusionLookKind::Ring);
		TestTrue(TEXT("the body's effect"), Hand.Effect == Look->Body.Effect);
		TestEqual(TEXT("Scale_All = body x0.2"), Hand.FloatParams.FindRef(SPEC_SCALE), InfusionLookDefaults::HAND_SCALE_OF_BODY, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("the floor ring off"), Hand.FloatParams.FindRef(SPEC_LAYER), 0.0f, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("its Level 2 is x1.6 of the hand size"), InfusionLook::ComputeFloatParams(Hand, {}, 2).FindRef(SPEC_SCALE),
				  InfusionLookDefaults::HAND_SCALE_OF_BODY * InfusionLookDefaults::BODY_LEVEL_TWO_SCALE, LOOK_SPEC_TOLERANCE);
		TestFalse(TEXT("an empty weapon place falls back"), Look->GetPlace(EInfusionLookKind::Weapon).IsSet());
	});

	It("colours from the effect palette: the core by default, a layer's shade times its brightness", [this]()
	{
		FInfusionLookPlace Plain;
		const TArray<TPair<FName, FLinearColor>> Tint = InfusionLook::ComputeColours(Plain, ESpellElement::Wind, false);
		TestTrue(TEXT("Color_ at Wind's core"), Tint.Num() == 1 && Tint[0].Key == InfusionLookDefaults::TINT_PARAM && Tint[0].Value == InfusionEffectPalette::WindCore);

		FInfusionLookPlace Layered;
		Layered.Colours.Add({TEXT("Color_Plane1"), EInfusionPaletteShade::Deep, 10.0f, 0.3f});
		const TArray<TPair<FName, FLinearColor>> Layer = InfusionLook::ComputeColours(Layered, ESpellElement::Fire, false);
		TestTrue(TEXT("one layer"), Layer.Num() == 1);
		TestEqual(TEXT("deep red x10"), Layer[0].Value.R, InfusionEffectPalette::FireDeep.R * 10.0f, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("its alpha"), Layer[0].Value.A, 0.3f, LOOK_SPEC_TOLERANCE);
		TestEqual(TEXT("Water's Ice takes Ice's core"), InfusionLook::ComputeColours(Plain, ESpellElement::Water, true)[0].Value, InfusionEffectPalette::IceCore);
		TestEqual(TEXT("no white but Light: Darkness black"), InfusionEffectPalette::GetShade(ESpellElement::Darkness, false, EInfusionPaletteShade::Core), FLinearColor::Black);
	});

	It("tints through the look's own tint parameter in every place (Kiki: MainColor)", [this]()
	{
		static const FName KIKI_TINT(TEXT("MainColor"));
		UInfusionLookData *Look = NewObject<UInfusionLookData>();
		Look->Body = MakeBody();
		Look->TintParameter = KIKI_TINT;
		for (const EInfusionLookKind Kind : {EInfusionLookKind::Weapon, EInfusionLookKind::Aura, EInfusionLookKind::Ring})
		{
			const TArray<TPair<FName, FLinearColor>> Tint = InfusionLook::ComputeColours(Look->GetPlace(Kind), ESpellElement::Reality, false);
			TestTrue(TEXT("MainColor at Reality's core"), Tint.Num() == 1 && Tint[0].Key == KIKI_TINT && Tint[0].Value == InfusionEffectPalette::RealityCore);
		}
	});

	It("keys a look by its element, Water's Ice by Ice", [this]()
	{
		TestEqual(TEXT("Fire"), InfusionLook::GetLookKey(ESpellElement::Fire, false), FName(TEXT("Fire")));
		TestEqual(TEXT("Ice"), InfusionLook::GetLookKey(ESpellElement::Water, true), FName(TEXT("Ice")));
		TestEqual(TEXT("Ice only on Water"), InfusionLook::GetLookKey(ESpellElement::Fire, true), FName(TEXT("Fire")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
