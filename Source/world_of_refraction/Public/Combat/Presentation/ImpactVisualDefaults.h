// Q-369b

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Equipment/Rings/EAdapterForm.h"
#include "Combat/Presentation/CastVisuals.h"
#include "Infusion/InfusionLook.h"
#include "ImpactVisualDefaults.generated.h"

class UNiagaraSystem;
class UInfusionLookData;

namespace ImpactVisualDefaultsAsset
{
	// TODO: author it in the editor (art).
	inline const TCHAR *PATH = TEXT("/Game/Data/Combat/DA_ImpactVisualDefaults.DA_ImpactVisualDefaults");
}

/** One infusion level's look (Crown 2026-11-24): how much brighter (the glow's and trail's tint) and bigger (the glow's Scale_All) it plays. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FInfusionLevelVisual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Glows", meta = (ClampMin = "0.0"))
	float Intensity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Glows", meta = (ClampMin = "0.0"))
	float Size = 1.0f;

	FLinearColor Brighten(const FLinearColor &Color) const
	{
		return FLinearColor(Color.R * Intensity, Color.G * Intensity, Color.B * Intensity, Color.A);
	}
};

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UImpactVisualDefaults : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const UImpactVisualDefaults *Get();

	FString GetDefaultsString() const;

#if WITH_EDITOR
	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintDefaults() const;
#endif

	/** A skill's element's hit visual when the skill has no Impact entry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact Visuals")
	TMap<ESpellElement, TSoftObjectPtr<UNiagaraSystem>> ElementHitVFX;

	/** When neither the skill nor its element has one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact Visuals")
	TSoftObjectPtr<UNiagaraSystem> GenericHitVFX;

	/** A crit without a CritImpact entry plays the hit visual this much larger. TODO: tune. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact Visuals", meta = (ClampMin = "1.0"))
	float CritImpactVFXScale = 1.5f;

	// D-170, Q-394

	/** Each adapter type's cast flash (D-170: Ring is the default type; no per-adapter override). An adapter spell, a
	 *  Refractor's innate spell and an evolution spell play their adapter type's row (Ring with no adapter worn);
	 *  an empty row plays the skill's own Muzzle VFX. TODO: art (AssetAudit: NS_Magic_Circle1_*, element-tinted). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cast Visuals")
	TMap<EAdapterForm, TSoftObjectPtr<UNiagaraSystem>> AdapterCastVFX;

	/** The Generic class's preference when it wears both a weapon and an adapter (Q-394: Adapter). (D-170) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cast Visuals")
	ECastVFXPreference GenericCastVFXPreference = ECastVFXPreference::Adapter;

	/** Every trailing weapon's swing trail (not bows, guns, shields). A ribbon between the user vectors TrailStart and
	 *  TrailEnd (local space), tinted by ElementColor. TODO: art. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Trails")
	TSoftObjectPtr<UNiagaraSystem> WeaponTrailVFX;

	/** The tint with no infusion, a Physical or a Raw one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Trails")
	FLinearColor PlainTrailColor = FLinearColor::White;

	/** A montage with no trail window starts its trail this long (seconds) before its first Impact. TODO: tune. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon Trails", meta = (ClampMin = "0.0"))
	float TrailWindUpSeconds = 0.25f;

	/** Each element's default infusion glow, used when the infusion's display data has no VFXSystem of its own.
	 *  Tinted by ElementColor like any glow. TODO: art. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Glows")
	TMap<ESpellElement, TSoftObjectPtr<UNiagaraSystem>> ElementInfusionGlowVFX;

	/** A Physical infusion's default glow: a source with no element (it deals None). TODO: art. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Glows")
	TSoftObjectPtr<UNiagaraSystem> PhysicalInfusionGlowVFX;

	/** A Raw infusion's default glow (enhanced physical, paid in HP). TODO: art. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Glows")
	TSoftObjectPtr<UNiagaraSystem> RawInfusionGlowVFX;

	/** An Ice infusion's default glow: a Water infusion whose hit deals Ice (Crown 2026-11-24; Ice is Water's damage
	 *  type, ED-04). TODO: art. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Glows")
	TSoftObjectPtr<UNiagaraSystem> IceInfusionGlowVFX;

	/** Each infusion level's look, level 1 first; a level past the end uses the last row. Every glow (all elements,
	 *  Physical, Raw) and the weapon trail's tint use the same table. TODO: tune. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Glows")
	TArray<FInfusionLevelVisual> InfusionLevelVisuals;

	// D-277
	// TODO: art (the editor worker).

	/** The adapter (ring) flame, per element. Attached to RingFingerSockets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks")
	FInfusionLookSet RingFlameLooks;

	/** The body aura (Innate, Evolution, Raw), per element. Attached to the actor, AuraOffset below it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks")
	FInfusionLookSet BodyAuraLooks;

	/** The finger bones, first ring worn first (the index finger). Q-626: the right hand by default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks")
	TArray<FName> RingFingerSockets;

	/** One look per element. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks|Defaults")
	TMap<ESpellElement, TSoftObjectPtr<UInfusionLookData>> DefaultInfusionLooks;

	/** Water's Ice (B-593). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks|Defaults")
	TSoftObjectPtr<UInfusionLookData> DefaultIceInfusionLook;

	/** A Raw infusion's look (enhanced physical, paid in HP), whatever the element; never picked. Empty: Raw plays RawInfusionGlowVFX, as before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks|Defaults")
	TSoftObjectPtr<UInfusionLookData> DefaultRawInfusionLook;

	/** The bone a hand look (an adapter's) rides: the Resonator's palm (Crown: right hand, palm and knuckles). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion Looks|Defaults")
	FName InfusionHandSocket = FName(TEXT("hand_r"));

	UImpactVisualDefaults();

	const UInfusionLookData *GetDefaultInfusionLook(ESpellElement Element, bool bIce, bool bRaw = false) const;

	TSoftObjectPtr<UNiagaraSystem> GetInfusionLookVFX(EInfusionLookKind Kind, ESpellElement Element, bool bRaw = false, bool bIce = false) const;

	TSoftObjectPtr<UNiagaraSystem> GetInfusionGlowVFX(ESpellElement Element, bool bRaw = false, bool bIce = false) const;

	FInfusionLevelVisual GetInfusionLevelVisual(int32 Level) const;

	static FInfusionLevelVisual ForInfusionLevel(int32 Level);
};
