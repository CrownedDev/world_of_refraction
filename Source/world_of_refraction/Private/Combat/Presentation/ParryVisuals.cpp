
#include "Combat/Presentation/ParryVisuals.h"
#include "Combat/Presentation/ImpactVisuals.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "Combat/CombatPresentationComponent.h"
#include "Character/CharacterData.h"
#include "Character/CosmeticsData.h"
#include "Character/ECharacterClass.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Field/FieldSkillTypes.h"
#include "Infusion/ElementColors.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace
{
	const TCHAR *ParryElementSourceName(EParryElementSource Source)
	{
		switch (Source)
		{
		case EParryElementSource::None:
			return TEXT("none");
		case EParryElementSource::Weapon:
			return TEXT("Weapon");
		case EParryElementSource::Magic:
			return TEXT("Magic");
		}
		return TEXT("?");
	}

	FString ParryElementName(ESpellElement Element)
	{
		return StaticEnum<ESpellElement>()->GetNameStringByValue(static_cast<int64>(Element));
	}

	FString ParryAssetName(const TSoftObjectPtr<UNiagaraSystem> &VFX)
	{
		return VFX.IsNull() ? FString(TEXT("(none)")) : VFX.GetAssetName();
	}

	ESpellElement WeaponCrystalElement(const ULoadoutComponent &Loadout)
	{
		const FRuntimeAttachedItem *Attachment = Loadout.GetActiveWeapon() ? Loadout.GetActiveWeaponAttachment() : nullptr;
		return Attachment && !Attachment->IsEmpty() && !Attachment->IsBroken() ? Attachment->GetElement() : ESpellElement::None;
	}

	// D-170
	ESpellElement OwnMagicElement(const ULoadoutComponent &Loadout)
	{
		const UCharacterData *CharData = Loadout.GetOwnerCharacterData();
		if (CharData && CharData->CharacterClass == ECharacterClass::Caster && ParryVisuals::IsColouringElement(CharData->GetElement()))
		{
			return CharData->GetElement();
		}
		const FRingLoadoutEntry *Adapter = CharData && CharData->CharacterClass == ECharacterClass::Resonator
											   ? Loadout.GetActiveRingLoadout()
											   : Loadout.GetPrimaryRingLoadout();
		return Adapter ? Adapter->RingEntry.GetElement() : ESpellElement::None;
	}

	void SpawnParryBurst(AActor *Defender, UNiagaraSystem *System, const FVector &Location, bool bTinted, const FLinearColor &Tint)
	{
		UNiagaraComponent *Spawned = UNiagaraFunctionLibrary::SpawnSystemAtLocation(Defender, System, Location);
		if (Spawned && bTinted)
		{
			Spawned->SetColorParameter(ParryVisuals::TINT_CORE_PARAM, Tint);
			Spawned->SetColorParameter(ParryVisuals::TINT_EDGE_PARAM, Tint);
		}
		if (UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(Defender))
		{
			FCosmeticVFX ForClients;
			ForClients.System = System;
			ForClients.Location = Location;
			ForClients.bTinted = bTinted;
			ForClients.CoreColor = Tint;
			ForClients.EdgeColor = Tint;
			Presentation->SendVFX(ForClients);
		}
	}
}

namespace ParryVisuals
{
	bool IsColouringElement(ESpellElement Element)
	{
		return Element != ESpellElement::None && Element != ESpellElement::Generic;
	}

	EParryElementSource PickElementSource(const FParryVisualInputs &Inputs)
	{
		// Q-393
		const bool bWeapon = Inputs.Guard == EGuardStyle::Weapon && IsColouringElement(Inputs.WeaponElement);
		const bool bMagic = IsColouringElement(Inputs.MagicElement);
		if (bWeapon && bMagic)
		{
			return Inputs.Priority == EParryElementPriority::Magic ? EParryElementSource::Magic : EParryElementSource::Weapon;
		}
		if (bWeapon)
		{
			return EParryElementSource::Weapon;
		}
		return bMagic ? EParryElementSource::Magic : EParryElementSource::None;
	}

	void ApplyFieldPick(FParryVisualInputs &Inputs, const FFieldAttackEntry &Pick, bool bWeaponInHand)
	{
		const bool bWeaponGuard = Pick.IsSwing() && bWeaponInHand;
		Inputs.Guard = bWeaponGuard ? EGuardStyle::Weapon : EGuardStyle::Unarmed;
		Inputs.WeaponElement = bWeaponGuard ? Pick.Element : ESpellElement::None;
		Inputs.MagicElement = bWeaponGuard ? ESpellElement::None : Pick.Element;
		Inputs.Priority = bWeaponGuard ? EParryElementPriority::Weapon : EParryElementPriority::Magic;
		Inputs.bIce = Pick.bIce;
	}

	FParryVisualChoice Resolve(const FParryVisualInputs &Inputs)
	{
		FParryVisualChoice Choice;
		// D-170
		if (Inputs.Guard == EGuardStyle::Weapon && !Inputs.bPerfect)
		{
			Choice.Spark = Inputs.Spark;
		}
		Choice.ElementSource = PickElementSource(Inputs);
		if (Choice.ElementSource == EParryElementSource::None)
		{
			return Choice;
		}
		Choice.Element = Choice.ElementSource == EParryElementSource::Weapon ? Inputs.WeaponElement : Inputs.MagicElement;
		Choice.Tint = Inputs.bIce && Choice.Element == ESpellElement::Water ? ElementColors::Ice : ElementColors::GetColorForElement(Choice.Element);
		Choice.Effect = Inputs.Guard == EGuardStyle::Weapon ? Inputs.WeaponGuardEffect : Inputs.UnarmedGuardEffect;
		return Choice;
	}

	FParryVisualInputs GatherInputs(const AActor *Defender, bool bPerfect)
	{
		FParryVisualInputs Inputs;
		Inputs.bPerfect = bPerfect;
		const ULoadoutComponent *Loadout = Defender ? Defender->FindComponentByClass<ULoadoutComponent>() : nullptr;
		if (!Loadout)
		{
			return Inputs;
		}
		FFieldAttackEntry Pick;
		if (Loadout->GetFieldAttackPick(Pick))
		{
			ApplyFieldPick(Inputs, Pick, Loadout->GetActiveWeapon() != nullptr);
		}
		else
		{
			Inputs.Guard = Loadout->GetGuardStyle();
			Inputs.WeaponElement = WeaponCrystalElement(*Loadout);
			Inputs.MagicElement = OwnMagicElement(*Loadout);
			Inputs.Priority = Loadout->GetParryElementPriority();
		}
		const UCharacterData *CharData = Loadout->GetOwnerCharacterData();
		if (const UCosmeticsData *Cosmetics = CharData ? CharData->Cosmetics : nullptr)
		{
			Inputs.Spark = Cosmetics->GuardSparkVFX;
			Inputs.WeaponGuardEffect = Cosmetics->WeaponGuardParryEffectVFX;
			Inputs.UnarmedGuardEffect = Cosmetics->UnarmedGuardParryEffectVFX;
		}
		return Inputs;
	}

	FParryVisualChoice ResolveForDefender(const AActor *Defender, bool bPerfect)
	{
		return Resolve(GatherInputs(Defender, bPerfect));
	}

	FParryVisualChoice SpawnForLandedParry(AActor *Defender, bool bPerfect)
	{
		if (!IsValid(Defender))
		{
			return FParryVisualChoice();
		}
		const FParryVisualChoice Choice = ResolveForDefender(Defender, bPerfect);
		if (!Choice.ShouldSpawnSpark() && !Choice.ShouldSpawnEffect())
		{
			return Choice;
		}
		const FVector Location = ImpactVisuals::GetSpawnLocation(Defender);
		// S-87: the fight-start preload holds the fighters' cosmetics
		if (UNiagaraSystem *Spark = Choice.ShouldSpawnSpark() ? WoRHitchLog::LoadNoted(Choice.Spark, TEXT("parry spark")) : nullptr)
		{
			SpawnParryBurst(Defender, Spark, Location, false, FLinearColor::White);
		}
		if (UNiagaraSystem *Effect = Choice.ShouldSpawnEffect() ? WoRHitchLog::LoadNoted(Choice.Effect, TEXT("parry effect")) : nullptr)
		{
			SpawnParryBurst(Defender, Effect, Location, true, Choice.Tint);
		}
		return Choice;
	}

	FString GetInputsString(const FParryVisualInputs &Inputs)
	{
		return FString::Printf(TEXT("guard %s | weapon %s, magic %s%s, priority %s"),
							   *StaticEnum<EGuardStyle>()->GetNameStringByValue(static_cast<int64>(Inputs.Guard)),
							   *ParryElementName(Inputs.WeaponElement), *ParryElementName(Inputs.MagicElement), Inputs.bIce ? TEXT(" (Ice)") : TEXT(""),
							   *StaticEnum<EParryElementPriority>()->GetNameStringByValue(static_cast<int64>(Inputs.Priority)));
	}

	FString GetChoiceString(const FParryVisualChoice &Choice)
	{
		const FString Spark = Choice.ShouldSpawnSpark() ? FString::Printf(TEXT("spark %s"), *ParryAssetName(Choice.Spark)) : FString(TEXT("no spark"));
		const FString Effect = Choice.ElementSource == EParryElementSource::None
								   ? FString(TEXT("no effect (no element)"))
								   : FString::Printf(TEXT("effect %s tinted %s (%s)"), *ParryAssetName(Choice.Effect), *ParryElementName(Choice.Element),
													 ParryElementSourceName(Choice.ElementSource));
		return FString::Printf(TEXT("%s + %s"), *Spark, *Effect);
	}
}
