// WoRAbsorb.h
// GAS stage 3 (B-042j, D-092): the absorbing family, Barrier / Shield / Ward, ported from the deckbuilder
// (`04-effects.md` "The charge family", EffectsOverhaul.md §2.5). One mechanism, three scopes:
// Barrier catches any damage, Shield physical damage (no element + a physical type), Ward one element.
// Spent by Uses (each caught damage instance spends one charge and negates up to the magnitude;
// 0 charges = unlimited, spends nothing) or by Pool (one budget drawn down across hits).
// Order: Ward, then Shield, then Barrier; oldest first within a verb. A charge that catches nothing
// isn't spent. In our hit they sit after Guard and Defense (Q-044e B), one damage instance per impact
// (Q-044f A). The charges live on the holder's UWoRTurnEffectTracker, keyed by their absorb GE.
// Debug: FWoRAbsorbCharge::ToString, the tracker's GetDebugString, `wor.Absorb.Add`.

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
