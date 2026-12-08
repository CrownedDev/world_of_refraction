
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/CombatPresentationComponent.h"
#include "Combat/CombatConstants.h"
#include "Combat/Defense/GuardRules.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "GameFramework/Pawn.h"
#include "Character/CharacterDataComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "HAL/PlatformTime.h"
#include "WoRLog.h"
#include "WoRGameNames.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Combat/CombatAnimInstance.h"
#include "Character/CharacterData.h"
#include "Loadout/LoadoutComponent.h"
#include "Combat/CombatControl.h"
#include "Character/CosmeticsData.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	/** S-41: a window closed because the same defender's window opens again (the spell's per-impact reopen). */
	const TCHAR *const CLOSE_REASON_REOPENED = TEXT("reopened");
}

void UDefenseSystem::Initialize(FSubsystemCollectionBase &Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogTemp, Log, TEXT("[DefenseSystem] Initialized"));
}

void UDefenseSystem::Deinitialize()
{
	ResetForCombat();
	Super::Deinitialize();
}

void UDefenseSystem::ResetForCombat()
{
	if (UWorld *World = GetWorld())
	{
		for (auto &Pair : WindowTimerHandles)
		{
			World->GetTimerManager().ClearTimer(Pair.Value);
		}
	}

	if (ActiveDefenseStates.Num() > 0)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[DefenseSystem] Reset: dropped %d open defense window(s)"), ActiveDefenseStates.Num());
	}
	ActiveDefenseStates.Empty();
	WindowTimerHandles.Empty();
	if (UWorld *World = GetWorld())
	{
		for (auto &Pair : MissedImpacts)
		{
			World->GetTimerManager().ClearTimer(Pair.Value.Timer);
		}
	}
	MissedImpacts.Empty();
}

void UDefenseSystem::OpenDefenseWindow(
	AActor *Attacker,
	AActor *Defender,
	float AttackSize,
	int32 BaseDamage,
	float WindowDuration,
	bool bManualClose)
{
	if (!Defender)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefenseSystem] Cannot open window - null defender"));
		return;
	}

	if (ActiveDefenseStates.Contains(Defender))
	{
		CloseWindow(Defender, CLOSE_REASON_REOPENED);
	}

	FDefenseState State;
	State.Defender = Defender;
	State.Attacker = Attacker;
	State.bWindowOpen = true;
	State.AttackSize = AttackSize;
	State.BaseDamage = BaseDamage;
	State.DefenseChosen = EDefenseType::None;
	State.DodgeDirection = EDefenseDirection::None;
	State.WindowOpenTime = GetDefenseClockSeconds(this);
	State.WindowId = ++NextWindowId;
	State.WindowOpenRealTime = FPlatformTime::Seconds();
	State.WindowDuration = WindowDuration > 0.0f ? WindowDuration : DefaultWindowDuration;
	State.bInputReceived = false;
	State.bCountBasedClose = bManualClose;

	ActiveDefenseStates.Add(Defender, State);

	const float CloseTimerDuration = bManualClose ? MaxWindowDuration : State.WindowDuration;

	FTimerHandle TimerHandle;
	FTimerDelegate TimerDelegate;
	TimerDelegate.BindUObject(this, &UDefenseSystem::OnWindowTimerExpired, Defender);

	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			TimerHandle,
			TimerDelegate,
			CloseTimerDuration,
			false);

		WindowTimerHandles.Add(Defender, TimerHandle);
	}

	OnDefenseWindowOpened.Broadcast(Defender, AttackSize, State.WindowDuration);

	UE_LOG(LogWoRCombat, Log, TEXT("[DefenseSystem] Window #%d open: %s attacks %s (Size: %.1f, Damage: %d, Reaction: %.2fs); %s timer %.2fs set at game %.2fs"),
		   State.WindowId, *GetNameSafe(Attacker), *Defender->GetName(), AttackSize, BaseDamage, State.WindowDuration,
		   bManualClose ? TEXT("count-based, failsafe") : TEXT("close"), CloseTimerDuration, State.WindowOpenTime);
}

FDefenseResult UDefenseSystem::CloseDefenseWindow(AActor *Defender)
{
	return CloseWindow(Defender, TEXT("by the action"));
}

bool UDefenseSystem::MakeWindowCountBased(AActor *Defender)
{
	FDefenseState *State = Defender ? ActiveDefenseStates.Find(Defender) : nullptr;
	UWorld *World = GetWorld();
	if (!State || !World)
	{
		return false;
	}
	State->bCountBasedClose = true;
	FTimerHandle &TimerHandle = WindowTimerHandles.FindOrAdd(Defender);
	World->GetTimerManager().SetTimer(TimerHandle, FTimerDelegate::CreateUObject(this, &UDefenseSystem::OnWindowTimerExpired, Defender),
									  MaxWindowDuration, false);
	UE_LOG(LogWoRCombat, Log, TEXT("[DefenseSystem] Window #%d on %s now closes by count; failsafe timer %.2fs"), State->WindowId,
		   *Defender->GetName(), MaxWindowDuration);
	return true;
}

FDefenseResult UDefenseSystem::CloseWindow(AActor *Defender, const TCHAR *Reason)
{
	FDefenseResult Result;

	if (!Defender)
	{
		return Result;
	}

	FDefenseState *StatePtr = ActiveDefenseStates.Find(Defender);
	if (!StatePtr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefenseSystem] No active defense window for %s"),
			   *Defender->GetName());
		return Result;
	}

	FDefenseState State = *StatePtr;
	ActiveDefenseStates.Remove(Defender);

	bool bTimerCleared = false;
	if (FTimerHandle *TimerHandle = WindowTimerHandles.Find(Defender))
	{
		if (UWorld *World = GetWorld())
		{
			bTimerCleared = World->GetTimerManager().IsTimerActive(*TimerHandle);
			World->GetTimerManager().ClearTimer(*TimerHandle);
		}
		WindowTimerHandles.Remove(Defender);
	}
	// S-41: both clocks, so a slowed game clock (an unfocused, throttled editor) shows apart from a stuck window.
	const double OpenGameSeconds = GetDefenseClockSeconds(this) - State.WindowOpenTime;
	const double OpenRealSeconds = FPlatformTime::Seconds() - State.WindowOpenRealTime;
	const TCHAR *TimerState = bTimerCleared ? TEXT("cleared") : TEXT("already done");
	if (FCString::Strcmp(Reason, CLOSE_REASON_REOPENED) == 0)
	{
		// the reopen logs its own line (spell path); this one only on Verbose
		UE_LOG(LogWoRCombat, Verbose, TEXT("[DefenseSystem] Window #%d closed (%s) for %s after %.2fs game / %.2fs real; timer %s"),
			   State.WindowId, Reason, *Defender->GetName(), OpenGameSeconds, OpenRealSeconds, TimerState);
	}
	else
	{
		UE_LOG(LogWoRCombat, Log, TEXT("[DefenseSystem] Window #%d closed (%s) for %s after %.2fs game / %.2fs real; timer %s"),
			   State.WindowId, Reason, *Defender->GetName(), OpenGameSeconds, OpenRealSeconds, TimerState);
	}

	Result = CalculateDefenseResult(
		State.BaseDamage,
		State.DefenseChosen,
		State.bInputReceived);

	Result.bWasInWindow = State.bInputReceived;

	// D-087
	if (!State.bCountBasedClose && Result.bSuccess && State.DefenseChosen == EDefenseType::Parry && Result.ReflectedDamage > 0)
	{
		if (State.Attacker.IsValid())
		{
			ApplyReflectedDamage(State.Attacker.Get(), Result.ReflectedDamage);
			OnParryReflect.Broadcast(Defender, State.Attacker.Get(), Result.ReflectedDamage);
		}
	}

	OnDefenseWindowClosed.Broadcast(Defender, Result);

	// S-84: a count-based window's hits each took their own matched input at impact; the close's number is only for hits left
	UE_LOG(LogTemp, Verbose, TEXT("[DefenseSystem] Defense window closed for %s - Type: %d, Success: %s, Damage: %d → %d%s"),
		   *Defender->GetName(),
		   static_cast<int32>(State.DefenseChosen),
		   Result.bSuccess ? TEXT("Yes") : TEXT("No"),
		   State.BaseDamage,
		   Result.FinalDamage,
		   State.bCountBasedClose ? TEXT(" (only for hits not landed yet; each landed hit used its own guard)") : TEXT(""));

	return Result;
}

void UDefenseSystem::SubmitDefenseInput(AActor *Defender, EDefenseType DefenseType, EDefenseDirection Direction, double InputTime)
{
	if (!Defender)
	{
		return;
	}
	DefenseType = GuardRules::Normalize(DefenseType);  // D-084
	const double PressTime = (InputTime != 0.0) ? InputTime : GetDefenseClockSeconds(this);

	// S-118: a press just after an undefended impact is that impact's Too late, and counts for nothing else
	if (TakeLatePress(Defender, PressTime))
	{
		PlayDefenseAnimation(Defender, DefenseType, Direction);
		OnDefenseInputReceived.Broadcast(Defender, DefenseType, Direction);
		return;
	}

	FDefenseState *StatePtr = ActiveDefenseStates.Find(Defender);
	if (!StatePtr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefenseSystem] No active defense window for %s - input ignored"),
			   *Defender->GetName());
		return;
	}

	if (!StatePtr->bWindowOpen)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefenseSystem] Defense window not open for %s - input ignored"),
			   *Defender->GetName());
		return;
	}

	if (DefenseType == EDefenseType::Dodge)
	{
		if (Direction != EDefenseDirection::Left && Direction != EDefenseDirection::Right)
		{
			UE_LOG(LogTemp, Warning, TEXT("[DefenseSystem] Dodge requires Left or Right direction"));
			Direction = EDefenseDirection::Left;
		}
	}

	FTimestampedDefenseInput Entry;
	Entry.Type = DefenseType;
	Entry.Direction = Direction;
	Entry.InputTime = PressTime;
	Entry.bConsumed = false;
	StatePtr->InputBuffer.Add(Entry);

	if (!StatePtr->bInputReceived)
	{
		StatePtr->DefenseChosen = DefenseType;
		StatePtr->DodgeDirection = Direction;
		StatePtr->bInputReceived = true;
	}

	PlayDefenseAnimation(Defender, DefenseType, Direction);

	OnDefenseInputReceived.Broadcast(Defender, DefenseType, Direction);

	UE_LOG(LogTemp, Verbose, TEXT("[DefenseSystem] Defense input buffered: %s chose %d (Direction: %d, BufferSize: %d)"),
		   *Defender->GetName(),
		   static_cast<int32>(DefenseType),
		   static_cast<int32>(Direction),
		   StatePtr->InputBuffer.Num());
}

bool UDefenseSystem::IsDefenseWindowOpen(AActor *Defender) const
{
	if (!Defender)
	{
		return false;
	}

	const FDefenseState *StatePtr = ActiveDefenseStates.Find(Defender);
	return StatePtr && StatePtr->bWindowOpen;
}

AActor *UDefenseSystem::GetActiveDefenderForLocalPlayer() const
{
	for (const TPair<TWeakObjectPtr<AActor>, FDefenseState> &Pair : ActiveDefenseStates)
	{
		if (!Pair.Value.bWindowOpen)
		{
			continue;
		}

		AActor *Defender = Pair.Key.Get();
		if (!Defender)
		{
			continue;
		}

		const APawn *Pawn = Cast<APawn>(Defender);
		if (Pawn && CombatControl::IsPlayerDriven(Pawn))
		{
			return Defender;
		}
	}

	return nullptr;
}

AActor *UDefenseSystem::GetDefenderForPress() const
{
	if (AActor *Defender = GetActiveDefenderForLocalPlayer())
	{
		return Defender;
	}
	// S-118: just after the last impact the window may be closed, but a late press still shows Too late
	for (const TPair<TWeakObjectPtr<AActor>, FMissedImpact> &Pair : MissedImpacts)
	{
		const APawn *Pawn = Cast<APawn>(Pair.Key.Get());
		if (Pawn && CombatControl::IsPlayerDriven(Pawn))
		{
			return Pair.Key.Get();
		}
	}
	return nullptr;
}

FDefenseInputMatch UDefenseSystem::MatchAndConsumeInput(AActor *Defender, double ImpactTime, EActionType AttackType,
														const FDefenseDifficultyTriple &Difficulty)
{
	FDefenseInputMatch Match;

	if (!Defender)
	{
		return Match;
	}

	FDefenseState *StatePtr = ActiveDefenseStates.Find(Defender);
	if (!StatePtr)
	{
		return Match;
	}

	const float EffectiveWindow = GetEffectiveDefenseInputWindow(Defender, StatePtr->Attacker.Get(), AttackType);

	auto TypeTier = [&Difficulty](EDefenseType Type) -> EDefenseDifficulty
	{
		return (Type == EDefenseType::Parry) ? Difficulty.Parry :
			   (Type == EDefenseType::Dodge) ? Difficulty.Dodge :
			   (Type == EDefenseType::Block) ? Difficulty.Block :
											   EDefenseDifficulty::Easy;
	};
	auto TypeMult = [&TypeTier](EDefenseType Type) -> float
	{
		return DefenseDifficultyMultiplier(TypeTier(Type));
	};

	// S-132 (Q-132): one attempt per impact. The first press in its window decides and every other press in that window is
	// used up with it; any press before the window makes the impact Too early, even with a later press in the window (mashing
	// loses the impact).
	int32 BestIndex = INDEX_NONE;
	double BestInputTime = TNumericLimits<double>::Max();
	TArray<int32, TInlineAllocator<4>> InWindow;
	// S-118: a press before this impact's window is Too early for it; one before even the Easy window (the widest any impact of
	// this attack gets) can match no later impact either, so it is used up
	const double WidestWindow = FMath::Max(CombatConstants::MINIMUM_DEFENSE_WINDOW, EffectiveWindow * CombatConstants::DEFENSE_DIFFICULTY_EASY);
	TArray<int32, TInlineAllocator<4>> PastEveryWindow;
	bool bAnyEarly = false;
	double LatestEarlyDelta = 0.0;
	for (int32 i = 0; i < StatePtr->InputBuffer.Num(); ++i)
	{
		const FTimestampedDefenseInput &Entry = StatePtr->InputBuffer[i];
		if (Entry.bConsumed)
		{
			continue;
		}

		const EDefenseDifficulty Tier = TypeTier(Entry.Type);
		const float Mult = DefenseDifficultyMultiplier(Tier);
		const float Floor = (Tier == EDefenseDifficulty::Impossible)
								? CombatConstants::IMPOSSIBLE_WINDOW_FLOOR
								: CombatConstants::MINIMUM_DEFENSE_WINDOW;
		const float BeforeWindow = FMath::Max(Floor, EffectiveWindow * Mult);
		const float AfterWindow = CombatConstants::DEFENSE_AFTER_GRACE_SECONDS * Mult;

		const double Delta = ImpactTime - Entry.InputTime;
		if (Delta > BeforeWindow)
		{
			LatestEarlyDelta = bAnyEarly ? FMath::Min(LatestEarlyDelta, Delta) : Delta;
			bAnyEarly = true;
			if (Delta > WidestWindow)
			{
				PastEveryWindow.Add(i);
			}
			continue;
		}
		if (Delta < -static_cast<double>(AfterWindow))
		{
			continue;
		}

		InWindow.Add(i);
		if (Entry.InputTime < BestInputTime)
		{
			BestInputTime = Entry.InputTime;
			BestIndex = i;
		}
	}

	for (const int32 Early : PastEveryWindow)
	{
		StatePtr->InputBuffer[Early].bConsumed = true;
	}
	for (const int32 Pressed : InWindow)
	{
		StatePtr->InputBuffer[Pressed].bConsumed = true;
	}
	if (BestIndex == INDEX_NONE || bAnyEarly)
	{
		Match.bTooEarly = bAnyEarly;
		Match.TimingSeconds = static_cast<float>(LatestEarlyDelta);
		return Match;
	}

	FTimestampedDefenseInput &Hit = StatePtr->InputBuffer[BestIndex];
	Hit.bConsumed = true;

	const double Delta = ImpactTime - Hit.InputTime;
	Match.bMatched = true;
	Match.TimingSeconds = static_cast<float>(Delta);
	Match.Type = Hit.Type;
	Match.Direction = Hit.Direction;

	const float PerfectBand = PerfectThreshold * TypeMult(Hit.Type);
	Match.bPerfect = (FMath::Abs(Delta) <= static_cast<double>(PerfectBand));

	UE_LOG(LogTemp, Verbose, TEXT("[DefenseSystem] Impact matched for %s — Type: %d, Delta: %.3fs, %s"),
		   *Defender->GetName(), static_cast<int32>(Match.Type), Delta,
		   Match.bPerfect ? TEXT("PERFECT") : TEXT("normal"));

	return Match;
}

EDefenseAttemptResult UDefenseSystem::ClassifyAttempt(const FDefenseInputMatch &Match, EDefenseType FinalType, bool bFinalSuccess)
{
	if (bFinalSuccess && FinalType == EDefenseType::Dodge)
	{
		return EDefenseAttemptResult::Dodge;
	}
	if (bFinalSuccess && (FinalType == EDefenseType::Block || FinalType == EDefenseType::Parry))
	{
		return Match.bPerfect ? EDefenseAttemptResult::PerfectGuard : EDefenseAttemptResult::Guard;
	}
	return Match.bTooEarly ? EDefenseAttemptResult::TooEarly : EDefenseAttemptResult::NoDefence;
}

void UDefenseSystem::ReportImpactAttempt(AActor *Defender, AActor *Attacker, int32 ImpactIndex, double ImpactTime,
										 EDefenseAttemptResult Result, float TimingSeconds)
{
	if (!Defender)
	{
		return;
	}
	ResolveMissedImpact(Defender);  // an older miss still waiting ends as No defence before this impact's result
	if (Result != EDefenseAttemptResult::NoDefence)
	{
		AnnounceAttempt(Defender, Attacker, ImpactIndex, Result, TimingSeconds);
		return;
	}
	FMissedImpact &Miss = MissedImpacts.Add(Defender);
	Miss.Attacker = Attacker;
	Miss.ImpactIndex = ImpactIndex;
	Miss.ImpactTime = ImpactTime;
	if (UWorld *World = GetWorld())
	{
		const TWeakObjectPtr<AActor> WeakDefender(Defender);
		World->GetTimerManager().SetTimer(Miss.Timer, FTimerDelegate::CreateWeakLambda(this, [this, WeakDefender]()
										  {
											  if (!WeakDefender.IsValid())
											  {
												  MissedImpacts.Remove(WeakDefender);  // a defender gone before its miss ended
												  return;
											  }
											  ResolveMissedImpact(WeakDefender.Get());
										  }),
										  CombatConstants::DEFENSE_TOO_LATE_SECONDS, false);
	}
}

void UDefenseSystem::ResolveMissedImpact(AActor *Defender)
{
	FMissedImpact Miss;
	if (!Defender || !MissedImpacts.RemoveAndCopyValue(Defender, Miss))
	{
		return;
	}
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(Miss.Timer);
	}
	AnnounceAttempt(Defender, Miss.Attacker.Get(), Miss.ImpactIndex, EDefenseAttemptResult::NoDefence, 0.0f);
}

bool UDefenseSystem::HasMissedImpactWaiting(const AActor *Defender) const
{
	return Defender && MissedImpacts.Contains(Defender);
}

bool UDefenseSystem::TakeLatePress(AActor *Defender, double PressTime)
{
	const FMissedImpact *Miss = MissedImpacts.Find(Defender);
	if (!Miss)
	{
		return false;
	}
	const double SinceImpact = PressTime - Miss->ImpactTime;
	if (SinceImpact > CombatConstants::DEFENSE_TOO_LATE_SECONDS)
	{
		ResolveMissedImpact(Defender);
		return false;
	}
	if (SinceImpact < 0.0)
	{
		return false;
	}
	FMissedImpact Late;
	MissedImpacts.RemoveAndCopyValue(Defender, Late);
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(Late.Timer);
	}
	AnnounceAttempt(Defender, Late.Attacker.Get(), Late.ImpactIndex, EDefenseAttemptResult::TooLate, static_cast<float>(-SinceImpact));
	return true;
}

void UDefenseSystem::AnnounceAttempt(AActor *Defender, AActor *Attacker, int32 ImpactIndex, EDefenseAttemptResult Result, float TimingSeconds)
{
	UE_LOG(LogTemp, Log, TEXT("[Defense] impact %d on %s from %s: %s (%+.3f s before the impact)"), ImpactIndex, *GetNameSafe(Defender),
		   *GetNameSafe(Attacker), *GetShownAttemptName(Defender, Result).ToString(), TimingSeconds);  // S-118b: the shown word
	OnDefenseAttemptResolved.Broadcast(Defender, Attacker, Result, ImpactIndex, TimingSeconds);
}

FText UDefenseSystem::GetShownAttemptName(AActor *Defender, EDefenseAttemptResult Result) const
{
	const USkillEffectManager *Effects = Result == EDefenseAttemptResult::NoDefence ? WoRFight::Get<USkillEffectManager>(this) : nullptr;
	const bool bHoldsDefend = Effects && Effects->HasEffectByID(Defender, CombatConstants::DEFEND_EFFECT_ID);
	return bHoldsDefend ? WoRGameNames::GetGuardingName() : WoRGameNames::GetDefenseAttemptName(Result);
}

void UDefenseSystem::ApplyParryReflect(AActor *Attacker, AActor *Defender, int32 ReflectedDamage)
{
	if (!Attacker || ReflectedDamage <= 0)
	{
		return;
	}

	ApplyReflectedDamage(Attacker, ReflectedDamage);
	OnParryReflect.Broadcast(Defender, Attacker, ReflectedDamage);
}

FDefenseState UDefenseSystem::GetDefenseState(AActor *Defender) const
{
	if (!Defender)
	{
		return FDefenseState();
	}

	const FDefenseState *StatePtr = ActiveDefenseStates.Find(Defender);
	return StatePtr ? *StatePtr : FDefenseState();
}

float UDefenseSystem::GetRemainingWindowTime(AActor *Defender) const
{
	if (!Defender)
	{
		return 0.0f;
	}

	const FDefenseState *StatePtr = ActiveDefenseStates.Find(Defender);
	if (!StatePtr || !StatePtr->bWindowOpen)
	{
		return 0.0f;
	}

	double Elapsed = GetDefenseClockSeconds(this) - StatePtr->WindowOpenTime;
	float Remaining = StatePtr->WindowDuration - static_cast<float>(Elapsed);
	return FMath::Max(0.0f, Remaining);
}

double UDefenseSystem::GetDefenseClockSeconds(const UObject *WorldContext)
{
	const UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetTimeSeconds() : 0.0;
}

float UDefenseSystem::GetEffectiveDefenseInputWindow(AActor *Defender, AActor *Attacker, EActionType AttackType) const
{
	float Window = DefenseInputWindow;

	UCharacterDataComponent *DefComp = GetCharacterDataComponent(Defender);
	if (DefComp && DefComp->CharacterData)
	{
		float ReflexTerm = DefComp->CharacterData->CalculateReflexWindowBonus();
		ReflexTerm *= DefComp->ReflexWindowGearFactor();
		Window += FMath::Min(ReflexTerm, CombatConstants::WINDOW_GEAR_CEILING_SECONDS);
	}

	UCharacterDataComponent *AtkComp = GetCharacterDataComponent(Attacker);
	if (AtkComp && AtkComp->CharacterData)
	{
		float SpeedTerm = AtkComp->CharacterData->CalculateSpeedWindowPenalty(AttackType);
		SpeedTerm *= AtkComp->SpeedWindowGearFactor(AttackType);
		Window -= FMath::Min(SpeedTerm, CombatConstants::WINDOW_GEAR_CEILING_SECONDS);
	}

	return FMath::Max(CombatConstants::MINIMUM_DEFENSE_WINDOW, Window);
}

FDefenseResult UDefenseSystem::CalculateDefenseResult(
	int32 BaseDamage,
	EDefenseType DefenseType,
	bool bDefenseSuccessful,
	bool bPerfect)
{
	DefenseType = GuardRules::Normalize(DefenseType);
	FDefenseResult Result;
	Result.DefenseType = DefenseType;
	Result.FinalDamage = BaseDamage;
	Result.ReflectedDamage = 0;
	Result.bSuccess = false;

	if (DefenseType == EDefenseType::None || !bDefenseSuccessful)
	{
		Result.FailureReason = TEXT("No defense or missed timing");
		return Result;
	}

	switch (DefenseType)
	{
	case EDefenseType::Block:
		// D-084, Q-168, D-087
		Result.bSuccess = true;
		Result.FinalDamage = FMath::RoundToInt(BaseDamage * (1.0f - (bPerfect ? PerfectGuardReduction : BlockReduction)));
		break;

	case EDefenseType::Dodge:
		Result.bSuccess = true;
		Result.FinalDamage = 0;
		break;

	default:
		break;
	}

	return Result;
}

void UDefenseSystem::PlayPerfectGuardFeedback(AActor *Defender)
{
	const ULoadoutComponent *LoadoutComp = Defender ? Defender->FindComponentByClass<ULoadoutComponent>() : nullptr;
	const UCharacterData *CharData = LoadoutComp ? LoadoutComp->GetOwnerCharacterData() : nullptr;
	const UCosmeticsData *Cosmetics = CharData ? CharData->Cosmetics : nullptr;
	if (!Cosmetics)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefenseSystem] No Cosmetics for %s - no Perfect Guard flash"),
			   Defender ? *Defender->GetName() : TEXT("null"));
		return;
	}

	// S-87: the fight-start preload holds the fighters' cosmetics
	const FVector ImpactLocation = Defender->GetActorLocation();
	if (UNiagaraSystem *Flash = WoRHitchLog::LoadNoted(Cosmetics->PerfectGuardFlashVFX, TEXT("perfect guard flash")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Defender, Flash, ImpactLocation);
	}
	if (USoundBase *Sound = WoRHitchLog::LoadNoted(Cosmetics->PerfectGuardSound, TEXT("perfect guard sound")))
	{
		UGameplayStatics::PlaySoundAtLocation(Defender, Sound, ImpactLocation);
	}
	UE_LOG(LogTemp, Verbose, TEXT("[DefenseSystem] Perfect Guard feedback for %s"), *Defender->GetName());
}

void UDefenseSystem::PlayDefenseAnimation(AActor *Defender, EDefenseType DefenseType, EDefenseDirection Direction)
{
	if (!Defender)
	{
		return;
	}

	ULoadoutComponent *LoadoutComp = Defender->FindComponentByClass<ULoadoutComponent>();
	if (!LoadoutComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefenseSystem] No LoadoutComponent for %s - cannot play defense animation"),
			   *Defender->GetName());
		return;
	}

	UAnimMontage *MontageToPlay = nullptr;
	float PlayRate = 1.0f;

	switch (DefenseType)
	{
	// Q-182, D-170
	case EDefenseType::Block:
	case EDefenseType::Parry:
		MontageToPlay = LoadoutComp->GetGuardMontage();
		break;

	case EDefenseType::Dodge:
		if (Direction == EDefenseDirection::Left)
		{
			MontageToPlay = LoadoutComp->GetDodgeLeftMontage();
		}
		else
		{
			MontageToPlay = LoadoutComp->GetDodgeRightMontage();
		}
		break;

	default:
		return;
	}

	if (!MontageToPlay)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DefenseSystem] No montage for %s defense type %d"),
			   *Defender->GetName(), static_cast<int32>(DefenseType));
		return;
	}

	ACharacter *Character = Cast<ACharacter>(Defender);
	if (!Character)
	{
		return;
	}

	UCombatAnimInstance *CombatAnim = Cast<UCombatAnimInstance>(Character->GetMesh()->GetAnimInstance());
	if (CombatAnim)
	{
		CombatAnim->PlayActionMontage(MontageToPlay, PlayRate);
		if (CombatControl::IsPlayerDriven(Character))
		{
			WoRFightPerf::NoteResponse(TEXT("defence montage"));  // S-94
		}
		UE_LOG(LogTemp, Verbose, TEXT("[DefenseSystem] Playing %s for %s (Rate: %.1f)"),
			   *MontageToPlay->GetName(), *Defender->GetName(), PlayRate);
	}
	if (UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(Defender))
	{
		Presentation->SendMontage(MontageToPlay, PlayRate);
	}
}

void UDefenseSystem::OnWindowTimerExpired(AActor *Defender)
{
	if (!Defender)
	{
		return;
	}

	UE_LOG(LogWoRCombat, Log, TEXT("[DefenseSystem] Window timer fired for %s at game %.2fs"), *Defender->GetName(),
		   GetDefenseClockSeconds(this));

	const FDefenseState *State = ActiveDefenseStates.Find(Defender);
	CloseWindow(Defender, State && State->bCountBasedClose ? TEXT("failsafe timer") : TEXT("window timer"));
}

void UDefenseSystem::ApplyReflectedDamage(AActor *Attacker, int32 Damage)
{
	if (!Attacker || Damage <= 0)
	{
		return;
	}

	UCharacterDataComponent *Comp = GetCharacterDataComponent(Attacker);
	if (Comp)
	{
		Comp->ServerTakeDamage(Damage);
		UE_LOG(LogTemp, Verbose, TEXT("[DefenseSystem] Applied %d reflected damage to %s"),
			   Damage, *Attacker->GetName());
	}
}

UCharacterDataComponent *UDefenseSystem::GetCharacterDataComponent(AActor *Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}

	return Actor->FindComponentByClass<UCharacterDataComponent>();
}
