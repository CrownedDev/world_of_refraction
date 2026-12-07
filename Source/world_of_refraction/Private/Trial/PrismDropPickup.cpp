
#include "Trial/PrismDropPickup.h"
#include "Player/WoRPlayerState.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Currency/CurrencyTypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerStart.h"
#include "Trial/DefeatRules.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Hub/HubHUDModel.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "PrismDropPickup"

namespace PrismDropPickupConstants
{
	const FVector MESH_SCALE(0.3);
	constexpr double ARRIVAL_GRACE_SECONDS = 1.0;
	// Q-S85: the pile lies where the fight began, inside the winner's trigger; no fight starts this close to it
	constexpr double FIGHT_HOLD_RADIUS = 500.0;
	constexpr float TAKEN_FIGHT_GRACE_SECONDS = 3.0f;
}

APrismDropPickup::APrismDropPickup()
{
	FeatureMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FeatureMesh->SetRelativeScale3D(PrismDropPickupConstants::MESH_SCALE);
	// S-85: the trigger keeps its full reach; the mesh's scale shrank it to the pile's centre
	InteractionTrigger->SetUsingAbsoluteScale(true);
	// TODO: a Prism look (soft mesh / Niagara on a data asset, D-057) once the art exists.
}

void APrismDropPickup::BeginPlay()
{
	Super::BeginPlay();
	PlacedTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	InteractionTrigger->OnComponentBeginOverlap.AddDynamic(this, &APrismDropPickup::OnPickupBeginOverlap);
	InteractionTrigger->OnComponentEndOverlap.AddDynamic(this, &APrismDropPickup::OnPickupEndOverlap);
}

void APrismDropPickup::Interact(APawn *Pawn)
{
	PickUp(Pawn);
}

bool APrismDropPickup::PickUp(APawn *Pawn)
{
	if (!HasAuthority() || IsActorBeingDestroyed() || bTaken)
	{
		return false;
	}
	// D-160
	const int32 Taken = Pawn ? WoRDefeat::PickUpDropFor(GetWorld(), Pawn) : WoRDefeat::PickUpDrop(GetWorld());
	if (Taken <= 0)
	{
		UE_LOG(LogWoR, Verbose, TEXT("[PrismDrop] %s: nothing taken (no drop of this player's, or no wallet)"), *GetName());
		return false;
	}
	const FText Message = FText::Format(LOCTEXT("PickedUp", "You pick up your {0} {1}."), FText::AsNumber(Taken),
										WoRGameNames::GetCurrencyName(ECurrencyType::Gold));
	if (!Pawn || Pawn->IsLocallyControlled())
	{
		ShowMessage(Message);
	}
	else if (AWoRPlayerState *Player = Pawn->GetPlayerState<AWoRPlayerState>())
	{
		Player->Client_ShowFeatureMessage(Message);
		UE_LOG(LogWoR, Log, TEXT("[PrismDrop] %s picked up their %d Prism(s)"), *Pawn->GetName(), Taken);
	}
	if (WoRDefeat::GetPresentDroppedPrisms(GetWorld()) <= 0)
	{
		// Q-S85: gone from view now, kept a moment so the fight hold lasts past the pickup
		bTaken = true;
		SetActorHiddenInGame(true);
		InteractionTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetLifeSpan(PrismDropPickupConstants::TAKEN_FIGHT_GRACE_SECONDS);
	}
	return true;
}

APrismDropPickup *APrismDropPickup::PlaceForRun(UWorld *World, UTrialRunSubsystem &Run)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<APrismDropPickup> It(World); It; ++It)
	{
		It->Destroy();
	}
	if (Run.GetTotalDroppedPrisms() <= 0)
	{
		return nullptr;
	}
	FVector Spot;
	if (!Run.GetDropSpot(Spot))
	{
		TActorIterator<APlayerStart> Start(World);
		Spot = Start ? Start->GetActorLocation() : FVector::ZeroVector;
		UE_LOG(LogWoR, Log, TEXT("[PrismDrop] The fight had no map spot: the drop lies at the trial's start (%s)"),
			   Start ? *Start->GetName() : TEXT("no PlayerStart, the world origin"));
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APrismDropPickup *Pickup = World->SpawnActor<APrismDropPickup>(Spot, FRotator::ZeroRotator, Params);
	UE_LOG(LogWoR, Log, TEXT("[PrismDrop] %d Prism(s) lie at %s"), Run.GetTotalDroppedPrisms(), *Spot.ToCompactString());
	return Pickup;
}

int32 APrismDropPickup::CountIn(const UWorld *World)
{
	int32 Count = 0;
	if (!World)
	{
		return Count;
	}
	for (TActorIterator<APrismDropPickup> It(World); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && !It->bTaken)
		{
			++Count;
		}
	}
	return Count;
}

bool APrismDropPickup::HoldsBackFight(const AActor *Pawn)
{
	UWorld *World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<APrismDropPickup> It(World); It; ++It)
	{
		if (It->IsActorBeingDestroyed())
		{
			continue;
		}
		if (It->bTaken || FVector::DistSquared(It->GetActorLocation(), Pawn->GetActorLocation()) <=
							  FMath::Square(PrismDropPickupConstants::FIGHT_HOLD_RADIUS))
		{
			return true;
		}
	}
	return false;
}

FInteractPrompt APrismDropPickup::GetPrompt() const
{
	return FInteractPrompt(EInteractVerb::PickUp, WoRGameNames::GetCurrencyName(ECurrencyType::Gold));  // D-159
}

FString APrismDropPickup::GetHintText() const
{
	const UTrialRunSubsystem *Run = GetTrialRun();
	const int32 Amount = Run ? Run->GetDroppedPrisms() : 0;
	// D-213
	FInteractPrompt Prompt = GetPrompt();
	if (Amount > 0)
	{
		Prompt.What = FText::Format(LOCTEXT("HintAmount", "{0} {1}"), FText::AsNumber(Amount), Prompt.What);
	}
	return WoRHubHUD::FormatPromptLine(Prompt).ToString();
}

void APrismDropPickup::OnPickupBeginOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
											UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/,
											bool /*bFromSweep*/, const FHitResult & /*SweepResult*/)
{
	APawn *Pawn = Cast<APawn>(OtherActor);
	if (!HasAuthority() || IsActorBeingDestroyed() || bTaken || !Pawn || !Pawn->IsPlayerControlled() || ArrivedInside.Contains(Pawn))
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : PlacedTime;
	if (Now - PlacedTime < PrismDropPickupConstants::ARRIVAL_GRACE_SECONDS)
	{
		ArrivedInside.Add(Pawn);
		return;
	}
	PickUp(Pawn);
}

void APrismDropPickup::OnPickupEndOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
										  UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/)
{
	ArrivedInside.Remove(Cast<APawn>(OtherActor));
}

#undef LOCTEXT_NAMESPACE
