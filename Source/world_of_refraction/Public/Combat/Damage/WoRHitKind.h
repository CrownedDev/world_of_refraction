// SB-11, D-029, ED-04

#pragma once

#include "CoreMinimal.h"
#include "UObject/Class.h"
#include "Combat/Resistance/EWoRDamageType.h"
#include "WoRHitKind.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWoRHitKind
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	ESpellElement Element = ESpellElement::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	EPhysicalDamageType Physical = EPhysicalDamageType::None;

	/** What the hit deals. FromPair derives it; an override (Ice) is set after. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	EWoRDamageType DamageType = EWoRDamageType::None;

	static FWoRHitKind FromPair(ESpellElement InElement, EPhysicalDamageType InPhysical)
	{
		FWoRHitKind Kind;
		Kind.Element = InElement;
		Kind.Physical = InPhysical;
		Kind.DamageType = WoRDamageType::ToDamageType(InElement, InPhysical);
		return Kind;
	}

	static FWoRHitKind FromPair(ESpellElement InElement, EPhysicalDamageType InPhysical, EWoRDamageType DealtTypeOverride)
	{
		FWoRHitKind Kind = FromPair(InElement, InPhysical);
		if (DealtTypeOverride != EWoRDamageType::None)
		{
			Kind.DamageType = DealtTypeOverride;
		}
		return Kind;
	}

	static EWoRDamageType GetDealtTypeOverride(const FWoRHitKind &Kind)
	{
		return Kind.DamageType == WoRDamageType::ToDamageType(Kind.Element, Kind.Physical) ? EWoRDamageType::None
																						   : Kind.DamageType;
	}

	// D-029
	static FWoRHitKind Ice(EPhysicalDamageType InPhysical = EPhysicalDamageType::None)
	{
		FWoRHitKind Kind = FromPair(ESpellElement::Water, InPhysical);
		Kind.DamageType = EWoRDamageType::Ice;
		return Kind;
	}

	EWoRDamageType ElementType() const
	{
		const bool bDealtIsElemental = DamageType != EWoRDamageType::None && !WoRDamageType::IsPhysical(DamageType);
		return bDealtIsElemental ? DamageType : WoRDamageType::ElementToDamageType(Element);
	}

	FString ToString() const
	{
		return FString::Printf(TEXT("%s / %s -> %s"), *UEnum::GetValueAsString(Element), *UEnum::GetValueAsString(Physical),
							   *UEnum::GetValueAsString(DamageType));
	}
};
