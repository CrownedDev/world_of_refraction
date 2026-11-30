// D-092, Q-044e, Q-044f

#pragma once

#include "CoreMinimal.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Resistance/EWoRDamageType.h"
#include "WoRAbsorb.generated.h"

/** The three absorbing verbs, in spend order (Ward first). */
UENUM(BlueprintType)
enum class EWoRAbsorbVerb : uint8
{
	Ward,
	Shield,
	Barrier
};

/** What a Ward covers. (D-092) */
UENUM(BlueprintType)
enum class EWoRWardScope : uint8
{
	Element,
	Elemental,
	All
};

/** How an absorber's number is spent (the deckbuilder's ChargeMode). */
UENUM(BlueprintType)
enum class EWoRChargeMode : uint8
{
	/** Each caught damage instance negates up to the magnitude and spends a charge (unless unlimited). */
	Uses,
	/** One budget of the magnitude, drawn down across hits. */
	Pool
};

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWoRAbsorbCharge
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Absorb")
	EWoRAbsorbVerb Verb = EWoRAbsorbVerb::Barrier;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Absorb")
	EWoRChargeMode Mode = EWoRChargeMode::Uses;

	/** Ward only: the element it catches (Scope Element). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Absorb")
	ESpellElement Element = ESpellElement::None;

	/** Ward only, Scope Element, Element Water (B-064c, Q-064c): keyed Ice, so it catches Ice hits as well as Water ones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Absorb")
	bool bKeyedIce = false;

	/** Ward only (B-042j2): one element, every element, or everything. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Absorb")
	EWoRWardScope Scope = EWoRWardScope::Element;

	/** Uses: the most one instance negates. Pool: the whole budget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Absorb", meta = (ClampMin = 0))
	int32 Magnitude = 0;

	/** Uses: charges per refill; 0 = unlimited (spends nothing). Ignored for Pool. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Absorb", meta = (ClampMin = 0))
	int32 MaxUses = 0;

	int32 UsesLeft = 0;
	int32 PoolLeft = 0;
	bool bTimed = false;
	int32 Arrival = 0;

	// Q-044
	int32 EffectID = 0;
	int32 SourceKey = 0;

	// D-253
	bool bPartOfCharacter = false;

	void Fill();

	bool Catches(ESpellElement HitElement, EPhysicalDamageType HitPhysical, EWoRDamageType HitDealt = EWoRDamageType::None) const;

	bool IsLive() const;

	bool IsUsedUp() const;

	FString ToString() const;
};

namespace WoRAbsorb
{
	WORLD_OF_REFRACTION_API int32 Spend(TArrayView<FWoRAbsorbCharge *> Charges, int32 Damage, ESpellElement HitElement,
										EPhysicalDamageType HitPhysical, EWoRDamageType HitDealt = EWoRDamageType::None);

	WORLD_OF_REFRACTION_API bool IsValidCharge(const FWoRAbsorbCharge &Charge);
}
