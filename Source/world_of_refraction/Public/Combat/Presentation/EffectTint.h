// D-273

#pragma once

#include "CoreMinimal.h"
#include "NiagaraComponent.h"
#include "Combat/Presentation/ParryVisuals.h"

namespace EffectTint
{
	inline const FName SOFTTOFU_COLOR_PARAM(TEXT("Color_"));

	// D-273
	inline bool ShouldSetSoftTofuColour(ESpellElement Element)
	{
		return ParryVisuals::IsColouringElement(Element);
	}

	inline void SetSoftTofuColour(UNiagaraComponent &Comp, const FLinearColor &Colour)
	{
		Comp.SetVectorParameter(SOFTTOFU_COLOR_PARAM, FVector(Colour.R, Colour.G, Colour.B));
	}
}
