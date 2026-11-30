// WoRPlayerState.cpp

#include "Player/WoRPlayerState.h"

#include "Character/Forms/CharacterFormSubsystem.h"
#include "Character/Forms/SpiritLook.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Character/Outfit/OutfitComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Currency/CurrencyComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Party/PartyInteractionComponent.h"
#include "Player/RunStateComponent.h"
#include "Player/WoRGameState.h"
#include "Online/HostSuccession.h"
#include "Save/SaveSubsystem.h"
#include "Save/CoopCheckpoint.h"
#include "Save/GuestKeepSubsystem.h"
#include "Save/WoRSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Loadout/LoadoutComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetDriver.h"
#include "Memory/MemoryData.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "Memory/MemoryUnlock.h"
#include "Memory/HiddenCounterSubsystem.h"
#include "Memory/HiddenQuestSubsystem.h"
#include "Trial/TrialMapFeature.h"
#include "Memory/MemorySpot.h"
#include "Memory/MemoryFragment.h"
#include "EngineUtils.h"
#include "UI/Hub/RestSpotWidget.h"
#include "Trial/TrialRestSpot.h"
#include "Trial/TrialRunSubsystem.h"
#include "Combat/TurnManager.h"
#include "Combat/WoRFightSubsystem.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "WoRLog.h"

namespace
{
	// D-150
	FAutoConsoleCommandWithWorldAndArgs GRequestJoinCmd(
		TEXT("wor.Party.RequestJoin"),
		TEXT("D-150: wor.Party.RequestJoin <CharacterData asset path> - ask the host for a seat in its run with that character (your own)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString> &Args, UWorld *World)
			{
				APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
				AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
				if (!Player || Args.Num() < 1)
				{
					UE_LOG(LogWoR, Display, TEXT("[PlayerState] usage: wor.Party.RequestJoin <CharacterData asset path>"));
					return;
				}
				UCharacterData *Character = LoadObject<UCharacterData>(nullptr, *Args[0]);
				if (!Character)
				{
					UE_LOG(LogWoR, Display, TEXT("[PlayerState] no CharacterData at '%s'"), *Args[0]);
					return;
				}
				Player->RequestJoin(Character);
			}));

	FAutoConsoleCommandWithWorld GMemorySentCmd(
		TEXT("wor.Memory.Sent"),
		TEXT("B-235d (host): each player's own characters and the memories they have (reported, found or sent; B-235e)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				const AGameStateBase *GameState = World ? World->GetGameState() : nullptr;
				if (!GameState)
				{
					UE_LOG(LogWoR, Display, TEXT("[PlayerState] wor.Memory.Sent: no game state"));
					return;
				}
				for (const APlayerState *Player : GameState->PlayerArray)
				{
					if (const AWoRPlayerState *WoRPlayer = Cast<AWoRPlayerState>(Player))
					{
						UE_LOG(LogWoR, Display, TEXT("[PlayerState] %s"), *WoRPlayer->GetSharedMemoriesString());
					}
				}
			}));
}

// OBSOLETE (B-558): the body paths moved to WoRSpiritLook::GetBodyMeshPath; delete in stage 6.
namespace PlayerFormLook
{
    // TODO: V's lighter void material once B-143 lands.
    const TCHAR *const MANNY_MESH = TEXT("/Game/Data/Characters/Models/CharacterBase/SKM_Manny_Base.SKM_Manny_Base");
    const TCHAR *const QUINN_MESH = TEXT("/Game/Data/Characters/Models/CharacterBase/SKM_Quinn.SKM_Quinn");
}

AWoRPlayerState::AWoRPlayerState()
{
	Wallet = CreateDefaultSubobject<UCurrencyComponent>(TEXT("Wallet"));
}

void AWoRPlayerState::BeginPlay()
{
	Super::BeginPlay();
	const UGameInstance *GI = GetGameInstance();
	if (const USaveSubsystem *Save = GI && HasAuthority() && IsLocalPlayerWallet() ? GI->GetSubsystem<USaveSubsystem>() : nullptr)
	{
		Save->ApplyWalletTo(Wallet);
	}
	OnPawnSet.AddUniqueDynamic(this, &AWoRPlayerState::HandlePawnSet);
	HandlePawnSet(this, GetPawn(), nullptr);
	FollowLocalForm();
}

void AWoRPlayerState::ClientInitialize(AController *Controller)
{
	Super::ClientInitialize(Controller);
	FollowLocalForm();
	const UWorld *World = GetWorld();
	const UGameInstance *GI = GetGameInstance();
	const UMemoryJournalSubsystem *Journal = GI ? GI->GetSubsystem<UMemoryJournalSubsystem>() : nullptr;
	if (Journal && World && World->GetNetMode() == NM_Client)
	{
		TArray<FName> MemoryIds;
		for (const UMemoryData *Memory : Journal->GetMemories())
		{
			if (Memory)
			{
				MemoryIds.Add(Memory->GetMemoryId());
			}
		}
		ServerReportJournal(MemoryIds);
		if (const USaveSubsystem *Save = GI->GetSubsystem<USaveSubsystem>())
		{
			ServerReportWallet(Save->GetData().Wallet, Save->GetCarriedGold());
			if (UGuestKeepSubsystem *Keep = GI->GetSubsystem<UGuestKeepSubsystem>())
			{
				const UNetDriver *Driver = World ? World->GetNetDriver() : nullptr;
				Keep->NoteReportedWallet(Save->GetData().Wallet, Driver ? Driver->ServerConnection : nullptr);
			}
		}
		if (const UHiddenQuestSubsystem *Quests = GI->GetSubsystem<UHiddenQuestSubsystem>())
		{
			ServerReportQuests(Quests->Capture().Quests);
		}
	}
}

void AWoRPlayerState::FollowLocalForm()
{
	const UGameInstance *GI = GetGameInstance();
	if (UCharacterFormSubsystem *Forms = GI && IsLocalPlayerWallet() ? GI->GetSubsystem<UCharacterFormSubsystem>() : nullptr)
	{
		Forms->OnWornFormChanged.AddUniqueDynamic(this, &AWoRPlayerState::HandleLocalFormChanged);
		// TODO: co-op replicates it (B-228+).
		Forms->OnOutfitChanged.RemoveAll(this);
		Forms->OnOutfitChanged.AddUObject(this, &AWoRPlayerState::ApplyFormLook);
		HandleLocalFormChanged(Forms->GetWornForm());
	}
}

void AWoRPlayerState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const UGameInstance *GI = GetGameInstance();
	if (USaveSubsystem *Save = GI && HasAuthority() && IsLocalPlayerWallet() ? GI->GetSubsystem<USaveSubsystem>() : nullptr)
	{
		Save->BankWallet(Wallet);
	}
	// Q-561
	UGuestKeepSubsystem *Keep = GI && !HasAuthority() && IsLocalPlayerWallet() ? GI->GetSubsystem<UGuestKeepSubsystem>() : nullptr;
	if (Keep)
	{
		Keep->FoldWallet(Wallet, EndPlayReason != EEndPlayReason::LevelTransition);
	}
	if (UCharacterFormSubsystem *Forms = GI ? GI->GetSubsystem<UCharacterFormSubsystem>() : nullptr)
	{
		Forms->OnWornFormChanged.RemoveDynamic(this, &AWoRPlayerState::HandleLocalFormChanged);
		Forms->OnOutfitChanged.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AWoRPlayerState::CopyProperties(APlayerState *PlayerState)
{
	if (AWoRPlayerState *NextPlace = Cast<AWoRPlayerState>(PlayerState))
	{
		NextPlace->SetJoinSequence(JoinSequence);
		NextPlace->bReportedWalletApplied = bReportedWalletApplied;
	}
	Super::CopyProperties(PlayerState);
	AWoRPlayerState *Next = Cast<AWoRPlayerState>(PlayerState);
	if (Next && Next->Wallet && Wallet)
	{
		Next->Wallet->CopyBalancesFrom(*Wallet);
	}
	if (Next)
	{
		Next->SetForm(WornForm, BaseForm);
		Next->KnownMemoryIds = KnownMemoryIds;
		Next->ReportedQuests = ReportedQuests;
		Next->OfferedQuests = OfferedQuests;
		for (UCharacterData *Character : ClaimedCharacters)
		{
			Next->ClaimCharacter(Character);
		}
		for (const FGuid &MemberId : ClaimedMembers)
		{
			Next->ClaimMember(MemberId);
		}
	}
}

void AWoRPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWoRPlayerState, WornForm);
	DOREPLIFETIME(AWoRPlayerState, BaseForm);
	DOREPLIFETIME(AWoRPlayerState, ClaimedCharacters);
	DOREPLIFETIME(AWoRPlayerState, ClaimedMembers);
}

bool AWoRPlayerState::ClaimsMember(const FGuid &MemberId) const
{
	return MemberId.IsValid() && ClaimedMembers.Contains(MemberId);
}

void AWoRPlayerState::ClaimMember(const FGuid &MemberId)
{
	if (!HasAuthority() || !MemberId.IsValid() || ClaimedMembers.Contains(MemberId))
	{
		return;
	}
	const UWorld *World = GetWorld();
	if (const AGameStateBase *GameState = World ? World->GetGameState() : nullptr)
	{
		for (const APlayerState *Other : GameState->PlayerArray)
		{
			const AWoRPlayerState *OtherPlayer = Cast<AWoRPlayerState>(Other);
			if (OtherPlayer && OtherPlayer != this && OtherPlayer->ClaimsMember(MemberId))
			{
				UE_LOG(LogWoR, Warning, TEXT("[PlayerState] %s cannot claim member %s: %s already commands it (B-360b)"), *GetPlayerName(),
					   *MemberId.ToString(EGuidFormats::Short), *OtherPlayer->GetPlayerName());
				return;
			}
		}
	}
	ClaimedMembers.Add(MemberId);
	UE_LOG(LogWoR, Log, TEXT("[PlayerState] %s claims member %s (B-360b)"), *GetPlayerName(), *MemberId.ToString(EGuidFormats::Short));
}

TArray<UCharacterData *> AWoRPlayerState::GetOwnCharacters() const
{
	TArray<UCharacterData *> Own(ClaimedCharacters);
	const UGameInstance *GI = GetGameInstance();
	const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	if (const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr)
	{
		for (const FPartyMember &Member : Party->Members)
		{
			if (Member.CharacterData && ClaimedMembers.Contains(Member.MemberId))
			{
				Own.AddUnique(Member.CharacterData);
			}
		}
	}
	Own.Remove(nullptr);
	return Own;
}

FString AWoRPlayerState::GetSharedMemoriesString() const
{
	TArray<FString> Characters;
	for (const UCharacterData *Character : GetOwnCharacters())
	{
		Characters.Add(GetNameSafe(Character));
	}
	TArray<FString> Sent;
	for (const FName &MemoryId : KnownMemoryIds)
	{
		Sent.Add(MemoryId.ToString());
	}
	Sent.Sort();
	return FString::Printf(TEXT("%s: characters [%s], memories known [%s]"), *GetPlayerName(), *FString::Join(Characters, TEXT(", ")),
						   *FString::Join(Sent, TEXT(", ")));
}

void AWoRPlayerState::ReleaseMember(const FGuid &MemberId)
{
	if (!HasAuthority() || ClaimedMembers.Remove(MemberId) == 0)
	{
		return;
	}
	UE_LOG(LogWoR, Log, TEXT("[PlayerState] %s releases member %s (B-360b)"), *GetPlayerName(), *MemberId.ToString(EGuidFormats::Short));
}

bool AWoRPlayerState::ClaimsCharacter(const UCharacterData *Character) const
{
	return Character && ClaimedCharacters.Contains(Character);
}

void AWoRPlayerState::ClaimCharacter(UCharacterData *Character)
{
	if (!HasAuthority() || !Character || ClaimedCharacters.Contains(Character))
	{
		return;
	}
	const UWorld *World = GetWorld();
	if (const AGameStateBase *GameState = World ? World->GetGameState() : nullptr)
	{
		for (const APlayerState *Other : GameState->PlayerArray)
		{
			const AWoRPlayerState *OtherPlayer = Cast<AWoRPlayerState>(Other);
			if (OtherPlayer && OtherPlayer != this && OtherPlayer->ClaimsCharacter(Character))
			{
				UE_LOG(LogWoR, Warning, TEXT("[PlayerState] %s cannot claim %s: %s already commands it (B-232)"), *GetPlayerName(),
					   *GetNameSafe(Character), *OtherPlayer->GetPlayerName());
				return;
			}
		}
	}
	ClaimedCharacters.Add(Character);
	UE_LOG(LogWoR, Log, TEXT("[PlayerState] %s claims %s (B-232)"), *GetPlayerName(), *GetNameSafe(Character));
}

void AWoRPlayerState::ReleaseCharacter(UCharacterData *Character)
{
	if (!HasAuthority() || !Character || ClaimedCharacters.Remove(Character) == 0)
	{
		return;
	}
	UE_LOG(LogWoR, Log, TEXT("[PlayerState] %s releases %s (B-232)"), *GetPlayerName(), *GetNameSafe(Character));
}

void AWoRPlayerState::RequestJoin(UCharacterData *Character)
{
	if (!Character)
	{
		UE_LOG(LogWoR, Warning, TEXT("[PlayerState] RequestJoin with no character (D-150: pick your own character first)"));
		return;
	}
	if (HasAuthority())
	{
		ServerRequestJoin_Implementation(Character);
	}
	else
	{
		ServerRequestJoin(Character);
	}
}

void AWoRPlayerState::ServerRequestJoin_Implementation(UCharacterData *Character)
{
	if (URunStateComponent *Run = URunStateComponent::Find(this))
	{
		Run->RequestJoin(this, Character, TSoftClassPtr<ACombatCharacter>());
	}
	else
	{
		UE_LOG(LogWoR, Warning, TEXT("[PlayerState] %s asked to join but there is no run state here"), *GetPlayerName());
	}
}

void AWoRPlayerState::RequestJoinWithPicks(const FPlayerPicks &Picks)
{
	if (HasAuthority())
	{
		ServerRequestJoinWithPicks_Implementation(Picks);
	}
	else
	{
		ServerRequestJoinWithPicks(Picks);
	}
}

void AWoRPlayerState::ServerRequestJoinWithPicks_Implementation(const FPlayerPicks &Picks)
{
	// TODO: co-op trust (B-233+): the picks are the guest's word; the host builds from its own class table only.
	URunStateComponent *Run = URunStateComponent::Find(this);
	UE_CLOG(!Run, LogWoR, Warning, TEXT("[PlayerState] %s asked to join but there is no run state here"), *GetPlayerName());
	if (Run)
	{
		Run->RequestJoinWithPicks(this, Picks);
	}
}

void AWoRPlayerState::SetForm(UCharacterFormData *InWornForm, EPlayerBaseForm InBaseForm)
{
	if (!HasAuthority() || (WornForm == InWornForm && BaseForm == InBaseForm))
	{
		return;
	}
	WornForm = InWornForm;
	BaseForm = InBaseForm;
	OnRep_Form();
}

void AWoRPlayerState::ServerSetForm_Implementation(UCharacterFormData *InWornForm, EPlayerBaseForm InBaseForm)
{
	// TODO: co-op trust: the client's own save says the form is unlocked; the host doesn't re-check (B-233+).
	SetForm(InWornForm, InBaseForm);
}

void AWoRPlayerState::HandleLocalFormChanged(UCharacterFormData *Form)
{
	const UGameInstance *GI = GetGameInstance();
	const UCharacterFormSubsystem *Forms = GI ? GI->GetSubsystem<UCharacterFormSubsystem>() : nullptr;
	const EPlayerBaseForm Base = Forms ? Forms->GetBaseForm() : BaseForm;
	if (HasAuthority())
	{
		SetForm(Form, Base);
	}
	else
	{
		ServerSetForm(Form, Base);
	}
}

void AWoRPlayerState::HandlePawnSet(APlayerState *Player, APawn *NewPawn, APawn *OldPawn)
{
	ApplyFormLook();
	// Q-21
	const UCharacterDataComponent *NewComp = NewPawn ? NewPawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	const UCharacterDataComponent *OldComp = OldPawn ? OldPawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	const UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
	auto MemberOf = [&](const UCharacterDataComponent *Comp)
	{
		const int32 Slot = Party ? PartySession->GetMemberSlotOf(Comp) : INDEX_NONE;
		return Party && Party->Members.IsValidIndex(Slot) ? Party->Members[Slot].MemberId : FGuid();
	};
	const FGuid NewMember = MemberOf(NewComp);
	const FGuid OldMember = MemberOf(OldComp);
	UCharacterData *NewData = NewComp ? NewComp->CharacterData : nullptr;
	UCharacterData *OldData = OldComp ? OldComp->CharacterData : nullptr;
	if (OldMember.IsValid() && OldMember != NewMember)
	{
		ReleaseMember(OldMember);
	}
	else if (!OldMember.IsValid() && OldData && OldData != NewData)
	{
		ReleaseCharacter(OldData);
	}
	if (NewMember.IsValid() && (NewComp->PartyMemberId.IsValid() || !HasAnyClaim()))
	{
		ClaimMember(NewMember);
	}
	else if (!NewMember.IsValid() && NewData)
	{
		ClaimCharacter(NewData);
	}
}

void AWoRPlayerState::OnRep_Form()
{
	ApplyFormLook();
}

void AWoRPlayerState::ApplyFormLook()
{
	const ACharacter *Character = Cast<ACharacter>(GetPawn());
	USkeletalMeshComponent *Mesh = Character ? Character->GetMesh() : nullptr;
	const UGameInstance *OutfitGI = GetGameInstance();
	const bool bLocalLook = IsLocalPlayerWallet() || (Character && Character->IsLocallyControlled());
	const UCharacterFormSubsystem *LocalForms = OutfitGI && bLocalLook ? OutfitGI->GetSubsystem<UCharacterFormSubsystem>() : nullptr;
	UCharacterFormData *Form = LocalForms ? LocalForms->GetWornForm() : WornForm.Get();
	const EPlayerBaseForm Base = LocalForms ? LocalForms->GetBaseForm() : BaseForm;
	// TODO: co-op (D-103): a remote player's outfit isn't known here, so its pawn is stripped; replicate the set.
	const bool bWearsOutfit = LocalForms && !LocalForms->GetCurrentOutfit().IsEmpty();
	if (UOutfitComponent *Worn = Mesh && !bWearsOutfit && Character ? Character->FindComponentByClass<UOutfitComponent>() : nullptr)
	{
		Worn->ApplyOutfit(FOutfitSet(), Mesh);
	}
	// D-234
	if (!Mesh)
	{
		return;
	}
	// D-238
	const UCharacterDataComponent *CharacterComponent = Character->FindComponentByClass<UCharacterDataComponent>();
	const FLinearColor Colour = WoRSpiritLook::GetBodyColour(CharacterComponent ? CharacterComponent->CharacterData : nullptr);
	const bool bAlreadyDressed = DressedPawn.Get() == Character && DressedForm.Get() == Form && DressedBase == Base &&
								 DressedColour == Colour &&
								 DressedMesh.Get() == Mesh->GetSkeletalMeshAsset();
	if (!bAlreadyDressed)
	{
		if (!WoRSpiritLook::Dress(*Mesh, Form, Base, &Colour))
		{
			UE_LOG(LogWoR, Warning, TEXT("[CharacterForms] %s has no mesh to wear"), Form ? *Form->GetName() : *UEnum::GetValueAsString(Base));
			return;
		}
		DressedPawn = Character;
		DressedForm = Form;
		DressedBase = Base;
		DressedColour = Colour;
		DressedMesh = Mesh->GetSkeletalMeshAsset();
		UE_LOG(LogWoR, Log, TEXT("[CharacterForms] %s dressed as %s"), *GetNameSafe(Character), *GetNameSafe(Mesh->GetSkeletalMeshAsset()));
	}
	// TODO: co-op guests read it replicated.
	if (bWearsOutfit)
	{
		AActor *Pawn = const_cast<ACharacter *>(Character);
		UOutfitComponent *Outfit = Pawn->FindComponentByClass<UOutfitComponent>();
		if (!Outfit)
		{
			Outfit = NewObject<UOutfitComponent>(Pawn);
			Pawn->AddInstanceComponent(Outfit);
			Outfit->RegisterComponent();
		}
		Outfit->ApplyOutfit(LocalForms->GetCurrentOutfit(), Mesh);
	}
}

bool AWoRPlayerState::IsLocalPlayerWallet() const
{
	const APlayerController *PC = Cast<APlayerController>(GetOwner());
	return PC && PC->IsLocalController();
}

void AWoRPlayerState::ServerRecruit_Implementation(AActor *RecruitOwner)
{
	UPartyInteractionComponent *Recruit = RecruitOwner ? RecruitOwner->FindComponentByClass<UPartyInteractionComponent>() : nullptr;
	const APawn *Pawn = GetPawn();
	if (!Recruit)
	{
		UE_LOG(LogWoR, Warning, TEXT("[PartyInteraction] %s's recruit refused: the recruit did not reach the server (%s)"),
			   *GetPlayerName(), RecruitOwner ? TEXT("no party interaction") : TEXT("not replicated?"));
		return;
	}
	if (!Pawn || !Recruit->IsWithinReach(Pawn))
	{
		UE_LOG(LogWoR, Log, TEXT("[PartyInteraction] %s's recruit of %s refused: out of reach"), *GetPlayerName(), *GetNameSafe(RecruitOwner));
		return;
	}
	Recruit->InviteForClient();
}

bool AWoRPlayerState::CommandsFighter(const AActor *Fighter) const
{
	const UCharacterDataComponent *CharComp = Fighter ? Fighter->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!CharComp)
	{
		return false;
	}
	return CharComp->PartyMemberId.IsValid() ? ClaimsMember(CharComp->PartyMemberId) : ClaimsCharacter(CharComp->CharacterData);
}

namespace WoRGuardSync
{
	ULoadoutComponent *FindCommandedLoadout(const AWoRPlayerState &Player, AActor *Fighter, const TCHAR *What)
	{
		ULoadoutComponent *Loadout = Fighter ? Fighter->FindComponentByClass<ULoadoutComponent>() : nullptr;
		if (!Loadout || !Player.CommandsFighter(Fighter))
		{
			UE_LOG(LogWoR, Warning, TEXT("[Guard] %s's %s for %s refused: %s"), *Player.GetPlayerName(), What, *GetNameSafe(Fighter),
				   !Fighter ? TEXT("the fighter did not reach the server (not replicated?)") : !Loadout ? TEXT("no loadout") : TEXT("not their fighter"));
			return nullptr;
		}
		return Loadout;
	}
}

void AWoRPlayerState::ServerSetGuard_Implementation(AActor *Fighter, EGuardStyle Style)
{
	if (!StaticEnum<EGuardStyle>()->IsValidEnumValue(static_cast<int64>(Style)))
	{
		UE_LOG(LogWoR, Warning, TEXT("[Guard] %s sent an unknown guard (%d)"), *GetPlayerName(), static_cast<int32>(Style));
		return;
	}
	if (ULoadoutComponent *Loadout = WoRGuardSync::FindCommandedLoadout(*this, Fighter, TEXT("guard")))
	{
		Loadout->SetGuardStyle(Style);
	}
}

void AWoRPlayerState::ServerSetParryPriority_Implementation(AActor *Fighter, EParryElementPriority Priority)
{
	if (!StaticEnum<EParryElementPriority>()->IsValidEnumValue(static_cast<int64>(Priority)))
	{
		UE_LOG(LogWoR, Warning, TEXT("[Guard] %s sent an unknown parry priority (%d)"), *GetPlayerName(), static_cast<int32>(Priority));
		return;
	}
	if (ULoadoutComponent *Loadout = WoRGuardSync::FindCommandedLoadout(*this, Fighter, TEXT("parry priority")))
	{
		Loadout->SetParryElementPriority(Priority);
	}
}
void AWoRPlayerState::SendCheckpoint(int32 CheckpointId, const TArray<uint8> &Compressed, int32 UncompressedSize)
{
	if (!HasAuthority())
	{
		return;
	}
	const TArray<TArray<uint8>> Chunks = WoRCheckpoint::Split(Compressed);
	for (int32 Index = 0; Index < Chunks.Num(); ++Index)
	{
		Client_ReceiveCheckpointChunk(CheckpointId, Index, Chunks.Num(), UncompressedSize, Chunks[Index]);
	}
}

void AWoRPlayerState::Client_ReceiveCheckpointChunk_Implementation(int32 CheckpointId, int32 ChunkIndex, int32 ChunkCount, int32 UncompressedSize,
																	const TArray<uint8> &Chunk)
{
	if (!CheckpointAssembler.Add(CheckpointId, ChunkIndex, ChunkCount, Chunk))
	{
		return;
	}
	TArray<uint8> Bytes;
	if (UncompressedSize <= 0 || !WoRCheckpoint::Decompress(CheckpointAssembler.GetBytes(), UncompressedSize, Bytes))
	{
		UE_LOG(LogWoR, Warning, TEXT("[Checkpoint] Copy %d did not decompress (%d bytes, expected %d); not kept"), CheckpointId,
			   CheckpointAssembler.GetBytes().Num(), UncompressedSize);
		return;
	}
	if (!UGameplayStatics::LoadGameFromMemory(Bytes))
	{
		UE_LOG(LogWoR, Warning, TEXT("[Checkpoint] Copy %d is not a save (%d bytes); not kept"), CheckpointId, Bytes.Num());
		return;
	}
	const APlayerController *PC = Cast<APlayerController>(GetOwner());
	const ULocalPlayer *Local = PC ? PC->GetLocalPlayer() : nullptr;
	const int32 UserIndex = Local ? Local->GetPlatformUserIndex() : 0;
	if (!UGameplayStatics::SaveDataToSlot(Bytes, WoRCheckpoint::SLOT_NAME, UserIndex))
	{
		UE_LOG(LogWoR, Warning, TEXT("[Checkpoint] Could not keep copy %d (%d bytes) in '%s'"), CheckpointId, Bytes.Num(), WoRCheckpoint::SLOT_NAME);
		return;
	}
	KeptCheckpointId = CheckpointId;
	KeptCheckpointBytes = Bytes.Num();
	KeptCheckpointTime = FDateTime::Now();
	UE_LOG(LogWoR, Log, TEXT("[Checkpoint] Kept the host's copy %d (%d bytes) in '%s'"), CheckpointId, Bytes.Num(), WoRCheckpoint::SLOT_NAME);
	// Q-561
	UGuestKeepSubsystem *Keep = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGuestKeepSubsystem>() : nullptr;
	const UWoRSaveGame *Copy = Keep && Keep->IsJoined() ? Cast<UWoRSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes)) : nullptr;
	if (Copy)
	{
		Keep->FoldCheckpoint(Copy->Data, Wallet);
	}
}

void AWoRPlayerState::OnSetUniqueId()
{
	Super::OnSetUniqueId();
	if (AWoRGameState *GameState = GetWorld() ? GetWorld()->GetGameState<AWoRGameState>() : nullptr)
	{
		GameState->UpdateHostOrder(this, /*bJoined=*/true);
	}
}

void AWoRPlayerState::Client_BeginPlannedHandOver_Implementation()
{
	UGameInstance *GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (UWoRHostHandOverSubsystem *HandOver = GI ? GI->GetSubsystem<UWoRHostHandOverSubsystem>() : nullptr)
	{
		HandOver->HandlePlannedHandOver(GetWorld());
	}
}

FString AWoRPlayerState::GetCheckpointString() const
{
	if (KeptCheckpointId == INDEX_NONE)
	{
		return FString::Printf(TEXT("%s: no checkpoint copy kept this session (receiving %d / %d of copy %d)"), *GetPlayerName(),
							   CheckpointAssembler.GetReceivedCount(), CheckpointAssembler.GetChunkCount(), CheckpointAssembler.GetCheckpointId());
	}
	return FString::Printf(TEXT("%s: copy %d kept (%d bytes) at %s in '%s'"), *GetPlayerName(), KeptCheckpointId, KeptCheckpointBytes,
						   *KeptCheckpointTime.ToString(TEXT("%H:%M:%S")), WoRCheckpoint::SLOT_NAME);
}

static FAutoConsoleCommandWithWorld GCoopPrintCheckpointCommand(
	TEXT("wor.Coop.PrintCheckpoint"),
	TEXT("B-234: the host's last checkpoint copy this machine kept (a client), and whether one is on disk."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
		const AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr;
		const ULocalPlayer *Local = PC ? PC->GetLocalPlayer() : nullptr;
		const bool bOnDisk = UGameplayStatics::DoesSaveGameExist(WoRCheckpoint::SLOT_NAME, Local ? Local->GetPlatformUserIndex() : 0);
		UE_LOG(LogWoR, Display, TEXT("[Checkpoint] %s; on disk: %s"), Player ? *Player->GetCheckpointString() : TEXT("no player state"),
			   bOnDisk ? TEXT("yes") : TEXT("no"));
	}));
void AWoRPlayerState::Client_ShowFeatureMessage_Implementation(const FText &Message)
{
	ATrialMapFeature::ShowMessage(Message);
}

void AWoRPlayerState::Client_OpenRestMenu_Implementation(bool bCanRevive, int32 RevivalNumber, const FText &OpponentName)
{
	APlayerController *PC = Cast<APlayerController>(GetOwner());
	if (URestSpotWidget *Menu = PC && PC->IsLocalController() ? URestSpotWidget::Open(PC) : nullptr)
	{
		Menu->SetHostRevive(bCanRevive, RevivalNumber, OpponentName);
	}
}

void AWoRPlayerState::ServerReviveMiniBoss_Implementation()
{
	UWorld *World = GetWorld();
	// Q-450
	const FText Refused = ReviveVote::MakeLine(ReviveVote::ELine::Refused, WoRRestSpot::GetReviveOpponentName(World));
	if (!WoRRestSpot::CanReviveHere(World))
	{
		UE_LOG(LogWoR, Log, TEXT("[RestSpot] %s's revive refused: no revivable mini-boss at the last rest spot"), *GetPlayerName());
		Client_ShowFeatureMessage(Refused);
		return;
	}
	// Q-187e
	const AWoRGameState *VoteState = World ? World->GetGameState<AWoRGameState>() : nullptr;
	if (VoteState && VoteState->IsPlayerInBattle(this))
	{
		UE_LOG(LogWoR, Log, TEXT("[RestSpot] %s's revive refused: in a fight"), *GetPlayerName());
		Client_ShowFeatureMessage(Refused);
		return;
	}
	const UGameInstance *GI = GetGameInstance();
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	FTransform Stand;
	const APawn *Pawn = GetPawn();
	if (!Pawn || !Run || !Run->GetRestStand(Stand) ||
		FVector::Dist(Pawn->GetActorLocation(), Stand.GetLocation()) > WoRRestSpot::CLIENT_REVIVE_REACH_CM)
	{
		UE_LOG(LogWoR, Log, TEXT("[RestSpot] %s's revive refused: not at the rest spot"), *GetPlayerName());
		Client_ShowFeatureMessage(Refused);
		return;
	}
	// Q-187e
	UE_LOG(LogWoR, Log, TEXT("[RestSpot] %s asks to revive the mini-boss (B-187e vote)"), *GetPlayerName());
	if (AWoRGameState *GameState = World ? World->GetGameState<AWoRGameState>() : nullptr)
	{
		GameState->StartReviveVote(this);
	}
}

void AWoRPlayerState::ServerCastReviveVote_Implementation(bool bYes)
{
	if (AWoRGameState *GameState = GetWorld() ? GetWorld()->GetGameState<AWoRGameState>() : nullptr)
	{
		GameState->CastReviveVote(this, bYes);
	}
}

void AWoRPlayerState::ServerInteractFeature_Implementation(ATrialMapFeature *Feature)
{
	APawn *Pawn = GetPawn();
	if (!Feature || !Pawn || !Feature->IsWithinReach(Pawn))
	{
		UE_LOG(LogWoR, Log, TEXT("[TrialMapFeature] %s's use of %s refused: out of reach"), *GetPlayerName(), *GetNameSafe(Feature));
		return;
	}
	Feature->Interact(Pawn);
}

void AWoRPlayerState::ServerReportJournal_Implementation(const TArray<FName> &MemoryIds)
{
	constexpr int32 MaxJournalReport = 4096; // TODO: tune to the authored memory count once the catalogue is in
	const int32 Taken = FMath::Min(MemoryIds.Num(), MaxJournalReport);
	for (int32 Index = 0; Index < Taken; ++Index)
	{
		KnownMemoryIds.Add(MemoryIds[Index]);
	}
	UE_LOG(LogWoR, Log, TEXT("[MemoryUnlock] %s reported %d memory(ies) in their journal (B-235e)%s"), *GetPlayerName(), Taken,
		   Taken < MemoryIds.Num() ? TEXT(", the rest dropped (over the cap)") : TEXT(""));
}

void AWoRPlayerState::ServerReportWallet_Implementation(const FSavedWallet &Saved, int32 CarriedGold)
{
	if (bReportedWalletApplied || !Wallet)
	{
		UE_LOG(LogWoR, Verbose, TEXT("[Wallet] %s's wallet report ignored: %s (B-425)"), *GetPlayerName(),
			   Wallet ? TEXT("already applied") : TEXT("no wallet"));
		return;
	}
	bReportedWalletApplied = true;
	USaveSubsystem::ApplyWallet(Saved, Wallet);
	const int32 MissingGold = CarriedGold - Wallet->GetBalance(ECurrencyType::Gold);
	if (MissingGold > 0)
	{
		Wallet->Add(ECurrencyType::Gold, MissingGold);
	}
	UE_LOG(LogWoR, Log, TEXT("[Wallet] %s's saved wallet applied on the host: %d balance(s), %d carried Gold (B-425)"),
		   *GetPlayerName(), Saved.Balances.Num(), FMath::Max(0, CarriedGold));
}

void AWoRPlayerState::ServerReportQuests_Implementation(const TArray<FSavedQuestProgress> &Quests)
{
	ReportedQuests.Reset();
	constexpr int32 MaxQuestReport = 1024; // TODO: tune to the authored quest count once the catalogue is in
	const int32 Taken = FMath::Min(Quests.Num(), MaxQuestReport);
	if (Taken < Quests.Num())
	{
		UE_LOG(LogWoR, Warning, TEXT("[HiddenQuest] %s reported %d quests; the %d over the cap are dropped"), *GetPlayerName(), Quests.Num(),
			   Quests.Num() - Taken);
	}
	for (int32 Index = 0; Index < Taken; ++Index)
	{
		const FSavedQuestProgress &Quest = Quests[Index];
		if (Quest.QuestId.IsNone())
		{
			continue;
		}
		if (!Quest.bFinished)
		{
			ReportedQuests.Add(Quest.QuestId, Quest.StepsDone);
			OfferedQuests.Remove(Quest.QuestId);
		}
		else
		{
			OfferedQuests.Add(Quest.QuestId);
		}
	}
}

void AWoRPlayerState::Client_QuestStepMet_Implementation(FName QuestId, int32 StepIndex)
{
	if (UHiddenQuestSubsystem *Quests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHiddenQuestSubsystem>() : nullptr)
	{
		Quests->ApplyStepMetFromHost(QuestId, StepIndex);
	}
}

void AWoRPlayerState::Client_StartQuest_Implementation(UHiddenQuestData *Quest)
{
	if (UHiddenQuestSubsystem *Quests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHiddenQuestSubsystem>() : nullptr)
	{
		Quests->StartQuest(Quest);
	}
}

namespace
{
	constexpr float MEMORY_REPORT_REACH_CM = 600.0f; // TODO: tune

	bool IsPawnAtMemoryPlace(const APawn *Pawn)
	{
		const UWorld *World = Pawn ? Pawn->GetWorld() : nullptr;
		if (!World)
		{
			return false;
		}
		const FVector Where = Pawn->GetActorLocation();
		const auto IsNear = [&Where](const AActor *Place)
		{ return FVector::Dist(Where, Place->GetActorLocation()) <= MEMORY_REPORT_REACH_CM; };
		for (TActorIterator<AMemorySpot> Spot(World); Spot; ++Spot)
		{
			if (IsNear(*Spot))
			{
				return true;
			}
		}
		for (TActorIterator<AMemoryFragment> Fragment(World); Fragment; ++Fragment)
		{
			if (IsNear(*Fragment))
			{
				return true;
			}
		}
		return false;
	}
}

void AWoRPlayerState::ServerReportFoundMemory_Implementation(UMemoryData *Memory, EMemorySource Source)
{
	if (!Memory)
	{
		return;
	}
	if (!MemoryUnlock::QualifiesFor(Memory, GetOwnCharacters()))
	{
		UE_LOG(LogWoR, Warning, TEXT("[MemoryUnlock] %s's find of %s refused: none of their characters has it"), *GetPlayerName(),
			   *Memory->GetMemoryId().ToString());
		return;
	}
	// TODO: the other sources (bound gear, a quest's end) are trusted as reported, co-op only (WithValidation later).
	if ((Source == EMemorySource::MapSpot || Source == EMemorySource::Fragment) && !IsPawnAtMemoryPlace(GetPawn()))
	{
		UE_LOG(LogWoR, Warning, TEXT("[MemoryUnlock] %s's find of %s refused: their pawn isn't near a memory spot or fragment"),
			   *GetPlayerName(), *Memory->GetMemoryId().ToString());
		return;
	}
	AddMemoryId(Memory->GetMemoryId());
	if (!Memory->CharacterDepth.IsEmpty())
	{
		// Q-235d
		const UGameInstance *GI = GetGameInstance();
		if (UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr)
		{
			TrialRun->CollectMemory(Memory);
		}
		return;
	}
	TArray<AWoRPlayerState *> Others = MemoryUnlock::GetRemotePlayers(GetGameInstance());
	Others.Remove(this);
	MemoryUnlock::UnlockFor(GetGameInstance(), Memory, Source, /*bHostReceives=*/true, Others);
}

#define LOCTEXT_NAMESPACE "WoRPlayerState"

void AWoRPlayerState::Client_AddCounter_Implementation(FName Counter, UCharacterData *Character)
{
	if (UHiddenCounterSubsystem *Counters = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHiddenCounterSubsystem>() : nullptr)
	{
		Counters->Add(Counter, Character);
	}
}

void AWoRPlayerState::Client_UnlockMemory_Implementation(UMemoryData *Memory, EMemorySource Source)
{
	UMemoryJournalSubsystem *Journal = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMemoryJournalSubsystem>() : nullptr;
	if (!Memory || !Journal || !Journal->RecordMemory(Memory, Source))
	{
		return;
	}
	ATrialMapFeature::ShowMessage(FText::Format(LOCTEXT("MemoryUnlocked", "New memory: {0}"), Memory->Title));
	UE_LOG(LogWoR, Log, TEXT("[MemoryUnlock] %s recorded in this player's journal"), *Memory->GetMemoryId().ToString());
}

#undef LOCTEXT_NAMESPACE
