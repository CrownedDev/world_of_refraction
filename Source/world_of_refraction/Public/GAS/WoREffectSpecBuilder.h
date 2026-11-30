// Q-044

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
