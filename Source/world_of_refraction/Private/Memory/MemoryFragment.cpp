
#include "Memory/MemoryFragment.h"

#include "Player/RunStateComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Memory/MemoryConditions.h"
#include "Memory/MemoryData.h"
#include "Memory/MemoryUnlock.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Hub/HubHUDModel.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "MemoryFragment"

namespace MemoryFragmentConstants
{
	const FVector FRAGMENT_SCALE(0.3f);
}

AMemoryFragment::AMemoryFragment()
{
	FeatureMesh->SetRelativeScale3D(MemoryFragmentConstants::FRAGMENT_SCALE);
	// S-86: the trigger keeps its full reach; the mesh's scale shrank it to the fragment's centre (as the Prism pile, S-85)
	InteractionTrigger->SetUsingAbsoluteScale(true);
}

void AMemoryFragment::BeginPlay()
{
	Super::BeginPlay();
	if (IsTaken())
	{
		RemoveFromMap();
	}
}

bool AMemoryFragment::IsTaken() const
{
	return URunStateComponent::HasFoundFeature(this, GetFeatureId()) || MemoryUnlock::IsCollected(GetGameInstance(), Memory);
}

void AMemoryFragment::Interact(APawn * /*Pawn*/)
{
	UTrialRunSubsystem *TrialRun = GetTrialRun();
	UGameInstance *GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (!TrialRun || !GameInstance || IsTaken())
	{
		return;
	}
	if (!Memory)
	{
		UE_LOG(LogWoR, Warning, TEXT("[MemoryFragment] %s has no Memory set - nothing to pick up"), *GetName());
		return;
	}
	// D-100
	FMemoryEvent Event = MemoryConditions::MakeEvent(GameInstance, EMemorySource::Fragment);
	Event.Locations.Add(GetFeatureId());
	Event.Named.Add(Memory);
	MemoryConditions::CheckEvent(GameInstance, Event);
	if (!MemoryUnlock::IsCollected(GameInstance, Memory))
	{
		ShowMessage(LOCTEXT("FragmentUnmoved", "Nothing happens."));
		return;
	}
	TrialRun->RecordFound(GetFeatureId(), LOCTEXT("FragmentFound", "A memory fragment"));
	ShowMessage(LOCTEXT("FragmentMessage", "You found a memory fragment."));
	RemoveFromMap();
}

FInteractPrompt AMemoryFragment::GetPrompt() const
{
	return IsTaken() ? FInteractPrompt() : FInteractPrompt(EInteractVerb::PickUp, LOCTEXT("FragmentPromptName", "Memory fragment"));
}

FString AMemoryFragment::GetHintText() const
{
	return WoRHubHUD::FormatPromptLine(GetPrompt()).ToString();  // D-213
}

void AMemoryFragment::RefreshFromRun()
{
	if (IsTaken())
	{
		RemoveFromMap();
	}
}

void AMemoryFragment::RemoveFromMap()
{
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	RefreshHint();
}

#undef LOCTEXT_NAMESPACE
