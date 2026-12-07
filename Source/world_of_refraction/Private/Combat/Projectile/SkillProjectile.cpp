
#include "Combat/Projectile/SkillProjectile.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/SkillVFXEntry.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Components/SphereComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "Infusion/HybridSpellColors.h"
#include "Combat/Presentation/EffectTint.h"
#include "DrawDebugHelpers.h"

namespace SkillProjectileConstants
{
    constexpr float DEFAULT_SPEED = 1500.f;

    constexpr float DEFAULT_BEAM_DURATION = 1.0f;

    constexpr float DESTINATION_THRESHOLD = 50.f;

    constexpr float POST_IMPACT_LIFETIME = 2.0f;
    // TODO: tune.
    constexpr float COSMETIC_MAX_LIFETIME = 10.0f;

    constexpr float DEFAULT_COLLISION_RADIUS = 50.f;

    constexpr float UNITS_SCALE = 100.f;
}

ASkillProjectile::ASkillProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;

    HitBox = CreateDefaultSubobject<USphereComponent>(TEXT("HitBox"));
    HitBox->SetupAttachment(Root);
    HitBox->SetSphereRadius(SkillProjectileConstants::DEFAULT_COLLISION_RADIUS);
    HitBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
    HitBox->SetGenerateOverlapEvents(true);

    MuzzleFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("MuzzleFX"));
    MuzzleFX->SetupAttachment(Root);
    MuzzleFX->bAutoActivate = false;

    ProjectileFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ProjectileFX"));
    ProjectileFX->SetupAttachment(Root);
    ProjectileFX->bAutoActivate = false;

    HitFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("HitFX"));
    HitFX->SetupAttachment(Root);
    HitFX->bAutoActivate = false;

    DeliveryType = ESpellDeliveryType::Projectile;
    Element = ESpellElement::Fire;
    SourceSpell = nullptr;
    Caster = nullptr;
    Target = nullptr;
    TargetLocation = FVector::ZeroVector;
    Speed = SkillProjectileConstants::DEFAULT_SPEED;
    ImpactRadius = 1.0f;
    Damage = 0;
    VisualScale = 1.0f;
    bHasImpacted = false;
}

void ASkillProjectile::BeginPlay()
{
    Super::BeginPlay();

    HitBox->OnComponentBeginOverlap.AddDynamic(this, &ASkillProjectile::OnHitBoxOverlap);
}

void ASkillProjectile::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!bIsLaunched || bHasImpacted)
        return;

    if (bHasImpacted)
        return;

    switch (DeliveryType)
    {
    case ESpellDeliveryType::Projectile:
        TickProjectile(DeltaTime);
        break;

    default:
        UE_LOG(LogTemp, Warning, TEXT("[SkillProjectile] Invalid DeliveryType for projectile actor"));
        DestroyProjectile();
        break;
    }
}

void ASkillProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    HitBox->OnComponentBeginOverlap.RemoveAll(this);

    Super::EndPlay(EndPlayReason);
}

void ASkillProjectile::InitializeProjectile(
    USpellData *Spell,
    AActor *InCaster,
    AActor *InTarget,
    float FinalImpactRadius,
    float FinalVisualScale,
    int32 FinalDamage,
    ESpellElement InResolvedElement)
{
    SourceSpell = Spell;
    Caster = InCaster;
    Target = InTarget;
    ImpactRadius = FinalImpactRadius;
    VisualScale = FinalVisualScale;
    Damage = FinalDamage;

    Element = InResolvedElement;

    if (Spell)
    {
        DeliveryType = Spell->DeliveryType;
        Speed = Spell->ProjectileSpeed;
    }
    else
    {
        DeliveryType = ESpellDeliveryType::Projectile;
        Speed = SkillProjectileConstants::DEFAULT_SPEED;
    }

    InitializeCommon();
}

void ASkillProjectile::InitializeProjectile(
    const FSkillCastEntry &Entry,
    USkillDataBase *Skill,
    AActor *InCaster,
    AActor *InTarget,
    float FinalImpactRadius,
    float FinalVisualScale,
    int32 FinalDamage,
    int32 InCastEntryIndex,
    ESpellElement InResolvedElement)
{
    SourceSpell = Skill;
    Caster = InCaster;
    Target = InTarget;
    ImpactRadius = FinalImpactRadius;
    VisualScale = FinalVisualScale;
    Damage = FinalDamage;

    CastEntryIndex = InCastEntryIndex;

    DeliveryType = Entry.DeliveryType;
    Element = InResolvedElement;
    Speed = Entry.ProjectileSpeed;

    InitializeCommon();
}

void ASkillProjectile::InitializeProjectile(
    const FSkillCastEntry &Entry,
    USpellData *Spell,
    AActor *InCaster,
    AActor *InTarget,
    float FinalImpactRadius,
    float FinalVisualScale,
    int32 FinalDamage,
    int32 InCastEntryIndex,
    ESpellElement InResolvedElement)
{
    InitializeProjectile(Entry, static_cast<USkillDataBase *>(Spell),
                         InCaster, InTarget, FinalImpactRadius, FinalVisualScale,
                         FinalDamage, InCastEntryIndex, InResolvedElement);
}

void ASkillProjectile::InitializeCommon()
{
    if (Target)
    {
        TargetLocation = Target->GetActorLocation();
    }

    float CollisionRadius = ImpactRadius * SkillProjectileConstants::UNITS_SCALE;
    HitBox->SetSphereRadius(CollisionRadius);

    if (Caster)
    {
        LaunchOrigin = GetLaunchOrigin(Caster, SourceSpell);  // S-112: from the casting hand, not the capsule centre
        SetActorLocation(LaunchOrigin);

        FVector Direction = (TargetLocation - GetActorLocation()).GetSafeNormal();
        if (!Direction.IsNearlyZero())
        {
            SetActorRotation(Direction.Rotation());
        }
    }

    ApplyElementColors();
    ApplyVisualScale();

    UE_LOG(LogTemp, Verbose, TEXT("[SkillProjectile] Initialized: Type=%d, Target=%s, Radius=%.2f, Speed=%.1f"),
           (int32)DeliveryType,
           Target ? *Target->GetName() : TEXT("None"),
           ImpactRadius,
           Speed);
}

void ASkillProjectile::SetVFXAssets(
    UNiagaraSystem *InMuzzleFX,
    UNiagaraSystem *InProjectileFX,
    UNiagaraSystem *InHitFX)
{
    if (InMuzzleFX && MuzzleFX)
    {
        MuzzleFX->SetAsset(InMuzzleFX);
    }

    if (InProjectileFX && ProjectileFX)
    {
        ProjectileFX->SetAsset(InProjectileFX);
    }

    if (InHitFX && HitFX)
    {
        HitFX->SetAsset(InHitFX);
    }

    ApplyVisualScale();
    ApplyElementColors();
}

FCosmeticProjectileLaunch ASkillProjectile::MakeCosmeticLaunch() const
{
    FCosmeticProjectileLaunch Out;
    Out.ProjectileClass = GetClass();
    Out.MuzzleFX = MuzzleFX ? MuzzleFX->GetAsset() : nullptr;
    Out.TrailFX = ProjectileFX ? ProjectileFX->GetAsset() : nullptr;
    Out.ImpactFX = HitFX ? HitFX->GetAsset() : nullptr;
    Out.Target = Target;
    Out.TargetLocation = TargetLocation;
    Out.Speed = Speed;
    Out.Element = Element;
    Out.VisualScale = VisualScale;
    Out.Origin = LaunchOrigin;
    Out.bHasOrigin = Caster != nullptr;
    return Out;
}

const FName ASkillProjectile::DEFAULT_LAUNCH_SOCKET(TEXT("hand_r"));

FName ASkillProjectile::ChooseLaunchSocket(const USkillDataBase *Skill, TFunctionRef<bool(FName)> HasSocket)
{
    const FSkillVFXEntry *Muzzle = Skill ? Skill->VFXArray.FindByPredicate([](const FSkillVFXEntry &Entry)
                                                                         { return Entry.Role == EVFXRole::Muzzle && Entry.Attach == EVFXAttach::CasterSocket; })
                                         : nullptr;
    if (Muzzle && !Muzzle->SocketName.IsNone() && HasSocket(Muzzle->SocketName))
    {
        return Muzzle->SocketName;
    }
    return HasSocket(DEFAULT_LAUNCH_SOCKET) ? DEFAULT_LAUNCH_SOCKET : NAME_None;
}

FVector ASkillProjectile::GetLaunchOrigin(const AActor *Caster, const USkillDataBase *Skill)
{
    if (!Caster)
    {
        return FVector::ZeroVector;
    }
    const ACharacter *Character = Cast<ACharacter>(Caster);
    const USkeletalMeshComponent *Mesh = Character ? Character->GetMesh() : nullptr;
    const FName Socket = Mesh ? ChooseLaunchSocket(Skill, [Mesh](FName Name) { return Mesh->DoesSocketExist(Name); }) : NAME_None;
    UE_LOG(LogTemp, Verbose, TEXT("[SkillProjectile] %s launches from %s"), *Caster->GetName(), Socket.IsNone() ? TEXT("its capsule centre") : *Socket.ToString());
    return Socket.IsNone() ? Caster->GetActorLocation() : Mesh->GetSocketLocation(Socket);
}

void ASkillProjectile::InitializeCosmetic(AActor *InCaster, const FCosmeticProjectileLaunch &InLaunch)
{
    bCosmeticOnly = true;
    DeliveryType = ESpellDeliveryType::Projectile;
    Caster = InCaster;
    Target = InLaunch.Target;
    Speed = InLaunch.Speed > 0.0f ? InLaunch.Speed : SkillProjectileConstants::DEFAULT_SPEED;
    SetLifeSpan(SkillProjectileConstants::COSMETIC_MAX_LIFETIME);
    Element = InLaunch.Element;
    VisualScale = InLaunch.VisualScale;
    HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (InLaunch.bHasOrigin || Caster)
    {
        LaunchOrigin = InLaunch.bHasOrigin ? InLaunch.Origin : Caster->GetActorLocation();  // S-112: the server's hand
        SetActorLocation(LaunchOrigin);
    }
    TargetLocation = InLaunch.TargetLocation;
    const FVector Direction = (TargetLocation - GetActorLocation()).GetSafeNormal();
    if (!Direction.IsNearlyZero())
    {
        SetActorRotation(Direction.Rotation());
    }
    SetVFXAssets(InLaunch.MuzzleFX, InLaunch.TrailFX, InLaunch.ImpactFX);
}

void ASkillProjectile::Launch()
{
    if (!Caster || (!Target && !bCosmeticOnly))
    {
        UE_LOG(LogTemp, Warning, TEXT("[SkillProjectile] Launch called without valid Caster/Target"));
        return;
    }

    if (!ProjectileFX || !ProjectileFX->GetAsset())
    {
        UE_LOG(LogTemp, Warning, TEXT("[SkillProjectile] Launch called without ProjectileFX asset"));
    }

    if (MuzzleFX && MuzzleFX->GetAsset())
    {
        MuzzleFX->Activate(true);
    }

    if (DeliveryType == ESpellDeliveryType::Projectile)
    {
        if (ProjectileFX && ProjectileFX->GetAsset())
        {
            ProjectileFX->Activate(true);
        }
    }

    bIsLaunched = true;
    SetActorTickEnabled(true);

    UE_LOG(LogTemp, Verbose, TEXT("[SkillProjectile] Launched toward %s (VFX: %s)"),
           *GetNameSafe(Target),
           (ProjectileFX && ProjectileFX->GetAsset()) ? TEXT("Active") : TEXT("None"));
}

void ASkillProjectile::TickProjectile(float DeltaTime)
{
    FVector CurrentLocation = GetActorLocation();
    FVector Direction = (TargetLocation - CurrentLocation).GetSafeNormal();

    if (Direction.IsNearlyZero())
    {
        ResolveImpact();
        return;
    }

    FVector NewLocation = CurrentLocation + Direction * Speed * DeltaTime;
    SetActorLocationAndRotation(NewLocation, Direction.Rotation());

    float DistanceRemaining = FVector::Dist(NewLocation, TargetLocation);
    if (DistanceRemaining < SkillProjectileConstants::DESTINATION_THRESHOLD)
    {
        ResolveImpact();
    }
}

void ASkillProjectile::OnHitBoxOverlap(
    UPrimitiveComponent *OverlappedComponent,
    AActor *OtherActor,
    UPrimitiveComponent *OtherComp,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult &SweepResult)
{
    if (OtherActor == this || OtherActor == Caster)
        return;

    if (OtherActor != Target)
        return;
    if (bHasImpacted)
        return;

    UE_LOG(LogTemp, Verbose, TEXT("[SkillProjectile] Overlap with target: %s"), *OtherActor->GetName());

}

void ASkillProjectile::ResolveImpact()
{
    if (bHasImpacted)
        return;
    bHasImpacted = true;
    SetActorTickEnabled(false);

    UE_LOG(LogTemp, Verbose, TEXT("[SkillProjectile] Resolving impact at %s (CastEntryIndex=%d)"),
           *GetActorLocation().ToString(), CastEntryIndex);

    if (ProjectileFX)
    {
        ProjectileFX->Deactivate();
    }

    if (bCosmeticOnly)
    {
        PlayHitEffect(GetActorLocation());
    }
    // Q-S89: no move-dodge in fixed-position combat; a target that shifted (phase, knockback) still takes the hit.
    // Misses come from stats and timing (luck dodge, Dodge press). CheckMoveDodge is OBSOLETE: remove after PIE.
    else
    {
        FVector ImpactLocation = GetActorLocation();
        UE_LOG(LogTemp, Verbose, TEXT("[SkillProjectile] Impact! Damage=%d, Radius=%.2f"), Damage, ImpactRadius);
        OnSkillImpact.Broadcast(Target, ImpactLocation, ImpactRadius, Damage, CastEntryIndex);
        PlayHitEffect(ImpactLocation);
    }

    FTimerHandle TimerHandle;
    GetWorld()->GetTimerManager().SetTimer(
        TimerHandle,
        this,
        &ASkillProjectile::DestroyProjectile,
        SkillProjectileConstants::POST_IMPACT_LIFETIME,
        false);
}

bool ASkillProjectile::CheckMoveDodge() const
{
    if (!Target || !IsValid(Target))
        return false;

    FVector CurrentTargetLocation = Target->GetActorLocation();
    float DistanceMoved = FVector::Dist(CurrentTargetLocation, TargetLocation);

    float ImpactRadiusUnits = ImpactRadius * SkillProjectileConstants::UNITS_SCALE;

    bool bDodged = DistanceMoved > ImpactRadiusUnits;

    UE_LOG(LogTemp, Verbose, TEXT("[SkillProjectile] Dodge check: Moved=%.1f, Radius=%.1f, Dodged=%d"),
           DistanceMoved, ImpactRadiusUnits, bDodged);

    return bDodged;
}

void ASkillProjectile::PlayHitEffect(FVector Location)
{
    if (HitFX && HitFX->GetAsset())
    {
        HitFX->SetWorldLocation(Location);
        HitFX->Activate(true);
    }
}

void ASkillProjectile::DestroyProjectile()
{
    UE_LOG(LogTemp, Verbose, TEXT("[SkillProjectile] Destroying projectile"));
    Destroy();
}

void ASkillProjectile::ApplyElementColors()
{
    FHybridSpellColorData Colors = UHybridSpellColors::GetInfusionColors(Element, false);

    TArray<UNiagaraComponent *> VFXComponents = {MuzzleFX, ProjectileFX, HitFX};

    for (UNiagaraComponent *Comp : VFXComponents)
    {
        if (Comp && Comp->GetAsset())
        {
            Comp->SetColorParameter(FName("CoreColor"), Colors.PrimaryColor);
            Comp->SetColorParameter(FName("EdgeColor"), Colors.BlendedColor);
            Comp->SetColorParameter(FName("TrailColor"), Colors.SecondaryColor);
            if (EffectTint::ShouldSetSoftTofuColour(Element))
            {
                EffectTint::SetSoftTofuColour(*Comp, Colors.PrimaryColor);
            }
        }
    }
}

void ASkillProjectile::ApplyVisualScale()
{
    FVector Scale = FVector(VisualScale);

    if (ProjectileFX)
    {
        ProjectileFX->SetWorldScale3D(Scale);
    }

    if (HitFX)
    {
        HitFX->SetWorldScale3D(Scale);
    }

}

#if WITH_EDITOR
void ASkillProjectile::Debug_DrawCollision()
{
    if (HitBox)
    {
        float Radius = HitBox->GetScaledSphereRadius();
        DrawDebugSphere(GetWorld(), GetActorLocation(), Radius, 16, FColor::Green, false, 5.0f);

        UE_LOG(LogTemp, Display, TEXT("[SkillProjectile] Collision radius: %.1f"), Radius);
    }
}

void ASkillProjectile::Debug_PrintState()
{
    UE_LOG(LogTemp, Display, TEXT("=========================================="));
    UE_LOG(LogTemp, Display, TEXT("SPELL PROJECTILE STATE"));
    UE_LOG(LogTemp, Display, TEXT("=========================================="));
    UE_LOG(LogTemp, Display, TEXT("DeliveryType: %d"), (int32)DeliveryType);
    UE_LOG(LogTemp, Display, TEXT("Element: %d"), (int32)Element);
    UE_LOG(LogTemp, Display, TEXT("Caster: %s"), Caster ? *Caster->GetName() : TEXT("None"));
    UE_LOG(LogTemp, Display, TEXT("Target: %s"), Target ? *Target->GetName() : TEXT("None"));
    UE_LOG(LogTemp, Display, TEXT("TargetLocation: %s"), *TargetLocation.ToString());
    UE_LOG(LogTemp, Display, TEXT("Speed: %.1f"), Speed);
    UE_LOG(LogTemp, Display, TEXT("ImpactRadius: %.2f"), ImpactRadius);
    UE_LOG(LogTemp, Display, TEXT("Damage: %d"), Damage);
    UE_LOG(LogTemp, Display, TEXT("VisualScale: %.2f"), VisualScale);
    UE_LOG(LogTemp, Display, TEXT("bHasImpacted: %d"), bHasImpacted);
    UE_LOG(LogTemp, Display, TEXT("=========================================="));
}
#endif
