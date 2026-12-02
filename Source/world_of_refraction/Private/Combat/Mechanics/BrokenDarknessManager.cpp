
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "WoRLog.h"
#include "Combat/Elements/ElementTable.h"
#include "Combat/Defense/GuardRules.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Skills/Definitions/WorldStatRequirements.h"
#include "Character/StatConstants.h"
#include "Combat/CombatConstants.h"
#include "Skills/Definitions/ElementHelpers.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Skills/Definitions/EScalingTier.h"
#include "Combat/CombatOrchestrator.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Party/PartySessionSubsystem.h"
#include "Combat/Tuning/CombatTuningData.h"
#include "Debug/Skills/GenericSpellResolveDebug.h"

namespace BrokenDarknessConstants
{
	constexpr float BREAK_CHANCE_S_TIER = 0.015f;
	constexpr float BREAK_CHANCE_A_TIER = 0.010f;
	constexpr float BREAK_CHANCE_B_TIER = 0.006f;
	constexpr float BREAK_CHANCE_C_TIER = 0.003f;
	constexpr float BREAK_CHANCE_D_TIER = 0.001f;
	constexpr float BREAK_CHANCE_E_TIER = 0.0f;
	constexpr float BREAK_CHANCE_F_TIER = 0.0f;
	constexpr float BREAK_CHANCE_L1_MULTIPLIER = 1.5f;
	constexpr float BREAK_CHANCE_L2_MULTIPLIER = 2.0f;

	// D-299 (Crown, 2026-12-01; was D-294's 50%): a Guard gives a quarter of the attack's cost, a Perfect Guard (x2 below) half
	constexpr float PARRY_BASE_RATE = 0.25f;
	constexpr float BLOCK_BASE_RATE = 0.25f;
	constexpr float ABSORPTION_EFFICIENCY_K = 8.0f;
	/** D-295: each live Mind level adds this share to the guard absorption rate. */
	constexpr float ABSORPTION_PER_MIND_LEVEL = 0.10f; // TODO: tune
	constexpr float PERFECT_ABSORPTION_MULT = 2.0f;

	constexpr float STACK_0_MULT = 1.0f;
	constexpr float STACK_1_MULT = 1.0f;
	constexpr float STACK_2_MULT = 2.0f;
	constexpr float STACK_3_MULT = 4.0f;

	constexpr float OVERLOAD_CAPACITY_FRACTION = 0.30f;
	/** D-299: each live Spirit level adds this share of MaxEP to the overload room. */
	constexpr float OVERLOAD_ROOM_PER_SPIRIT_LEVEL = 0.05f; // TODO: tune

	constexpr float AURA_RANGE_MIN = 2.0f;
	constexpr float AURA_RANGE_MAX = 4.5f;
}

namespace
{
	float GetBaseBreakChance(EItemTier Tier)
	{
		switch (Tier)
		{
		case EItemTier::S_Tier: return BrokenDarknessConstants::BREAK_CHANCE_S_TIER;
		case EItemTier::A_Tier: return BrokenDarknessConstants::BREAK_CHANCE_A_TIER;
		case EItemTier::B_Tier: return BrokenDarknessConstants::BREAK_CHANCE_B_TIER;
		case EItemTier::C_Tier: return BrokenDarknessConstants::BREAK_CHANCE_C_TIER;
		case EItemTier::D_Tier: return BrokenDarknessConstants::BREAK_CHANCE_D_TIER;
		case EItemTier::E_Tier: return BrokenDarknessConstants::BREAK_CHANCE_E_TIER;
		case EItemTier::F_Tier: return BrokenDarknessConstants::BREAK_CHANCE_F_TIER;
		default: return 0.0f;
		}
	}

	float GetInfusionMultiplier(int32 InfusionLevel)
	{
		switch (InfusionLevel)
		{
		case 1: return BrokenDarknessConstants::BREAK_CHANCE_L1_MULTIPLIER;
		case 2: return BrokenDarknessConstants::BREAK_CHANCE_L2_MULTIPLIER;
		default: return 1.0f;
		}
	}
}

UBrokenDarknessManager::UBrokenDarknessManager()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBrokenDarknessManager::BeginPlay()
{
	Super::BeginPlay();

	if (AActor *Owner = GetOwner())
	{
		if (UCharacterDataComponent *CharComp = Owner->FindComponentByClass<UCharacterDataComponent>())
		{
			CharComp->OnEPChanged.AddDynamic(this, &UBrokenDarknessManager::HandleOwnerEnergyChanged);
		}
	}
}

void UBrokenDarknessManager::ApplyCarriedStrain(float Strain)
{
	if (bIsFlipped)
	{
		return;
	}
	AccruedStrain = FMath::Max(0.0f, Strain);
	UE_LOG(LogTemp, Verbose, TEXT("[BrokenDarkness] %s: carried strain %.1f"), *GetNameSafe(GetOwner()), AccruedStrain);
}

void UBrokenDarknessManager::InitializeBornBrokenDarkness()
{
	if (bIsFlipped)
	{
		return;
	}

	AActor *Owner = GetOwner();
	UCharacterDataComponent *CharComp = Owner ? Owner->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!CharComp || !CharComp->IsBrokenDarkness())
	{
		return;
	}

	bIsFlipped = true;
	SeedBaseElement();
	UE_LOG(LogTemp, Verbose, TEXT("[BrokenDarkness] %s: auto-flipped bIsFlipped for character-created BD"),
		   *Owner->GetName());
}

FCarriedAbsorptionState UBrokenDarknessManager::SnapshotCarriedAbsorption() const
{
	FCarriedAbsorptionState Carried;
	const UCharacterDataComponent *CharComp = GetCharComp();
	// Q-348b
	if (!bIsFlipped || !CharComp || !CharComp->CharacterData)
	{
		return Carried;
	}
	Carried.bCarried = true;
	Carried.AbsorbedElements = AbsorbedElements;
	Carried.AlignmentElement = CurrentAlignmentElement;
	Carried.AbsorptionStacks = CurrentAbsorptionStacks;
	Carried.ConsecutiveAbsorptions = ConsecutiveAbsorptions;
	Carried.OverloadEP = FMath::RoundToInt(GetOverloadEnergy());
	return Carried;
}

void UBrokenDarknessManager::ApplyCarriedAbsorption(const FCarriedAbsorptionState &Carried)
{
	UCharacterDataComponent *CharComp = GetCharComp();
	if (!Carried.bCarried || !bIsFlipped || !CharComp)
	{
		return;
	}
	if (Carried.AbsorbedElements.Num() > 0)
	{
		AbsorbedElements = Carried.AbsorbedElements;
	}
	CurrentAlignmentElement = Carried.AlignmentElement;
	CurrentAbsorptionStacks = FMath::Clamp(Carried.AbsorptionStacks, 0, MaxAbsorptionStacks);
	ConsecutiveAbsorptions = FMath::Max(0, Carried.ConsecutiveAbsorptions);
	if (Carried.OverloadEP > 0 && CharComp->CurrentEP >= CharComp->MaxEP)
	{
		const int32 AbsoluteMax = CharComp->MaxEP + FMath::RoundToInt(GetOverloadCapacity());
		CharComp->ServerGainBrokenDarknessEnergy(Carried.OverloadEP, AbsoluteMax);
	}
	UE_LOG(LogTemp, Verbose, TEXT("[BrokenDarkness] %s: carried absorption resumed (%d stacks, alignment %s, overload %d)"),
		   GetOwner() ? *GetOwner()->GetName() : TEXT("<null>"), CurrentAbsorptionStacks,
		   *UEnum::GetValueAsString(CurrentAlignmentElement), Carried.OverloadEP);
}

void UBrokenDarknessManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UCharacterDataComponent *CharComp = GetCharComp())
	{
		CharComp->OnEPChanged.RemoveDynamic(this, &UBrokenDarknessManager::HandleOwnerEnergyChanged);
	}

	Super::EndPlay(EndPlayReason);
}

bool UBrokenDarknessManager::RollForBreak(EItemTier Tier, int32 InfusionLevel, const FString &TriggerReason)
{
	if (bIsFlipped)
	{
		return false;
	}

	const float BaseChance = GetBaseBreakChance(Tier);
	const float Multiplier = GetInfusionMultiplier(InfusionLevel);
	const float Chance = BaseChance * Multiplier;

	AActor *Owner = GetOwner();

	if (Chance <= 0.0f)
	{
		UE_LOG(LogTemp, Verbose, TEXT("BrokenDarkness: %s skipped break check (Tier too low, Reason: %s)"),
			   Owner ? *Owner->GetName() : TEXT("Unknown"),
			   *TriggerReason);
		return false;
	}

	const float Roll = UBattleRandomSubsystem::FRand(this);
	const bool bBreaks = Roll < Chance;

	if (bBreaks)
	{
		UE_LOG(LogWoRCombat, Log,
			   TEXT("BrokenDarkness: %s BROKE! (Reason: %s, Tier: %s, Level: L%d, Roll: %.4f < %.4f)"),
			   Owner ? *Owner->GetName() : TEXT("Unknown"),
			   *TriggerReason,
			   *UEnum::GetValueAsString(Tier),
			   InfusionLevel,
			   Roll, Chance);

		TriggerTransformation();
		return true;
	}
	else
	{
		UE_LOG(LogWoRCombat, Verbose,
			   TEXT("BrokenDarkness: %s survived break check (Reason: %s, Tier: %s, Level: L%d, Roll: %.4f >= %.4f)"),
			   Owner ? *Owner->GetName() : TEXT("Unknown"),
			   *TriggerReason,
			   *UEnum::GetValueAsString(Tier),
			   InfusionLevel,
			   Roll, Chance);

		return false;
	}
}

float UBrokenDarknessManager::ComputeStrainForDeficit(int32 Deficit) const
{
	if (Deficit <= 0)
	{
		return 0.0f;
	}

	const UCharacterDataComponent *CharComp = GetCharComp();
	if (!CharComp)
	{
		return 0.0f;
	}

	const float SpellDamageFrac = CharComp->GetEffectiveSpellDamage() - 1.0f;
	const float DefenceFrac = CharComp->GetEvolutionModifiedFlatDefense();

	const UCombatTuningData &Tuning = WoRTuning::Get();
	const float PowerFactor = FMath::Min(1.0f + SpellDamageFrac, Tuning.StrainPowerFactorMax);
	const float ControlFactor = FMath::Max(1.0f - DefenceFrac, Tuning.StrainControlFactorMin);

	const float StrainPerCast = Deficit * Tuning.StrainPerDeficitPoint * PowerFactor * ControlFactor;

	const float MinFloor = Tuning.StrainPerDeficitPoint;
	return FMath::Max(StrainPerCast, MinFloor);
}

float UBrokenDarknessManager::GetBreakThreshold() const
{
	const UCharacterDataComponent *CharComp = GetCharComp();
	if (!CharComp || CharComp->MaxEP <= 0)
	{
		return 0.0f;
	}
	return static_cast<float>(CharComp->MaxEP) * WoRTuning::Get().StrainThresholdPerEP;
}

void UBrokenDarknessManager::AddStrain(int32 Deficit, const FString &TriggerReason)
{
	if (bIsFlipped)
	{
		return;
	}

	if (Deficit <= 0)
	{
		return;
	}

	AActor *Owner = GetOwner();

	UCharacterDataComponent *CharComp = GetCharComp();
	if (!CharComp)
	{
		return;
	}

	const float BreakThreshold = GetBreakThreshold();
	if (BreakThreshold <= 0.0f)
	{
		return;
	}

	const float StrainAdded = ComputeStrainForDeficit(Deficit);

	const float SkipChance = CharComp->GetLuckModifiedChance(0.0f, CombatConstants::LUCK_BREAK_SKIP_MAX);
	if (UBattleRandomSubsystem::FRand(this) < SkipChance)
	{
		UE_LOG(LogTemp, Verbose,
			   TEXT("BrokenDarkness: %s LUCKY strain skip (would have added %.2f, skip chance %.2f, Reason: %s)"),
			   Owner ? *Owner->GetName() : TEXT("Unknown"),
			   StrainAdded, SkipChance, *TriggerReason);
		return;
	}

	AccruedStrain += StrainAdded;

	UE_LOG(LogWoRCombat, Verbose,
		   TEXT("BrokenDarkness: %s +%.2f strain (now %.2f / %.2f) (Reason: %s, Deficit: %d)"),
		   Owner ? *Owner->GetName() : TEXT("Unknown"),
		   StrainAdded, AccruedStrain, BreakThreshold,
		   *TriggerReason, Deficit);

	if (AccruedStrain >= BreakThreshold)
	{
		UE_LOG(LogWoRCombat, Log,
			   TEXT("BrokenDarkness: %s BROKE via strain! (%.2f >= %.2f, Reason: %s)"),
			   Owner ? *Owner->GetName() : TEXT("Unknown"),
			   AccruedStrain, BreakThreshold,
			   *TriggerReason);

		TriggerTransformation();
	}
}

bool UBrokenDarknessManager::DoesSpellExceedRequirements(USpellData *Spell, UCharacterData *Character)
{
	if (!Spell || !Character)
	{
		return false;
	}

	return Spell->Requirements.GetTotalDeficit(Character) > 0;
}

bool UBrokenDarknessManager::DoesAbilityExceedRequirements(UAbilityData *Ability, UCharacterData *Character)
{
	if (!Ability || !Character)
	{
		return false;
	}

	return Ability->Requirements.GetTotalDeficit(Character) > 0;
}

void UBrokenDarknessManager::ForceTransformation()
{
	if (!bIsFlipped)
	{
		UE_LOG(LogTemp, Warning, TEXT("BrokenDarkness: Force transformation triggered"));
		TriggerTransformation();
	}
}

bool UBrokenDarknessManager::IsInBDForm(const AActor *Actor)
{
	const UBrokenDarknessManager *Manager = Actor ? Actor->FindComponentByClass<UBrokenDarknessManager>() : nullptr;
	return Manager && Manager->IsTransformed();
}

namespace
{
	void WriteBrokenDarknessRecord(const UCharacterDataComponent *CharComp, bool bBrokenDarkness)
	{
		// TODO: co-op seats' records, D-103).
		const AActor *Owner = CharComp ? CharComp->GetOwner() : nullptr;
		if (!Owner || !Owner->HasAuthority() || !CharComp->PartyMemberId.IsValid())
		{
			return;
		}
		const UWorld *World = CharComp->GetWorld();
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
		const int32 Slot = PartySession ? PartySession->GetMemberSlotOf(CharComp) : INDEX_NONE;
		if (Slot != INDEX_NONE)
		{
			PartySession->SetMemberBrokenDarkness(Slot, bBrokenDarkness, 0.0f);
		}
	}
}

void UBrokenDarknessManager::TriggerTransformation()
{
	if (bIsFlipped)
	{
		return;
	}

	bIsFlipped = true;

	SeedBaseElement();
	CurrentAbsorptionStacks = 0;
	ConsecutiveAbsorptions = 0;
	AccruedStrain = 0.0f;

	AActor *Owner = GetOwner();

	if (Owner)
	{
		if (UCharacterDataComponent *CharComp = Owner->FindComponentByClass<UCharacterDataComponent>())
		{
			CharComp->ServerSetBrokenDarkness(true);
			WriteBrokenDarknessRecord(CharComp, true);
		}
	}

	UE_LOG(LogWoRCombat, Log, TEXT("BrokenDarkness: %s has TRANSFORMED into Broken Darkness!"),
		   Owner ? *Owner->GetName() : TEXT("Unknown"));

	OnTransformed.Broadcast(Owner);

}

void UBrokenDarknessManager::RevertTransformation()
{
	if (!bIsFlipped)
		return;

	bIsFlipped = false;

	ExitOverload();
	ResetStacks();
	CurrentAlignmentElement = ESpellElement::Generic;
	AbsorbedElements.Empty();
	AccruedStrain = 0.0f;

	if (UCharacterDataComponent *CharComp = GetCharComp())
	{
		CharComp->ServerSetBrokenDarkness(false);
		WriteBrokenDarknessRecord(CharComp, false);
	}

	UE_LOG(LogWoRCombat, Log, TEXT("BrokenDarkness: %s has REVERTED to Darkness."),
		   GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"));

	OnReverted.Broadcast(GetOwner());
}

bool UBrokenDarknessManager::IsForbiddenElement(ESpellElement Element)
{
	return ElementTable::ForElement(Element).bBDForbidden;
}

bool UBrokenDarknessManager::CanAbsorbElement(ESpellElement Element)
{
	return ElementTable::ForElement(Element).bBDAbsorbable;
}

float UBrokenDarknessManager::CalculateForbiddenCastDamage(float SpellBaseDamage) const
{
	float SpellDamageMult = 1.0f;
	if (const UCharacterDataComponent *CharComp = GetCharComp())
	{
		SpellDamageMult = CharComp->GetEffectiveSpellDamage();
	}
	return SpellBaseDamage * ForbiddenCastSelfDamagePercent * SpellDamageMult;
}

bool UBrokenDarknessManager::ProcessForbiddenCast(ESpellElement SpellElement, float SpellBaseDamage)
{
	if (!bIsFlipped)
	{
		return false;
	}

	if (!IsForbiddenElement(SpellElement))
	{
		return false;
	}

	AActor *Owner = GetOwner();

	const float SelfDamage = CalculateForbiddenCastDamage(SpellBaseDamage);
	ApplyDamageToActor(Owner, SelfDamage);

	const float SelfBuildup = SpellBaseDamage * ForbiddenCastSelfBuildupPercent;
	if (SelfBuildup > 0.0f)
	{
		if (UWorld *World = GetWorld())
		{
			if (UGameInstance *GI = World->GetGameInstance())
			{
				if (UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(GI))
				{
					SBM->AddStatusBuildup(Owner, Owner, SelfBuildup, SpellElement, EPhysicalDamageType::None);
				}
			}
		}
	}

	UE_LOG(LogWoRCombat, Verbose,
		   TEXT("BrokenDarkness: Forbidden element %s self-cost on %s — damage %.1f, base buildup %.1f"),
		   *UEnum::GetValueAsString(SpellElement),
		   Owner ? *Owner->GetName() : TEXT("Unknown"),
		   SelfDamage, SelfBuildup);

	OnOverloadDamage.Broadcast(Owner, Owner, SelfDamage);

	return true;
}

void UBrokenDarknessManager::GrantAbsorptionEnergy(float Amount, ESpellElement Element)
{
	if (!bIsFlipped)
	{
		return;
	}

	AddAbsorptionEnergy(Amount);
	RecordAbsorbedElement(Element);
}

void UBrokenDarknessManager::DrainAndRevertToBase(float Amount)
{
	if (!bIsFlipped)
	{
		return;
	}

	const ESpellElement OldActive = GetActivePool();

	if (UCharacterDataComponent *CharComp = GetCharComp())
	{
		CharComp->ServerSpendEnergy(FMath::RoundToInt(Amount));
	}

	SeedBaseElement();

	if (OldActive != ESpellElement::Darkness)
	{
		OnAlignmentChanged.Broadcast(GetOwner(), OldActive, ESpellElement::Darkness);
	}
}

void UBrokenDarknessManager::AddAbsorptionEnergy(float Amount)
{
	if (Amount <= 0.0f)
	{
		return;
	}

	UCharacterDataComponent *CharComp = GetCharComp();
	if (!CharComp)
	{
		return;
	}

	const int32 AbsoluteMax = CharComp->MaxEP + FMath::RoundToInt(GetOverloadCapacity());
	CharComp->ServerGainBrokenDarknessEnergy(FMath::RoundToInt(Amount), AbsoluteMax);

	UE_LOG(LogTemp, Verbose, TEXT("BrokenDarkness: absorbed %.1f energy -> CurrentEP %d/%d (Overload: %s)"),
		   Amount, CharComp->CurrentEP, CharComp->MaxEP, bIsOverloaded ? TEXT("Yes") : TEXT("No"));
}

void UBrokenDarknessManager::RecordAbsorbedElement(ESpellElement Element)
{
	if (!CanAbsorbElement(Element))
	{
		return;
	}

	AbsorbedElements.Remove(Element);
	AbsorbedElements.Add(Element);

	ProcessElementAbsorption(Element);
}

void UBrokenDarknessManager::SeedBaseElement()
{
	AbsorbedElements.Empty();
	AbsorbedElements.Add(ESpellElement::Darkness);
	CurrentAlignmentElement = ESpellElement::Darkness;
}

float UBrokenDarknessManager::GetOverloadEnergy() const
{
	const UCharacterDataComponent *CharComp = GetCharComp();
	if (CharComp && CharComp->CurrentEP > CharComp->MaxEP)
	{
		return static_cast<float>(CharComp->CurrentEP - CharComp->MaxEP);
	}
	return 0.0f;
}

float UBrokenDarknessManager::GetOverloadCapacity() const
{
	const UCharacterDataComponent *CharComp = GetCharComp();
	if (!CharComp) return 0.0f;
	const float RoomFraction = BrokenDarknessConstants::OVERLOAD_CAPACITY_FRACTION +
		FMath::Max(0, CharComp->GetWorldSpirit()) * BrokenDarknessConstants::OVERLOAD_ROOM_PER_SPIRIT_LEVEL;
	return CharComp->MaxEP * RoomFraction;
}

void UBrokenDarknessManager::UpdateOverloadState()
{
	const UCharacterDataComponent *CharComp = GetCharComp();
	if (!CharComp)
	{
		return;
	}

	const bool bShouldBeOverloaded = CharComp->CurrentEP > CharComp->MaxEP;

	if (bShouldBeOverloaded && !bIsOverloaded)
	{
		EnterOverload();
	}
	else if (!bShouldBeOverloaded && bIsOverloaded)
	{
		ExitOverload();
	}
}

void UBrokenDarknessManager::EnterOverload()
{
	if (bIsOverloaded)
	{
		return;
	}

	bIsOverloaded = true;

	AActor *Owner = GetOwner();
	const UCharacterDataComponent *CharComp = GetCharComp();
	UE_LOG(LogWoRCombat, Log, TEXT("BrokenDarkness: %s entered OVERLOAD! (Energy: %d/%d)"),
		   Owner ? *Owner->GetName() : TEXT("Unknown"),
		   CharComp ? CharComp->CurrentEP : 0, CharComp ? CharComp->MaxEP : 0);

	OnOverloadStateChanged.Broadcast(Owner, true);

}

void UBrokenDarknessManager::ExitOverload()
{
	if (!bIsOverloaded)
	{
		return;
	}

	bIsOverloaded = false;

	AActor *Owner = GetOwner();
	const UCharacterDataComponent *CharComp = GetCharComp();
	UE_LOG(LogTemp, Verbose, TEXT("BrokenDarkness: %s exited overload (Energy: %d/%d)"),
		   Owner ? *Owner->GetName() : TEXT("Unknown"),
		   CharComp ? CharComp->CurrentEP : 0, CharComp ? CharComp->MaxEP : 0);

	OnOverloadStateChanged.Broadcast(Owner, false);
}

void UBrokenDarknessManager::ProcessOverloadTick(const TArray<AActor *> &NearbyEnemies,
												 float StatusMultiplierBonus, float EfficiencyMult)
{
	if (!bIsOverloaded || !bIsFlipped)
	{
		return;
	}

	AActor *Owner = GetOwner();
	UCharacterDataComponent *CharComp = GetCharComp();

	const float SpellDamageMult = CharComp ? CharComp->GetEffectiveSpellDamage() : 1.0f;

	const float AuraDamage = BaseOverloadAuraDamage * SpellDamageMult;
	for (AActor *Enemy : NearbyEnemies)
	{
		if (Enemy && Enemy != Owner)
		{
			ApplyDamageToActor(Enemy, AuraDamage);
			OnOverloadDamage.Broadcast(Owner, Enemy, AuraDamage);

			UE_LOG(LogTemp, Verbose, TEXT("BrokenDarkness: Overload aura dealt %.1f damage to %s"),
				   AuraDamage, *Enemy->GetName());
		}
	}

	const float SelfDamage = BaseOverloadSelfDamage * SpellDamageMult;
	ApplyDamageToActor(Owner, SelfDamage);
	OnOverloadDamage.Broadcast(Owner, Owner, SelfDamage);

	UE_LOG(LogTemp, Verbose, TEXT("BrokenDarkness: Overload self-damage %.1f"), SelfDamage);

	const float Released = BaseEnergyRelease * StatusMultiplierBonus * EfficiencyMult;

	if (CharComp)
	{
		const int32 DrainAmount = FMath::RoundToInt(Released);
		CharComp->ServerSpendEnergy(DrainAmount);

		UE_LOG(LogTemp, Verbose,
			   TEXT("BrokenDarkness: Overload leak released %.1f (StatusMult=%.2f, EffMult=%.2f), absorption now %d"),
			   Released, StatusMultiplierBonus, EfficiencyMult, CharComp->CurrentEP);
	}

	if (Released > 0.0f)
	{
		if (UWorld *World = GetWorld())
		{
			if (UGameInstance *GI = World->GetGameInstance())
			{
				if (UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(GI))
				{
					// Do NOT remove: the pre-bake is required by the drain, so the amplification cannot be deferred to AddStatusBuildup.
					SBM->AddStatusBuildup(Owner, Owner, Released,
										  CurrentAlignmentElement, EPhysicalDamageType::None,
										  /*bSkipBaseStatAmp=*/true);
				}
			}
		}
	}
}

void UBrokenDarknessManager::ApplyDamageToActor(AActor *Target, float Damage)
{
	if (!Target)
	{
		return;
	}

	UCharacterDataComponent *CharComp = Target->FindComponentByClass<UCharacterDataComponent>();
	if (CharComp)
	{
		CharComp->ServerTakeDamage(FMath::RoundToInt(Damage));
	}
}

UCharacterDataComponent *UBrokenDarknessManager::GetCharComp() const
{
	AActor *Owner = GetOwner();
	return Owner ? Owner->FindComponentByClass<UCharacterDataComponent>() : nullptr;
}

void UBrokenDarknessManager::HandleOwnerEnergyChanged(int32 InCurrentEP, int32 InMaxEP)
{
	if (!bIsFlipped)
	{
		return;
	}

	UpdateOverloadState();
}

float UBrokenDarknessManager::GetStackStatusMultiplier() const
{
	switch (CurrentAbsorptionStacks)
	{
	case 0:
		return BrokenDarknessConstants::STACK_0_MULT;
	case 1:
		return BrokenDarknessConstants::STACK_1_MULT;
	case 2:
		return BrokenDarknessConstants::STACK_2_MULT;
	case 3:
	default:
		return BrokenDarknessConstants::STACK_3_MULT;
	}
}

float UBrokenDarknessManager::GetElementStackStatusMultiplier(ESpellElement Element) const
{
	if (!bIsFlipped)
	{
		return 1.0f;
	}
	if (Element == CurrentAlignmentElement)
	{
		return GetStackStatusMultiplier();
	}
	return 1.0f;
}

void UBrokenDarknessManager::ProcessElementAbsorption(ESpellElement Element)
{
	AActor *Owner = GetOwner();
	ESpellElement OldAlignment = CurrentAlignmentElement;

	if (Element == CurrentAlignmentElement)
	{
		ConsecutiveAbsorptions++;

		int32 NewStacks = FMath::Min(ConsecutiveAbsorptions - 1, MaxAbsorptionStacks);

		if (NewStacks != CurrentAbsorptionStacks)
		{
			CurrentAbsorptionStacks = NewStacks;
			OnStacksChanged.Broadcast(Owner, Element, CurrentAbsorptionStacks);

			UE_LOG(LogTemp, Verbose, TEXT("BrokenDarkness: %s stacks increased to %d (x%.1f status mult)"),
				   *UEnum::GetValueAsString(Element),
				   CurrentAbsorptionStacks,
				   GetStackStatusMultiplier());
		}
	}
	else
	{
		ResetStacks();

		CurrentAlignmentElement = Element;
		ConsecutiveAbsorptions = 1;
		CurrentAbsorptionStacks = 0;

		OnAlignmentChanged.Broadcast(Owner, OldAlignment, Element);
		OnStacksChanged.Broadcast(Owner, Element, 0);

		UE_LOG(LogTemp, Verbose, TEXT("BrokenDarkness: Alignment changed %s -> %s (stacks reset)"),
			   *UEnum::GetValueAsString(OldAlignment),
			   *UEnum::GetValueAsString(Element));
	}
}

void UBrokenDarknessManager::ResetStacks()
{
	CurrentAbsorptionStacks = 0;
	ConsecutiveAbsorptions = 0;
}

bool UBrokenDarknessManager::HasAbsorbedElement(ESpellElement Element) const
{
	return AbsorbedElements.Num() > 0 && AbsorbedElements.Last() == Element;
}

bool UBrokenDarknessManager::IsElementCastable(AActor *Actor,
											   UCharacterDataComponent *CharComp,
											   UBrokenDarknessManager *BDManager,
											   ESpellElement Element)
{
	if (Element == ESpellElement::Generic)
	{
		return true;
	}

	if (!CharComp)
	{
		return true;
	}

	if (CharComp->IsBrokenDarkness() && BDManager)
	{
		// S-55: the pool it casts from (an absorbed element with no spells of its own leaves the Darkness pool)
		ESpellElement CastPool = BDManager->GetActivePool();
		if (const ULoadoutComponent *Loadout = Actor ? Actor->FindComponentByClass<ULoadoutComponent>() : nullptr)
		{
			Loadout->GetActiveLoadout().GetBDCastPool(BDManager->GetActivePool(), CastPool);
		}
		// D-301 point 3: its Darkness pool stays castable beside the absorbed element's list
		return Element == CastPool || Element == ESpellElement::Darkness
			|| ULoadoutComponent::HasEquippedSourceForElement(Actor, Element);
	}

	const UCharacterData *CharData = CharComp->CharacterData;
	if (!CharData)
	{
		return true;
	}
	const ESpellElement Innate = CharData->GetElement();
	return Element == Innate
		|| ElementHelpers::IsAnySpellSource(Innate)
		|| ULoadoutComponent::HasEquippedSourceForElement(Actor, Element);
}

void UBrokenDarknessManager::OnDefenseResolved(EDefenseType DefenseType,
											   const FDefenseResult &DefenseResult, ESpellElement AttackElement, float AttackEnergyCost, bool bPerfect)
{
	if (!bIsFlipped)
	{
		return;
	}

	// D-084
	DefenseType = GuardRules::IsPerfectGuard(DefenseType, bPerfect) ? EDefenseType::Parry : GuardRules::Normalize(DefenseType);

	if (DefenseType == EDefenseType::Dodge)
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("BrokenDarkness: Dodge - nothing to absorb"));
		return;
	}

	if (DefenseType != EDefenseType::Block && DefenseType != EDefenseType::Parry)
	{
		return;
	}

	if (!DefenseResult.bSuccess && !DefenseResult.bWasInWindow)
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("BrokenDarkness: Defense failed - no absorption"));
		return;
	}

	if (AttackElement == ESpellElement::Reality)
	{
		const float WouldBeGain = CalculateAbsorptionEnergy(DefenseType, AttackEnergyCost, bPerfect);
		DrainAndRevertToBase(WouldBeGain);
		UE_LOG(LogTemp, Verbose,
			   TEXT("BrokenDarkness: Reality parry/block — drained %.1f energy + reverted to base Darkness"),
			   WouldBeGain);
		return;
	}

	if (!CanAbsorbElement(AttackElement))
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("BrokenDarkness: Cannot absorb %s element"),
			   *UEnum::GetValueAsString(AttackElement));
		return;
	}

	float EnergyGained = CalculateAbsorptionEnergy(DefenseType, AttackEnergyCost, bPerfect);

	AddAbsorptionEnergy(EnergyGained);

	RecordAbsorbedElement(AttackElement);

	OnEnergyAbsorbed.Broadcast(GetOwner(), EnergyGained, AttackElement);

	UE_LOG(LogTemp, Verbose, TEXT("BrokenDarkness: %s absorbed %.1f energy from %s (Stacks: %d)"),
		   bPerfect ? TEXT("Perfect Guard") : TEXT("Guard"),
		   EnergyGained,
		   *UEnum::GetValueAsString(AttackElement),
		   CurrentAbsorptionStacks);
}

float UBrokenDarknessManager::CalculateAbsorptionEnergy(EDefenseType DefenseType, float AttackEnergyCost, bool bPerfect) const
{
	DefenseType = GuardRules::IsPerfectGuard(DefenseType, bPerfect) ? EDefenseType::Parry : DefenseType;
	float BaseRate = 0.0f;
	switch (DefenseType)
	{
	case EDefenseType::Parry:
		BaseRate = BrokenDarknessConstants::PARRY_BASE_RATE;
		break;
	case EDefenseType::Block:
		BaseRate = BrokenDarknessConstants::BLOCK_BASE_RATE;
		break;
	default:
		return 0.0f;
	}

	float EfficiencyFactor = 0.0f;
	float MindFactor = 1.0f;
	if (AActor *Owner = GetOwner())
	{
		if (UCharacterDataComponent *CharComp = Owner->FindComponentByClass<UCharacterDataComponent>())
		{
			EfficiencyFactor = GetScalingFraction(ESubStat::Efficiency, CharComp->GetEffectiveEfficiencyMultiplier());
			MindFactor = GetMindAbsorptionFactor(CharComp->GetWorldMind());
		}
	}

	const float AbsorptionRate = BaseRate * (1.0f + EfficiencyFactor * BrokenDarknessConstants::ABSORPTION_EFFICIENCY_K) * MindFactor;

	const float PerfectMult = bPerfect ? BrokenDarknessConstants::PERFECT_ABSORPTION_MULT : 1.0f;
	return AttackEnergyCost * AbsorptionRate * PerfectMult;
}

float UBrokenDarknessManager::GetMindAbsorptionFactor(int32 MindLevel)
{
	return 1.0f + FMath::Max(0, MindLevel) * BrokenDarknessConstants::ABSORPTION_PER_MIND_LEVEL;
}

void UBrokenDarknessManager::DebugLogAbsorption(float AttackEnergyCost) const
{
	float EffMult = 1.0f;
	int32 MindLevel = 0;
	if (const AActor *Owner = GetOwner())
	{
		if (const UCharacterDataComponent *CharComp = Owner->FindComponentByClass<UCharacterDataComponent>())
		{
			EffMult = CharComp->GetEffectiveEfficiencyMultiplier();
			MindLevel = CharComp->GetWorldMind();
		}
	}
	const float EffFactor = GetScalingFraction(ESubStat::Efficiency, EffMult);
	const float MindFactor = GetMindAbsorptionFactor(MindLevel);

	UE_LOG(LogTemp, Display, TEXT("=== AbsorptionSnapshot: %s (effMult %.3f → effFactor %.3f, K %.1f, Mind %d → x%.2f, cost %.1f) ==="),
		   GetOwner() ? *GetOwner()->GetName() : TEXT("?"),
		   EffMult, EffFactor, BrokenDarknessConstants::ABSORPTION_EFFICIENCY_K, MindLevel, MindFactor, AttackEnergyCost);

	const EDefenseType Types[] = {EDefenseType::Parry, EDefenseType::Block};
	for (const EDefenseType Type : Types)
	{
		const float BaseRate = (Type == EDefenseType::Parry)
								   ? BrokenDarknessConstants::PARRY_BASE_RATE
								   : BrokenDarknessConstants::BLOCK_BASE_RATE;
		const float Rate = BaseRate * (1.0f + EffFactor * BrokenDarknessConstants::ABSORPTION_EFFICIENCY_K) * MindFactor;
		const float NormalEnergy = CalculateAbsorptionEnergy(Type, AttackEnergyCost, /*bPerfect=*/false);
		const float PerfectEnergy = CalculateAbsorptionEnergy(Type, AttackEnergyCost, /*bPerfect=*/true);
		UE_LOG(LogTemp, Display, TEXT("  %s: base %.3f → rate %.3f → energy %.1f (normal) / %.1f (perfect ×%.1f)"),
			   Type == EDefenseType::Parry ? TEXT("Perfect Guard rate") : TEXT("Guard rate"),
			   BaseRate, Rate, NormalEnergy, PerfectEnergy, BrokenDarknessConstants::PERFECT_ABSORPTION_MULT);
	}

	if (const UCharacterDataComponent *CharComp = GetCharComp())
	{
		const float Room = GetOverloadCapacity();
		UE_LOG(LogTemp, Display, TEXT("  Overload room (D-299): Spirit %d → %.0f%% of MaxEP → cap %d EP"),
			   CharComp->GetWorldSpirit(), CharComp->MaxEP > 0 ? 100.0f * Room / CharComp->MaxEP : 0.0f,
			   CharComp->MaxEP + FMath::RoundToInt(Room));
	}
}

void UBrokenDarknessManager::DebugLogStrain() const
{
	const AActor *Owner = GetOwner();
	const FString Name = Owner ? Owner->GetName() : TEXT("?");

	const float Threshold = GetBreakThreshold();
	const int32 MaxEP = (Threshold > 0.0f && WoRTuning::Get().StrainThresholdPerEP > 0.0f)
							? FMath::RoundToInt(Threshold / WoRTuning::Get().StrainThresholdPerEP)
							: 0;

	UE_LOG(LogTemp, Display, TEXT("=== StrainSnapshot: %s — strain %.1f / %.1f (MaxEP %d x%.1f)%s ==="),
		   *Name, AccruedStrain, Threshold, MaxEP, WoRTuning::Get().StrainThresholdPerEP,
		   bIsFlipped ? TEXT(" [ALREADY BROKEN — strain inert]") : TEXT(""));

	if (bIsFlipped)
	{
		return;
	}

	if (Threshold <= 0.0f)
	{
		UE_LOG(LogTemp, Display, TEXT("  (no valid energy pool — cannot project casts-to-break)"));
		return;
	}

	const float Remaining = Threshold - AccruedStrain;

	UE_LOG(LogTemp, Display,
		   TEXT("  Projected casts-to-break at current stats (infusion adds +%d / +%d deficit → reads as a higher row):"),
		   WoRTuning::Get().StrainInfusionDeficitL1, WoRTuning::Get().StrainInfusionDeficitL2);
	UE_LOG(LogTemp, Display, TEXT("  Deficit | strain/cast | casts-to-break"));
	UE_LOG(LogTemp, Display, TEXT("  --------+-------------+---------------"));

	const int32 SampleDeficits[] = {1, 3, 6, 12, 21};
	for (const int32 Deficit : SampleDeficits)
	{
		const float PerCast = ComputeStrainForDeficit(Deficit);
		FString CastsStr;
		if (PerCast <= 0.0f)
		{
			CastsStr = TEXT("inf");
		}
		else
		{
			CastsStr = FString::Printf(TEXT("%d"), FMath::CeilToInt(Remaining / PerCast));
		}
		UE_LOG(LogTemp, Display, TEXT("    %2d    |   %7.1f   |   %s"),
			   Deficit, PerCast, *CastsStr);
	}
}

#if !UE_BUILD_SHIPPING
namespace
{
	/** S-50: every combatant gets a manager (Character/CombatCharacter.cpp:34), so with no Pick a Broken Darkness member comes first;
	 *  Pick is a combatant index (as listed) or part of an actor or character name. */
	UBrokenDarknessManager *FindCombatBDManager(UWorld *World, const TCHAR *Command, bool bTransformedOnly, const TCHAR *NoneMessage,
												const FString &Pick = FString())
	{
		if (!World)
		{
			UE_LOG(LogTemp, Warning, TEXT("[BrokenDarkness] %s: no world"), Command);
			return nullptr;
		}
		ACombatOrchestrator *Orchestrator =
			Cast<ACombatOrchestrator>(UGameplayStatics::GetActorOfClass(World, ACombatOrchestrator::StaticClass()));
		if (!Orchestrator)
		{
			UE_LOG(LogTemp, Warning, TEXT("[BrokenDarkness] %s: no CombatOrchestrator (run during a PIE combat)"), Command);
			return nullptr;
		}
		TArray<AActor *> Combatants = Orchestrator->GetLocalParty();
		Combatants.Append(Orchestrator->GetOpposingParty());
		TArray<UBrokenDarknessManager *> Candidates;
		FString List;
		for (AActor *Actor : Combatants)
		{
			UBrokenDarknessManager *Mgr = Actor ? Actor->FindComponentByClass<UBrokenDarknessManager>() : nullptr;
			if (Mgr && (!bTransformedOnly || Mgr->IsTransformed()))
			{
				const UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
				const UCharacterData *Data = CharComp ? CharComp->CharacterData : nullptr;
				List += FString::Printf(TEXT(" [%d] %s (%s)%s"), Candidates.Num(), Data ? *Data->Name : TEXT("?"), *Actor->GetName(),
										CharComp && CharComp->IsBrokenDarkness() ? TEXT(" BD") : TEXT(""));
				Candidates.Add(Mgr);
			}
		}
		UE_LOG(LogTemp, Display, TEXT("[BrokenDarkness] %s: combatants with a manager:%s"), Command, *List);
		const auto IsPicked = [&Pick, &Candidates](int32 Index)
		{
			const UBrokenDarknessManager *Mgr = Candidates[Index];
			const UCharacterDataComponent *CharComp = Mgr->GetOwner()->FindComponentByClass<UCharacterDataComponent>();
			if (Pick.IsEmpty())
			{
				return CharComp && CharComp->IsBrokenDarkness();
			}
			if (Pick.IsNumeric())
			{
				return Index == FCString::Atoi(*Pick);
			}
			const UCharacterData *Data = CharComp ? CharComp->CharacterData : nullptr;
			return Mgr->GetOwner()->GetName().Contains(Pick) || (Data && Data->Name.Contains(Pick));
		};
		for (int32 Index = 0; Index < Candidates.Num(); ++Index)
		{
			if (IsPicked(Index))
			{
				return Candidates[Index];
			}
		}
		if (Pick.IsEmpty() && Candidates.Num() > 0)
		{
			return Candidates[0];
		}
		UE_LOG(LogTemp, Warning, TEXT("[BrokenDarkness] %s: %s"), Command, Pick.IsEmpty() ? NoneMessage : *FString::Printf(TEXT("no combatant matches '%s'"), *Pick));
		return nullptr;
	}

	void RunAbsorptionSnapshotCommand(const TArray<FString> &Args, UWorld *World)
	{
		UBrokenDarknessManager *BDManager = FindCombatBDManager(World, TEXT("wor.BrokenDarkness.Print"), /*bTransformedOnly=*/false,
																TEXT("no BrokenDarknessManager among combatants"), FString::Join(Args, TEXT(" ")));
		if (!BDManager)
		{
			return;
		}

		const float SampleCosts[] = {50.0f, 100.0f};
		for (const float Cost : SampleCosts)
		{
			BDManager->DebugLogAbsorption(Cost);
		}
		UGenericSpellResolveDebug::PrintBDPools(BDManager->GetOwner());  // S-61: the pools and the "Casts from" line (S-56 check 7)
	}

	void RunBDRevertCommand(UWorld *World)
	{
		UBrokenDarknessManager *BDManager = FindCombatBDManager(World, TEXT("wor.BrokenDarkness.Revert"), /*bTransformedOnly=*/true, TEXT("no transformed Broken Darkness actor among combatants"));
		if (!BDManager)
		{
			return;
		}

		UE_LOG(LogTemp, Warning, TEXT("[BrokenDarkness] wor.BrokenDarkness.Revert: reverting %s..."),
			   BDManager->GetOwner() ? *BDManager->GetOwner()->GetName() : TEXT("?"));
		BDManager->RevertTransformation();
	}

	void RunStrainSnapshotCommand(UWorld *World)
	{
		UBrokenDarknessManager *BDManager = FindCombatBDManager(World, TEXT("wor.BrokenDarkness.ShowStrain"), /*bTransformedOnly=*/false, TEXT("no BrokenDarknessManager among combatants"));
		if (!BDManager)
		{
			return;
		}

		BDManager->DebugLogStrain();
	}
}

static FAutoConsoleCommandWithWorldAndArgs GAbsorptionSnapshotCommand(
	TEXT("wor.BrokenDarkness.Print"),
	TEXT("[index | name] Log a Broken Darkness actor's absorption breakdown (base rate, Efficiency factor, rate, energy) ")
	TEXT("for sample attack energy costs across parry + block — inspect the Efficiency-scaled curve without ")
	TEXT("triggering an exact parry. Lists the combatants; with no argument picks the first Broken Darkness member (S-50)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunAbsorptionSnapshotCommand));

static FAutoConsoleCommandWithWorld GTestBDRevertCommand(
	TEXT("wor.BrokenDarkness.Revert"),
	TEXT("Forcibly revert the active combat's first transformed Broken Darkness actor back to Darkness ")
	TEXT("(RevertTransformation). Arc-2 debug hook — confirms EP reset to MaxEP, bar relabel, OnReverted fire."),
	FConsoleCommandWithWorldDelegate::CreateStatic(&RunBDRevertCommand));

static FAutoConsoleCommandWithWorld GStrainSnapshotCommand(
	TEXT("wor.BrokenDarkness.ShowStrain"),
	TEXT("Print current BD strain % + projected casts-to-break"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&RunStrainSnapshotCommand));
#endif

float UBrokenDarknessManager::CalculateAuraRange() const
{
	if (!bIsOverloaded)
	{
		return 0.0f;
	}

	AActor *Owner = GetOwner();
	if (!Owner)
	{
		return BrokenDarknessConstants::AURA_RANGE_MIN;
	}

	UCharacterDataComponent *CharComp = Owner->FindComponentByClass<UCharacterDataComponent>();
	if (!CharComp || !CharComp->CharacterData)
	{
		return BrokenDarknessConstants::AURA_RANGE_MIN;
	}

	int32 MaxEnergyPoints = CharComp->CharacterData->GetTotalMaxEnergy();

	float PointRatio = FMath::Clamp(
		(float)MaxEnergyPoints / (float)StatConstants::MAX_SUBSTAT_POINTS_PER_PILLAR,
		0.0f,
		1.0f);

	return BrokenDarknessConstants::AURA_RANGE_MIN +
		   (PointRatio * (BrokenDarknessConstants::AURA_RANGE_MAX - BrokenDarknessConstants::AURA_RANGE_MIN));
}