
#include "Party/PartySessionSubsystem.h"
#include "Party/SeatRules.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/PlayerBuild.h"
#include "Character/CombatCharacter.h"
#include "Combat/Grid/CombatGridConstants.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "Player/WoRPlayerState.h"
#include "Party/Party.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialRunSubsystem.h"
#include "Combat/TurnManager.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// D-221
	void WritePickToRecord(UGameInstance *GI, const FPartyMember &Member)
	{
		UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
		if (Pool)
		{
			FWheelPick Pick;
			Pick.FieldSkill = Member.FieldSkill;
			Pick.FieldAttackIndex = Member.FieldAttackIndex;
			Pick.bPicked = Member.bFieldAttackPicked;
			Pool->SetWheelPick(UPoolSubsystem::GetCharacterKey(Member), Pick);
		}
	}

	/** D-291: kept as it was for the next pick, minus what a fight carried (vitals, as ClearAllMemberVitals). */
	void BenchMember(UGameInstance *GI, UParty &Party, FPartyMember Member)
	{
		WritePickToRecord(GI, Member);
		Member.CurrentHP = PartyConstants::NO_CARRIED_VITALS;
		Member.CurrentEP = PartyConstants::NO_CARRIED_VITALS;
		Member.CarriedGear = FCarriedGearState();
		Member.CarriedAbsorption = FCarriedAbsorptionState();
		Member.RunStrain = 0.0f;
		// S-90: one bench entry per member; benching it again replaces the old entry
		const int32 Already = Member.MemberId.IsValid()
								  ? Party.Bench.IndexOfByPredicate([&Member](const FPartyMember &Benched) { return Benched.MemberId == Member.MemberId; })
								  : INDEX_NONE;
		if (Already != INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[PartySession] %s was already on the bench: entry replaced, not doubled (S-90)"),
				   Member.CharacterData ? *Member.CharacterData->Name : TEXT("<no data>"));
			Party.Bench[Already] = Member;
			return;
		}
		Party.Bench.Add(Member);
	}

	bool PullPickFromRecord(const UGameInstance *GI, FPartyMember &Member)
	{
		const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
		const FWornGear *Worn = Pool && Member.CharacterData ? Pool->GetWornGear(UPoolSubsystem::GetCharacterKey(Member)) : nullptr;
		if (!Worn)
		{
			return false;
		}
		Member.FieldSkill = Worn->WheelPick.FieldSkill;
		Member.FieldAttackIndex = Worn->WheelPick.FieldAttackIndex;
		Member.bFieldAttackPicked = Worn->WheelPick.bPicked;
		if (Worn->ActiveGearID.IsValid())
		{
			Member.ActiveWeaponId = Worn->ActiveGearID;
		}
		return true;
	}
}

namespace PartySessionDebug
{
	UPartySessionSubsystem *FindPartySession(const UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	}

	void SetControl(const TArray<FString> &Args, UWorld *World)
	{
		UPartySessionSubsystem *PartySession = FindPartySession(World);
		if (!PartySession || Args.Num() < 2)
		{
			UE_LOG(LogTemp, Warning, TEXT("[PartySession] Usage: wor.Party.SetControl <slot> <Player|AI>"));
			return;
		}
		PartySession->SetMemberPlayerControlled(FCString::Atoi(*Args[0]), !Args[1].Equals(TEXT("AI"), ESearchCase::IgnoreCase));
		PartySession->LogPartyState();
	}

	void SetAIDifficulty(const TArray<FString> &Args, UWorld *World)
	{
		UPartySessionSubsystem *PartySession = FindPartySession(World);
		const UEnum *DifficultyEnum = StaticEnum<EAIDifficulty>();
		const int64 Value = Args.Num() >= 2 && DifficultyEnum ? DifficultyEnum->GetValueByNameString(Args[1]) : INDEX_NONE;
		if (!PartySession || Value == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[PartySession] Usage: wor.Party.SetAIDifficulty <slot> <Easy|Medium|Hard|Expert>"));
			return;
		}
		PartySession->SetMemberAISeatDifficulty(FCString::Atoi(*Args[0]), static_cast<EAIDifficulty>(Value));
		PartySession->LogPartyState();
	}

	void SetLetAIFinish(const TArray<FString> &Args, UWorld *World)
	{
		UPartySessionSubsystem *PartySession = FindPartySession(World);
		if (!PartySession || Args.Num() < 1)
		{
			UE_LOG(LogTemp, Warning, TEXT("[PartySession] Usage: wor.Party.LetAIFinish <0|1>"));
			return;
		}
		PartySession->SetLetAIFinish(FCString::Atoi(*Args[0]) != 0);
	}

	void SetFormation(const TArray<FString> &Args, UWorld *World)
	{
		UPartySessionSubsystem *PartySession = FindPartySession(World);
		const UEnum *RowEnum = StaticEnum<ECombatRow>();
		const int64 RowValue = Args.Num() >= 3 && RowEnum ? RowEnum->GetValueByNameString(Args[1]) : INDEX_NONE;
		if (!PartySession || RowValue == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[PartySession] Usage: wor.Party.SetFormation <slot> <Back|Middle|Front> <column 0-2>"));
			return;
		}
		PartySession->SetMemberFormation(FCString::Atoi(*Args[0]), static_cast<ECombatRow>(RowValue), FCString::Atoi(*Args[2]));
		PartySession->LogPartyState();
	}

	void ReviveFallen(UWorld *World)
	{
		if (UPartySessionSubsystem *PartySession = FindPartySession(World))
		{
			PartySession->ReviveFallenMembers();
			PartySession->LogPartyState();
		}
	}

	void RecruitForRun(const TArray<FString> &Args, UWorld *World)
	{
		UPartySessionSubsystem *PartySession = FindPartySession(World);
		UCharacterData *Data = Args.Num() >= 1 ? LoadObject<UCharacterData>(nullptr, *Args[0]) : nullptr;
		const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
		if (!Data || !Party || Party->Members.Num() == 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("[PartySession] Usage: wor.Party.RecruitForRun <CharacterData path> (needs a party)"));
			return;
		}
		PartySession->InviteRunMember(Party->Members[PartyConstants::LEADER_SLOT].PawnClass, Data);
		PartySession->LogPartyState();
	}

	void Print(UWorld *World)
	{
		if (const UPartySessionSubsystem *PartySession = FindPartySession(World))
		{
			PartySession->LogPartyState();
		}
	}
}

static FAutoConsoleCommandWithWorldAndArgs GPartySetControlCommand(
	TEXT("wor.Party.SetControl"),
	TEXT("wor.Party.SetControl <slot> <Player|AI> - make a member an AI seat before a fight (B-346; the leader is always yours)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PartySessionDebug::SetControl));

static FAutoConsoleCommandWithWorldAndArgs GPartySetAIDifficultyCommand(
	TEXT("wor.Party.SetAIDifficulty"),
	TEXT("wor.Party.SetAIDifficulty <slot> <Easy|Medium|Hard|Expert> - an AI seat's difficulty, set before a fight (B-346, default Medium)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PartySessionDebug::SetAIDifficulty));

static FAutoConsoleCommandWithWorldAndArgs GPartyLetAIFinishCommand(
	TEXT("wor.Party.LetAIFinish"),
	TEXT("wor.Party.LetAIFinish <0|1> - 1: the AI finishes a fight once your Player members are down; 0: you take over (D-045)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PartySessionDebug::SetLetAIFinish));

static FAutoConsoleCommandWithWorldAndArgs GPartySetFormationCommand(
	TEXT("wor.Party.SetFormation"),
	TEXT("wor.Party.SetFormation <slot> <Back|Middle|Front> <column 0-2> - the member's start row (B-342, D-134); the column is kept only as a tie-break for the start slot."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PartySessionDebug::SetFormation));

static FAutoConsoleCommandWithWorld GPartyReviveFallenCommand(
	TEXT("wor.Party.ReviveFallen"),
	TEXT("wor.Party.ReviveFallen - a rest spot's revive (D-043): fallen members come back at full HP/EP."),
	FConsoleCommandWithWorldDelegate::CreateStatic(&PartySessionDebug::ReviveFallen));

static FAutoConsoleCommandWithWorldAndArgs GPartyRecruitForRunCommand(
	TEXT("wor.Party.RecruitForRun"),
	TEXT("wor.Party.RecruitForRun <CharacterData path> - a character found in the trial joins for this run only, ungeared (B-076, D-026)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PartySessionDebug::RecruitForRun));

static FAutoConsoleCommandWithWorld GPartyPrintCommand(
	TEXT("wor.Party.Print"),
	TEXT("Print the local party: members, formation, carried vitals, control."),
	FConsoleCommandWithWorldDelegate::CreateStatic(&PartySessionDebug::Print));

void UPartySessionSubsystem::Deinitialize()
{
	Parties.Empty();
	Super::Deinitialize();
}

UParty *UPartySessionSubsystem::GetLocalParty() const
{
	return Parties.IsValidIndex(0) ? Parties[0].Get() : nullptr;
}

void UPartySessionSubsystem::ForgetLocalParty()
{
	if (!Parties.IsValidIndex(0))
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Local party '%s' forgotten (B-234b hand-over)"), *GetNameSafe(Parties[0]));
	Parties.RemoveAt(0);
	OnPartyChanged.Broadcast(nullptr);
}

UParty *UPartySessionSubsystem::CreateSoloParty(APlayerController *Leader, TSoftClassPtr<ACombatCharacter> LeaderPawnClass)
{
	if (UParty *Existing = GetLocalParty())
	{
		RebindLeader(Leader);
		UE_LOG(LogTemp, Log, TEXT("[PartySession] Local party already exists (%d members) - leader rebound"),
			   Existing->GetMemberCount());
		return Existing;
	}

	UParty *NewParty = NewObject<UParty>(GetGameInstance());
	NewParty->SetLeader(Leader);
	NewParty->DisplayName = MakeDefaultDisplayName(Leader);
	Parties.Add(NewParty);

	if (!LeaderPawnClass.IsNull())
	{
		InviteMemberInternal(LeaderPawnClass);
	}

	UE_LOG(LogTemp, Log, TEXT("[PartySession] Created solo party '%s' (%d members)"),
		   *NewParty->DisplayName.ToString(), NewParty->GetMemberCount());

	OnPartyChanged.Broadcast(NewParty);
	return NewParty;
}

UParty *UPartySessionSubsystem::RestoreLocalParty(const FText &DisplayName, bool bLetAIFinish,
												  const TArray<FPartyMember> &Members)
{
	if (GetLocalParty() || Members.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] Saved party not restored: %s"),
			   GetLocalParty() ? TEXT("a local party already exists") : TEXT("no members"));
		return nullptr;
	}

	UParty *Restored = NewObject<UParty>(GetGameInstance());
	Restored->DisplayName = DisplayName;
	Restored->bLetAIFinish = bLetAIFinish;
	Restored->Members = Members;
	if (Restored->Members.Num() > PartyConstants::MAX_PARTY_MEMBERS)
	{
		Restored->Members.SetNum(PartyConstants::MAX_PARTY_MEMBERS);
	}
	// D-004
	Restored->Members[0].bPlayerControlled = true;
	TArray<const UCharacterData *> PlainKeyed;
	for (FPartyMember &Member : Restored->Members)
	{
		Member.bAISeat = !Member.bPlayerControlled;
		if (!Member.MemberId.IsValid())
		{
			Member.MemberId = FGuid::NewGuid();
		}
		if (!Member.bKeyedByMember)
		{
			Member.bKeyedByMember = PlainKeyed.Contains(Member.CharacterData.Get());
			if (!Member.bKeyedByMember)
			{
				PlainKeyed.Add(Member.CharacterData.Get());
			}
		}
	}
	Parties.Add(Restored);

	// S-120: a party saved before its leader joined (the menu level) has no name yet; SetLeader gives it the leader's
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Restored saved party %s (%d members)"),
		   Restored->DisplayName.IsEmpty() ? TEXT("(no name yet: the leader's comes when they join)") : *FString::Printf(TEXT("'%s'"), *Restored->DisplayName.ToString()),
		   Restored->GetMemberCount());
	OnPartyChanged.Broadcast(Restored);
	return Restored;
}

UParty *UPartySessionSubsystem::EnsureLocalParty(APlayerController *PC, TSoftClassPtr<ACombatCharacter> PawnClass)
{
	if (UParty *Existing = GetLocalParty())
	{
		RebindLeader(PC);
		return Existing;
	}

	TSoftClassPtr<ACombatCharacter> Resolved = PawnClass;
	if (Resolved.IsNull() && PC)
	{
		if (const APawn *CurrentPawn = PC->GetPawn())
		{
			Resolved = TSoftClassPtr<ACombatCharacter>(CurrentPawn->GetClass()->GetPathName());
		}
	}
	if (Resolved.IsNull())
	{
		Resolved = DefaultSoloPawnClass;
	}
	if (Resolved.IsNull())
	{
		UE_LOG(LogTemp, Error,
			   TEXT("[PartySession] Cannot create Trial Party - no pawn class from argument, PC0 pawn, or "
					"DefaultSoloPawnClass (author it in DefaultGame.ini)"));
		return nullptr;
	}

	UParty *Party = CreateSoloParty(PC, Resolved);
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Trial Party lazily created with %d member(s) from %s"),
		   Party ? Party->GetMemberCount() : 0, *Resolved.ToString());
	return Party;
}

bool UPartySessionSubsystem::IsTrialPartyMember(const AActor *Actor) const
{
	if (!Actor)
	{
		return false;
	}

	const UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (!Comp || !Comp->CharacterData)
	{
		return false;
	}
	return GetMemberSlotByData(Comp->CharacterData) != INDEX_NONE;
}

int32 UPartySessionSubsystem::GetMemberSlotByData(UCharacterData *CharacterData) const
{
	return GetNthMemberSlotByData(CharacterData, 0);
}

int32 UPartySessionSubsystem::GetNthMemberSlotByData(const UCharacterData *CharacterData, int32 Occurrence, bool bLivingOnly) const
{
	const UParty *Party = GetLocalParty();
	if (!CharacterData || !Party)
	{
		return INDEX_NONE;
	}

	int32 Seen = 0;
	for (int32 SlotIndex = 0; SlotIndex < Party->Members.Num(); ++SlotIndex)
	{
		const FPartyMember &Member = Party->Members[SlotIndex];
		if (Member.CharacterData == CharacterData && !(bLivingOnly && Member.IsFallen()) && Seen++ == Occurrence)
		{
			return SlotIndex;
		}
	}
	return INDEX_NONE;
}

int32 UPartySessionSubsystem::GetMemberSlotById(const FGuid &MemberId) const
{
	const UParty *Party = GetLocalParty();
	if (!MemberId.IsValid() || !Party)
	{
		return INDEX_NONE;
	}
	return Party->Members.IndexOfByPredicate([&MemberId](const FPartyMember &Member) { return Member.MemberId == MemberId; });
}

int32 UPartySessionSubsystem::GetMemberSlotOf(const UCharacterDataComponent *Comp) const
{
	if (!Comp)
	{
		return INDEX_NONE;
	}
	return Comp->PartyMemberId.IsValid() ? GetMemberSlotById(Comp->PartyMemberId) : GetMemberSlotByData(Comp->CharacterData);
}

bool UPartySessionSubsystem::InviteMember(TSoftClassPtr<ACombatCharacter> PawnClass)
{
	const bool bAdded = InviteMemberInternal(PawnClass);
	if (bAdded)
	{
		OnPartyChanged.Broadcast(GetLocalParty());
	}
	return bAdded;
}

bool UPartySessionSubsystem::InviteMemberWithData(TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *Data)
{
	if (!Data)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] InviteMemberWithData with no CharacterData - invite rejected"));
		return false;
	}
	const bool bAdded = InviteMemberInternal(PawnClass, Data);
	if (bAdded)
	{
		OnPartyChanged.Broadcast(GetLocalParty());
	}
	return bAdded;
}

bool UPartySessionSubsystem::InviteMemberInternal(TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *DataOverride)
{
	UParty *Party = GetLocalParty();
	if (!Party)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] InviteMember with no local party - call CreateSoloParty first"));
		return false;
	}

	if (Party->IsFull())
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] Party full (%d) - invite rejected"),
			   PartyConstants::MAX_PARTY_MEMBERS);
		return false;
	}

	if (PawnClass.IsNull())
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] InviteMember with null pawn class"));
		return false;
	}

	UCharacterData *Data = DataOverride ? DataOverride : ResolveCharacterData(PawnClass);
	if (!Data)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] %s carries no CharacterData - invite rejected"),
			   *PawnClass.ToString());
		return false;
	}

	// D-291: a benched companion comes back as it was (kept levels, its member key for the Gate kit and gear).
	// A character already in the party only takes back a benched copy keyed by its own member (B-360b), never the plain one.
	const bool bCopy = GetMemberSlotByData(Data) != INDEX_NONE;
	int32 BenchIndex = Party->Bench.IndexOfByPredicate([Data, bCopy](const FPartyMember &Benched)
	{
		return Benched.CharacterData == Data && Benched.bKeyedByMember == bCopy;
	});
	// S-92: the same character can come as another data object (a recruit's built data vs its asset); missing its bench entry here made a second member, benched beside the first
	if (BenchIndex == INDEX_NONE && !Data->Name.IsEmpty() && Data->Name != GetDefault<UCharacterData>()->Name)
	{
		// S-97: only a built data object stands in for another; two assets sharing a name (an old Lord and its successor) are two characters
		BenchIndex = Party->Bench.IndexOfByPredicate([Data, bCopy](const FPartyMember &Benched)
		{
			return Benched.CharacterData && Benched.CharacterData->Name == Data->Name && Benched.bKeyedByMember == bCopy &&
				   (WoRPlayerBuild::IsBuilt(Data) || WoRPlayerBuild::IsBuilt(Benched.CharacterData));
		});
		UE_CLOG(BenchIndex != INDEX_NONE, LogTemp, Log, TEXT("[PartySession] %s: its bench entry holds another data object of the same name; that member comes back (S-92)"), *Data->Name);
	}
	const bool bFromBench = BenchIndex != INDEX_NONE;
	// D-150
	FPartyMember Member;
	if (bFromBench)
	{
		Member = Party->Bench[BenchIndex];
		Party->Bench.RemoveAt(BenchIndex);
	}
	Member.PawnClass = PawnClass;
	Member.CharacterData = Data;
	// D-238
	const FPlayerPicks *RecruitPicks = WoRPlayerBuild::IsBuilt(Data) ? WoRPlayerBuild::FindRecruitPicks(*Data, GetGameInstance()) : nullptr;
	if (!bFromBench && RecruitPicks && RecruitPicks->bRecruit && Data->GetFName() == WoRPlayerBuild::GetBuiltName(*RecruitPicks))
	{
		Member.Picks = *RecruitPicks;
		Member.SpiritBody = RecruitPicks->Body;
	}
	if (!bFromBench)
	{
		Member.MemberId = FGuid::NewGuid();
		Member.bKeyedByMember = GetMemberSlotByData(Data) != INDEX_NONE;
	}
	PullPickFromRecord(GetGameInstance(), Member);  // D-221
	Party->Members.Add(Member);

	UE_LOG(LogTemp, Log, TEXT("[PartySession] Invited %s (%d/%d)%s%s"),
		   *Data->Name, Party->GetMemberCount(), PartyConstants::MAX_PARTY_MEMBERS,
		   Member.bKeyedByMember ? TEXT(" as a separate copy of a character already here (B-360b)") : TEXT(""),
		   bFromBench ? TEXT(" back from the bench (D-291)") : TEXT(""));
	return true;
}

bool UPartySessionSubsystem::DismissMember(int32 SlotIndex)
{
	if (SlotIndex == 0)
	{
		UE_LOG(LogTemp, Warning,
			   TEXT("[PartySession] Refused to dismiss slot 0 (party leader) - leader is protected. "
					"Use RebindLeader to change leadership."));
		return false;
	}

	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] DismissMember: invalid slot %d"), SlotIndex);
		return false;
	}

	if (!Party->Members[SlotIndex].bRunOnly)
	{
		BenchMember(GetGameInstance(), *Party, Party->Members[SlotIndex]);
	}
	Party->Members.RemoveAt(SlotIndex);
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Dismissed slot %d (%d remaining)"),
		   SlotIndex, Party->GetMemberCount());

	OnPartyChanged.Broadcast(Party);
	return true;
}

bool PartySeats::RecruitIsAISeat(ENetMode NetMode)
{
	return NetMode != NM_Standalone;
}

bool UPartySessionSubsystem::InviteRunMember(TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *Data)
{
	const UParty *Party = GetLocalParty();
	if (!Data || !Party || Party->Members.Num() == 0 || !InviteMemberInternal(PawnClass, Data))
	{
		return false;
	}
	FPartyMember &Member = GetLocalParty()->Members.Last();
	Member.bRunOnly = true;
	SetMemberVitalsFull(Member);
	if (Member.IsBrokenDarkness())
	{
		Member.CurrentEP = 0;  // S-100 (Q-S99): the Void Market's starting EP is the run's start only, not a mid-run recruit's
	}
	// D-150
	const UWorld *World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (PartySeats::RecruitIsAISeat(World ? World->GetNetMode() : NM_Standalone))
	{
		Member.bAISeat = true;
		Member.bPlayerControlled = false; // OBSOLETE mirror, kept for the save
	}
	// D-239
	UTrialRunSubsystem *TrialRun = GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
	const bool bOnKit = TrialRun && TrialRun->StartRecruitOnKit(Data, UPoolSubsystem::GetCharacterKey(Member));
	UE_LOG(LogTemp, Log, TEXT("[PartySession] %s joins for this run only, %s%s"), *Data->Name, bOnKit ? TEXT("on its class kit") : TEXT("ungeared"),
		   Member.bAISeat ? TEXT(", as an AI seat (multiplayer)") : TEXT(""));
	if (bOnKit)
	{
		PullWheelPicksFromPool();
	}
	OnPartyChanged.Broadcast(GetLocalParty());
	return true;
}

namespace
{
	// D-250, D-152
	void ReleaseRunMember(const FPartyMember &Member, UPoolSubsystem &Pool, FName HostKey)
	{
		const FName Key = UPoolSubsystem::GetCharacterKey(Member);
		TArray<FGuid> Worn;
		for (const TPair<FGuid, FName> &Pair : Pool.GetWearers())
		{
			if (Pair.Value == Key)
			{
				Worn.Add(Pair.Key);
			}
		}
		for (const FGuid &GearID : Worn)
		{
			Pool.ReleaseWearer(GearID);
		}
		Pool.NoteClashes(Key, {});
		Pool.ReleasePouch(Key, HostKey);  // D-250
		// S-83b (Q-523): at a run's end FinishRun already gave the host what the recruit learned in the run (HandOverRunLearnedSkills) and the lists are put back, so the recruit holds only its asset's list; it hands nothing more over
		if (!Pool.IsRunLayerActive())
		{
			UE_LOG(LogTemp, Log, TEXT("[PartySession] %s leaves at the run's end: its run-learned skills went to the host before the lists were put back (Q-523)"), *Key.ToString());
			return;
		}
		// Q-S83: only a recruit that started on its kit (its run list began, so its hub list is kept aside) leaves the kit's skills behind
		const UTrialRunSubsystem *TrialRun = Pool.GetGameInstance() ? Pool.GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
		const bool bOnKitSkills = TrialRun && Pool.GetRunStartSkills().Contains(Key);
		Pool.HandOverSkills(Key, HostKey, bOnKitSkills ? TrialRun->GetRecruitKitSkills(Member.CharacterData) : TArray<const UObject *>());
	}
}

bool UPartySessionSubsystem::IsPlayerSlot(int32 SlotIndex) const
{
	const UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}
	if (SlotIndex == 0)
	{
		return true;
	}
	const UWorld *World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const AGameStateBase *GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return false;
	}
	const FGuid &MemberId = Party->Members[SlotIndex].MemberId;
	return GameState->PlayerArray.ContainsByPredicate([&MemberId](const APlayerState *Player)
	{
		const AWoRPlayerState *WoRPlayer = Cast<AWoRPlayerState>(Player);
		return WoRPlayer && WoRPlayer->ClaimsMember(MemberId);
	});
}

bool UPartySessionSubsystem::InviteRunMemberInPlaceOf(TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *Data, int32 StepOutSlot)
{
	const UParty *Party = GetLocalParty();
	if (!Data || !Party || !Party->Members.IsValidIndex(StepOutSlot) || IsPlayerSlot(StepOutSlot))
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] %s can't take slot %d: only an NPC steps out (D-179)"), Data ? *Data->Name : TEXT("<none>"), StepOutSlot);
		return false;
	}
	if (StepOutSlot == 0)
	{
		return false;
	}
	UParty *MutableParty = GetLocalParty();
	const FPartyMember Leaving = MutableParty->Members[StepOutSlot];
	MutableParty->Members.RemoveAt(StepOutSlot);
	if (!InviteRunMember(PawnClass, Data))
	{
		MutableParty->Members.Insert(Leaving, StepOutSlot);
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] %s's invite was refused: %s stays (D-179)"), *Data->Name,
			   Leaving.CharacterData ? *Leaving.CharacterData->Name : TEXT("?"));
		return false;
	}
	if (UPoolSubsystem *Pool = Leaving.bRunOnly ? GetGameInstance()->GetSubsystem<UPoolSubsystem>() : nullptr)
	{
		ReleaseRunMember(Leaving, *Pool, GetHostKey());
	}
	UE_LOG(LogTemp, Log, TEXT("[PartySession] %s steps out for %s (D-179)"), Leaving.CharacterData ? *Leaving.CharacterData->Name : TEXT("?"), *Data->Name);
	return true;
}

int32 UPartySessionSubsystem::DismissRunMembers()
{
	UParty *Party = GetLocalParty();
	if (UPoolSubsystem *Pool = Party ? GetGameInstance()->GetSubsystem<UPoolSubsystem>() : nullptr)
	{
		const FName HostKey = GetHostKey();
		for (const FPartyMember &Member : Party->Members)
		{
			if (Member.bRunOnly)
			{
				ReleaseRunMember(Member, *Pool, HostKey);
			}
		}
	}
	const int32 Left = Party ? Party->Members.RemoveAll([](const FPartyMember &Member) { return Member.bRunOnly; }) : 0;
	if (Left > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[PartySession] The run is over: %d run-only member(s) leave"), Left);
		OnPartyChanged.Broadcast(Party);
	}
	return Left;
}

int32 UPartySessionSubsystem::EmptyToLeader()
{
	UParty *Party = GetLocalParty();
	int32 Benched = 0;
	for (int32 SlotIndex = Party ? Party->Members.Num() - 1 : 0; SlotIndex > 0; --SlotIndex)
	{
		if (IsPlayerSlot(SlotIndex) || Party->Members[SlotIndex].bRunOnly)
		{
			continue;
		}
		BenchMember(GetGameInstance(), *Party, Party->Members[SlotIndex]);
		Party->Members.RemoveAt(SlotIndex);
		++Benched;
	}
	if (Benched > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[PartySession] Back in the hub: %d companion(s) step back to the bench, the party is the leader (D-291)"), Benched);
		OnPartyChanged.Broadcast(Party);
	}
	return Benched;
}

FName UPartySessionSubsystem::GetHostKey() const
{
	const UParty *Party = GetLocalParty();
	const FPartyMember *Host = Party ? Party->Members.FindByPredicate([](const FPartyMember &Member) { return !Member.bRunOnly && Member.CharacterData; })
									 : nullptr;
	return Host ? UPoolSubsystem::GetCharacterKey(*Host) : NAME_None;
}

FName UPartySessionSubsystem::GetPouchKey(FName Key) const
{
	const UParty *Party = GetLocalParty();
	const FPartyMember *Member = Party && !Key.IsNone() ? Party->Members.FindByPredicate([Key](const FPartyMember &M)
																						  { return M.CharacterData && UPoolSubsystem::GetCharacterKey(M) == Key; })
														: nullptr;
	const FName HostKey = Member && Member->bRunOnly ? GetHostKey() : NAME_None;
	return HostKey.IsNone() ? Key : HostKey;
}

bool UPartySessionSubsystem::SetRunMemberGear(int32 SlotIndex, const FGuid &Weapon, const FGuid &Ring)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex) || !Party->Members[SlotIndex].bRunOnly)
	{
		return false;
	}
	Party->Members[SlotIndex].RunWeapon = Weapon;
	Party->Members[SlotIndex].RunRing = Ring;
	OnPartyChanged.Broadcast(Party);
	return true;
}

void UPartySessionSubsystem::SetDisplayName(const FText &NewName)
{
	if (UParty *Party = GetLocalParty())
	{
		Party->DisplayName = NewName;
		OnPartyChanged.Broadcast(Party);
	}
}

void UPartySessionSubsystem::SetMemberFormation(int32 SlotIndex, ECombatRow Row, int32 Column)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] SetMemberFormation: invalid slot %d"), SlotIndex);
		return;
	}

	if (Column < 0 || Column >= CombatGridConstants::GRID_COLUMNS)
	{
		UE_LOG(LogTemp, Warning,
			   TEXT("[PartySession] SetMemberFormation: column %d out of range [0, %d) - slot %d unchanged"),
			   Column, CombatGridConstants::GRID_COLUMNS, SlotIndex);
		return;
	}

	FPartyMember &Member = Party->Members[SlotIndex];

	if (Member.HasFormation() && Member.PreferredRow == Row && Member.PreferredColumn == Column)
	{
		return;
	}

	const ECombatRow PreviousRow = Member.PreferredRow;
	const int32 PreviousColumn = Member.PreferredColumn;

	for (int32 OtherIndex = 0; OtherIndex < Party->Members.Num(); ++OtherIndex)
	{
		if (OtherIndex == SlotIndex)
		{
			continue;
		}

		FPartyMember &Other = Party->Members[OtherIndex];
		if (Other.HasFormation() && Other.PreferredRow == Row && Other.PreferredColumn == Column)
		{
			Other.PreferredRow = PreviousRow;
			Other.PreferredColumn = PreviousColumn;
			UE_LOG(LogTemp, Log, TEXT("[PartySession] Formation swap: slot %d <-> slot %d"),
				   SlotIndex, OtherIndex);
			break;
		}
	}

	Member.PreferredRow = Row;
	Member.PreferredColumn = Column;

	UE_LOG(LogTemp, Log, TEXT("[PartySession] Slot %d placed at %s row, column %d"),
		   SlotIndex, *CombatRowHelpers::GetRowName(Row), Column);

	OnPartyChanged.Broadcast(Party);
}

bool UPartySessionSubsystem::GetMemberFormation(int32 SlotIndex, ECombatRow &OutRow, int32 &OutColumn) const
{
	const UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}

	const FPartyMember &Member = Party->Members[SlotIndex];
	if (!Member.HasFormation())
	{
		return false;
	}

	OutRow = Member.PreferredRow;
	OutColumn = Member.PreferredColumn;
	return true;
}

bool UPartySessionSubsystem::IsFightRunning() const
{
	const UGameInstance *GI = GetGameInstance();
	const UTurnManager *Turns = WoRFight::Get<UTurnManager>(GI);
	return Turns && Turns->IsCombatActive();
}

bool UPartySessionSubsystem::ReplaceAISeatWithPlayer(int32 SlotIndex, TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *Character)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex) || !Character)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] ReplaceAISeatWithPlayer: invalid slot %d or no character"), SlotIndex);
		return false;
	}
	if (SlotIndex == PartyConstants::LEADER_SLOT || !Party->Members[SlotIndex].bAISeat)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] Refused: slot %d is not an AI seat (D-150: a joiner takes an AI seat)"), SlotIndex);
		return false;
	}
	if (IsFightRunning())
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] Refused: seats are fixed during a fight (Q-21-audit)"));
		return false;
	}
	bool bCopyOfAnother = false;
	for (int32 Other = 0; Other < Party->Members.Num(); ++Other)
	{
		bCopyOfAnother |= Other != SlotIndex && Party->Members[Other].CharacterData == Character;
	}

	// D-150
	FPartyMember &Member = Party->Members[SlotIndex];
	const FName FromKey = UPoolSubsystem::GetCharacterKey(Member);
	const FName ToKey = UPoolSubsystem::GetCharacterKey(Party->Members[PartyConstants::LEADER_SLOT]);
	int32 GearMoved = 0;
	int32 StacksMoved = 0;
	if (UPoolSubsystem *Pool = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPoolSubsystem>() : nullptr)
	{
		TArray<FGuid> Owned;
		for (const TPair<FGuid, FName> &Owner : Pool->GetGearOwners())
		{
			if (Owner.Value == FromKey)
			{
				Owned.Add(Owner.Key);
			}
		}
		for (const FGuid &GearID : Owned)
		{
			Pool->ReleaseWearer(GearID);
			if (Pool->GiveGear(GearID, ToKey))
			{
				++GearMoved;
			}
			else
			{
				// Q-323, D-150, D-115, D-116
				Pool->SetGearOwner(GearID, ToKey);
				++GearMoved;
			}
		}
		TArray<TPair<FCrystalId, int32>> Stacks;
		for (const TPair<FCrystalId, int32> &Stack : Pool->GetPouch(FromKey).Stacks)
		{
			Stacks.Add(Stack);
		}
		for (const TPair<FCrystalId, int32> &Stack : Stacks)
		{
			const int32 Taken = Pool->TakeCarried(FromKey, Stack.Key, Stack.Value);
			if (Taken > 0)
			{
				Pool->CarryOrStore(ToKey, Stack.Key, Taken);
				++StacksMoved;
			}
		}
	}

	const FString Left = Member.CharacterData ? Member.CharacterData->Name : TEXT("?");
	const FPartyMember Seat = Member;
	Member = FPartyMember();
	Member.PawnClass = PawnClass.IsNull() ? Party->Members[PartyConstants::LEADER_SLOT].PawnClass : PawnClass;
	Member.CharacterData = Character;
	Member.MemberId = FGuid::NewGuid();
	Member.bKeyedByMember = bCopyOfAnother;
	Member.bAISeat = false;
	Member.bPlayerControlled = true; // OBSOLETE mirror, kept for the save
	// Q-360b
	Member.PreferredRow = Seat.PreferredRow;
	Member.PreferredColumn = Seat.PreferredColumn;
	Member.bRunOnly = Seat.bRunOnly;
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Slot %d: %s (AI seat) leaves, %s joins as a player's; %d gear piece(s) and %d stack(s) went to the host (D-150)"),
		   SlotIndex, *Left, *Character->Name, GearMoved, StacksMoved);
	OnPartyChanged.Broadcast(Party);
	return true;
}

bool UPartySessionSubsystem::SetMemberAISeat(int32 SlotIndex, bool bAISeat)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] SetMemberAISeat: invalid slot %d"), SlotIndex);
		return false;
	}
	if (SlotIndex == PartyConstants::LEADER_SLOT && bAISeat)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] Refused: the leader is never an AI seat (Q-21-audit)"));
		return false;
	}
	if (IsFightRunning())
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] Refused: seats are fixed during a fight (Q-21-audit)"));
		return false;
	}

	FPartyMember &Member = Party->Members[SlotIndex];
	if (Member.bAISeat != bAISeat)
	{
		Member.bAISeat = bAISeat;
		Member.bPlayerControlled = !bAISeat; // OBSOLETE mirror, kept for the save
		UE_LOG(LogTemp, Log, TEXT("[PartySession] Slot %d is now %s"), SlotIndex, bAISeat ? TEXT("an AI seat") : TEXT("yours"));
		OnPartyChanged.Broadcast(Party);
	}
	return true;
}

bool UPartySessionSubsystem::SetMemberAISeatDifficulty(int32 SlotIndex, EAIDifficulty Difficulty)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex) || IsFightRunning())
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] SetMemberAISeatDifficulty refused for slot %d (invalid, or a fight is running)"), SlotIndex);
		return false;
	}
	FPartyMember &Member = Party->Members[SlotIndex];
	if (Member.AISeatDifficulty != Difficulty)
	{
		Member.AISeatDifficulty = Difficulty;
		OnPartyChanged.Broadcast(Party);
	}
	return true;
}

bool UPartySessionSubsystem::SetMemberHeadStart(int32 SlotIndex, int32 Mind, int32 Body, int32 Spirit)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}
	FPartyMember &Member = Party->Members[SlotIndex];
	Member.HeadStartMind = Mind;
	Member.HeadStartBody = Body;
	Member.HeadStartSpirit = Spirit;
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Slot %d head-start %d / %d / %d (B-348b)"), SlotIndex, Mind, Body, Spirit);
	return true;
}

bool UPartySessionSubsystem::SetMemberBrokenDarkness(int32 SlotIndex, bool bBrokenDarkness, float RunStrain)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}
	FPartyMember &Member = Party->Members[SlotIndex];
	if (Member.bBrokenDarkness != bBrokenDarkness)
	{
		UE_LOG(LogTemp, Log, TEXT("[PartySession] Slot %d %s Broken Darkness (B-348c)"), SlotIndex, bBrokenDarkness ? TEXT("is now in") : TEXT("left"));
	}
	Member.bBrokenDarkness = bBrokenDarkness;
	Member.RunStrain = FMath::Max(0.0f, RunStrain);
	return true;
}

bool UPartySessionSubsystem::SetMemberGuard(int32 SlotIndex, EGuardStyle Style, const FGuid &GuardWeaponId)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}
	FPartyMember &Member = Party->Members[SlotIndex];
	Member.GuardStyle = Style;
	Member.GuardWeaponId = GuardWeaponId;
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Slot %d guard %s (B-392)"), SlotIndex,
		   *StaticEnum<EGuardStyle>()->GetNameStringByValue(static_cast<int64>(Style)));
	return true;
}

bool UPartySessionSubsystem::SetMemberParryPriority(int32 SlotIndex, EParryElementPriority Priority)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}
	Party->Members[SlotIndex].ParryElementPriority = Priority;
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Slot %d parry colour priority %s (B-393)"), SlotIndex,
		   *StaticEnum<EParryElementPriority>()->GetNameStringByValue(static_cast<int64>(Priority)));
	return true;
}

bool UPartySessionSubsystem::SetMemberFieldSkill(int32 SlotIndex, const FFieldSkillChoice &Choice)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}
	Party->Members[SlotIndex].FieldSkill = Choice;
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Slot %d field skill %s %s (B-214a)"), SlotIndex,
		   *FieldSkillRules::SourceName(Choice.Source), *FieldSkillRules::TypeName(Choice.Type));
	WritePickToRecord(GetGameInstance(), Party->Members[SlotIndex]);
	return true;
}

bool UPartySessionSubsystem::SetMemberFieldAttackIndex(int32 SlotIndex, int32 FieldAttackIndex)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}
	Party->Members[SlotIndex].FieldAttackIndex = FieldAttackIndex;
	Party->Members[SlotIndex].bFieldAttackPicked = true;  // D-218
	WritePickToRecord(GetGameInstance(), Party->Members[SlotIndex]);
	return true;
}

int32 UPartySessionSubsystem::PullWheelPicksFromPool()
{
	UParty *Party = GetLocalParty();
	if (!Party)
	{
		return 0;
	}
	int32 Pulled = 0;
	for (FPartyMember &Member : Party->Members)
	{
		Pulled += PullPickFromRecord(GetGameInstance(), Member) ? 1 : 0;
	}
	UE_LOG(LogTemp, Log, TEXT("[PartySession] %d member(s) took their wheel pick from their worn-gear record (D-221)"), Pulled);
	return Pulled;
}

bool UPartySessionSubsystem::SetMemberActiveWeapon(int32 SlotIndex, const FGuid &WeaponId)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}
	Party->Members[SlotIndex].ActiveWeaponId = WeaponId;
	return true;
}

bool UPartySessionSubsystem::IsMemberAISeat(int32 SlotIndex) const
{
	const UParty *Party = GetLocalParty();
	return Party && Party->Members.IsValidIndex(SlotIndex) && Party->Members[SlotIndex].bAISeat;
}

bool UPartySessionSubsystem::SetMemberPlayerControlled(int32 SlotIndex, bool bPlayerControlled)
{
	// OBSOLETE (B-346): the AI seat is the one setting now.
	return SetMemberAISeat(SlotIndex, !bPlayerControlled);
}

bool UPartySessionSubsystem::IsMemberPlayerControlled(int32 SlotIndex) const
{
	// OBSOLETE (B-346).
	return !IsMemberAISeat(SlotIndex);
}

void UPartySessionSubsystem::SetLetAIFinish(bool bLetAIFinish)
{
	if (UParty *Party = GetLocalParty(); Party && Party->bLetAIFinish != bLetAIFinish)
	{
		Party->bLetAIFinish = bLetAIFinish;
		UE_LOG(LogTemp, Log, TEXT("[PartySession] When your fighters fall: %s"),
			   bLetAIFinish ? TEXT("let AI finish") : TEXT("take over"));
		OnPartyChanged.Broadcast(Party);
	}
}

bool UPartySessionSubsystem::GetLetAIFinish() const
{
	const UParty *Party = GetLocalParty();
	return Party && Party->bLetAIFinish;
}

void UPartySessionSubsystem::RebindLeader(APlayerController *Leader)
{
	UParty *Party = GetLocalParty();
	if (!Party)
	{
		return;
	}

	Party->SetLeader(Leader);
	if (Party->DisplayName.IsEmpty())
	{
		Party->DisplayName = MakeDefaultDisplayName(Leader);
	}
}

void UPartySessionSubsystem::SetMemberVitals(int32 SlotIndex, int32 HP, int32 EP)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] SetMemberVitals: invalid slot %d"), SlotIndex);
		return;
	}

	FPartyMember &Member = Party->Members[SlotIndex];
	Member.CurrentHP = HP;
	Member.CurrentEP = EP;
}

void UPartySessionSubsystem::SetMemberCarriedState(int32 SlotIndex, const FCarriedGearState &Gear, const FCarriedAbsorptionState &Absorption)
{
	UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] SetMemberCarriedState: invalid slot %d"), SlotIndex);
		return;
	}
	Party->Members[SlotIndex].CarriedGear = Gear;
	Party->Members[SlotIndex].CarriedAbsorption = Absorption;
}

const FPartyMember *UPartySessionSubsystem::GetMemberCarriedState(int32 SlotIndex) const
{
	const UParty *Party = GetLocalParty();
	return Party && Party->Members.IsValidIndex(SlotIndex) ? &Party->Members[SlotIndex] : nullptr;
}

int32 UPartySessionSubsystem::RefreshCarriedSocket(const FGuid &GearID, const FRuntimeAttachedItem &Attached, const FRuntimeAttachedItem &StoneSocket)
{
	UParty *Party = GetLocalParty();
	if (!Party || !GearID.IsValid())
	{
		return 0;
	}
	int32 Changed = 0;
	for (FPartyMember &Member : Party->Members)
	{
		for (FCarriedAttachment &Carried : Member.CarriedGear.Attachments)
		{
			if (Carried.GearID == GearID)
			{
				Carried.Attached = Attached;
				Carried.StoneSocket = StoneSocket;
				++Changed;
			}
		}
	}
	if (Changed > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[PartySession] %s: socket changed between fights, the carried copy follows it (CS-4)"), *GearID.ToString());
	}
	return Changed;
}

bool UPartySessionSubsystem::GetMemberVitals(int32 SlotIndex, int32 &OutHP, int32 &OutEP) const
{
	const UParty *Party = GetLocalParty();
	if (!Party || !Party->Members.IsValidIndex(SlotIndex))
	{
		return false;
	}

	const FPartyMember &Member = Party->Members[SlotIndex];
	if (!Member.HasCarriedVitals())
	{
		return false;
	}

	OutHP = Member.CurrentHP;
	OutEP = Member.CurrentEP;
	return true;
}

void UPartySessionSubsystem::SetAllMembersFull()
{
	UParty *Party = GetLocalParty();
	if (!Party)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] SetAllMembersFull with no local party"));
		return;
	}

	for (FPartyMember &Member : Party->Members)
	{
		SetMemberVitalsFull(Member);
		Member.CarriedGear = FCarriedGearState();
		Member.CarriedAbsorption = FCarriedAbsorptionState();
	}

	UE_LOG(LogTemp, Log, TEXT("[PartySession] Vitals seeded to full for %d member(s)"), Party->GetMemberCount());
}

void UPartySessionSubsystem::SetMemberVitalsFull(FPartyMember &Member, bool bKeepBrokenDarknessEP)
{
	Member.CurrentHP = PartyConstants::NO_CARRIED_VITALS;
	if (!bKeepBrokenDarknessEP || !Member.IsBrokenDarkness())
	{
		Member.CurrentEP = PartyConstants::NO_CARRIED_VITALS;
	}
}

int32 UPartySessionSubsystem::RestMembersWhere(TFunctionRef<bool(const FPartyMember &)> IsRested)
{
	UParty *Party = GetLocalParty();
	if (!Party)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] RestMembersWhere with no local party"));
		return 0;
	}
	int32 Rested = 0;
	int32 Revived = 0;
	for (FPartyMember &Member : Party->Members)
	{
		if (!Member.CharacterData || !IsRested(Member))
		{
			continue;
		}
		Revived += Member.IsFallen() ? 1 : 0;
		SetMemberVitalsFull(Member, /*bKeepBrokenDarknessEP=*/true);
		Member.CarriedGear = FCarriedGearState();
		Member.CarriedAbsorption = FCarriedAbsorptionState();
		++Rested;
	}
	UE_LOG(LogTemp, Log, TEXT("[PartySession] Rested %d member(s), %d revived"), Rested, Revived);
	if (Rested > 0)
	{
		OnPartyChanged.Broadcast(Party);
	}
	return Revived;
}

int32 UPartySessionSubsystem::ReviveFallenMembers()
{
	UParty *Party = GetLocalParty();
	if (!Party)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PartySession] ReviveFallenMembers with no local party"));
		return 0;
	}

	int32 RevivedCount = 0;
	for (FPartyMember &Member : Party->Members)
	{
		if (Member.IsFallen() && Member.CharacterData)
		{
			SetMemberVitalsFull(Member, /*bKeepBrokenDarknessEP=*/true);
			++RevivedCount;
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[PartySession] Revived %d fallen member(s)"), RevivedCount);
	if (RevivedCount > 0)
	{
		OnPartyChanged.Broadcast(Party);
	}
	return RevivedCount;
}

bool UPartySessionSubsystem::IsMemberFallen(int32 SlotIndex) const
{
	const UParty *Party = GetLocalParty();
	return Party && Party->Members.IsValidIndex(SlotIndex) && Party->Members[SlotIndex].IsFallen();
}

void UPartySessionSubsystem::ClearAllMemberVitals()
{
	UParty *Party = GetLocalParty();
	if (!Party)
	{
		return;
	}

	for (FPartyMember &Member : Party->Members)
	{
		Member.CurrentHP = PartyConstants::NO_CARRIED_VITALS;
		Member.CurrentEP = PartyConstants::NO_CARRIED_VITALS;
		Member.CarriedGear = FCarriedGearState();
		Member.CarriedAbsorption = FCarriedAbsorptionState();
		Member.RunStrain = 0.0f;  // Q-348b
	}

	UE_LOG(LogTemp, Log, TEXT("[PartySession] Carried vitals cleared for %d member(s)"), Party->GetMemberCount());
}

FString UPartySessionSubsystem::GetPartyStateString() const
{
	const UParty *Party = GetLocalParty();
	if (!Party)
	{
		return TEXT("[PartySession] No local party");
	}

	FString Out = FString::Printf(TEXT("[PartySession] '%s' - %d/%d member(s), leader %s\n"),
								  *Party->DisplayName.ToString(), Party->GetMemberCount(),
								  PartyConstants::MAX_PARTY_MEMBERS,
								  Party->Leader.IsValid() ? *Party->Leader->GetName() : TEXT("<stale>"));

	for (int32 SlotIndex = 0; SlotIndex < Party->Members.Num(); ++SlotIndex)
	{
		const FPartyMember &Member = Party->Members[SlotIndex];
		const FString MemberName = Member.CharacterData ? Member.CharacterData->Name : TEXT("<no data>");

		const FString Formation =
			Member.HasFormation()
				? FString::Printf(TEXT("%s/%d"), *CombatRowHelpers::GetRowName(Member.PreferredRow),
								  Member.PreferredColumn)
				: FString(TEXT("unplaced"));
		FString ControlLabel = SeatRules::GetSeatString(Member.bAISeat, Member.AISeatDifficulty);
		if (Member.bRunOnly)
		{
			ControlLabel += TEXT(", run only");
		}
		ControlLabel += FString::Printf(TEXT(" - member %s%s"), *Member.MemberId.ToString(EGuidFormats::Short),
										Member.bKeyedByMember ? TEXT(" (a copy: keyed by member)") : TEXT(""));
		const TCHAR *Control = *ControlLabel;

		if (!Member.HasCarriedVitals())
		{
			const int32 FallbackHP = Member.CharacterData ? Member.CharacterData->CalculateMaxHealth() : 0;
			const int32 FallbackEP = Member.CharacterData ? Member.GetShownEP(Member.CharacterData->CalculateMaxEnergy()) : 0;
			Out += FString::Printf(TEXT("  [%d] %s - no carry (falls back to HP %d / EP %d) - formation %s - %s\n"),
								   SlotIndex, *MemberName, FallbackHP, FallbackEP, *Formation, Control);
		}
		else
		{
			Out += FString::Printf(TEXT("  [%d] %s - carried HP %d / EP %d%s - formation %s - %s\n"),
								   SlotIndex, *MemberName, Member.CurrentHP, Member.CurrentEP,
								   Member.IsFallen() ? TEXT(" (FALLEN - sits out until revived)") : TEXT(""),
								   *Formation, Control);
		}
		if (Member.CarriedGear.bCarried)
		{
			FString Durabilities;
			for (const FCarriedAttachment &Attachment : Member.CarriedGear.Attachments)
			{
				Durabilities += Attachment.Attached.IsEmpty()
									? FString(TEXT(" empty"))
									: FString::Printf(TEXT(" %d"), Attachment.Attached.GetCurrentDurability());
			}
			Out += FString::Printf(TEXT("      carried crystals:%s%s\n"), *Durabilities,
								   Member.CarriedGear.bHasPrimaryEvolution
									   ? *FString::Printf(TEXT(" - evolution %d"), Member.CarriedGear.PrimaryEvolution.CurrentDurability)
									   : TEXT(""));
		}
		if (Member.CarriedAbsorption.bCarried)
		{
			Out += FString::Printf(TEXT("      carried absorption: %d stacks, overload %d EP\n"),
								   Member.CarriedAbsorption.AbsorptionStacks, Member.CarriedAbsorption.OverloadEP);
		}
	}
	for (const FPartyMember &Benched : Party->Bench)
	{
		// S-90: the id and the copy flag tell a B-360b copy from a doubled entry
		Out += FString::Printf(TEXT("  bench: %s [%s]%s - kept +%d/+%d/+%d (D-291)\n"), Benched.CharacterData ? *Benched.CharacterData->Name : TEXT("<no data>"),
							   *Benched.MemberId.ToString(EGuidFormats::Short), Benched.bKeyedByMember ? TEXT(" (a copy, B-360b)") : TEXT(""),
							   Benched.KeptMind, Benched.KeptBody, Benched.KeptSpirit);
	}
	Out += FString::Printf(TEXT("  When your fighters fall: %s\n"),
						   Party->bLetAIFinish ? TEXT("let AI finish") : TEXT("take over"));
	return Out;
}

void UPartySessionSubsystem::LogPartyState() const
{
	UE_LOG(LogTemp, Log, TEXT("%s"), *GetPartyStateString());
}

UCharacterData *UPartySessionSubsystem::ResolveCharacterData(const TSoftClassPtr<ACombatCharacter> &PawnClass)
{
	UClass *Loaded = PawnClass.LoadSynchronous();
	if (!Loaded)
	{
		return nullptr;
	}

	const ACombatCharacter *DefaultPawn = Loaded->GetDefaultObject<ACombatCharacter>();
	if (!DefaultPawn || !DefaultPawn->CharacterDataComponent)
	{
		return nullptr;
	}
	return DefaultPawn->CharacterDataComponent->CharacterData;
}

FText UPartySessionSubsystem::MakeDefaultDisplayName(const APlayerController *Leader)
{
	if (Leader && Leader->PlayerState)
	{
		const FString PlayerName = Leader->PlayerState->GetPlayerName();
		if (!PlayerName.IsEmpty())
		{
			return FText::Format(NSLOCTEXT("Party", "NamedPartyName", "{0}'s Party"),
								 FText::FromString(PlayerName));
		}
	}
	return NSLOCTEXT("Party", "DefaultPartyName", "Party");
}
