// HybridSpellColors.cpp
// Implementation for Broken Darkness hybrid spell color system

#include "Infusion/HybridSpellColors.h"
#include "Combat/Elements/ElementTable.h"

namespace
{
	constexpr float DARKNESS_OVERLAY_ELEMENT_TINT = 0.1f;

	constexpr float PARTICLE_SPAWN_BRIGHTNESS_BOOST = 1.2f;
	constexpr float PARTICLE_DEATH_DARKNESS_BLEND   = 0.7f;

	constexpr float EMISSIVE_INTENSITY_FORBIDDEN = 2.5f;
	constexpr float EMISSIVE_INTENSITY_NORMAL    = 1.5f;

	constexpr float        PURE_BD_DARKNESS_BLEND = 0.9f;

	constexpr float OVERLOAD_COLOR_BOOST = 1.4f;
	constexpr float OVERLOAD_RED_TINT    = 0.15f;

	constexpr float FORBIDDEN_BLEND_BONUS = 0.15f;

	constexpr float WEAPON_TRAIL_DIM         = 0.6f;
	constexpr float BD_WEAPON_GLOW_FORBIDDEN = 1.8f;
	constexpr float BD_WEAPON_GLOW_NORMAL    = 1.3f;
}

FHybridSpellColorData UHybridSpellColors::GetHybridSpellColors(ESpellElement AbsorbedElement)
{
	if (AbsorbedElement == ESpellElement::Darkness)
	{
		return GetPureBrokenDarknessColors();
	}

	bool bForbidden = IsForbiddenElement(AbsorbedElement);
	float BlendAmount = bForbidden ? ForbiddenDarknessBlend : NormalDarknessBlend;

	FLinearColor Primary = GetPrimaryColor(AbsorbedElement);
	FLinearColor Secondary = GetDarknessOverlayColor(AbsorbedElement);
	FLinearColor Blended = CalculateBlendedColor(Primary, BlendAmount);

	return FHybridSpellColorData(
		AbsorbedElement,
		Primary,
		Secondary,
		Blended,
		BlendAmount,
		bForbidden
	);
}

FLinearColor UHybridSpellColors::GetPrimaryColor(ESpellElement Element)
{
	return ElementColors::GetColorForElement(Element);
}

FLinearColor UHybridSpellColors::GetDarknessOverlayColor(ESpellElement Element)
{
	FLinearColor ElementColor = ElementColors::GetColorForElement(Element);
	
	return FLinearColor(
		DarknessBase.R + (ElementColor.R * DARKNESS_OVERLAY_ELEMENT_TINT),
		DarknessBase.G + (ElementColor.G * DARKNESS_OVERLAY_ELEMENT_TINT),
		DarknessBase.B + (ElementColor.B * DARKNESS_OVERLAY_ELEMENT_TINT),
		1.0f
	);
}

FLinearColor UHybridSpellColors::CalculateBlendedColor(FLinearColor ElementColor, float BlendAmount)
{
	return FLinearColor(
		FMath::Lerp(ElementColor.R, DarknessBase.R, BlendAmount),
		FMath::Lerp(ElementColor.G, DarknessBase.G, BlendAmount),
		FMath::Lerp(ElementColor.B, DarknessBase.B, BlendAmount),
		1.0f
	);
}

bool UHybridSpellColors::IsForbiddenElement(ESpellElement Element)
{
	return ElementTable::ForElement(Element).bBDForbidden;
}

void UHybridSpellColors::GetNiagaraColorParams(ESpellElement AbsorbedElement,
	FLinearColor& OutCoreColor,
	FLinearColor& OutEdgeColor,
	FLinearColor& OutTrailColor,
	float& OutGlowIntensity)
{
	FHybridSpellColorData Data = GetHybridSpellColors(AbsorbedElement);

	OutCoreColor = Data.PrimaryColor;
	
	OutEdgeColor = Data.BlendedColor;
	
	OutTrailColor = Data.SecondaryColor;
	
	OutGlowIntensity = Data.bIsForbidden ? ForbiddenGlowIntensity : 1.0f;
}

FLinearColor UHybridSpellColors::GetParticleSpawnColor(ESpellElement Element)
{
	FLinearColor Base = ElementColors::GetColorForElement(Element);
	
	return FLinearColor(
		FMath::Min(Base.R * PARTICLE_SPAWN_BRIGHTNESS_BOOST, 1.0f),
		FMath::Min(Base.G * PARTICLE_SPAWN_BRIGHTNESS_BOOST, 1.0f),
		FMath::Min(Base.B * PARTICLE_SPAWN_BRIGHTNESS_BOOST, 1.0f),
		1.0f
	);
}

FLinearColor UHybridSpellColors::GetParticleDeathColor(ESpellElement Element)
{
	FLinearColor Base = ElementColors::GetColorForElement(Element);
	return CalculateBlendedColor(Base, PARTICLE_DEATH_DARKNESS_BLEND);
}

void UHybridSpellColors::GetMaterialParams(ESpellElement AbsorbedElement,
	FLinearColor& OutBaseColor,
	FLinearColor& OutEmissiveColor,
	float& OutDarknessAmount,
	float& OutEmissiveIntensity)
{
	FHybridSpellColorData Data = GetHybridSpellColors(AbsorbedElement);

	OutBaseColor = Data.BlendedColor;
	
	OutEmissiveColor = Data.PrimaryColor;
	
	OutDarknessAmount = Data.DarknessBlend;
	
	OutEmissiveIntensity = Data.bIsForbidden ? EMISSIVE_INTENSITY_FORBIDDEN : EMISSIVE_INTENSITY_NORMAL;
}

FHybridSpellColorData UHybridSpellColors::GetPureBrokenDarknessColors()
{
	const FLinearColor BDBlack = ElementColors::Darkness;

	return FHybridSpellColorData(
		ESpellElement::Darkness,
		BDBlack,
		BDBlack,
		BDBlack,
		PURE_BD_DARKNESS_BLEND,
		false
	);
}

FHybridSpellColorData UHybridSpellColors::GetOverloadColors(ESpellElement AbsorbedElement)
{
	FHybridSpellColorData Data = GetHybridSpellColors(AbsorbedElement);

	Data.PrimaryColor = FLinearColor(
		FMath::Min(Data.PrimaryColor.R * OVERLOAD_COLOR_BOOST, 1.0f),
		FMath::Min(Data.PrimaryColor.G * OVERLOAD_COLOR_BOOST, 1.0f),
		FMath::Min(Data.PrimaryColor.B * OVERLOAD_COLOR_BOOST, 1.0f),
		1.0f
	);

	Data.SecondaryColor = FLinearColor(
		Data.SecondaryColor.R + OVERLOAD_RED_TINT,
		Data.SecondaryColor.G,
		Data.SecondaryColor.B,
		1.0f
	);

	Data.BlendedColor = FLinearColor(
		FMath::Lerp(Data.PrimaryColor.R, Data.SecondaryColor.R, Data.DarknessBlend),
		FMath::Lerp(Data.PrimaryColor.G, Data.SecondaryColor.G, Data.DarknessBlend),
		FMath::Lerp(Data.PrimaryColor.B, Data.SecondaryColor.B, Data.DarknessBlend),
		1.0f
	);

	return Data;
}

FHybridSpellColorData UHybridSpellColors::GetInfusionColors(ESpellElement Element, bool bIsBrokenDarkness)
{
	if (!bIsBrokenDarkness)
	{
		FLinearColor ElementColor = ElementColors::GetColorForElement(Element);
		return FHybridSpellColorData(
			Element,
			ElementColor,
			ElementColor,
			ElementColor,
			0.0f,
			false
		);
	}

	return GetHybridSpellColors(Element);
}

FHybridSpellColorData UHybridSpellColors::GetWeaponInfusionColors(ESpellElement Element, bool bIsBrokenDarkness)
{
	if (!bIsBrokenDarkness)
	{
		FLinearColor ElementColor = ElementColors::GetColorForElement(Element);
		return FHybridSpellColorData(
			Element,
			ElementColor,
			ElementColor,
			ElementColor,
			0.0f,
			false
		);
	}

	bool bForbidden = IsForbiddenElement(Element);
	float BlendAmount = bForbidden ? (WeaponDarknessBlend + FORBIDDEN_BLEND_BONUS) : WeaponDarknessBlend;

	FLinearColor Primary = GetPrimaryColor(Element);
	FLinearColor Secondary = GetDarknessOverlayColor(Element);
	FLinearColor Blended = CalculateBlendedColor(Primary, BlendAmount);

	return FHybridSpellColorData(
		Element,
		Primary,
		Secondary,
		Blended,
		BlendAmount,
		bForbidden
	);
}

FHybridSpellColorData UHybridSpellColors::GetAbilityInfusionColors(ESpellElement Element, bool bIsBrokenDarkness)
{
	if (!bIsBrokenDarkness)
	{
		FLinearColor ElementColor = ElementColors::GetColorForElement(Element);
		return FHybridSpellColorData(
			Element,
			ElementColor,
			ElementColor,
			ElementColor,
			0.0f,
			false
		);
	}

	bool bForbidden = IsForbiddenElement(Element);
	float BlendAmount = bForbidden ? (AbilityDarknessBlend + FORBIDDEN_BLEND_BONUS) : AbilityDarknessBlend;

	FLinearColor Primary = GetPrimaryColor(Element);
	FLinearColor Secondary = GetDarknessOverlayColor(Element);
	FLinearColor Blended = CalculateBlendedColor(Primary, BlendAmount);

	return FHybridSpellColorData(
		Element,
		Primary,
		Secondary,
		Blended,
		BlendAmount,
		bForbidden
	);
}

void UHybridSpellColors::GetWeaponInfusionNiagaraParams(ESpellElement Element, bool bIsBrokenDarkness,
	FLinearColor& OutWeaponGlow,
	FLinearColor& OutTrailColor,
	FLinearColor& OutParticleColor,
	float& OutGlowIntensity)
{
	FHybridSpellColorData Data = GetWeaponInfusionColors(Element, bIsBrokenDarkness);

	OutWeaponGlow = Data.PrimaryColor;

	if (bIsBrokenDarkness)
	{
		OutTrailColor = Data.SecondaryColor;
	}
	else
	{
		OutTrailColor = FLinearColor(
			Data.PrimaryColor.R * WEAPON_TRAIL_DIM,
			Data.PrimaryColor.G * WEAPON_TRAIL_DIM,
			Data.PrimaryColor.B * WEAPON_TRAIL_DIM,
			1.0f
		);
	}

	OutParticleColor = Data.BlendedColor;

	if (bIsBrokenDarkness)
	{
		OutGlowIntensity = Data.bIsForbidden ? BD_WEAPON_GLOW_FORBIDDEN : BD_WEAPON_GLOW_NORMAL;
	}
	else
	{
		OutGlowIntensity = 1.0f;
	}
}
