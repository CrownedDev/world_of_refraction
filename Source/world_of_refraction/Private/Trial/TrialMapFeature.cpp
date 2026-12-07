
#include "Trial/TrialMapFeature.h"
#include "Player/RunStateComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Player/WoRPlayerState.h"
#include "Trial/DefeatRules.h"
#include "Player/WoRInteract.h"

#include "Character/CharacterData.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "Combat/Encounter/EFirstStrike.h"
#include "Combat/Encounter/EnemyZone.h"
#include "Combat/Transition/BattleTransitionData.h"
#include "Combat/Transition/BattleTransitionSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Trial/TrialGate.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Trial/TrialLoot.h"
#include "Trial/TrialPoolLook.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Hub/HubHUDModel.h"
#include "UI/Hub/HubHUDWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "TrialMapFeature"

namespace TrialMapFeatureConstants
{
	const FVector DEFAULT_INTERACTION_EXTENT(150.0f, 150.0f, 100.0f);
	constexpr float MESSAGE_SECONDS = 6.0f;
	constexpr int32 MESSAGE_KEY = -1;
}

void ATrialMapFeature::ShowMessage(const FText &Message)
{
	// S-61: player text goes on the field HUD's toast; the debug line is only for a level with no field HUD
	if (UHubHUDWidget::ShowToast(Message))
	{
		return;
	}
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(TrialMapFeatureConstants::MESSAGE_KEY, TrialMapFeatureConstants::MESSAGE_SECONDS,
										 FColor::Yellow, Message.ToString());
	}
}

ATrialMapFeature::ATrialMapFeature()
{
	PrimaryActorTick.bCanEverTick = false;

	FeatureMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FeatureMesh"));
	RootComponent = FeatureMesh;
	// S-82: a prop beside the player (a rest spot) no longer pulls the follow camera in through the character
	FeatureMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		FeatureMesh->SetStaticMesh(CubeFinder.Object);
	}

	InteractionTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionTrigger"));
	InteractionTrigger->SetupAttachment(RootComponent);
	InteractionTrigger->SetBoxExtent(TrialMapFeatureConstants::DEFAULT_INTERACTION_EXTENT);
	InteractionTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionTrigger->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
}

void ATrialMapFeature::BeginPlay()
{
	Super::BeginPlay();
	InteractionTrigger->OnComponentBeginOverlap.AddDynamic(this, &ATrialMapFeature::OnTriggerBeginOverlap);
	InteractionTrigger->OnComponentEndOverlap.AddDynamic(this, &ATrialMapFeature::OnTriggerEndOverlap);
}

void ATrialMapFeature::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	WoRInteract::HideHint(*this);
	PawnInRange.Reset();
	Super::EndPlay(EndPlayReason);
}

ATrialMapFeature *ATrialMapFeature::FindNearestInRange(APawn *Pawn)
{
	return WoRInteract::FindNearestOverlapping<ATrialMapFeature>(Pawn);
}

FName ATrialMapFeature::GetFeatureId() const
{
	return FName(*UWorld::RemovePIEPrefix(GetPathName()));
}

bool ATrialMapFeature::IsWithinReach(const APawn *Pawn) const
{
	return Pawn && InteractionTrigger && InteractionTrigger->IsOverlappingActor(Pawn);
}

namespace
{
	// Q-187d
	bool IsOpenedByAnyone(const UTrialRunSubsystem &TrialRun, FName FeatureId)
	{
		const FString FriendPrefix = FeatureId.ToString() + TEXT("@");
		for (const TPair<FName, FText> &Found : TrialRun.GetFoundFeatures())
		{
			if (Found.Key == FeatureId || Found.Key.ToString().StartsWith(FriendPrefix))
			{
				return true;
			}
		}
		return false;
	}
}

FName ATrialMapFeature::GetFeatureIdFor(const APawn *Pawn) const
{
	const APlayerState *Player = Pawn ? Pawn->GetPlayerState() : nullptr;
	const APlayerController *PC = Player ? Cast<APlayerController>(Player->GetOwner()) : nullptr;
	if (!Player || (PC && PC->IsLocalController()))
	{
		return GetFeatureId();
	}
	return FName(*FString::Printf(TEXT("%s@%s"), *GetFeatureId().ToString(), *WoRDefeat::PlayerDropKey(Player)));
}

void ATrialMapFeature::ShowMessageTo(const APawn *Pawn, const FText &Message)
{
	const APlayerController *PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Pawn || (PC && PC->IsLocalController()))
	{
		ShowMessage(Message);
		return;
	}
	if (AWoRPlayerState *Player = Pawn->GetPlayerState<AWoRPlayerState>())
	{
		Player->Client_ShowFeatureMessage(Message);
	}
}

UTrialRunSubsystem *ATrialMapFeature::GetTrialRun() const
{
	const UGameInstance *GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UTrialRunSubsystem>() : nullptr;
}

void ATrialMapFeature::RefreshHint()
{
	WoRInteract::ShowHint(*this, FColor::Cyan, PawnInRange.IsValid() ? GetHintText() : FString());
}

void ATrialMapFeature::OnTriggerBeginOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
											 UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/,
											 bool /*bFromSweep*/, const FHitResult & /*SweepResult*/)
{
	APawn *Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}
	PawnInRange = Pawn;
	RefreshHint();
}

void ATrialMapFeature::OnTriggerEndOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
										   UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/)
{
	if (OtherActor != PawnInRange.Get())
	{
		return;
	}
	PawnInRange.Reset();
	RefreshHint();
}

FGameplayTag ATrialChest::GetLootPool() const
{
	return LootPool.IsValid() ? LootPool : AEnemyZone::FindZoneAt(GetWorld(), GetActorLocation()).LootPool;
}

void ATrialChest::Interact(APawn *Pawn)
{
	UTrialRunSubsystem *TrialRun = GetTrialRun();
	// D-103
	const FName PlayerFeatureId = GetFeatureIdFor(Pawn);
	if (!TrialRun || TrialRun->HasFound(PlayerFeatureId))
	{
		return;
	}
	const FGameplayTag Pool = GetLootPool();
	const int32 Seed = static_cast<int32>(
		HashCombine(GetTypeHash(TrialRun->GetRunSeed()), FCrc::StrCrc32(*PlayerFeatureId.ToString())));
	UObject *Item = TrialLoot::PickFromPool(TrialLoot::GatherPool(Pool), Pool, Seed);
	if (!Item)
	{
		UE_LOG(LogWoR, Warning, TEXT("[TrialChest] %s - loot pool '%s' has no items; opened empty"), *GetName(),
			   *Pool.ToString());
		TrialRun->RecordFound(PlayerFeatureId, LOCTEXT("ChestEmpty", "The chest is empty."));
		ShowMessageTo(Pawn, LOCTEXT("ChestEmptyMessage", "The chest is empty."));
		RefreshHint();
		return;
	}
	if (!TrialLoot::GrantTo(Pawn, Item))
	{
		UE_LOG(LogWoR, Warning, TEXT("[TrialChest] %s - could not give %s to %s"), *GetName(), *Item->GetName(),
			   Pawn ? *Pawn->GetName() : TEXT("<none>"));
		ShowMessageTo(Pawn, LOCTEXT("ChestNoRoom", "No room for what is in the chest."));
		return;
	}
	const FText ItemName = TrialLoot::GetItemName(Item);
	// Q-187d
	if (!IsOpenedByAnyone(*TrialRun, GetFeatureId()))
	{
		TrialRun->RecordChestReward();  // D-094
	}
	const FText FoundLine = FText::Format(LOCTEXT("ChestFound", "Found {0}."), ItemName);
	TrialRun->RecordItemFound(FoundLine);  // S-102: listed on the return box too
	TrialRun->RecordFound(PlayerFeatureId, FoundLine);
	ShowMessageTo(Pawn, Cast<USkillDataBase>(Item)
							? FText::Format(LOCTEXT("ChestFoundSkillMessage", "Found {0}. {1}"), ItemName, WoRTrialPoolLook::GetSlotToKeepNote())
							: FText::Format(LOCTEXT("ChestFoundMessage", "Found {0}."), ItemName));
	RefreshHint();
}

bool ATrialChest::IsOpenedForLocalPlayer() const
{
	FName OwnKey = GetFeatureId();
	const APlayerController *LocalPC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (GetNetMode() == NM_Client && LocalPC && LocalPC->PlayerState)
	{
		OwnKey = FName(*FString::Printf(TEXT("%s@%s"), *GetFeatureId().ToString(), *WoRDefeat::PlayerDropKey(LocalPC->PlayerState)));
	}
	return URunStateComponent::HasFoundFeature(this, OwnKey);
}

FString ATrialChest::GetHintText() const
{
	// D-213
	// shortcut: this on-screen hint shows the keyboard key only (it has no widget to ask about the device); the floating prompt (B-443) shows the pad's, and replaces it.
	return (IsOpenedForLocalPlayer() ? LOCTEXT("ChestOpenedHint", "Opened chest") : WoRHubHUD::FormatPromptLine(GetPrompt())).ToString();
}

FInteractPrompt ATrialChest::GetPrompt() const
{
	return IsOpenedForLocalPlayer() ? FInteractPrompt() : FInteractPrompt(EInteractVerb::Open, LOCTEXT("ChestPromptName", "Chest"));
}

ATrialLoreObject::ATrialLoreObject()
{
	Title = LOCTEXT("LoreDefaultTitle", "Weathered inscription");
	Body = LOCTEXT("LoreDefaultBody", "The words are worn away. (Placeholder lore.)");
}

void ATrialLoreObject::Interact(APawn * /*Pawn*/)
{
	ShowMessage(FText::Format(LOCTEXT("LoreMessage", "{0}: {1}"), Title, Body));
	const UGameInstance *GameInstance = GetGameInstance();
	if (UMemoryJournalSubsystem *Journal = GameInstance ? GameInstance->GetSubsystem<UMemoryJournalSubsystem>() : nullptr)
	{
		Journal->RecordLore(GetFeatureId(), Title, Body, Kind);
	}
	UTrialRunSubsystem *TrialRun = GetTrialRun();
	if (TrialRun && !TrialRun->HasFound(GetFeatureId()))
	{
		TrialRun->RecordFound(GetFeatureId(), FText::Format(LOCTEXT("LoreFound", "Lore: {0}"), Title));
		RefreshHint();
	}
}

FString ATrialLoreObject::GetHintText() const
{
	return WoRHubHUD::FormatPromptLine(GetPrompt()).ToString();
}

FInteractPrompt ATrialLoreObject::GetPrompt() const
{
	return FInteractPrompt(EInteractVerb::Read, Title);
}

UCharacterData *ABossArenaTrigger::GetBoss() const
{
	const UTrialRunSubsystem *TrialRun = GetTrialRun();
	const FTrialVariation *Variation = TrialRun ? TrialRun->GetChosenVariation() : nullptr;
	return Variation && Variation->Boss ? Variation->Boss.Get() : FallbackBoss.Get();
}

TArray<UCharacterData *> ABossArenaTrigger::GetLivingParty() const
{
	const UGameInstance *GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *PartySession = GameInstance ? GameInstance->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	const UParty *LocalParty = PartySession ? PartySession->GetLocalParty() : nullptr;
	return LocalParty ? LocalParty->GetLivingMemberCharacterData() : TArray<UCharacterData *>();
}

void ABossArenaTrigger::Interact(APawn * /*Pawn*/)
{
	UTrialRunSubsystem *TrialRun = GetTrialRun();
	UCharacterData *Boss = GetBoss();
	const TArray<UCharacterData *> BattleParty = GetLivingParty();
	if (!TrialRun || TrialRun->IsEncounterBeaten(GetFeatureId()) || GetWorldTimerManager().IsTimerActive(ChallengeTimer))
	{
		return;
	}
	if (!Boss || BattleParty.Num() == 0 || !TrialRun->GetActiveTrial())
	{
		UE_LOG(LogWoR, Warning, TEXT("[BossArena] %s - not starting: %s"), *GetName(),
			   !Boss				 ? TEXT("no boss (no variation boss and no FallbackBoss)")
			   : BattleParty.Num() == 0 ? TEXT("no living party")
										: TEXT("no active trial (enter through the trial door)"));
		ShowMessage(LOCTEXT("ArenaFightNotStarted", "The fight can't start."));
		return;
	}

	UE_LOG(LogWoR, Log, TEXT("[BossArena] %s - challenging %s (%d in the party)"), *GetName(), *Boss->Name,
		   BattleParty.Num());
	const UBattleTransitionData &Look = UBattleTransitionData::Get();
	WoRInteract::HideHint(*this);  // S-14: not drawn over the shatter
	if (UBattleTransitionSubsystem *Transition = UBattleTransitionSubsystem::Get(this))
	{
		Transition->Play(GetActorLocation());
	}
	GetWorldTimerManager().SetTimer(ChallengeTimer, this, &ABossArenaTrigger::ChallengeBoss, Look.CrackSeconds + Look.BreakSeconds, false);
}

void ABossArenaTrigger::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorldTimerManager().IsTimerActive(ChallengeTimer))
	{
		GetWorldTimerManager().ClearTimer(ChallengeTimer);
		if (UBattleTransitionSubsystem *Transition = UBattleTransitionSubsystem::Get(this))
		{
			Transition->Release();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ABossArenaTrigger::ChallengeBoss()
{
	UTrialRunSubsystem *TrialRun = GetTrialRun();
	UCharacterData *Boss = GetBoss();
	const TArray<UCharacterData *> BattleParty = GetLivingParty();
	if (!TrialRun || TrialRun->IsEncounterBeaten(GetFeatureId()) || !Boss || BattleParty.Num() == 0 || !TrialRun->GetActiveTrial())
	{
		UE_LOG(LogWoR, Warning, TEXT("[BossArena] %s - the run or party changed during the transition; not starting"), *GetName());
		if (UBattleTransitionSubsystem *Transition = UBattleTransitionSubsystem::Get(this))
		{
			Transition->Release();
		}
		RefreshHint();
		return;
	}
	TrialRun->SetPendingEncounterSources({GetFeatureId()});
	TrialRun->SetPendingEnemyRanks({});
	TrialRun->SetPendingFirstStrike(EFirstStrike::None);
	TrialRun->SetPendingZone(AEnemyZone::FindZoneAt(GetWorld(), GetActorLocation()));
	const EAIDifficulty BossAI = TrialGate::ResolveEncounterAIDifficulty(TrialRun->GetTrialDifficulty(), bOverrideAIDifficulty, Difficulty);
	// S-108b: say where the boss's AI tier comes from (an instance override on this arena is level data, not the Gate)
	UE_LOG(LogWoR, Log, TEXT("[BossArena] %s: boss AI %s (%s)"), *GetName(), *UEnum::GetValueAsString(BossAI),
		   bOverrideAIDifficulty ? TEXT("this arena's own override, bOverrideAIDifficulty") : TEXT("the trial difficulty"));
	TrialRun->EnterEncounter(TrialRun->GetActiveTrial(), BattleParty, {Boss}, BossAI, EEncounterRank::Boss);
	if (!TrialRun->HasPendingEncounter())
	{
		TrialRun->SetPendingEncounterSources({});
		TrialRun->SetPendingZone(FEncounterZoneInfo());
		if (UBattleTransitionSubsystem *Transition = UBattleTransitionSubsystem::Get(this))
		{
			Transition->Release();
		}
		RefreshHint();
		ShowMessage(LOCTEXT("ArenaFightNotStarted", "The fight can't start."));
	}
}

FString ABossArenaTrigger::GetHintText() const
{
	const UTrialRunSubsystem *TrialRun = GetTrialRun();
	if (TrialRun && TrialRun->IsEncounterBeaten(GetFeatureId()))
	{
		// D-187
		const UCharacterData *Beaten = GetBoss();
		return Beaten ? FText::Format(LOCTEXT("ArenaBeatenHint", "{0} is beaten"), FText::FromString(Beaten->Name)).ToString()
					  : LOCTEXT("ArenaBeatenNoName", "Beaten").ToString();
	}
	const UCharacterData *Boss = GetBoss();
	return Boss ? WoRHubHUD::FormatPromptLine(GetPrompt()).ToString() : LOCTEXT("ArenaEmptyHint", "No one is waiting here").ToString();
}

FInteractPrompt ABossArenaTrigger::GetPrompt() const
{
	const UTrialRunSubsystem *TrialRun = GetTrialRun();
	const bool bBeaten = TrialRun && TrialRun->IsEncounterBeaten(GetFeatureId());
	// D-187
	const UCharacterData *Boss = GetBoss();
	return bBeaten || !Boss ? FInteractPrompt() : FInteractPrompt(EInteractVerb::Challenge, FText::FromString(Boss->Name));
}

#undef LOCTEXT_NAMESPACE
