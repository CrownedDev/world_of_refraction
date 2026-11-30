
#include "Skills/Definitions/SpellData.h"
#include "Character/CharacterData.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "WoRGameNames.h"

void USpellData::PostLoad()
{
    Super::PostLoad();

    if (!SkillMontage && CastAnimation)
    {
        SkillMontage = CastAnimation;
    }

    if (VFXArray.IsEmpty())
    {
        if (MuzzleVFX)
        {
            FSkillVFXEntry &Entry = VFXArray.AddDefaulted_GetRef();
            Entry.Label = TEXT("Muzzle (migrated)");
            Entry.Role = EVFXRole::Muzzle;
            Entry.VFX = MuzzleVFX;
            Entry.Attach = EVFXAttach::Caster;
        }
        if (ImpactVFX)
        {
            FSkillVFXEntry &Entry = VFXArray.AddDefaulted_GetRef();
            Entry.Label = TEXT("Impact (migrated)");
            Entry.Role = EVFXRole::Impact;
            Entry.VFX = ImpactVFX;
            Entry.Attach = EVFXAttach::Target;
        }
    }

    if (CastArray.IsEmpty())
    {
        const USpellData *Defaults = GetDefault<USpellData>(GetClass());
        const bool bHasDeliveryAuthoring =
            SpellVFX != Defaults->SpellVFX ||
            DeliveryType != Defaults->DeliveryType ||
            ProjectileSpeed != Defaults->ProjectileSpeed ||
            BaseSize != Defaults->BaseSize ||
            HitboxRatio != Defaults->HitboxRatio;

        if (bHasDeliveryAuthoring)
        {
            FSkillCastEntry &Entry = CastArray.AddDefaulted_GetRef();
            Entry.Label = TEXT("Migrated");
            Entry.DeliveryType = DeliveryType;
            Entry.ProjectileSpeed = ProjectileSpeed;
            Entry.Size = BaseSize * HitboxRatio;
            Entry.VisualScale = BaseSize;
            Entry.Trail = SpellVFX;
        }
    }
}

int32 USpellData::CalculateDamage(UCharacterData *Character, const FActionStatModifiers &ActionMods) const
{
    if (!Character)
        return 0;

    const int32 EffectiveBase = BaseDamage;

    float FinalDamage = EffectiveBase;

    return FMath::RoundToInt(FinalDamage);
}

int32 USpellData::CalculateStatusBuildup(UCharacterData *Character, const FActionStatModifiers &ActionMods) const
{
    if (!Character)
        return 0;

    const float AuthoredBuildup = SupportSkillRules::GetAuthoredStatusBuildup(this);

    float Multiplier = Character->CalculateStatusMultiplier();
    Multiplier = ActionMods.ApplyTo(Multiplier, ESubStat::StatusMultiplier);

    return FMath::RoundToInt(AuthoredBuildup * Multiplier);
}

int32 USpellData::CalculateEnergyCost(UCharacterData *Character) const
{
    if (!Character)
        return BaseEnergyCost;

    float Cost = BaseEnergyCost;

    return FMath::RoundToInt(Cost);
}

bool USpellData::CanCharacterCast(UCharacterData *Character) const
{
    if (!Character)
        return false;

    return true;
}

FString USpellData::GetDisplayName(UCharacterData *Caster) const
{
    return Name;
}

FString USpellData::GetDisplayName(ESpellElement ResolvedElement, bool bIsBrokenDarkness) const
{
    if (Element != ESpellElement::Generic)
    {
        return Name;
    }

    if (ResolvedElement == ESpellElement::None || ResolvedElement == ESpellElement::Generic)
    {
        return Name;
    }

    const FString ElementName = WoRGameNames::GetElementName(ResolvedElement).ToString();
    if (ElementName.IsEmpty())
    {
        return Name;
    }

    // D-095
    if (ResolvedElement == ESpellElement::Reality)
    {
        return FString::Printf(TEXT("%s %s"), *ElementName, *Name);
    }

    if (bIsBrokenDarkness)
    {
        if (ResolvedElement == ESpellElement::Darkness)
        {
            return FString::Printf(TEXT("%s %s"), *ElementName, *Name);
        }
        return FString::Printf(TEXT("Dark %s %s"), *ElementName, *Name);
    }

    return FString::Printf(TEXT("%s %s"), *ElementName, *Name);
}

bool USpellData::CanBeBlocked() const
{
    return true;
}

bool USpellData::CanBeParried() const
{
    return DeliveryType == ESpellDeliveryType::Projectile ||
           DeliveryType == ESpellDeliveryType::AOE ||
           DeliveryType == ESpellDeliveryType::Instant;
}

bool USpellData::CanBeDodgedByMoving() const
{
    return DeliveryType == ESpellDeliveryType::Projectile;
}

bool USpellData::CanBeDodgedByTiming() const
{
    return DeliveryType == ESpellDeliveryType::Projectile ||
           DeliveryType == ESpellDeliveryType::Instant;
}

// D-084
TArray<EDefenseType> USpellData::GetAvailableDefenses() const
{
    TArray<EDefenseType> Options;

    Options.Add(EDefenseType::Block);

    if (CanBeParried())
    {
        Options.Add(EDefenseType::Parry);
    }

    if (CanBeDodgedByMoving() || CanBeDodgedByTiming())
    {
        Options.Add(EDefenseType::Dodge);
    }

    return Options;
}

#if WITH_EDITOR
EDataValidationResult USpellData::IsDataValid(FDataValidationContext &Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    if (StatusBuildup < 0)
    {
        Context.AddError(FText::FromString(TEXT("Status Buildup cannot be negative")));
        Result = EDataValidationResult::Invalid;
    }

    // D-029
    if (!IsIceKeyValid())
    {
        Context.AddWarning(FText::FromString(FString::Printf(TEXT("Deals Ice does nothing on a %s spell: key it Water or Generic"),
                                                             *UEnum::GetValueAsString(Element))));
    }

    if (bIsConstruct)
    {
        if (ConstructedWeapon == nullptr)
        {
            Context.AddError(FText::FromString(TEXT("Construct spell must have a weapon assigned")));
            Result = EDataValidationResult::Invalid;
        }
    }

    return Result;
}
#endif
