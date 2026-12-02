
#include "Trial/TrialRestSpot.h"

#include "Player/WoRPlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Merchant/MerchantData.h"
#include "Player/RunStateComponent.h"
#include "Trial/LevelDropPlacement.h"
#include "WoRGameNames.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Character/Forms/CharacterFormSubsystem.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Hub/HubHUDModel.h"
#include "UI/Hub/RestSpotWidget.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "TrialRestSpot"

namespace RestSpotConstants
{
	const TCHAR *const SHRINE_SALT = TEXT("PillarPointSeller");
}

bool WoRRestSpot::RestsMember(const FPartyMember &Member, const AWoRPlayerState *Presser, bool bPresserIsHost,
							  const TArray<const AWoRPlayerState *> &Players)
{
	const auto Claims = [&Member](const AWoRPlayerState *Player)
	{
		return Player && (Player->ClaimsMember(Member.MemberId) || Player->ClaimsCharacter(Member.CharacterData));
	};
	if (Claims(Presser))
	{
		return true;
	}
	return bPresserIsHost && !Players.ContainsByPredicate(Claims);
}

int32 WoRRestSpot::Rest(UWorld *World, FName RestSpotId, const AWoRPlayerState *Presser)
{
	UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	// D-103
	if (!Run || !Run->IsRunActive() || !PartySession || World->GetNetMode() == NM_Client)
	{
		return INDEX_NONE;
	}
	// Q-187d, D-043
	TArray<const AWoRPlayerState *> Players;
	if (const AGameStateBase *GameState = World->GetGameState())
	{
		for (const APlayerState *Player : GameState->PlayerArray)
		{
			Players.Add(Cast<AWoRPlayerState>(Player));
		}
	}
	const APlayerController *PresserPC = Presser ? Cast<APlayerController>(Presser->GetOwner()) : nullptr;
	const bool bPresserIsHost = !PresserPC || PresserPC->IsLocalController();
	const int32 Revived = Presser ? PartySession->RestMembersWhere([Presser, bPresserIsHost, &Players](const FPartyMember &Member)
														   { return RestsMember(Member, Presser, bPresserIsHost, Players); })
								  : PartySession->RestMembersWhere([](const FPartyMember &) { return true; });
	Run->NoteRestSpotUsed(RestSpotId);  // D-155
	GiveFreePoints(World, RestSpotId);
	if (bPresserIsHost)
	{
		Run->SetAtRestSpot(true);  // D-156
	}
	if (USaveSubsystem *Save = GI->GetSubsystem<USaveSubsystem>())
	{
		Save->SaveNow(World, true);
	}
	UE_LOG(LogWoR, Log, TEXT("[RestSpot] Rested at %s (%s): %d revived"), *RestSpotId.ToString(),
		   Presser ? *Presser->GetPlayerName() : TEXT("whole party"), Revived);
	return Revived;
}

bool WoRRestSpot::CanReviveHere(const UWorld *World)
{
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	return Run && Run->CanReviveEncounter(Run->GetLastRestSpot());
}

bool WoRRestSpot::ReviveMiniBoss(UWorld *World)
{
	UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const UTrialData *Trial = Run ? Run->GetActiveTrial() : nullptr;
	if (!Run || World->GetNetMode() == NM_Client || !Trial || Trial->Level.IsNull() || !Run->ReviveEncounter(Run->GetLastRestSpot()))
	{
		return false;
	}
	if (USaveSubsystem *Save = GI->GetSubsystem<USaveSubsystem>())
	{
		Save->SaveNow(World, true);
	}
	FTransform Stand;
	if (Run->GetRestStand(Stand))
	{
		Run->SetPendingReturnStand(Stand);
	}
	StepAway(World);
	Run->ReloadTrialLevel();
	return true;
}

void WoRRestSpot::StepAway(UWorld *World)
{
	UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	if (UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr)
	{
		Run->SetAtRestSpot(false);
	}
	if (UCharacterFormSubsystem *Forms = GI ? GI->GetSubsystem<UCharacterFormSubsystem>() : nullptr)
	{
		Forms->SetAtRestSpot(false);
	}
}

bool WoRRestSpot::CanExtractHere(const UWorld *World)
{
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (!Run || !Run->IsRunActive())
	{
		return false;
	}
	const ATrialRestSpot *Spot = FindRestingSpot(World);
	return Run->IsBeatenMiniBoss(Run->GetLastRestSpot()) || (Spot && Spot->GetService() == ERestService::Extract);
}

const ATrialRestSpot *WoRRestSpot::FindRestingSpot(const UWorld *World)
{
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const ATrialRestSpot *Spot = Run && Run->IsAtRestSpot() ? FindLastRestSpot(World) : nullptr;
	const APlayerController *Host = Spot ? World->GetFirstPlayerController() : nullptr;
	const APawn *HostPawn = Host ? Host->GetPawn() : nullptr;
	return Spot && (!HostPawn || Spot->IsWithinReach(HostPawn)) ? Spot : nullptr;
}

const ATrialRestSpot *WoRRestSpot::FindLastRestSpot(const UWorld *World)
{
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	return FindRestSpot(World, Run && Run->IsRunActive() ? Run->GetLastRestSpot() : NAME_None);
}

const ATrialRestSpot *WoRRestSpot::FindRestSpot(const UWorld *World, FName RestSpotId)
{
	if (!World || RestSpotId.IsNone())
	{
		return nullptr;
	}
	for (TActorIterator<ATrialRestSpot> It(World); It; ++It)
	{
		if (It->GetRestSpotId() == RestSpotId)
		{
			return *It;
		}
	}
	return nullptr;
}

bool WoRRestSpot::GetServiceVendor(ERestService Service, EMerchantType &OutVendor)
{
	switch (Service)
	{
	case ERestService::Blacksmith:
		OutVendor = EMerchantType::Blacksmith;
		return true;
	case ERestService::Spiritualist:
		OutVendor = EMerchantType::Spiritualist;
		return true;
	case ERestService::Jeweler:
		OutVendor = EMerchantType::Jeweler;
		return true;
	default:
		return false;
	}
}

// OBSOLETE (D-289, S-16): nothing reads the awake shrine now; delete after Crown's PIE pass.
int32 WoRRestSpot::PickShrineIndex(int32 RunSeed, int32 Count)
{
	return Count > 1 ? static_cast<int32>(HashCombine(GetTypeHash(RunSeed), FCrc::StrCrc32(RestSpotConstants::SHRINE_SALT)) % static_cast<uint32>(Count)) : 0;
}

const ATrialRestSpot *WoRRestSpot::FindAwakeShrine(const UWorld *World)
{
	const int32 RunSeed = World && URunStateComponent::GetActiveTrial(World) ? URunStateComponent::GetRunSeed(World) : 0;
	if (RunSeed == 0)
	{
		return nullptr;
	}
	TArray<const ATrialRestSpot *> Shrines;
	for (TActorIterator<ATrialRestSpot> It(World); It; ++It)
	{
		if (It->GetService() == ERestService::PillarShrine)
		{
			Shrines.Add(*It);
		}
	}
	Shrines.Sort([](const ATrialRestSpot &A, const ATrialRestSpot &B) { return A.GetRestSpotId().ToString() < B.GetRestSpotId().ToString(); });
	return Shrines.IsEmpty() ? nullptr : Shrines[PickShrineIndex(RunSeed, Shrines.Num())];
}

bool WoRRestSpot::SellsPointsHere(const UWorld *World)
{
	const ATrialRestSpot *Spot = FindRestingSpot(World);
	return Spot && !Spot->IsMiniBossSpot();  // D-289
}

int32 WoRRestSpot::GetPointPriceHere(const UWorld *World, const FPartyMember &Member)
{
	const ATrialRestSpot *Spot = FindRestingSpot(World);
	return Spot && Spot->IsRunStartSpot() ? RUN_START_SPOT_POINT_PRICE : WoRLevelDrops::GetPointPrice(World, Member, FOUND_SPOT_PRICE_SCALE);
}

FText WoRRestSpot::TryBuyPointHere(UWorld *World, const FPartyMember &Member, UCurrencyComponent *Wallet)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return LOCTEXT("HostBuys", "Only the host can buy for now.");
	}
	if (!SellsPointsHere(World))
	{
		return LOCTEXT("NoPointsHere", "No pillar points are sold here.");
	}
	const ATrialRestSpot *Spot = FindRestingSpot(World);
	UTrialRunSubsystem *Run = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const FName Key = UPoolSubsystem::GetCharacterKey(Member);
	if (!Spot->IsRunStartSpot())
	{
		return WoRLevelDrops::TryBuyPoint(World, Member, Wallet, FOUND_SPOT_PRICE_SCALE);
	}
	// D-289 (refined)
	if (!Run || Run->GetRunStartSpotBuys(Key) >= RUN_START_SPOT_POINTS_FOR_SALE)
	{
		return LOCTEXT("StartSpotSold", "This rest area's point is already bought.");
	}
	const FText Refusal = WoRLevelDrops::TryBuyPoint(World, Member, Wallet, 1, RUN_START_SPOT_POINT_PRICE);
	if (Refusal.IsEmpty())
	{
		Run->AddRunStartSpotBuy(Key);
	}
	return Refusal;
}

int32 WoRRestSpot::GiveFreePoints(UWorld *World, FName RestSpotId)
{
	UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	const UParty *Party = PartySession ? PartySession->GetLocalParty() : nullptr;
	const ATrialRestSpot *Spot = FindRestSpot(World, RestSpotId);
	const bool bGives = (Run && Run->IsBeatenMiniBoss(RestSpotId)) || (Spot && Spot->IsRunStartSpot());
	if (!Party || !Run || !Run->IsRunActive() || World->GetNetMode() == NM_Client || !bGives || !Run->ClaimFreePoints(RestSpotId))
	{
		return 0;
	}
	int32 Given = 0;
	for (const FPartyMember &Member : Party->Members)
	{
		if (Member.CharacterData)
		{
			Run->AddUnspentLevels(UPoolSubsystem::GetCharacterKey(Member), FREE_POINTS_PER_MEMBER);
			++Given;
		}
	}
	UE_LOG(LogWoR, Log, TEXT("[RestSpot] First rest at %s (%s): %d member(s) get %d free point(s) to place (D-289)"), *RestSpotId.ToString(),
		   Spot && Spot->IsRunStartSpot() ? TEXT("the starting rest area") : TEXT("where a mini-boss fell"), Given, FREE_POINTS_PER_MEMBER);
	return Given;
}

FString WoRRestSpot::GetRestSpotsString(const UWorld *World)
{
	TArray<FString> Lines;
	if (World)
	{
		const ATrialRestSpot *Last = FindLastRestSpot(World);
		for (TActorIterator<ATrialRestSpot> It(World); It; ++It)
		{
			// D-289
			Lines.Add(FString::Printf(TEXT("%s: %s%s%s at %s"), *It->GetRestSpotId().ToString(),
									  *StaticEnum<ERestService>()->GetNameStringByValue(static_cast<int64>(It->GetService())),
									  It->IsMiniBossSpot()	  ? TEXT(" (a free point each, first rest)")
									  : It->IsRunStartSpot() ? TEXT(" (run start: a free point each, one more sold)")
															 : TEXT(" (sells points x2)"),
									  *It == Last ? TEXT(" (last rested here)") : TEXT(""),
									  *It->GetActorLocation().ToCompactString()));
		}
	}
	return FString::Printf(TEXT("[RestSpot] %d placed: %s; extract here: %s; points sold here: %s"), Lines.Num(),
						   Lines.IsEmpty() ? TEXT("none") : *FString::Join(Lines, TEXT(" | ")), CanExtractHere(World) ? TEXT("yes") : TEXT("no"),
						   SellsPointsHere(World) ? TEXT("yes") : TEXT("no"));
}

bool WoRRestSpot::LeaveRun(UWorld *World)
{
	UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (!Run || !Run->IsRunActive() || World->GetNetMode() == NM_Client)
	{
		return false;
	}
	if (!CanExtractHere(World))
	{
		UE_LOG(LogWoR, Log, TEXT("[RestSpot] Extract refused: rest spot %s is not one a beaten boss left (D-186) nor V's (D-214)"), *Run->GetLastRestSpot().ToString());
		return false;
	}
	Run->LeaveRunEarly();
	return true;
}

FText WoRRestSpot::GetLeaveConfirmText()
{
	// ER-65d (D-189): boss beaten full, extract half, out of wipes a quarter
	return LOCTEXT("ExtractConfirm", "Extract? You keep half of what you earned. Full rewards only for finishing the trial; falling in battle keeps a quarter.");
}

void ATrialRestSpot::Interact(APawn *Pawn)
{
	const AWoRPlayerState *Presser = Pawn ? Pawn->GetPlayerState<AWoRPlayerState>() : nullptr;
	if (WoRRestSpot::Rest(GetWorld(), GetRestSpotId(), Presser) == INDEX_NONE)
	{
		return;
	}
	if (UTrialRunSubsystem *Run = Pawn ? GetTrialRun() : nullptr)
	{
		Run->NoteRestStand(Pawn->GetActorTransform());
	}
	// OBSOLETE (S-52): the field toast showed through behind the rest menu, which already says "The party is restored."
	// ShowMessageTo(Pawn, LOCTEXT("Rested", "The party is restored."));
	APlayerController *PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (PC && PC->IsLocalController())
	{
		URestSpotWidget::Open(PC);
	}
	else if (AWoRPlayerState *Player = PC ? PC->GetPlayerState<AWoRPlayerState>() : nullptr)
	{
		Player->Client_OpenRestMenu(WoRRestSpot::CanReviveHere(GetWorld()), WoRRestSpot::GetNextRevivalNumber(GetWorld()),
									WoRRestSpot::GetReviveOpponentName(GetWorld()));
	}
	RefreshHint();
}

int32 WoRRestSpot::GetNextRevivalNumber(const UWorld *World)
{
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UTrialRunSubsystem *Run = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	return Run ? Run->GetEncounterRevivals(Run->GetLastRestSpot()) + 1 : 0;
}

FText WoRRestSpot::GetReviveOpponentName(const UWorld *World)
{
	const ATrialRestSpot *Spot = FindLastRestSpot(World);
	return Spot && !Spot->GetOpponentName().IsEmpty() ? Spot->GetOpponentName() : LOCTEXT("ReviveOpponentUnnamed", "opponent");
}

FText WoRRestSpot::MakeReviveRowText(const FText &OpponentName, int32 RevivalNumber)
{
	return FText::Format(LOCTEXT("ReviveRow", "Revive the {0} ({1} of {2})"), OpponentName, FText::AsNumber(RevivalNumber),
						 FText::AsNumber(MiniBossRevival::MAX_REVIVALS));
}

ATrialRestSpot *ATrialRestSpot::SpawnForMiniBoss(UWorld *World, const FTransform &Where, FName EncounterId, const FText &InOpponentName)
{
	if (!World || EncounterId.IsNone())
	{
		return nullptr;
	}
	ATrialRestSpot *Spot = World->SpawnActorDeferred<ATrialRestSpot>(ATrialRestSpot::StaticClass(), Where, nullptr, nullptr,
																	 ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Spot)
	{
		return nullptr;
	}
	Spot->MiniBossEncounterId = EncounterId;
	Spot->OpponentName = InOpponentName;
	Spot->FinishSpawning(Where);
	UE_LOG(LogWoR, Log, TEXT("[RestSpot] A rest spot where mini-boss %s (%s) fell"), *EncounterId.ToString(), *InOpponentName.ToString());
	return Spot;
}

FString ATrialRestSpot::GetHintText() const
{
	return WoRHubHUD::FormatPromptLine(GetPrompt()).ToString();  // D-213
}

FInteractPrompt ATrialRestSpot::GetPrompt() const
{
	return FInteractPrompt(EInteractVerb::Rest, WoRGameNames::GetRestServiceName(GetService()));
}

void ATrialRestSpot::SetService(ERestService InService)
{
	Service = InService;
	RefreshHint();
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GTrialPrintRestSpotsCommand(
	TEXT("wor.Trial.PrintRestSpots"),
	TEXT("B-502: the rest spots placed in this level (service, where, which shrine sells points this run) and what the last rested one offers."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		UE_LOG(LogWoR, Display, TEXT("%s"), *WoRRestSpot::GetRestSpotsString(World));
	}));

static FAutoConsoleCommandWithWorldAndArgs GTrialSetRestServiceCommand(
	TEXT("wor.Trial.SetRestService"),
	TEXT("B-502 DEBUG: wor.Trial.SetRestService <none|anvil|tree|pedestal|shrine|v>: gives the rest spot nearest the player that service, for a PIE "
		 "check before the services are set in the trial maps. Not saved; the host's machine only."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString> &Args, UWorld *World)
	{
		static const TMap<FString, ERestService> Names = {{TEXT("none"), ERestService::None}, {TEXT("anvil"), ERestService::Blacksmith},
														  {TEXT("tree"), ERestService::Spiritualist}, {TEXT("pedestal"), ERestService::Jeweler},
														  {TEXT("shrine"), ERestService::PillarShrine}, {TEXT("v"), ERestService::Extract}};
		const ERestService *Wanted = Args.Num() > 0 ? Names.Find(Args[0].ToLower()) : nullptr;
		const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
		const APawn *Pawn = PC ? PC->GetPawn() : nullptr;
		ATrialRestSpot *Nearest = nullptr;
		if (Wanted && Pawn)
		{
			for (TActorIterator<ATrialRestSpot> It(World); It; ++It)
			{
				if (!Nearest || FVector::DistSquared(It->GetActorLocation(), Pawn->GetActorLocation()) <
									FVector::DistSquared(Nearest->GetActorLocation(), Pawn->GetActorLocation()))
				{
					Nearest = *It;
				}
			}
		}
		if (!Nearest)
		{
			UE_LOG(LogWoR, Warning, TEXT("[RestSpot] wor.Trial.SetRestService <none|anvil|tree|pedestal|shrine|v>: needs a service, a pawn and a rest spot in the level"));
			return;
		}
		Nearest->SetService(*Wanted);
		UE_LOG(LogWoR, Display, TEXT("%s"), *WoRRestSpot::GetRestSpotsString(World));
	}));
#endif

static FAutoConsoleCommandWithWorld GTrialRestCommand(
	TEXT("wor.Trial.Rest"),
	TEXT("B-187: rest the party as at a rest spot (full HP / EP, the fallen revived, the last rest spot noted) and open the rest menu."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		const int32 Revived = WoRRestSpot::Rest(World, TEXT("ConsoleRest"));
		if (Revived == INDEX_NONE)
		{
			UE_LOG(LogWoR, Display, TEXT("[RestSpot] wor.Trial.Rest: no run"));
			return;
		}
		URestSpotWidget::Open(World->GetFirstPlayerController());
	}));

#undef LOCTEXT_NAMESPACE
