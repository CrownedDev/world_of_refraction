// D-273

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/Presentation/EffectTint.h"
#include "NiagaraComponent.h"
#include "NiagaraTypes.h"
#include "NiagaraSystem.h"

BEGIN_DEFINE_SPEC(FEffectTintSpec, "WoR.Presentation.EffectTint",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FEffectTintSpec)

void FEffectTintSpec::Define()
{
	It("tints Color_ for an element, not for a plain or inherit effect", [this]()
	{
		TestTrue(TEXT("Fire tints"), EffectTint::ShouldSetSoftTofuColour(ESpellElement::Fire));
		TestTrue(TEXT("Wind tints"), EffectTint::ShouldSetSoftTofuColour(ESpellElement::Wind));
		TestFalse(TEXT("None (plain) keeps the pack's look"), EffectTint::ShouldSetSoftTofuColour(ESpellElement::None));
		TestFalse(TEXT("Generic (inherit) keeps the pack's look"), EffectTint::ShouldSetSoftTofuColour(ESpellElement::Generic));
	});

	It("writes the colour to the User.Color_ vector", [this]()
	{
		UNiagaraComponent *Comp = NewObject<UNiagaraComponent>(GetTransientPackage());
		const FLinearColor Colour(0.25f, 0.5f, 0.75f);
		EffectTint::SetSoftTofuColour(*Comp, Colour);
		const FNiagaraVariable Var(FNiagaraTypeDefinition::GetVec3Def(), TEXT("User.Color_"));
		if (TestTrue(TEXT("the vector parameter is set"), Comp->GetOverrideParameters().IndexOf(Var) != INDEX_NONE))
		{
			const FVector3f Value = Comp->GetOverrideParameters().GetParameterValue<FVector3f>(Var);
			TestEqual(TEXT("its value is the colour"), Value, FVector3f(Colour.R, Colour.G, Colour.B));
		}
	});

	It("S-126: also sets User.Color (a LinearColor) on a system that has it, and nowhere else", [this]()
	{
		const FNiagaraVariable UserColor(FNiagaraTypeDefinition::GetColorDef(), EffectTint::USER_COLOR_PARAM);
		UNiagaraSystem *Stylized = NewObject<UNiagaraSystem>(GetTransientPackage());
		Stylized->GetExposedParameters().AddParameter(UserColor, /*bInitialize=*/true);
		UNiagaraSystem *Plain = NewObject<UNiagaraSystem>(GetTransientPackage());
		TestTrue(TEXT("a system exposing User.Color has it"), EffectTint::HasUserColour(Stylized));
		TestFalse(TEXT("one without it does not"), EffectTint::HasUserColour(Plain));
		TestFalse(TEXT("no system, no colour"), EffectTint::HasUserColour(nullptr));

		const FLinearColor Colour(0.25f, 0.5f, 0.75f, 1.0f);
		UNiagaraComponent *Slash = NewObject<UNiagaraComponent>(GetTransientPackage());
		Slash->SetAsset(Stylized);
		EffectTint::SetSoftTofuColour(*Slash, Colour);
		if (TestTrue(TEXT("the slash gets User.Color"), Slash->GetOverrideParameters().IndexOf(UserColor) != INDEX_NONE))
		{
			TestEqual(TEXT("as the colour"), Slash->GetOverrideParameters().GetParameterValue<FLinearColor>(UserColor), Colour);
		}
		UNiagaraComponent *Other = NewObject<UNiagaraComponent>(GetTransientPackage());
		Other->SetAsset(Plain);
		EffectTint::SetSoftTofuColour(*Other, Colour);
		TestEqual(TEXT("a system without it gets no User.Color"), Other->GetOverrideParameters().IndexOf(UserColor), static_cast<int32>(INDEX_NONE));
	});
}

#endif
