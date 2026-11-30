// InfusionLook.h
// B-626 (D-277, Crown 2026-11-25): an infusion's look depends on its source. A weapon crystal shows the weapon glow, an
// adapter (ring) a flame on a finger, Innate or Evolution (and Raw, Q-626) an aura on the body. Stacked sources (B-435)
// each show their own kind at once. Only the defaults exist now (UImpactVisualDefaults); a later look picker may
// replace a kind's look with another of the same kind only (CanWear).

#pragma once

#include "CoreMinimal.h"
#include "Infusion/EInfusionSourceOption.h"
#include "Skills/Definitions/ESpellElement.h"
#include "InfusionLook.generated.h"

class UNiagaraSystem;
struct FLoadoutSlot;

/** Where an infusion's look shows: what kind of look a source wears. */
UENUM(BlueprintType)
enum class EInfusionLookKind : uint8
{
	None UMETA(DisplayName = "None"),
	/** The weapon glow, on the weapon in hand (a weapon crystal). */
	Weapon UMETA(DisplayName = "Weapon Glow"),
	/** A flame on the finger the adapter is worn on. */
	Ring UMETA(DisplayName = "Ring Flame"),
	/** An aura around the body (Innate, Evolution, Raw). */
	Aura UMETA(DisplayName = "Body Aura"),
};

/** One kind's looks: each element's, then a default (a missing element row, Raw). Tinted by ElementColor and the
 *  SoftTofu User.Color_. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FInfusionLookSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks")
	TMap<ESpellElement, TSoftObjectPtr<UNiagaraSystem>> ElementVFX;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks")
	TSoftObjectPtr<UNiagaraSystem> DefaultVFX;

	TSoftObjectPtr<UNiagaraSystem> GetVFX(ESpellElement Element) const;
};

namespace InfusionLook
{
	// Q-626
	WORLD_OF_REFRACTION_API TArray<FName> GetDefaultRingFingerSockets();

	WORLD_OF_REFRACTION_API EInfusionLookKind KindForSource(EInfusionSourceOption Source);

	inline bool CanWear(EInfusionLookKind Look, EInfusionLookKind Place) { return Look != EInfusionLookKind::None && Look == Place; }

	WORLD_OF_REFRACTION_API int32 RingFingerIndex(const TArray<FLoadoutSlot> &Slots, const FLoadoutSlot *InUse);

	WORLD_OF_REFRACTION_API FName FingerSocket(const TArray<FName> &Sockets, int32 FingerIndex);

	WORLD_OF_REFRACTION_API TArray<EInfusionLookKind> KindsForStack(const TArray<EInfusionSourceOption> &Stack);
}
