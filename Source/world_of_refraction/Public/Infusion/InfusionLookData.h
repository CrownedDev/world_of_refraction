// InfusionLookData.h
// B-626c (Crown, 2026-11-25: "make infusion data assets we can use for cosmetics and they should be defaults behind the
// scenes ... for now we will have them as items"). One look of one element in its three places (D-277): the weapon
// (a weapon crystal), the body (Innate, Evolution) and the hand (an adapter, the Resonator's palm). Each place has its
// effect, the user parameters it plays with, its Level 2 rule and its colours from the effect palette
// (docs/Design/InfusionVisualDefaults.md). The defaults set (UImpactVisualDefaults::DefaultInfusionLooks) is what every
// character shows; an owned look picked for a character replaces it, place by place (an empty place keeps the default).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Infusion/InfusionEffectPalette.h"
#include "Infusion/InfusionLook.h"
#include "Skills/Definitions/ESpellElement.h"
#include "InfusionLookData.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

namespace InfusionLookDefaults
{
	constexpr float BODY_LEVEL_TWO_SCALE = 1.6f;
	constexpr float BODY_LEVEL_TWO_SPEED = 1.5f;
	constexpr float HAND_SCALE_OF_BODY = 0.2f;
	inline const FName SCALE_ALL_PARAM(TEXT("Scale_All"));
	inline const FString VELOCITY_PARAM_PREFIX(TEXT("Velocity_"));
	inline const FName TINT_PARAM(TEXT("Color_"));
}

/** One colour user parameter: the element's palette shade times Brightness (glowing layers take HDR), with Alpha. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FInfusionLookColour
{
	GENERATED_BODY()

	/** The user parameter, without "User." (Color_Plane1, MainColor, CoreColor). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	FName Parameter;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	EInfusionPaletteShade Shade = EInfusionPaletteShade::Core;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look", meta = (ClampMin = 0))
	float Brightness = 1.0f;

	/** Above 1 is fine: some layers read it as a strength (the aura's Color_Plane2 at 30). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look", meta = (ClampMin = 0))
	float Alpha = 1.0f;
};

/** One place's look: the effect and how it plays at Level 1 and Level 2. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FInfusionLookPlace
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	TSoftObjectPtr<UNiagaraSystem> Effect;

	/** A separate Level 2 copy (a weapon flame with bigger sprites); empty plays Effect at both levels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	TSoftObjectPtr<UNiagaraSystem> LevelTwoEffect;

	/** The Level 1 user parameters, without "User." (Scale_All, Scale_Wave1 0 to switch a layer off, Rate1,
	 *  TrailSpawnRate 1). A parameter not listed keeps the effect's own value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	TMap<FName, float> FloatParams;

	/** Level 2's own values, set over FloatParams (a weapon's more particles: Rate1 270, TrailSpawnRate 2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	TMap<FName, float> LevelTwoFloatParams;

	/** Level 2 multiplies Scale_All by this (the body: 1.6). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look", meta = (ClampMin = 0))
	float LevelTwoScale = 1.0f;

	/** Level 2 multiplies every Velocity_* parameter by this, listed or the effect's own (the body: 1.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look", meta = (ClampMin = 0))
	float LevelTwoSpeed = 1.0f;

	/** The colour parameters; none sets the look's tint parameter to the element's core. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	TArray<FInfusionLookColour> Colours;

	FName TintParameter = InfusionLookDefaults::TINT_PARAM;

	/** From the place (the weapon, the hand bone, the body's feet). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	FVector Offset = FVector::ZeroVector;

	/** The effect's up stays world-up however the weapon or hand turns (B-626b: forces follow the component). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	bool bWorldUp = true;

	bool IsSet() const { return !Effect.IsNull(); }

	TSoftObjectPtr<UNiagaraSystem> GetEffect(int32 Level) const;
};

namespace InfusionLook
{
	WORLD_OF_REFRACTION_API FName GetLookKey(ESpellElement Element, bool bIce);

	WORLD_OF_REFRACTION_API TMap<FName, float> ComputeFloatParams(const FInfusionLookPlace &Place, const TMap<FName, float> &EffectDefaults, int32 Level);

	WORLD_OF_REFRACTION_API TArray<TPair<FName, FLinearColor>> ComputeColours(const FInfusionLookPlace &Place, ESpellElement Element, bool bIce);

	WORLD_OF_REFRACTION_API TMap<FName, float> GetEffectFloatDefaults(const UNiagaraSystem *System);

	WORLD_OF_REFRACTION_API void ApplyPlace(UNiagaraComponent &Component, const FInfusionLookPlace &Place, ESpellElement Element, bool bIce, int32 Level);
}

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UInfusionLookData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The cosmetic's name in the Cosmetics tab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	ESpellElement Element = ESpellElement::Fire;

	/** Water's Ice (B-593), a look of its own (Element Water). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	bool bIce = false;

	/** D-279: the one place a cosmetic look unlocks (Weapon Glow, Ring Flame = the hand, Body Aura). None: every place,
	 *  as the defaults are (their places are filled in all three). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	EInfusionLookKind Place = EInfusionLookKind::None;

	/** A weapon crystal's look, on the weapon in hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	FInfusionLookPlace Weapon;

	/** An Innate or Evolution infusion's look, on the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	FInfusionLookPlace Body;

	/** An adapter's look, at the palm. Empty with bHandFromBody: the body's at HandScaleOfBody, with HandFloatParams
	 *  over it (a floor ring off: Scale_Wave1 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	FInfusionLookPlace Hand;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	bool bHandFromBody = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look", meta = (ClampMin = 0))
	float HandScaleOfBody = InfusionLookDefaults::HAND_SCALE_OF_BODY;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	TMap<FName, float> HandFloatParams;

	/** The one tint user parameter of this look's effects, without "User.": Color_ (SoftTofu), MainColor (Kiki). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Look")
	FName TintParameter = InfusionLookDefaults::TINT_PARAM;

	FInfusionLookPlace GetPlace(EInfusionLookKind Kind) const;

	FName GetLookKey() const { return InfusionLook::GetLookKey(Element, bIce); }

	// D-279
	bool CoversPlace(EInfusionLookKind Kind) const { return Kind != EInfusionLookKind::None && (Place == EInfusionLookKind::None || Place == Kind); }

	FString GetLookString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintLook() const;
};
