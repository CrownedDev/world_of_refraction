// InfusionEffectPalette.h
// B-626c (Crown, 2026-11-25; docs/PIE/qa/2026-11-25/B-626b/README.md): the infusion effects' own colours, a deep shade and
// a full-strength core per element, beside the UI's ElementColors (B-636). The hues are Crown's (red Fire, blue Water,
// yellow Earth, jade Wind, orange Lightning); no white except Light; Darkness is black. Linear; sRGB in the comment.

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"
#include "InfusionEffectPalette.generated.h"

/** Which of an element's two effect colours a layer takes. */
UENUM(BlueprintType)
enum class EInfusionPaletteShade : uint8
{
	/** The deep shade (the effects' MainColor). */
	Deep UMETA(DisplayName = "Deep"),
	/** The full-strength core (CoreColor, an Aura Pack Color_*). */
	Core UMETA(DisplayName = "Core"),
};

namespace InfusionEffectPalette
{
	inline const FLinearColor FireDeep = FLinearColor(0.392f, 0.006f, 0.0f);
	inline const FLinearColor FireCore = FLinearColor(1.0f, 0.010f, 0.0f);
	inline const FLinearColor WaterDeep = FLinearColor(0.0f, 0.067f, 0.392f);
	inline const FLinearColor WaterCore = FLinearColor(0.0f, 0.159f, 1.0f);
	inline const FLinearColor WindDeep = FLinearColor(0.0f, 0.392f, 0.147f);
	inline const FLinearColor WindCore = FLinearColor(0.0f, 1.0f, 0.361f);
	inline const FLinearColor LightningDeep = FLinearColor(0.392f, 0.056f, 0.0f);
	inline const FLinearColor LightningCore = FLinearColor(1.0f, 0.133f, 0.0f);
	inline const FLinearColor EarthDeep = FLinearColor(0.392f, 0.392f, 0.007f);
	inline const FLinearColor EarthCore = FLinearColor(1.0f, 1.0f, 0.014f);
	inline const FLinearColor IceDeep = FLinearColor(0.056f, 0.352f, 0.392f);
	inline const FLinearColor IceCore = FLinearColor(0.133f, 0.888f, 1.0f);
	inline const FLinearColor VoidDeep = FLinearColor(0.305f, 0.016f, 0.392f);
	inline const FLinearColor VoidCore = FLinearColor(0.776f, 0.033f, 1.0f);
	inline const FLinearColor RealityDeep = FLinearColor(0.012f, 0.0f, 0.392f);
	inline const FLinearColor RealityCore = FLinearColor(0.023f, 0.0f, 1.0f);
	inline const FLinearColor LightDeep = FLinearColor(0.578f, 0.578f, 0.578f);
	inline const FLinearColor LightCore = FLinearColor::White;
	inline const FLinearColor DarknessShade = FLinearColor::Black;

	inline FLinearColor GetShade(ESpellElement Element, bool bIce, EInfusionPaletteShade Shade)
	{
		const bool bCore = Shade == EInfusionPaletteShade::Core;
		if (bIce && Element == ESpellElement::Water)
		{
			return bCore ? IceCore : IceDeep;
		}
		switch (Element)
		{
		case ESpellElement::Fire:
			return bCore ? FireCore : FireDeep;
		case ESpellElement::Water:
			return bCore ? WaterCore : WaterDeep;
		case ESpellElement::Wind:
			return bCore ? WindCore : WindDeep;
		case ESpellElement::Lightning:
			return bCore ? LightningCore : LightningDeep;
		case ESpellElement::Earth:
			return bCore ? EarthCore : EarthDeep;
		case ESpellElement::Void:
			return bCore ? VoidCore : VoidDeep;
		case ESpellElement::Reality:
			return bCore ? RealityCore : RealityDeep;
		case ESpellElement::Light:
			return bCore ? LightCore : LightDeep;
		case ESpellElement::Darkness:
			return DarknessShade;
		default:
			return FLinearColor::White;
		}
	}
}
