
#pragma once

#include "CoreMinimal.h"
#include "Combat/WoRFightSubsystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/EDefenseDirection.h"
#include "Combat/Defense/DefenseDifficulty.h"
#include "Character/CharacterData.h"
#include "Combat/Actions/EActionType.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GameFramework/Character.h"
#include "DefenseSystem.generated.h"

class UCharacterDataComponent;

namespace DefenseCueRules
{
	// S-17 (Crown, 2026-12-01): the guard shield flashes this long before each impact and hides at it, so a
	// press made on seeing it (reaction about 0.25 s) lands in the Perfect band (ED-37). TODO: tune.
	constexpr float DEFENSE_ICON_LEAD_SECONDS = 0.35f;

	/** Seconds from now until an impact SecondsToImpact away should show its cue (0: now). */
	inline float GetCueDelay(float SecondsToImpact) { return FMath::Max(0.0f, SecondsToImpact - DEFENSE_ICON_LEAD_SECONDS); }

	/** How long the cue shows: the lead, or less when the impact is nearer. */
	inline float GetCueSeconds(float SecondsToImpact) { return FMath::Clamp(SecondsToImpact, 0.0f, DEFENSE_ICON_LEAD_SECONDS); }
}

/**
 * Result of a defense attempt
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDefenseResult
{
	GENERATED_BODY()

	/** Was defense window active when input received? */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bWasInWindow = false;

	/** Type of defense attempted */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EDefenseType DefenseType = EDefenseType::None;

	/** Was the defense successful? */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bSuccess = false;

	/** Damage after defense reduction */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 FinalDamage = 0;

	/** Damage reflected back to attacker (Parry only) */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 ReflectedDamage = 0;

	/** Why dodge failed (if applicable) */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	FString FailureReason;
};

/** One timestamped defense input (Stage 3). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FTimestampedDefenseInput
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EDefenseType Type = EDefenseType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EDefenseDirection Direction = EDefenseDirection::None;

	double InputTime = 0.0;

	bool bConsumed = false;
};

/**
 * Result of matching one impact frame against the input buffer (Stage 3).
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDefenseInputMatch
{
	GENERATED_BODY()

	/** Did an unconsumed in-window input match this impact? */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bMatched = false;

	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EDefenseType Type = EDefenseType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EDefenseDirection Direction = EDefenseDirection::None;

	/** True when the match landed inside PerfectThreshold of the impact. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bPerfect = false;

	/** S-118: no match, and a press fell before this impact's window (used up as Too early). */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bTooEarly = false;

	/** S-118: impact time minus the counted press's time (positive: before the impact); 0 with no press. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	float TimingSeconds = 0.0f;
};

/**
 * Active defense state for an actor
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDefenseState
{
	GENERATED_BODY()

	/** Actor being defended */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	TWeakObjectPtr<AActor> Defender;

	/** Actor attacking */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	TWeakObjectPtr<AActor> Attacker;

	/** Is defense window currently open? */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bWindowOpen = false;

	/** Size of incoming attack (affects dodge viability) */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	float AttackSize = 1.0f;

	/** Base damage before defense */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 BaseDamage = 0;

	/** Defense chosen by player (None until input) */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EDefenseType DefenseChosen = EDefenseType::None;

	/** Dodge direction chosen */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EDefenseDirection DodgeDirection = EDefenseDirection::None;

	double WindowOpenTime = 0.0;

	/** S-41: the window's number in the log, and the wall-clock open time beside the game clock. */
	int32 WindowId = 0;
	double WindowOpenRealTime = 0.0;

	float WindowDuration = 0.3f;

	bool bInputReceived = false;

	TArray<FTimestampedDefenseInput> InputBuffer;

	bool bCountBasedClose = false;
};

/**
 * Defense window configuration (embedded in attack data)
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDefenseWindowConfig
{
	GENERATED_BODY()

	/** When in animation does window open? (seconds from start) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense")
	float WindowStartTime = 0.5f;

	/** How long is window open? (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense")
	float WindowDuration = 0.3f;

	/** Visual/audio cue timing (seconds before window opens) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense")
	float CueLeadTime = 0.1f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnDefenseWindowOpened, AActor *, Defender, float, AttackSize, float, WindowDuration);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDefenseWindowClosed, AActor *, Defender, const FDefenseResult &, Result);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnDefenseInputReceived, AActor *, Defender, EDefenseType, DefenseType, EDefenseDirection, Direction);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDefenseCueTriggered, AActor *, Defender, float, TimeUntilWindow);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnParryReflect, AActor *, Defender, AActor *, Attacker, int32, ReflectedDamage);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_SixParams(FOnDefenseResolved, AActor *, Defender, AActor *, Attacker, EDefenseType, DefenseType, bool, bPerfect, int32, ImpactIndex, float, AttackEnergyCost);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FOnDefensePerfect, AActor *, Defender, AActor *, Attacker, EDefenseType, DefenseType, bool, bPerfect, int32, ImpactIndex);

// S-118: one per impact, every result (misses too). TimingSeconds: impact time minus press time (negative: after), 0 with no press.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FOnDefenseAttemptResolved, AActor *, Defender, AActor *, Attacker, EDefenseAttemptResult, Result, int32, ImpactIndex, float, TimingSeconds);

// D-158
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFlawlessParry, AActor *, Defender, AActor *, Attacker);

/**
 * UDefenseSystem
 *
 * Per-fight world subsystem (B-336) that handles real-time defense mechanics.
 * Players can Guard or Dodge incoming attacks during defense windows (D-084, B-168).
 *
 * Defense Types:
 * - Guard (EDefenseType::Block; a Parry press is a Guard press): BlockReduction (50%) on normal
 *   timing, PerfectGuardReduction (takes nothing, Q-168) on Perfect timing. Nothing reflects (D-087).
 * - Dodge: 100% avoidance on timing alone (left/right only)
 *
 * Usage:
 *   UDefenseSystem* Defense = WoRFight::Get<UDefenseSystem>(this);
 *   Defense->OpenDefenseWindow(Attacker, Defender, AttackSize, BaseDamage, WindowDuration);
 *   // Player presses button
 *   Defense->SubmitDefenseInput(Defender, EDefenseType::Block);
 *   // Window closes, damage applied
 */
UCLASS()
class WORLD_OF_REFRACTION_API UDefenseSystem : public UWoRFightSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	/**
	 * Open a defense window for a defender
	 * @param Attacker The actor attacking
	 * @param Defender The actor defending
	 * @param AttackSize Size of attack (affects dodge viability)
	 * @param BaseDamage Damage before defense reduction
	 * @param WindowDuration How long window stays open (auto-close timer duration)
	 * @param bManualClose Melee count-based close (Stage 1): when true the window is
	 *        closed externally by the count-based trigger (last landed hit), so the
	 *        auto-close timer is armed at MaxWindowDuration as a FAILSAFE only — not as
	 *        the closer. WindowDuration is still the AI reaction-delay seed regardless.
	 */
	UFUNCTION(BlueprintCallable, Category = "Defense System")
	void OpenDefenseWindow(
		AActor *Attacker,
		AActor *Defender,
		float AttackSize,
		int32 BaseDamage,
		float WindowDuration = 0.3f,
		bool bManualClose = false);

	/**
	 * Close defense window and calculate result
	 * Called automatically when window expires, or manually
	 */
	UFUNCTION(BlueprintCallable, Category = "Defense System")
	FDefenseResult CloseDefenseWindow(AActor *Defender);

	/** S-80: the defender's open window stays the same window but closes by count (the action's last impact), its
	 *  timer now the failsafe; no second open. False when the defender has no open window. */
	bool MakeWindowCountBased(AActor *Defender);

	void ResetForCombat();

	/**
	 * Submit player's defense input
	 * @param Defender The defending actor
	 * @param DefenseType Block/Parry/Dodge
	 * @param Direction Dodge direction (only for Dodge, left/right only)
	 * @param InputTime Optional explicit press timestamp (GetDefenseClockSeconds clock) for the
	 *        buffered entry. Default 0.0 → stamp now() (player path). A synthesized AI press passes
	 *        an impact-anchored time so MatchAndConsumeInput judges it for that impact.
	 */
	UFUNCTION(BlueprintCallable, Category = "Defense System")
	void SubmitDefenseInput(AActor *Defender, EDefenseType DefenseType, EDefenseDirection Direction = EDefenseDirection::None, double InputTime = 0.0);
	/**
	 * Play defense animation on defender
	 * @param Defender The defending actor
	 * @param DefenseType Block/Parry/Dodge
	 * @param Direction Dodge direction (only for Dodge)
	 */
	UFUNCTION(BlueprintCallable, Category = "Defense System")
	void PlayDefenseAnimation(AActor *Defender, EDefenseType DefenseType, EDefenseDirection Direction = EDefenseDirection::None);

	/** The Perfect Guard flash and sound at the defender, from its Cosmetics asset. The animation stays the Guard's block montage. (Q-182) */
	UFUNCTION(BlueprintCallable, Category = "Defense System")
	void PlayPerfectGuardFeedback(AActor *Defender);

	/**
	 * Check if defense window is currently open for actor
	 */
	UFUNCTION(BlueprintPure, Category = "Defense System")
	bool IsDefenseWindowOpen(AActor *Defender) const;

	/** Resolve the local player's active defender — the actor with an OPEN window whose CharacterData is NOT AI-controlled (the player's character currently under attack). */
	UFUNCTION(BlueprintPure, Category = "Defense System")
	AActor *GetActiveDefenderForLocalPlayer() const;

	/** S-118: the defender a player's Guard / Dodge press goes to: the open-window one, else one whose undefended hit is still
	 *  inside the Too late grace (its window may have closed). Menu keys keep GetActiveDefenderForLocalPlayer. */
	AActor *GetDefenderForPress() const;

	/** Match-and-consume one impact against the input buffer (Stage 3 mutator). */
	UFUNCTION(BlueprintCallable, Category = "Defense System")
	FDefenseInputMatch MatchAndConsumeInput(AActor *Defender, double ImpactTime, EActionType AttackType,
											const FDefenseDifficultyTriple &Difficulty);

	/** S-118: one impact's result from its match and its final defence (a luck dodge is a Dodge). */
	static EDefenseAttemptResult ClassifyAttempt(const FDefenseInputMatch &Match, EDefenseType FinalType, bool bFinalSuccess);

	/** S-118: report one impact's result. An undefended one waits DEFENSE_TOO_LATE_SECONDS for a late press (Too late), else
	 *  it is No defence; any other result is announced now (log + OnDefenseAttemptResolved). */
	void ReportImpactAttempt(AActor *Defender, AActor *Attacker, int32 ImpactIndex, double ImpactTime, EDefenseAttemptResult Result,
							 float TimingSeconds);

	/** S-118: announce the defender's waiting undefended impact as No defence (its timer, a newer impact, a reset). */
	void ResolveMissedImpact(AActor *Defender);

	bool HasMissedImpactWaiting(const AActor *Defender) const;

	/** S-152: the word an impact's result shows and logs: No defence on a defender holding Defend's damage cut (ET-20) is Guarding */
	FText GetShownAttemptName(AActor *Defender, EDefenseAttemptResult Result) const;

	/** Apply a parry's reflected damage to the attacker and broadcast OnParryReflect. */
	UFUNCTION(BlueprintCallable, Category = "Defense System")
	void ApplyParryReflect(AActor *Attacker, AActor *Defender, int32 ReflectedDamage);

	/**
	 * Get current defense state for actor
	 */
	UFUNCTION(BlueprintPure, Category = "Defense System")
	FDefenseState GetDefenseState(AActor *Defender) const;

	/**
	 * Get remaining time in defense window
	 */
	UFUNCTION(BlueprintPure, Category = "Defense System")
	float GetRemainingWindowTime(AActor *Defender) const;

	static double GetDefenseClockSeconds(const UObject *WorldContext);

	/** Effective defense input window for this attacker→defender duel: the tuned base DefenseInputWindow WIDENED by the defender's Reflex (CalculateReflexWindowBonus) and NARROWED by the attacker's speed (CalculateSpeedWindowPenalty, type-aware: physical → ActionSpeed/Body, spell → SpellSpeed/Mind), floored at MINIMUM_DEFENSE_WINDOW. window = max(MINIMUM_DEFENSE_WINDOW, base + defenderReflexBonus − attackerSpeedPenalty) Base on the subsystem, per-character terms through CharacterData. */
	UFUNCTION(BlueprintPure, Category = "Defense System")
	float GetEffectiveDefenseInputWindow(AActor *Defender, AActor *Attacker, EActionType AttackType) const;

	/**
	 * Calculate final damage after defense. Dodge succeeds on TIMING alone (the attack-size
	 * gate was removed) — a successful Dodge fully avoids regardless of attack size.
	 * @param BaseDamage Original damage
	 * @param DefenseType Defense used
	 * @param bDefenseSuccessful Was timing correct?
	 * @param bPerfect Perfect timing: a Guard becomes a Perfect Guard (D-084). No defense reflects.
	 */
	UFUNCTION(BlueprintPure, Category = "Defense System|Damage")
	FDefenseResult CalculateDefenseResult(
		int32 BaseDamage,
		EDefenseType DefenseType,
		bool bDefenseSuccessful,
		bool bPerfect = false);

	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnDefenseWindowOpened OnDefenseWindowOpened;

	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnDefenseWindowClosed OnDefenseWindowClosed;

	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnDefenseInputReceived OnDefenseInputReceived;

	/** S-17: an impact on Defender is TimeUntilWindow seconds away (the executor fires it once per impact, DefenseCueRules). */
	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnDefenseCueTriggered OnDefenseCueTriggered;

	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnParryReflect OnParryReflect;

	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnDefenseResolved OnDefenseResolved;

	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnDefensePerfect OnDefensePerfect;

	/** S-118: every impact's defence result, once (see FOnDefenseAttemptResolved). */
	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnDefenseAttemptResolved OnDefenseAttemptResolved;

	/** A Flawless Parry (FlawlessParry.h). A condition only, no built-in reward (D-158). */
	UPROPERTY(BlueprintAssignable, Category = "Defense System|Events")
	FOnFlawlessParry OnFlawlessParry;

	/** Guard damage reduction on normal timing (0.5 = 50% reduction) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float BlockReduction = 0.5f;

	/** Perfect Guard damage reduction (1.0 = takes nothing, like Expedition 33's parry; Q-168). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float PerfectGuardReduction = 1.0f;

	/** Legacy (unused since B-168: a Parry is a Perfect Guard, PerfectGuardReduction). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float ParryReduction = 0.7f;

	/** Legacy (unused since B-168: no built-in reflect, D-087). Parry reflect percentage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float ParryReflect = 0.3f;

	/** Default defense window duration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float DefaultWindowDuration = 0.3f;

	/** Stage 3: lead-in window — an input counts for an impact up to this many seconds
	 *  before the impact frame (delta = ImpactTime - InputTime must fall in [0, this]). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float DefenseInputWindow = 0.5f;

	/** Stage 3: perfect-timing threshold — a match with delta <= this is PERFECT. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float PerfectThreshold = 0.1f;

	/** Defense window duration for AOE attacks (longer than default) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float AoeWindowDuration = 0.5f;

	/** Max-duration FAILSAFE for manual-close (count-based) windows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Defense System|Config")
	float MaxWindowDuration = 8.0f;

private:

	TMap<TWeakObjectPtr<AActor>, FDefenseState> ActiveDefenseStates;

	TMap<TWeakObjectPtr<AActor>, FTimerHandle> WindowTimerHandles;

	int32 NextWindowId = 0;

	/** S-118: an undefended impact waiting DEFENSE_TOO_LATE_SECONDS for a late press. */
	struct FMissedImpact
	{
		TWeakObjectPtr<AActor> Attacker;
		int32 ImpactIndex = 0;
		double ImpactTime = 0.0;
		FTimerHandle Timer;
	};
	TMap<TWeakObjectPtr<AActor>, FMissedImpact> MissedImpacts;

	/** S-118: a press inside the waiting miss's grace is its Too late (used up); a later one ends the wait as No defence. */
	bool TakeLatePress(AActor *Defender, double PressTime);

	void AnnounceAttempt(AActor *Defender, AActor *Attacker, int32 ImpactIndex, EDefenseAttemptResult Result, float TimingSeconds);

	void OnWindowTimerExpired(AActor *Defender);

	/** S-41: CloseDefenseWindow with the reason logged (the action, a reopen, the failsafe timer). */
	FDefenseResult CloseWindow(AActor *Defender, const TCHAR *Reason);

	void ApplyReflectedDamage(AActor *Attacker, int32 Damage);

	UCharacterDataComponent *GetCharacterDataComponent(AActor *Actor) const;
};
