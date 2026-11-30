// WoREffectSpecBuilder.h
// GAS stage 3 (B-042b, step 6): turns an enum-path effect (FActiveSkillEffect) into a GameplayEffect
// spec: the family class for its type, SetByCaller.Magnitude = its stacked value, its identity in
// the FWoREffectContext, Immunity.* / Effect.Origin.Gear as dynamic tags, and a tick spec for a
// DOT or HOT. Apply replaces the target's GE of the same identity (Q-044 A: replace, fresh span)
// and hands a timed effect to the target's UWoRTurnEffectTracker. The enum path still decides
// stacking, does-not-stack and fires-once; the facade (B-042c) mirrors its result through here.
// Every type but None has a family (B-042k); None and instant effects build nothing.
// Debug: GetDebugString (every GE on an ASC with its identity and magnitude).

#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayEffectTypes.h"
#include "GAS/WoREffectContext.h"
#include "Templates/SubclassOf.h"

class AActor;
class UAbilitySystemComponent;
class UGameplayEffect;
struct FActiveSkillEffect;

struct FWoRBuiltEffect
{
	FGameplayEffectSpecHandle Spec;
	FGameplayEffectSpecHandle TickSpec;
	int32 Turns = 0;
	bool bPermanent = false;

	bool IsValid() const { return Spec.IsValid(); }
};

struct FWoRActiveEffectView
{
	FWoREffectIdentity Identity;
	float Magnitude = 0.0f;
};

struct WORLD_OF_REFRACTION_API FWoREffectSpecBuilder
{
	static TSubclassOf<UGameplayEffect> GetEffectClass(ESkillEffectType Type);

	static FWoREffectIdentity MakeIdentity(const FActiveSkillEffect &Effect);

	static FWoRBuiltEffect Build(UAbilitySystemComponent &TargetASC, const FActiveSkillEffect &Effect, AActor *Source,
								 bool bAlreadyStored = false);

	static FActiveGameplayEffectHandle Apply(AActor *Target, const FActiveSkillEffect &Effect, AActor *Source);

	static FActiveGameplayEffectHandle FindByIdentity(const UAbilitySystemComponent &ASC, const FWoREffectIdentity &Identity);

	static float SumMagnitude(const UAbilitySystemComponent &ASC, ESkillEffectType Type);

	static float SumMagnitudeForElement(const UAbilitySystemComponent &ASC, ESkillEffectType Type, ESpellElement Element);

	static float SumMagnitudeForHit(const UAbilitySystemComponent &ASC, ESkillEffectType Type, ESpellElement HitElement, bool bHitIsSpell);

	static TArray<FWoRActiveEffectView> GetEffectsOfType(const UAbilitySystemComponent &ASC, ESkillEffectType Type);

	static FString GetDebugString(const UAbilitySystemComponent &ASC);

	// Q-042f
	static FGameplayEffectSpecHandle BuildStatSources(UAbilitySystemComponent &ASC, TSubclassOf<UGameplayEffect> SourcesClass, float Level,
													  float GearFactor, float StoneFactor, float TransientFactor);

	static FGameplayEffectSpecHandle BuildPoolSources(UAbilitySystemComponent &ASC, TSubclassOf<UGameplayEffect> PoolClass, float Level,
													  float GearAmount, float PercentFactor);
};
