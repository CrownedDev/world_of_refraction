// D-273

#pragma once

#include "CoreMinimal.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Combat/Presentation/ParryVisuals.h"

namespace EffectTint
{
	inline const FName SOFTTOFU_COLOR_PARAM(TEXT("Color_"));
	inline const FName USER_COLOR_PARAM(TEXT("User.Color"));  // S-126: NS_Slash_Stylized's one colour, a LinearColor

	// S-126: only a system that exposes it gets User.Color, so a look without one is left as it is
	inline bool HasUserColour(const UNiagaraSystem *System)
	{
		return System && System->GetExposedParameters().FindParameterOffset(FNiagaraVariable(FNiagaraTypeDefinition::GetColorDef(), USER_COLOR_PARAM)) != nullptr;
	}

	// D-273
	inline bool ShouldSetSoftTofuColour(ESpellElement Element)
	{
		return ParryVisuals::IsColouringElement(Element);
	}

	inline void SetSoftTofuColour(UNiagaraComponent &Comp, const FLinearColor &Colour)
	{
		Comp.SetVectorParameter(SOFTTOFU_COLOR_PARAM, FVector(Colour.R, Colour.G, Colour.B));
		if (HasUserColour(Comp.GetAsset()))
		{
			Comp.SetVariableLinearColor(USER_COLOR_PARAM, Colour);
		}
	}
}
