
#include "Combat/CombatPresentationComponent.h"
#include "Animation/AnimMontage.h"
#include "Combat/CombatAnimInstance.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Presentation/EffectTint.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Character/CombatCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "WoRLog.h"

bool CombatPresentation::SendsFromHere(ENetMode NetMode)
{
	return NetMode == NM_ListenServer || NetMode == NM_DedicatedServer;
}

bool CombatPresentation::PlaysReceivedMontage(bool bHasAuthority)
{
	return !bHasAuthority;
}

UCombatPresentationComponent::UCombatPresentationComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UCombatPresentationComponent *UCombatPresentationComponent::Find(const AActor *Actor)
{
	if (const ACombatCharacter *Character = Cast<ACombatCharacter>(Actor))
	{
		return Character->CombatPresentation;
	}
	return Actor ? Actor->FindComponentByClass<UCombatPresentationComponent>() : nullptr;
}

void UCombatPresentationComponent::SendMontage(UAnimMontage *Montage, float PlayRate)
{
	const UWorld *World = GetWorld();
	if (!Montage || !World || !GetOwner() || !GetOwner()->HasAuthority() || !CombatPresentation::SendsFromHere(World->GetNetMode()))
	{
		return;
	}
	LastMontage = Montage->GetName();
	++MontagesSent;
	Multicast_PlayMontage(Montage, PlayRate);
}

void UCombatPresentationComponent::SendHit(int32 Damage, bool bCritical, float ElementMultiplier, EWoRDamageType DamageType, EHitReaction Reaction)
{
	FCombatHitShown Hit;
	Hit.Amount = Damage;
	Hit.bCritical = bCritical;
	Hit.ElementMultiplier = ElementMultiplier;
	Hit.DamageType = DamageType;
	Hit.Reaction = Reaction;
	SendShown(Hit);
}

void UCombatPresentationComponent::SendHeal(int32 Amount)
{
	FCombatHitShown Heal;
	Heal.Amount = Amount;
	Heal.bHeal = true;
	SendShown(Heal);
}

void UCombatPresentationComponent::SendDodge()
{
	FCombatHitShown Dodge;
	Dodge.bDodged = true;
	SendShown(Dodge);
}

void UCombatPresentationComponent::SendShown(const FCombatHitShown &Hit)
{
	const UWorld *World = GetWorld();
	if (!World || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (CombatPresentation::SendsFromHere(World->GetNetMode()))
	{
		Multicast_ShowHit(Hit);
		return;
	}
	Multicast_ShowHit_Implementation(Hit);
}

void UCombatPresentationComponent::SendProjectile(const ASkillProjectile &Projectile)
{
	const UWorld *World = GetWorld();
	if (!World || !GetOwner() || !GetOwner()->HasAuthority() || !CombatPresentation::SendsFromHere(World->GetNetMode()))
	{
		return;
	}
	++ProjectilesSent;
	Multicast_LaunchProjectile(Projectile.MakeCosmeticLaunch());
}

void UCombatPresentationComponent::Multicast_LaunchProjectile_Implementation(const FCosmeticProjectileLaunch &Launch)
{
	UWorld *World = GetWorld();
	if (!World || !GetOwner() || GetOwner()->HasAuthority() || !Launch.ProjectileClass)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = GetOwner();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASkillProjectile *Copy = World->SpawnActor<ASkillProjectile>(Launch.ProjectileClass, GetOwner()->GetActorLocation(), FRotator::ZeroRotator, Params);
	if (!Copy)
	{
		return;
	}
	Copy->InitializeCosmetic(GetOwner(), Launch);
	Copy->Launch();
	++ProjectilesFlown;
}

void UCombatPresentationComponent::SendVFX(const FCosmeticVFX &VFX)
{
	const UWorld *World = GetWorld();
	if (!VFX.System || !World || !GetOwner() || !GetOwner()->HasAuthority() || !CombatPresentation::SendsFromHere(World->GetNetMode()))
	{
		return;
	}
	++VFXSent;
	Multicast_SpawnVFX(VFX);
}

void UCombatPresentationComponent::Multicast_SpawnVFX_Implementation(const FCosmeticVFX &VFX)
{
	if (!GetOwner() || GetOwner()->HasAuthority())
	{
		return;
	}
	if (SpawnLocally(VFX))
	{
		++VFXSpawned;
	}
}

UNiagaraComponent *UCombatPresentationComponent::SpawnLocally(const FCosmeticVFX &VFX) const
{
	UWorld *World = GetWorld();
	if (!VFX.System || !World)
	{
		return nullptr;
	}
	UNiagaraComponent *Spawned = nullptr;
	const ACharacter *Character = Cast<ACharacter>(GetOwner());
	if (VFX.bAttached && Character && Character->GetMesh() && Character->GetMesh()->DoesSocketExist(VFX.Socket))
	{
		Spawned = UNiagaraFunctionLibrary::SpawnSystemAttached(VFX.System, Character->GetMesh(), VFX.Socket, FVector::ZeroVector,
															   FRotator::ZeroRotator, FVector(VFX.Scale), EAttachLocation::SnapToTarget, true,
															   ENCPoolMethod::None);
	}
	if (!Spawned)
	{
		Spawned = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, VFX.System, VFX.Location, FRotator::ZeroRotator, FVector(VFX.Scale), true, true);
	}
	if (Spawned && VFX.bTinted)
	{
		Spawned->SetColorParameter(FName("CoreColor"), VFX.CoreColor);
		Spawned->SetColorParameter(FName("EdgeColor"), VFX.EdgeColor);
		if (VFX.bSoftTofuColour)
		{
			EffectTint::SetSoftTofuColour(*Spawned, VFX.CoreColor);
		}
	}
	return Spawned;
}

void UCombatPresentationComponent::Multicast_PlayMontage_Implementation(UAnimMontage *Montage, float PlayRate)
{
	if (!CombatPresentation::PlaysReceivedMontage(GetOwner() && GetOwner()->HasAuthority()))
	{
		return;
	}
	LastMontage = GetNameSafe(Montage);
	++MontagesReceived;
	PlayLocally(Montage, PlayRate);
}

void UCombatPresentationComponent::Multicast_ShowHit_Implementation(const FCombatHitShown &Hit)
{
	if (Hit.bHeal)
	{
		++HealsShown;
	}
	else if (Hit.bDodged)
	{
		++DodgesShown;
	}
	else
	{
		LastHitDamage = Hit.Amount;
		bLastHitCritical = Hit.bCritical;
		LastHitElementMultiplier = Hit.ElementMultiplier;
		++HitsShown;
		PlayHitReaction(Hit.Reaction);
		OnHitShown.Broadcast(GetOwner(), Hit.Amount, Hit.bCritical);
	}
	OnHitDetailShown.Broadcast(GetOwner(), Hit);
}

void UCombatPresentationComponent::PlayHitReaction(EHitReaction Reaction)
{
	LastHitReaction = Reaction;
	const ACharacter *Character = Cast<ACharacter>(GetOwner());
	const UCharacterDataComponent *Stats = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	UCombatAnimInstance *CombatAnim = Character && Character->GetMesh() ? Cast<UCombatAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
	if (Reaction == EHitReaction::None || !CombatAnim || !Stats)
	{
		return;
	}
	const TSoftObjectPtr<UAnimMontage> Montage = HitReaction::GetMontage(Stats->CharacterData, Reaction);
	if (Montage.IsNull())
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[HitReact] %s: no %s hit montage set"), *GetNameSafe(GetOwner()), HitReaction::ToString(Reaction));
		return;
	}
	if (CombatAnim->PlayHitReaction(Montage.LoadSynchronous()))
	{
		++HitReactionsPlayed;
	}
}

void UCombatPresentationComponent::PlayLocally(UAnimMontage *Montage, float PlayRate)
{
	ACharacter *Character = Cast<ACharacter>(GetOwner());
	if (!Montage || !Character || !Character->GetMesh())
	{
		return;
	}
	if (UCombatAnimInstance *CombatAnim = Cast<UCombatAnimInstance>(Character->GetMesh()->GetAnimInstance()))
	{
		CombatAnim->PlayActionMontage(Montage, PlayRate);
		return;
	}
	Character->PlayAnimMontage(Montage, PlayRate);
}

FString UCombatPresentationComponent::GetDebugString() const
{
	return FString::Printf(TEXT("%s: last montage %s (%d sent, %d received), %d hit(s) shown, last %d%s x%.2f; %d heal(s) shown; %d dodge(s) shown; projectiles %d sent, %d flown; VFX %d sent, %d spawned; hit react last %s, %d played"),
						   *GetNameSafe(GetOwner()), LastMontage.IsEmpty() ? TEXT("none") : *LastMontage, MontagesSent, MontagesReceived,
						   HitsShown, LastHitDamage, bLastHitCritical ? TEXT(" (crit)") : TEXT(""), LastHitElementMultiplier, HealsShown, DodgesShown,
						   ProjectilesSent, ProjectilesFlown, VFXSent, VFXSpawned, HitReaction::ToString(LastHitReaction), HitReactionsPlayed);
}

static FAutoConsoleCommandWithWorld GNetPrintPresentationCommand(
	TEXT("wor.Net.PrintPresentation"),
	TEXT("B-231: every combatant's presentation traffic (montages sent by the server / received by this client, hits shown)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		if (!World)
		{
			return;
		}
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (const UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(*It))
			{
				UE_LOG(LogWoR, Display, TEXT("[Presentation] %s"), *Presentation->GetDebugString());
				++Count;
			}
		}
		UE_LOG(LogWoR, Display, TEXT("[Presentation] %d combatant(s), net mode %d"), Count, static_cast<int32>(World->GetNetMode()));
	}));
