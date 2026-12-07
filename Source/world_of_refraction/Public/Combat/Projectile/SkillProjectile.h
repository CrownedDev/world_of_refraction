
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Skills/Definitions/ESpellDeliveryType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "SkillProjectile.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class USphereComponent;
class USpellData;
class USkillDataBase;
struct FSkillCastEntry;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(
    FOnSkillImpact,
    AActor *, Target,
    FVector, ImpactLocation,
    float, ImpactRadius,
    int32, Damage,
    int32, CastEntryIndex);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnSkillDodged,
    AActor *, Target,
    FVector, ImpactLocation);

/** What a client needs to fly a cosmetic copy of the server's projectile (CombatPresentation multicast). */
USTRUCT()
struct WORLD_OF_REFRACTION_API FCosmeticProjectileLaunch
{
	GENERATED_BODY()

	UPROPERTY()
	TSubclassOf<class ASkillProjectile> ProjectileClass;

	UPROPERTY()
	TObjectPtr<UNiagaraSystem> MuzzleFX = nullptr;

	UPROPERTY()
	TObjectPtr<UNiagaraSystem> TrailFX = nullptr;

	UPROPERTY()
	TObjectPtr<UNiagaraSystem> ImpactFX = nullptr;

	UPROPERTY()
	TObjectPtr<AActor> Target = nullptr;

	/** Where the server's projectile flies (the target's spot at cast time). */
	UPROPERTY()
	FVector TargetLocation = FVector::ZeroVector;

	UPROPERTY()
	float Speed = 0.0f;

	UPROPERTY()
	ESpellElement Element = ESpellElement::None;

	UPROPERTY()
	float VisualScale = 1.0f;

	/** S-112: where the server's projectile left from (the casting hand), so the copy starts there too. */
	UPROPERTY()
	FVector Origin = FVector::ZeroVector;

	UPROPERTY()
	bool bHasOrigin = false;
};

/**
 * ASkillProjectile
 *
 * Unified spell delivery actor that handles:
 * - Projectile: Travels to fixed location, dodgeable by moving
 *
 * AOE and Instant spells don't use this actor.
 *
 * Usage:
 * 1. Spawn via SpawnActor
 * 2. Call InitializeProjectile() with spell data
 * 3. Call SetVFXAssets() to assign Niagara systems
 * 4. Bind to OnSkillImpact/OnSkillDodged events
 */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API ASkillProjectile : public AActor
{
    GENERATED_BODY()

public:
    ASkillProjectile();

protected:
    /** Root scene component */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    USceneComponent *Root;

    /** Collision detection sphere - sized by ImpactRadius */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    USphereComponent *HitBox;

    /** VFX: Spawn flash at caster (optional) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|VFX")
    UNiagaraComponent *MuzzleFX;

    /** VFX: Traveling projectile visual */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|VFX")
    UNiagaraComponent *ProjectileFX;

    /** VFX: Impact effect (spawned on hit/miss) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|VFX")
    UNiagaraComponent *HitFX;

public:

    /** Called when spell reaches target / impact point */
    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnSkillImpact OnSkillImpact;

    /** Called when target successfully dodged */
    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnSkillDodged OnSkillDodged;

protected:
    /** Delivery behavior type */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    ESpellDeliveryType DeliveryType;

    /** Element for VFX coloring */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    ESpellElement Element;

    /** Reference to the source skill data (spell, ability, or attack). */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    USkillDataBase *SourceSpell;

    /** Who cast this spell */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    AActor *Caster;

    /** Primary target actor */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    AActor *Target;

    /** Target location at cast time (for projectile) */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    FVector TargetLocation;

    /** S-112: where it left from (GetLaunchOrigin, or the server's for a cosmetic copy). */
    FVector LaunchOrigin = FVector::ZeroVector;

    /** Travel speed (units/second) */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    float Speed;

    /** Final calculated impact radius */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    float ImpactRadius;

    /** Final calculated damage */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    int32 Damage;

    /** Visual scale for VFX */
    UPROPERTY(BlueprintReadOnly, Category = "Config")
    float VisualScale;

public:

    /**
     * Initialize the projectile with spell data and combat context
     * Call this immediately after spawning
     *
     * @param Spell Source spell data asset
     * @param InCaster Actor who cast this spell
     * @param InTarget Target actor
     * @param FinalImpactRadius Calculated impact radius (BaseSize * HitboxRatio * multipliers)
     * @param FinalVisualScale Calculated visual scale for VFX
     * @param FinalDamage Calculated damage value
     */
    UFUNCTION(BlueprintCallable, Category = "SkillProjectile")
    void InitializeProjectile(
        USpellData *Spell,
        AActor *InCaster,
        AActor *InTarget,
        float FinalImpactRadius,
        float FinalVisualScale,
        int32 FinalDamage,
        ESpellElement InResolvedElement);

    void InitializeProjectile(
        const FSkillCastEntry &Entry,
        USkillDataBase *Skill,
        AActor *InCaster,
        AActor *InTarget,
        float FinalImpactRadius,
        float FinalVisualScale,
        int32 FinalDamage,
        int32 InCastEntryIndex,
        ESpellElement InResolvedElement);

    void InitializeProjectile(
        const FSkillCastEntry &Entry,
        USpellData *Spell,
        AActor *InCaster,
        AActor *InTarget,
        float FinalImpactRadius,
        float FinalVisualScale,
        int32 FinalDamage,
        int32 InCastEntryIndex,
        ESpellElement InResolvedElement);

    /**
     * Set VFX assets (call after Initialize or set via defaults)
     *
     * @param InMuzzleFX Spawn flash effect (optional)
     * @param InProjectileFX Traveling projectile effect
     * @param InHitFX Impact explosion effect (optional)
     */
    UFUNCTION(BlueprintCallable, Category = "SkillProjectile|VFX")
    void SetVFXAssets(
        UNiagaraSystem *InMuzzleFX,
        UNiagaraSystem *InProjectileFX,
        UNiagaraSystem *InHitFX);

    UFUNCTION(BlueprintCallable, Category = "SkillProjectile")
    void Launch();

    FCosmeticProjectileLaunch MakeCosmeticLaunch() const;

    /** S-112: the right hand, where a projectile leaves from when its skill names no caster socket. */
    static const FName DEFAULT_LAUNCH_SOCKET;

    /** S-112: the socket a projectile leaves from: the skill's Muzzle VFX entry's caster socket (where its cast flash plays), else
     *  DEFAULT_LAUNCH_SOCKET, of those the caster's mesh has; NAME_None = the caster's capsule centre. */
    static FName ChooseLaunchSocket(const USkillDataBase *Skill, TFunctionRef<bool(FName)> HasSocket);

    /** S-112: where a projectile from Caster leaves, read now (at the Cast notify), so it follows the animation. */
    static FVector GetLaunchOrigin(const AActor *Caster, const USkillDataBase *Skill);

    void InitializeCosmetic(AActor *InCaster, const FCosmeticProjectileLaunch &InLaunch);

    bool IsCosmeticOnly() const { return bCosmeticOnly; }

    UFUNCTION(BlueprintPure, Category = "SkillProjectile")
    FORCEINLINE ESpellDeliveryType GetDeliveryType() const { return DeliveryType; }

    UFUNCTION(BlueprintPure, Category = "SkillProjectile")
    FORCEINLINE AActor *GetCaster() const { return Caster; }

    UFUNCTION(BlueprintPure, Category = "SkillProjectile")
    FORCEINLINE AActor *GetTarget() const { return Target; }

    UFUNCTION(BlueprintPure, Category = "SkillProjectile")
    FORCEINLINE float GetImpactRadius() const { return ImpactRadius; }

    int32 CastEntryIndex = INDEX_NONE;

    bool bHasImpacted = false;

    bool bIsLaunched = false;

    bool bCosmeticOnly = false;

    UFUNCTION(BlueprintPure, Category = "SkillProjectile")
    FORCEINLINE bool HasImpacted() const { return bHasImpacted; }

protected:

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void InitializeCommon();

    void TickProjectile(float DeltaTime);

    UFUNCTION()
    void OnHitBoxOverlap(
        UPrimitiveComponent *OverlappedComponent,
        AActor *OtherActor,
        UPrimitiveComponent *OtherComp,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult &SweepResult);

    void ResolveImpact();

    bool CheckMoveDodge() const;

    void PlayHitEffect(FVector Location);

    void DestroyProjectile();

    void ApplyElementColors();

    void ApplyVisualScale();

#if WITH_EDITOR
public:
    /** Debug: Draw collision sphere */
    UFUNCTION(CallInEditor, Category = "Debug")
    void Debug_DrawCollision();

    /** Debug: Print projectile state */
    UFUNCTION(CallInEditor, Category = "Debug")
    void Debug_PrintState();
#endif
};
