// InfusionLookData.cpp

#include "Infusion/InfusionLookData.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraUserRedirectionParameterStore.h"
#include "WoRLog.h"

namespace
{
	constexpr int32 LEVEL_TWO = 2;
	const FString USER_PREFIX(TEXT("User."));

	FName WithoutUserPrefix(FName Name)
	{
		FString Text = Name.ToString();
		return Text.RemoveFromStart(USER_PREFIX) ? FName(*Text) : Name;
	}

	FString DescribePlace(const TCHAR *Label, const FInfusionLookPlace &Place)
	{
		if (!Place.IsSet())
		{
			return FString::Printf(TEXT("\n  %s: (default)"), Label);
		}
		return FString::Printf(TEXT("\n  %s: %s%s, %d param(s), L2 %d own, scale x%.2f, speed x%.2f, %d colour(s)%s"), Label,
							   *Place.Effect.GetAssetName(), Place.LevelTwoEffect.IsNull() ? TEXT("") : *FString::Printf(TEXT(" (L2 %s)"), *Place.LevelTwoEffect.GetAssetName()),
							   Place.FloatParams.Num(), Place.LevelTwoFloatParams.Num(), Place.LevelTwoScale, Place.LevelTwoSpeed, Place.Colours.Num(),
							   Place.bWorldUp ? TEXT(", world-up") : TEXT(""));
	}
}

TSoftObjectPtr<UNiagaraSystem> FInfusionLookPlace::GetEffect(int32 Level) const
{
	return Level >= LEVEL_TWO && !LevelTwoEffect.IsNull() ? LevelTwoEffect : Effect;
}

FInfusionLookPlace UInfusionLookData::GetPlace(EInfusionLookKind Kind) const
{
	FInfusionLookPlace Shown;
	if (!CoversPlace(Kind))
	{
		return Shown; // D-279: a look for another place shows nothing here (unset: the default plays)
	}
	switch (Kind)
	{
	case EInfusionLookKind::Weapon:
		Shown = Weapon;
		break;
	case EInfusionLookKind::Aura:
		Shown = Body;
		break;
	case EInfusionLookKind::Ring:
	{
		if (Hand.IsSet() || !bHandFromBody || !Body.IsSet())
		{
			Shown = Hand;
			break;
		}
		Shown = Body; // Crown: the body version at hand size
		const float *BodyScale = Body.FloatParams.Find(InfusionLookDefaults::SCALE_ALL_PARAM);
		Shown.FloatParams.Add(InfusionLookDefaults::SCALE_ALL_PARAM, (BodyScale ? *BodyScale : 1.0f) * HandScaleOfBody);
		Shown.FloatParams.Append(HandFloatParams);
		Shown.Offset = Hand.Offset;
		break;
	}
	default:
		break;
	}
	Shown.TintParameter = TintParameter;
	return Shown;
}

FString UInfusionLookData::GetLookString() const
{
	FString Out = FString::Printf(TEXT("%s (%s, %s, tint %s): %s"), *GetName(), *GetLookKey().ToString(),
								  Place == EInfusionLookKind::None ? TEXT("every place") : *UEnum::GetDisplayValueAsText(Place).ToString(),
								  *TintParameter.ToString(), *DisplayName.ToString());
	Out += DescribePlace(TEXT("Weapon"), Weapon);
	Out += DescribePlace(TEXT("Body"), Body);
	Out += Hand.IsSet() || !bHandFromBody ? DescribePlace(TEXT("Hand"), Hand)
										  : FString::Printf(TEXT("\n  Hand: the body's at x%.2f, %d override(s)"), HandScaleOfBody, HandFloatParams.Num());
	return Out;
}

void UInfusionLookData::PrintLook() const
{
	UE_LOG(LogWoR, Display, TEXT("%s"), *GetLookString());
}

FName InfusionLook::GetLookKey(ESpellElement Element, bool bIce)
{
	static const FName IceKey(TEXT("Ice"));
	if (bIce && Element == ESpellElement::Water)
	{
		return IceKey;
	}
	return FName(*StaticEnum<ESpellElement>()->GetNameStringByValue(static_cast<int64>(Element)));
}

TMap<FName, float> InfusionLook::ComputeFloatParams(const FInfusionLookPlace &Place, const TMap<FName, float> &EffectDefaults, int32 Level)
{
	// Every parameter either level touches is set at both, so going back to Level 1 undoes Level 2.
	const bool bLevelTwo = Level >= LEVEL_TWO;
	TMap<FName, float> Params;
	const auto SetBase = [&Params, &Place, &EffectDefaults](FName Param, const float *Fallback)
	{
		const float *Listed = Place.FloatParams.Find(Param);
		const float *Own = EffectDefaults.Find(Param);
		if (const float *Base = Listed ? Listed : (Own ? Own : Fallback))
		{
			Params.Add(Param, *Base);
		}
	};
	for (const TPair<FName, float> &Pair : Place.FloatParams)
	{
		SetBase(Pair.Key, nullptr);
	}
	for (const TPair<FName, float> &Pair : Place.LevelTwoFloatParams)
	{
		SetBase(Pair.Key, nullptr); // a value only Level 2 lists and the effect lacks can't be undone: left
	}
	static const float UNSCALED = 1.0f;
	if (Place.LevelTwoScale != UNSCALED || Place.FloatParams.Contains(InfusionLookDefaults::SCALE_ALL_PARAM))
	{
		SetBase(InfusionLookDefaults::SCALE_ALL_PARAM, &UNSCALED);
	}
	if (Place.LevelTwoSpeed != UNSCALED)
	{
		for (const TPair<FName, float> &Pair : EffectDefaults)
		{
			if (Pair.Key.ToString().StartsWith(InfusionLookDefaults::VELOCITY_PARAM_PREFIX))
			{
				SetBase(Pair.Key, nullptr);
			}
		}
	}
	if (!bLevelTwo)
	{
		return Params;
	}
	for (TPair<FName, float> &Param : Params)
	{
		if (Param.Key == InfusionLookDefaults::SCALE_ALL_PARAM)
		{
			Param.Value *= Place.LevelTwoScale;
		}
		else if (Param.Key.ToString().StartsWith(InfusionLookDefaults::VELOCITY_PARAM_PREFIX))
		{
			Param.Value *= Place.LevelTwoSpeed;
		}
	}
	Params.Append(Place.LevelTwoFloatParams); // Level 2's own values win
	return Params;
}

TArray<TPair<FName, FLinearColor>> InfusionLook::ComputeColours(const FInfusionLookPlace &Place, ESpellElement Element, bool bIce)
{
	TArray<TPair<FName, FLinearColor>> Colours;
	if (Place.Colours.IsEmpty())
	{
		Colours.Emplace(Place.TintParameter, InfusionEffectPalette::GetShade(Element, bIce, EInfusionPaletteShade::Core));
		return Colours;
	}
	for (const FInfusionLookColour &Colour : Place.Colours)
	{
		FLinearColor Value = InfusionEffectPalette::GetShade(Element, bIce, Colour.Shade) * Colour.Brightness;
		Value.A = Colour.Alpha;
		Colours.Emplace(Colour.Parameter, Value);
	}
	return Colours;
}

TMap<FName, float> InfusionLook::GetEffectFloatDefaults(const UNiagaraSystem *System)
{
	TMap<FName, float> Defaults;
	if (!System)
	{
		return Defaults;
	}
	const FNiagaraUserRedirectionParameterStore &Store = System->GetExposedParameters();
	TArray<FNiagaraVariable> Params;
	Store.GetUserParameters(Params);
	for (const FNiagaraVariable &Param : Params)
	{
		if (Param.GetType() == FNiagaraTypeDefinition::GetFloatDef())
		{
			Defaults.Add(WithoutUserPrefix(Param.GetName()), Store.GetParameterValue<float>(Param));
		}
	}
	return Defaults;
}

void InfusionLook::ApplyPlace(UNiagaraComponent &Component, const FInfusionLookPlace &Place, ESpellElement Element, bool bIce, int32 Level)
{
	// shortcut: loads on first use, which may hitch once; preload with the fight's assets if it shows.
	UNiagaraSystem *System = Place.GetEffect(Level).LoadSynchronous();
	if (System && Component.GetAsset() != System)
	{
		Component.SetAsset(System, /*bResetExistingOverrideParameters=*/false); // the Level 2 copy, or back; keeps the weapon mesh
		Component.Activate(true);
	}
	for (const TPair<FName, float> &Param : ComputeFloatParams(Place, GetEffectFloatDefaults(System), Level))
	{
		Component.SetVariableFloat(Param.Key, Param.Value);
	}
	for (const TPair<FName, FLinearColor> &Colour : ComputeColours(Place, Element, bIce))
	{
		Component.SetVariableLinearColor(Colour.Key, Colour.Value);
	}
}
