// PartyInteractionComponent.cpp

#include "Party/PartyInteractionComponent.h"

#include "GameFramework/PlayerController.h"
#include "Player/WoRPlayerState.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/PlayerBuild.h"
#include "Character/PlayerPicks.h"
#include "Character/Forms/CharacterFormSubsystem.h"
#include "Character/Forms/SpiritLook.h"
#include "GameFramework/Character.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Party/PartySessionSubsystem.h"
#include "Party/Party.h"
#include "Party/RecruitCard.h"
#include "UI/Party/RecruitCardWidget.h"
#include "Player/WoRInteract.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Hub/HubHUDModel.h"

namespace PartyInteractionConstants
{
	constexpr float DEFAULT_INTERACTION_RADIUS = 200.0f;
	constexpr float DEFAULT_VIEW_CONE_THRESHOLD = 0.0f;
}

UPartyInteractionComponent::UPartyInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	InteractionRadius = PartyInteractionConstants::DEFAULT_INTERACTION_RADIUS;
	ViewConeThreshold = PartyInteractionConstants::DEFAULT_VIEW_CONE_THRESHOLD;
}

void UPartyInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	USceneComponent *AttachRoot = GetOwner() ? GetOwner()->GetRootComponent() : nullptr;
	if (!AttachRoot)
	{
		UE_LOG(LogTemp, Warning, TEXT("PartyInteractionComponent on '%s': owner has no root scene component — no trigger created."),
			   GetOwner() ? *GetOwner()->GetName() : TEXT("<null>"));
		return;
	}

	TriggerSphere = NewObject<USphereComponent>(GetOwner(), TEXT("PartyInteractionTrigger"));
	TriggerSphere->SetSphereRadius(InteractionRadius);
	TriggerSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerSphere->SetCollisionObjectType(ECC_WorldDynamic);
	TriggerSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerSphere->SetGenerateOverlapEvents(true);
	TriggerSphere->SetupAttachment(AttachRoot);
	TriggerSphere->RegisterComponent();

	TriggerSphere->OnComponentBeginOverlap.AddDynamic(this, &UPartyInteractionComponent::OnTriggerBeginOverlap);
	TriggerSphere->OnComponentEndOverlap.AddDynamic(this, &UPartyInteractionComponent::OnTriggerEndOverlap);

	// D-238
	UCharacterData *Recruit = GetOwnerCharacterData();
	const UPartySessionSubsystem *PartySession = GetPartySession();
	const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
	const int32 Slot = Party && Recruit ? PartySession->GetMemberSlotByData(Recruit) : INDEX_NONE;
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UCharacterDataComponent *DataComponent = GetOwner()->FindComponentByClass<UCharacterDataComponent>();
	const FPlayerPicks *Row = DataComponent && DataComponent->CharacterData ? WoRPlayerBuild::FindRecruitPicks(*DataComponent->CharacterData, GI) : nullptr;
	FPartyMember Standing;
	if (Row && Recruit)
	{
		Standing.Picks = *Row;
		Standing.CharacterData = Recruit;
		Standing.SpiritBody = Row->Body;
	}
	const FPartyMember &Shown = Party && Party->Members.IsValidIndex(Slot) ? Party->Members[Slot] : Standing;
	UE_CLOG(Recruit && !Row, LogTemp, Warning, TEXT("[PartyInteraction] %s (%s): no recruit row in the class table, so it keeps its Blueprint look"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Recruit));
	if (ACharacter *Body = Cast<ACharacter>(GetOwner()))
	{
		WoRSpiritLook::DressMember(*Body, Shown, GI ? GI->GetSubsystem<UCharacterFormSubsystem>() : nullptr);
	}
}

void UPartyInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	WoRInteract::HideHint(*this);

	if (TriggerSphere)
	{
		TriggerSphere->OnComponentBeginOverlap.RemoveDynamic(this, &UPartyInteractionComponent::OnTriggerBeginOverlap);
		TriggerSphere->OnComponentEndOverlap.RemoveDynamic(this, &UPartyInteractionComponent::OnTriggerEndOverlap);
		TriggerSphere->DestroyComponent();
		TriggerSphere = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UPartyInteractionComponent::Interact()
{
	const UWorld *World = GetWorld();
	if (World && World->GetNetMode() == NM_Client)
	{
		const APlayerController *PC = World->GetFirstPlayerController();
		if (AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr)
		{
			Player->ServerRecruit(GetOwner());
			UE_LOG(LogTemp, Log, TEXT("[PartyInteraction] %s: recruit request sent to the host"), *GetNameSafe(GetOwner()));
		}
		return;
	}
	UCharacterData *OwnerData = GetOwnerCharacterData();
	UPartySessionSubsystem *PartySession = GetPartySession();
	if (!OwnerData || !PartySession)
	{
		UE_LOG(LogTemp, Warning, TEXT("PartyInteractionComponent on '%s': Interact with %s — ignored."),
			   GetOwner() ? *GetOwner()->GetName() : TEXT("<null>"),
			   !OwnerData ? TEXT("no owner CharacterData") : TEXT("no PartySessionSubsystem"));
		return;
	}

	const int32 SlotIndex = PartySession->GetMemberSlotByData(OwnerData);
	if (SlotIndex == INDEX_NONE)
	{
		// D-026
		const UTrialRunSubsystem *TrialRun = GetWorld()->GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
		const TSoftClassPtr<ACombatCharacter> PawnClass(GetOwner()->GetClass()->GetPathName());
		// D-179
		APlayerController *LocalPC = GetWorld()->GetFirstPlayerController();
		const APawn *LocalPawn = LocalPC ? LocalPC->GetPawn() : nullptr;
		if (TrialRun && TrialRun->IsRunActive() && LocalPawn && IsWithinReach(LocalPawn) && URecruitCardWidget::Open(LocalPC, this))
		{
			return;
		}
		const UParty *Party = PartySession->GetLocalParty();
		if (TrialRun && TrialRun->IsRunActive() && Party && Party->IsFull())
		{
			const FRecruitCard Card = BuildRecruitCard();
			UE_LOG(LogTemp, Log, TEXT("[PartyInteraction] %s"), *WoRRecruitCard::GetCardString(Card));
			WoRInteract::ShowHint(*this, FColor::Yellow,
								  Card.Refusal.IsEmpty() ? FString::Printf(TEXT("Party full: wor.Party.RecruitInPlaceOf <slot> (%s)"), *WoRRecruitCard::GetCardString(Card))
														 : Card.Refusal.ToString());
			return;
		}
		const bool bInvited = TrialRun && TrialRun->IsRunActive() ? PartySession->InviteRunMember(PawnClass, OwnerData)
																  : PartySession->InviteMemberWithData(PawnClass, OwnerData);
		UE_LOG(LogTemp, Log, TEXT("[PartyInteraction] %s: invite %s"),
			   *OwnerData->Name, bInvited ? TEXT("accepted") : TEXT("rejected"));
	}
	else
	{
		const bool bDismissed = PartySession->DismissMember(SlotIndex);
		UE_LOG(LogTemp, Log, TEXT("[PartyInteraction] %s: dismiss from slot %d %s"),
			   *OwnerData->Name, SlotIndex, bDismissed ? TEXT("done") : TEXT("refused"));
	}

	if (PawnInRange.IsValid())
	{
		WoRInteract::ShowHint(*this, FColor::Green, GetHintText());
	}
}

FRecruitCard UPartyInteractionComponent::BuildRecruitCard() const
{
	const UPartySessionSubsystem *PartySession = GetPartySession();
	const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
	static const TArray<FPartyMember> NoMembers;
	return WoRRecruitCard::Build(GetOwnerCharacterData(), Party ? Party->Members : NoMembers,
								 [PartySession](int32 Slot) { return PartySession && PartySession->IsPlayerSlot(Slot); });
}

bool UPartyInteractionComponent::InviteInPlaceOf(int32 StepOutSlot)
{
	UCharacterData *OwnerData = GetOwnerCharacterData();
	UPartySessionSubsystem *PartySession = GetPartySession();
	if (!OwnerData || !PartySession || !GetOwner() || PartySession->GetMemberSlotByData(OwnerData) != INDEX_NONE)
	{
		return false;
	}
	const TSoftClassPtr<ACombatCharacter> PawnClass(GetOwner()->GetClass()->GetPathName());
	return PartySession->InviteRunMemberInPlaceOf(PawnClass, OwnerData, StepOutSlot);
}

bool UPartyInteractionComponent::InviteForRun()
{
	UCharacterData *OwnerData = GetOwnerCharacterData();
	UPartySessionSubsystem *PartySession = GetPartySession();
	const UTrialRunSubsystem *TrialRun = GetWorld() && GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (!OwnerData || !PartySession || !GetOwner() || !TrialRun || !TrialRun->IsRunActive() || PartySession->GetMemberSlotByData(OwnerData) != INDEX_NONE)
	{
		return false;
	}
	const TSoftClassPtr<ACombatCharacter> PawnClass(GetOwner()->GetClass()->GetPathName());
	const bool bInvited = PartySession->InviteRunMember(PawnClass, OwnerData);
	if (bInvited && PawnInRange.IsValid())
	{
		WoRInteract::ShowHint(*this, FColor::Green, GetHintText());
	}
	return bInvited;
}

UPartyInteractionComponent *UPartyInteractionComponent::FindNearestInRange(APawn *Pawn)
{
	if (!Pawn)
	{
		return nullptr;
	}

	TArray<AActor *> Overlapping;
	Pawn->GetOverlappingActors(Overlapping);

	UPartyInteractionComponent *Nearest = nullptr;
	float NearestDistSquared = TNumericLimits<float>::Max();
	const FVector PawnLocation = Pawn->GetActorLocation();
	for (AActor *Actor : Overlapping)
	{
		UPartyInteractionComponent *Component = Actor->FindComponentByClass<UPartyInteractionComponent>();
		if (!Component || !IsWithinViewCone(Pawn, Actor, Component->ViewConeThreshold))
		{
			continue;
		}

		const float DistSquared = FVector::DistSquared(PawnLocation, Actor->GetActorLocation());
		if (DistSquared < NearestDistSquared)
		{
			NearestDistSquared = DistSquared;
			Nearest = Component;
		}
	}
	return Nearest;
}

bool UPartyInteractionComponent::IsWithinViewCone(const APawn *QueryingPawn, const AActor *Target, float MinDotProduct)
{
	if (!QueryingPawn || !Target)
	{
		return false;
	}

	FVector ViewLocation = QueryingPawn->GetActorLocation();
	FRotator ViewRotation = QueryingPawn->GetActorRotation();
	if (const AController *Controller = QueryingPawn->GetController())
	{
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}

	const FVector ToTarget = (Target->GetActorLocation() - ViewLocation).GetSafeNormal();
	return FVector::DotProduct(ViewRotation.Vector(), ToTarget) >= MinDotProduct;
}

void UPartyInteractionComponent::OnTriggerBeginOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
													   UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/,
													   bool /*bFromSweep*/, const FHitResult & /*SweepResult*/)
{
	APawn *Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}

	PawnInRange = Pawn;
	OnAvailabilityChanged.Broadcast(true);
	WoRInteract::ShowHint(*this, FColor::Green, GetHintText());
}

void UPartyInteractionComponent::OnTriggerEndOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
													 UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/)
{
	if (OtherActor != PawnInRange.Get())
	{
		return;
	}

	PawnInRange = nullptr;
	OnAvailabilityChanged.Broadcast(false);
	WoRInteract::HideHint(*this);
}

UCharacterData *UPartyInteractionComponent::GetOwnerCharacterData() const
{
	const UCharacterDataComponent *DataComponent =
		GetOwner() ? GetOwner()->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	UCharacterData *Authored = DataComponent ? DataComponent->CharacterData : nullptr;
	// D-238
	const UPartySessionSubsystem *PartySession = GetPartySession();
	const bool bAuthoredInParty = Authored && PartySession && PartySession->GetMemberSlotByData(Authored) != INDEX_NONE;
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const FPlayerPicks *Recruit = Authored && !bAuthoredInParty ? WoRPlayerBuild::FindRecruitPicks(*Authored, GI) : nullptr;
	UCharacterData *Built = Recruit ? WoRPlayerBuild::Build(*Recruit, GI) : nullptr;
	return Built ? Built : Authored;
}

UPartySessionSubsystem *UPartyInteractionComponent::GetPartySession() const
{
	const UWorld *World = GetWorld();
	UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
}

FInteractPrompt UPartyInteractionComponent::GetPrompt() const
{
	UCharacterData *OwnerData = GetOwnerCharacterData();
	if (!OwnerData)
	{
		return FInteractPrompt();
	}
	const UPartySessionSubsystem *PartySession = GetPartySession();
	const bool bIsMember = PartySession && PartySession->GetMemberSlotByData(OwnerData) != INDEX_NONE;
	return FInteractPrompt(bIsMember ? EInteractVerb::Dismiss : EInteractVerb::Invite, FText::FromString(OwnerData->Name));
}

FString UPartyInteractionComponent::GetHintText() const
{
	UCharacterData *OwnerData = GetOwnerCharacterData();
	if (!OwnerData)
	{
		return FString::Printf(TEXT("%s (no CharacterData — cannot join a party)"),
							   GetOwner() ? *GetOwner()->GetName() : TEXT("<null>"));
	}

	return WoRHubHUD::FormatPromptLine(GetPrompt()).ToString();  // D-213
}

bool UPartyInteractionComponent::IsWithinReach(const APawn *Pawn) const
{
	return Pawn && TriggerSphere && TriggerSphere->IsOverlappingActor(Pawn);
}

bool UPartyInteractionComponent::InviteForClient()
{
	UCharacterData *OwnerData = GetOwnerCharacterData();
	UPartySessionSubsystem *PartySession = GetPartySession();
	const UWorld *World = GetWorld();
	const UTrialRunSubsystem *TrialRun = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (!OwnerData || !PartySession || PartySession->GetMemberSlotByData(OwnerData) != INDEX_NONE)
	{
		UE_LOG(LogTemp, Log, TEXT("[PartyInteraction] A client's recruit of %s refused (already in the party, or no party)"), *GetNameSafe(GetOwner()));
		return false;
	}
	// D-026
	if (!TrialRun || !TrialRun->IsRunActive())
	{
		UE_LOG(LogTemp, Log, TEXT("[PartyInteraction] A client's recruit of %s refused: not in a run"), *OwnerData->Name);
		return false;
	}
	const TSoftClassPtr<ACombatCharacter> PawnClass(GetOwner()->GetClass()->GetPathName());
	const bool bInvited = PartySession->InviteRunMember(PawnClass, OwnerData);
	UE_LOG(LogTemp, Log, TEXT("[PartyInteraction] %s: a client's recruit %s"), *OwnerData->Name, bInvited ? TEXT("accepted") : TEXT("rejected"));
	return bInvited;
}
