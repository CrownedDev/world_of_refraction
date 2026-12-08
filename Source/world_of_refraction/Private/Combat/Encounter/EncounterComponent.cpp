
#include "Combat/Encounter/EncounterComponent.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/Forms/CharacterFormSubsystem.h"
#include "Combat/Encounter/EncounterData.h"
#include "Combat/Encounter/EnemyZone.h"
#include "Combat/Transition/BattleTransitionSubsystem.h"
#include "Character/CombatCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "Infusion/ElementColors.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Skills/Definitions/ESpellElement.h"
#include "TimerManager.h"
#include "Trial/TrialRunSubsystem.h"
#include "Trial/PrismDropPickup.h"
#include "Trial/TrialRestSpot.h"
#include "Trial/BattleGameMode.h"
#include "GameFramework/GameStateBase.h"

namespace EncounterConstants
{
	constexpr float ENGINE_SPHERE_MESH_RADIUS = 50.0f;
	// S-83c: the reloaded pawn has been placed and its overlaps begun by then
	constexpr float FLED_HOLD_CHECK_DELAY_SECONDS = 1.0f;
}

UEncounterComponent::UEncounterComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UEncounterComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor *Owner = GetOwner();

	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (Owner && TrialRun && TrialRun->IsEncounterBeaten(GetEncounterId()))
	{
		UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s was beaten earlier this run - removed"), *Owner->GetName());
		if (TrialRun->IsBeatenMiniBoss(GetEncounterId()) && Owner->HasAuthority())
		{
			// Q-450
			const TArray<UCharacterData *> Team = GetOwnTeam();
			const FText Leader = Team.IsEmpty() || !Team[0] ? FText::GetEmpty() : FText::FromString(Team[0]->Name);
			ATrialRestSpot::SpawnForMiniBoss(GetWorld(), Owner->GetActorTransform(), GetEncounterId(), Leader);
		}
		Owner->Destroy();
		return;
	}

	if (!Owner || !Owner->GetRootComponent())
	{
		UE_LOG(LogTemp, Warning, TEXT("[EncounterComponent] Owner has no root component - no trigger created"));
		return;
	}

	const AGameStateBase *GameState = GetWorld()->GetGameState();
	if (GameState && GameState->GameModeClass && GameState->GameModeClass->IsChildOf(ABattleGameMode::StaticClass()))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[EncounterComponent] %s is in a battle - no encounter trigger"), *Owner->GetName());
		return;
	}

	USphereComponent *Trigger = NewObject<USphereComponent>(Owner, TEXT("EncounterTrigger"));
	Trigger->SetupAttachment(Owner->GetRootComponent());
	Trigger->SetUsingAbsoluteScale(true);  // S-144: its reach stays TriggerRadius on a sized pawn
	Trigger->SetSphereRadius(TriggerRadius);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->RegisterComponent();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &UEncounterComponent::HandleOverlap);
	Trigger->OnComponentEndOverlap.AddDynamic(this, &UEncounterComponent::HandleEndOverlap);
	Sphere = Trigger;
	// S-144: as big on the map as on the battle stage (S-74), so a mini-boss looks bigger before the fight
	const UCharacterDataComponent *OwnerCharComp = Owner->FindComponentByClass<UCharacterDataComponent>();
	if (OwnerCharComp && OwnerCharComp->CharacterData)
	{
		ABattleGameMode::ApplyEnemyScale(*Owner, OwnerCharComp->CharacterData->GetEnemyScale());
	}
	// S-83c: a fled encounter whose reach the player isn't in once the map is up holds nothing back
	if (TrialRun && TrialRun->IsWalkInHeld(GetEncounterId()))
	{
		GetWorld()->GetTimerManager().SetTimer(FledHoldCheckTimer, this, &UEncounterComponent::ReleaseFledHoldIfOutside,
											   EncounterConstants::FLED_HOLD_CHECK_DELAY_SECONDS, false);
	}
}

UTrialRunSubsystem *UEncounterComponent::GetTrialRun() const
{
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
}

void UEncounterComponent::HandleEndOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
										   UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/)
{
	UTrialRunSubsystem *TrialRun = GetTrialRun();
	if (TrialRun && IsPlayerCombatant(OtherActor) && TrialRun->IsWalkInHeld(GetEncounterId()))
	{
		TrialRun->ReleaseWalkIn(GetEncounterId());
	}
}

void UEncounterComponent::ReleaseFledHoldIfOutside()
{
	UTrialRunSubsystem *TrialRun = GetTrialRun();
	TArray<AActor *> Inside;
	if (Sphere.IsValid())
	{
		Sphere->GetOverlappingActors(Inside);
	}
	if (TrialRun && !Inside.ContainsByPredicate([](const AActor *Each) { return IsPlayerCombatant(Each); }))
	{
		TrialRun->ReleaseWalkIn(GetEncounterId());
	}
}

void UEncounterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(JoinWindowTimer);
		World->GetTimerManager().ClearTimer(FledHoldCheckTimer);
	}
	if (ArenaSphere.IsValid())
	{
		ArenaSphere->Destroy();
	}
	ReleaseEngagedPlayer();
	Super::EndPlay(EndPlayReason);
}

EFirstStrike UEncounterComponent::JudgeFirstStrike(const FVector &TeamLocation, const FVector &TeamFacing,
												 const FVector &PlayerLocation, const FVector &PlayerFacing,
												 float NoticeHalfAngle)
{
	const FVector ToPlayer = (PlayerLocation - TeamLocation).GetSafeNormal2D();
	const bool bNoticed = FVector::DotProduct(TeamFacing.GetSafeNormal2D(), ToPlayer) >=
						  FMath::Cos(FMath::DegreesToRadians(NoticeHalfAngle));
	if (!bNoticed)
	{
		return EFirstStrike::Party;
	}
	const bool bTeamBehindPlayer = FVector::DotProduct(PlayerFacing.GetSafeNormal2D(), -ToPlayer) < 0.0f;
	return bTeamBehindPlayer ? EFirstStrike::Enemy : EFirstStrike::None;
}

FName UEncounterComponent::GetEncounterId() const
{
	return GetOwner() ? FName(*UWorld::RemovePIEPrefix(GetOwner()->GetPathName())) : NAME_None;
}

TArray<UCharacterData *> UEncounterComponent::GetOwnTeam() const
{
	const UCharacterDataComponent *OwnerCharComp = GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	return UEncounterData::BuildOpposingRoster(EncounterData, OwnerCharComp ? OwnerCharComp->CharacterData : nullptr);
}

TArray<UEncounterComponent *> UEncounterComponent::GatherCaughtEncounters() const
{
	TArray<UEncounterComponent *> Caught = {const_cast<UEncounterComponent *>(this)};
	const float CaughtRadiusSquared = FMath::Square(ArenaSphereMaxRadius);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		UEncounterComponent *Other = It->FindComponentByClass<UEncounterComponent>();
		if (Other && Other != this && !Other->bTriggered && IsValid(*It) &&
			FVector::DistSquared(It->GetActorLocation(), ArenaCenter) <= CaughtRadiusSquared)
		{
			Caught.Add(Other);
		}
	}
	return Caught;
}

const UEncounterComponent *UEncounterComponent::FindAnotherOpenWindow() const
{
	for (TObjectIterator<UEncounterComponent> It; It; ++It)
	{
		if (*It != this && It->bTriggered && It->GetWorld() == GetWorld())
		{
			return *It;
		}
	}
	return nullptr;
}

UPartySessionSubsystem *UEncounterComponent::GetPartySession() const
{
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
}

bool UEncounterComponent::IsPlayerCombatant(const AActor *Actor)
{
	const UCharacterDataComponent *CharComp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	return CharComp && CharComp->CharacterData && CharComp->CharacterData->IsPlayerOrigin();
}

void UEncounterComponent::HandleOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor,
										UPrimitiveComponent *OtherComp, int32 OtherBodyIndex,
										bool bFromSweep, const FHitResult &SweepResult)
{
	if (!OtherActor || OtherActor == GetOwner())
	{
		return;
	}
	// S-85b: every overlap a player's pawn makes that starts no fight says why, so a field where nothing engages can be read from the log
	const APawn *OtherPawn = Cast<APawn>(OtherActor);
	if (!IsPlayerCombatant(OtherActor))
	{
		if (OtherPawn && OtherPawn->IsPlayerControlled())
		{
			UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s touched %s but is not a player character (no player CharacterData) - not engaging"),
				   *OtherActor->GetName(), *GetOwner()->GetName());
		}
		return;
	}
	if (bTriggered)
	{
		UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s touched %s - its join window is already open"), *OtherActor->GetName(), *GetOwner()->GetName());
		return;
	}
	if (const UEncounterComponent *Open = FindAnotherOpenWindow())
	{
		UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s touched %s - held back: %s's join window is open"), *OtherActor->GetName(),
			   *GetOwner()->GetName(), Open->GetOwner() ? *Open->GetOwner()->GetName() : *Open->GetName());
		return;
	}
	// Q-S85: walking in for the Prism pile never starts a fight; a field strike (no overlapped component) still does
	if (OverlappedComponent && APrismDropPickup::HoldsBackFight(OtherActor))
	{
		UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s touched %s - held back by the Prism pile (beside it, or just taken)"),
			   *OtherActor->GetName(), *GetOwner()->GetName());
		return;
	}
	// S-83c: back from fleeing it, still in its reach; a field strike still starts it
	const UTrialRunSubsystem *TrialRun = GetTrialRun();
	if (OverlappedComponent && TrialRun && TrialRun->IsWalkInHeld(GetEncounterId()))
	{
		UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s touched %s - held back: fled, step out of its reach first"),
			   *OtherActor->GetName(), *GetOwner()->GetName());
		return;
	}

	// TODO(co-op): a second local player walking in takes the leadership here (RebindLeader).
	UPartySessionSubsystem *PartySession = GetPartySession();
	if (PartySession)
	{
		const APawn *Instigator = Cast<APawn>(OtherActor);
		APlayerController *Leader = Instigator ? Cast<APlayerController>(Instigator->GetController()) : nullptr;
		if (!Leader)
		{
			const UParty *Party = PartySession->GetLocalParty();
			Leader = Party ? Party->ResolveLeader(GetWorld()) : nullptr;
		}
		if (!Leader)
		{
			UE_LOG(LogTemp, Warning, TEXT("[EncounterComponent] %s has no player behind it and no party leader - not engaging"),
				   *OtherActor->GetName());
			return;
		}
		PartySession->EnsureLocalParty(Leader, TSoftClassPtr<ACombatCharacter>(OtherActor->GetClass()->GetPathName()));
	}

	if (PartySession && !PartySession->IsTrialPartyMember(OtherActor))
	{
		UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s is not in the Trial Party - spectating, not engaging"),
			   *OtherActor->GetName());
		return;
	}

	bTriggered = true;
	PendingBattleParty.Reset();
	PendingBattleParty.Add(OtherActor);
	// D-255
	if (const APawn *Engaged = Cast<APawn>(OtherActor))
	{
		HoldEngagedPlayer(Cast<APlayerController>(Engaged->GetController()));
	}

	ArenaCenter = (OtherActor->GetActorLocation() + GetOwner()->GetActorLocation()) * 0.5f;

	const FVector TeamVelocity = GetOwner()->GetVelocity();
	const FVector TeamFacing = TeamVelocity.IsNearlyZero() ? GetOwner()->GetActorForwardVector() : TeamVelocity;
	PendingFirstStrike = JudgeFirstStrike(GetOwner()->GetActorLocation(), TeamFacing, OtherActor->GetActorLocation(),
										  OtherActor->GetActorForwardVector(), NoticeHalfAngleDegrees);
	if (PendingFieldStrike.IsSet())
	{
		PendingFirstStrike = EFirstStrike::Party;
	}
	UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s: first strike %s"), *GetOwner()->GetName(),
		   *UEnum::GetValueAsString(PendingFirstStrike));
	SpawnArenaSphere(ArenaCenter);

	// D-212
	if (UBattleTransitionSubsystem *Transition = UBattleTransitionSubsystem::Get(this))
	{
		Transition->Play(ArenaCenter);
		Transition->ExpectMapChangeIn(JoinWindowSeconds);  // S-106: the fight starts as the window closes
	}

	GetWorld()->GetTimerManager().SetTimer(JoinWindowTimer, this, &UEncounterComponent::OnJoinWindowExpired,
										   FMath::Max(JoinWindowSeconds, KINDA_SMALL_NUMBER), false);

	UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s engaged by %s - join window %.1fs open at %s"),
		   *GetOwner()->GetName(), *OtherActor->GetName(), JoinWindowSeconds, *ArenaCenter.ToCompactString());
}

void UEncounterComponent::SpawnArenaSphere(const FVector &Center)
{
	AStaticMeshActor *Arena = GetWorld()->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);
	if (!Arena)
	{
		UE_LOG(LogTemp, Warning, TEXT("[EncounterComponent] ArenaSphere spawn failed - encounter proceeds without arena visual"));
		return;
	}

	UStaticMeshComponent *Mesh = Arena->GetStaticMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	if (UStaticMesh *SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		Mesh->SetStaticMesh(SphereMesh);
	}
	Arena->SetActorScale3D(FVector(ArenaSphereMaxRadius / EncounterConstants::ENGINE_SPHERE_MESH_RADIUS));

	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Mesh->SetGenerateOverlapEvents(true);
	Mesh->OnComponentBeginOverlap.AddDynamic(this, &UEncounterComponent::HandleJoin);

	if (UMaterialInterface *AuthoredMaterial = ArenaSphereMaterial.LoadSynchronous())
	{
		Mesh->SetMaterial(0, AuthoredMaterial);
	}
	else if (UMaterialInstanceDynamic *ArenaMID = Mesh->CreateDynamicMaterialInstance(0))
	{
		ArenaMID->SetVectorParameterValue(TEXT("Color"), ElementColors::GetColorForElement(ESpellElement::Void));
	}

	ArenaSphere = Arena;
}

void UEncounterComponent::HandleJoin(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor,
									 UPrimitiveComponent *OtherComp, int32 OtherBodyIndex,
									 bool bFromSweep, const FHitResult &SweepResult)
{
	if (!OtherActor || OtherActor == GetOwner() || PendingBattleParty.Contains(OtherActor) || !IsPlayerCombatant(OtherActor))
	{
		return;
	}

	const UPartySessionSubsystem *PartySession = GetPartySession();
	if (PartySession && !PartySession->IsTrialPartyMember(OtherActor))
	{
		UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s entered the arena but is not in the Trial Party - spectating"),
			   *OtherActor->GetName());
		return;
	}

	PendingBattleParty.Add(OtherActor);

	if (ArenaSphere.IsValid())
	{
		const float ShrunkRadius = FMath::Max(ArenaSphereMinRadius,
											  ArenaSphereMaxRadius - ArenaSphereShrinkPerCombatant * (PendingBattleParty.Num() - 1));
		ArenaSphere->SetActorScale3D(FVector(ShrunkRadius / EncounterConstants::ENGINE_SPHERE_MESH_RADIUS));
	}

	UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s joined the encounter (%d pending)"),
		   *OtherActor->GetName(), PendingBattleParty.Num());
}

void UEncounterComponent::OnJoinWindowExpired()
{
	// TODO(multiplayer): remote players still join via the arena overlap window.
	UPartySessionSubsystem *PartySession = GetPartySession();
	const UParty *LocalParty = PartySession ? PartySession->GetLocalParty() : nullptr;
	const TArray<UCharacterData *> BattlePartyData =
		LocalParty ? LocalParty->GetLivingMemberCharacterData() : TArray<UCharacterData *>();

	const TArray<UEncounterComponent *> Caught = GatherCaughtEncounters();
	TArray<TArray<UCharacterData *>> CaughtTeams;
	TArray<FName> CaughtIds;
	const UGameInstance *DifficultyGI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *DifficultyRun = DifficultyGI ? DifficultyGI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const ETrialDifficulty TrialDifficulty = DifficultyRun ? DifficultyRun->GetTrialDifficulty() : TrialGate::DEFAULT_DIFFICULTY;
	EAIDifficulty FightDifficulty = GetFightAIDifficulty(TrialDifficulty);
	EEncounterRank FightRank = Rank;
	for (const UEncounterComponent *Encounter : Caught)
	{
		CaughtTeams.Add(Encounter->GetOwnTeam());
		CaughtIds.Add(Encounter->GetEncounterId());
		FightDifficulty = FMath::Max(FightDifficulty, Encounter->GetFightAIDifficulty(TrialDifficulty));
		// S-108b: an encounter's own override is level data, not the Gate
		UE_CLOG(Encounter->bOverrideAIDifficulty, LogTemp, Log, TEXT("[EncounterComponent] %s overrides its AI tier to %s"),
				*GetNameSafe(Encounter->GetOwner()), *UEnum::GetValueAsString(Encounter->Difficulty));
		FightRank = HarderEncounterRank(FightRank, Encounter->Rank);
	}
	TArray<int32> TeamOfMember;
	const TArray<UCharacterData *> OpposingPartyData = UEncounterData::BuildCaughtRoster(CaughtTeams, TeamOfMember);
	// Q-224c, D-091
	TArray<EEncounterRank> MemberRanks;
	for (int32 Index = 0; Index < OpposingPartyData.Num(); ++Index)
	{
		const UEncounterComponent *Team = Caught.IsValidIndex(TeamOfMember[Index]) ? Caught[TeamOfMember[Index]] : this;
		MemberRanks.Add(UEncounterData::GetMemberRank(Team->EncounterData, Team->Rank, OpposingPartyData[Index]));
	}
	UCharacterFormSubsystem *Forms = GetWorld()->GetGameInstance()->GetSubsystem<UCharacterFormSubsystem>();
	for (const UEncounterComponent *Encounter : Caught)
	{
		FightRank = UEncounterData::GetFightRank(Encounter->EncounterData, FightRank, OpposingPartyData);
		if (Forms && Encounter->EncounterData && Encounter->EncounterData->MiniBossForm)
		{
			Forms->RegisterForm(Encounter->EncounterData->MiniBossForm);
		}
	}

	UTrialRunSubsystem *TrialRun = GetWorld()->GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
	UTrialData *ActiveTrial = TrialRun ? TrialRun->GetActiveTrial() : nullptr;

	// TODO: stopgap.
	if (!ActiveTrial || OpposingPartyData.Num() == 0 || !LocalParty || BattlePartyData.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[EncounterComponent] %s - encounter aborted (%s) - re-arming"),
			   *GetOwner()->GetName(),
			   !ActiveTrial	   ? TEXT("no active trial on TrialRunSubsystem")
			   : OpposingPartyData.Num() == 0 ? TEXT("no enemy team and the owner has no CharacterData")
			   : !LocalParty   ? TEXT("no local party - the encounter path did not create one")
							   : TEXT("party wiped - no living members"));
		RearmEncounter();
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] Join window closed - handing off %d v %d to battle stage (difficulty %s, %d team(s) caught)"),
		   BattlePartyData.Num(), OpposingPartyData.Num(), *UEnum::GetValueAsString(FightDifficulty), Caught.Num());

	// Q-187b
	TArray<int32> MemberTierSteps;
	for (int32 Index = 0; Index < OpposingPartyData.Num(); ++Index)
	{
		const UEncounterComponent *Team = Caught.IsValidIndex(TeamOfMember[Index]) ? Caught[TeamOfMember[Index]] : this;
		MemberTierSteps.Add(TrialRun->GetEncounterRevivals(Team->GetEncounterId()) * MiniBossRevival::TIER_STEPS_PER_REVIVAL);
	}
	TArray<FName> MiniBossIds;
	for (const UEncounterComponent *Encounter : Caught)
	{
		if (UEncounterData::GetFightRank(Encounter->EncounterData, Encounter->Rank, Encounter->GetOwnTeam()) == EEncounterRank::MiniBoss)
		{
			MiniBossIds.Add(Encounter->GetEncounterId());
		}
	}
	TrialRun->SetPendingEnemyTierSteps(MemberTierSteps);
	TrialRun->SetPendingMiniBossSources(MiniBossIds);
	TrialRun->SetPendingEncounterSources(CaughtIds);
	TrialRun->SetPendingEnemyRanks(MemberRanks);
	TrialRun->SetPendingFirstStrike(PendingFirstStrike);
	TrialRun->SetPendingFieldStrike(PendingFieldStrike);
	TrialRun->SetPendingZone(AEnemyZone::FindZoneAt(GetWorld(), ArenaCenter));
	UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s: fight AI %s (trial %s, the highest caught team wins)"), *GetOwner()->GetName(),
		   *UEnum::GetValueAsString(FightDifficulty), *UEnum::GetValueAsString(TrialDifficulty));  // S-108b
	TrialRun->EnterEncounter(ActiveTrial, BattlePartyData, OpposingPartyData, FightDifficulty, FightRank);
	if (!TrialRun->HasPendingEncounter())
	{
		UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s - the trial refused the fight (EnterEncounter left nothing pending) - re-arming"),
			   *GetOwner()->GetName());
		TrialRun->SetPendingEncounterSources({});
		TrialRun->SetPendingEnemyTierSteps({});
		TrialRun->SetPendingMiniBossSources({});
		TrialRun->SetPendingEnemyRanks({});
		TrialRun->SetPendingFirstStrike(EFirstStrike::None);
		TrialRun->SetPendingFieldStrike(FFieldStrike());
		TrialRun->SetPendingZone(FEncounterZoneInfo());
		RearmEncounter();
	}
}

void UEncounterComponent::RearmEncounter()
{
	if (ArenaSphere.IsValid())
	{
		ArenaSphere->Destroy();
	}
	if (UBattleTransitionSubsystem *Transition = UBattleTransitionSubsystem::Get(this))
	{
		Transition->Release();
	}
	PendingBattleParty.Reset();
	PendingFirstStrike = EFirstStrike::None;
	PendingFieldStrike = FFieldStrike();
	bTriggered = false;
	ReleaseEngagedPlayer();  // D-255
}

void UEncounterComponent::HoldEngagedPlayer(APlayerController *Player)
{
	const bool bRemotePlayer = Player && !Player->IsLocalController() && Player->GetNetConnection();
	if (!Player || bRemotePlayer || HeldPlayer.IsValid())
	{
		return; // shortcut: a remote co-op player isn't held (its input and camera live on its own machine), upgrade with a client RPC if co-op play shows it
	}
	HeldPlayer = Player;
	Player->SetIgnoreMoveInput(true);
	if (APlayerCameraManager *Camera = Player->PlayerCameraManager)
	{
		HeldPlayerLimits = WoRCameraRules::Read(*Camera);
		WoRCameraRules::Apply(*Camera, WoRCameraRules::MakeContactLimits(Player->GetControlRotation(), HeldPlayerLimits));
	}
	UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s held at contact: no move, look near %s"), *Player->GetName(),
		   *Player->GetControlRotation().ToCompactString());
}

void UEncounterComponent::ReleaseEngagedPlayer()
{
	APlayerController *Player = HeldPlayer.Get();
	HeldPlayer.Reset();
	if (!Player)
	{
		return;
	}
	Player->SetIgnoreMoveInput(false);
	if (APlayerCameraManager *Camera = Player->PlayerCameraManager)
	{
		WoRCameraRules::Apply(*Camera, HeldPlayerLimits);
	}
	UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s released: move and look given back"), *Player->GetName());
}

bool UEncounterComponent::StrikeFromField(AActor *Attacker, const FFieldStrike &Strike)
{
	if (bTriggered || !Attacker)
	{
		return false;
	}
	PendingFieldStrike = Strike;
	HandleOverlap(nullptr, Attacker, nullptr, INDEX_NONE, false, FHitResult());
	if (!bTriggered)
	{
		PendingFieldStrike = FFieldStrike();
		return false;
	}
	UE_LOG(LogTemp, Log, TEXT("[EncounterComponent] %s struck on the field by %s: %s%s, %s, buildup %.0f"),
		   *GetOwner()->GetName(), *Attacker->GetName(), *UEnum::GetValueAsString(Strike.Element),
		   Strike.bIce ? TEXT(" (Ice)") : TEXT(""), *UEnum::GetValueAsString(Strike.Physical), Strike.Buildup);
	return true;
}

EAIDifficulty UEncounterComponent::GetFightAIDifficulty(ETrialDifficulty TrialDifficulty) const
{
	return TrialGate::ResolveEncounterAIDifficulty(TrialDifficulty, bOverrideAIDifficulty, Difficulty);
}
