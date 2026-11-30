// D-029, Q-145b, D-148, Q-358, SB-19, SB-21

#pragma once

#include "CoreMinimal.h"
#include "Combat/Resistance/EWoRDamageType.h"

namespace ResistanceColumns
{
	constexpr EWoRDamageType PHYSICAL_COLUMN = EWoRDamageType::Slash;

	constexpr float PHYSICAL_FIELD_COUNT = 3.0f;

	// Q-064c
	inline const TArray<EWoRDamageType> &Types()
	{
		static const TArray<EWoRDamageType> ColumnTypes = {
			EWoRDamageType::Fire, EWoRDamageType::Water, EWoRDamageType::Earth, EWoRDamageType::Wind,
			EWoRDamageType::Light, EWoRDamageType::Darkness, EWoRDamageType::Lightning, EWoRDamageType::Void,
			EWoRDamageType::Reality, PHYSICAL_COLUMN, EWoRDamageType::Ice};
		return ColumnTypes;
	}

	// Q-064c, Q-145b
	constexpr int32 ROLLED_COLUMN_COUNT = 10;

	template <class TRow>
	auto Field(TRow &Row, EWoRDamageType Type) -> decltype(&Row.Fire)
	{
		switch (Type)
		{
		case EWoRDamageType::Fire:      return &Row.Fire;
		case EWoRDamageType::Water:     return &Row.Water;
		case EWoRDamageType::Earth:     return &Row.Earth;
		case EWoRDamageType::Wind:      return &Row.Wind;
		case EWoRDamageType::Light:     return &Row.Light;
		case EWoRDamageType::Darkness:  return &Row.Darkness;
		case EWoRDamageType::Lightning: return &Row.Lightning;
		case EWoRDamageType::Void:      return &Row.Void;
		case EWoRDamageType::Reality:   return &Row.Reality;
		case EWoRDamageType::Slash:     return &Row.Slash;
		case EWoRDamageType::Pierce:    return &Row.Pierce;
		case EWoRDamageType::Impact:    return &Row.Impact;
		case EWoRDamageType::Ice:       return &Row.Ice;
		case EWoRDamageType::None:
		default:
			return nullptr;
		}
	}

	// Q-358
	template <class TRow>
	float Get(const TRow &Row, EWoRDamageType Type)
	{
		if (WoRDamageType::IsPhysical(Type))
		{
			return (Row.Slash + Row.Pierce + Row.Impact) / PHYSICAL_FIELD_COUNT;
		}
		const float *Value = ResistanceColumns::Field(Row, Type);
		return Value ? *Value : 0.0f;
	}

	template <class TRow>
	void Set(TRow &Row, EWoRDamageType Type, float Value)
	{
		if (WoRDamageType::IsPhysical(Type))
		{
			Row.Slash = Value;
			Row.Pierce = Value;
			Row.Impact = Value;
			return;
		}
		if (float *Stored = ResistanceColumns::Field(Row, Type))
		{
			*Stored = Value;
		}
	}

	template <class TTo, class TFrom>
	TTo Convert(const TFrom &From)
	{
		TTo To{};
		for (const EWoRDamageType Type : Types())
		{
			ResistanceColumns::Set(To, Type, ResistanceColumns::Get(From, Type));
		}
		return To;
	}

	template <class TInto, class TOther>
	void Add(TInto &Into, const TOther &Other)
	{
		for (const EWoRDamageType Type : Types())
		{
			ResistanceColumns::Set(Into, Type, ResistanceColumns::Get(Into, Type) + ResistanceColumns::Get(Other, Type));
		}
	}

	template <class TA, class TB>
	bool Equal(const TA &A, const TB &B)
	{
		for (const EWoRDamageType Type : Types())
		{
			if (ResistanceColumns::Get(A, Type) != ResistanceColumns::Get(B, Type))
			{
				return false;
			}
		}
		return true;
	}

	template <class TRow>
	FString ToString(const TRow &R)
	{
		return FString::Printf(TEXT("Fi %+.0f Wa %+.0f Ea %+.0f Wi %+.0f Li %+.0f Da %+.0f Lt %+.0f Vo %+.0f Re %+.0f | Ph %+.0f | Ic %+.0f"),
							   R.Fire, R.Water, R.Earth, R.Wind, R.Light, R.Darkness, R.Lightning, R.Void, R.Reality,
							   ResistanceColumns::Get(R, PHYSICAL_COLUMN), R.Ice);
	}
}
