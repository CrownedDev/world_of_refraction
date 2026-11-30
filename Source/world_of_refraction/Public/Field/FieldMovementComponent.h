// D-099, Q-214a, D-215

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "Engine/TimerHandle.h"
#include "Field/FieldSkillTypes.h"
#include "FieldMovementComponent.generated.h"

class UAnimMontage;
class UCharacterDataComponent;
struct FPartyMember;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnhancedSprintChanged, bool, bActive);

UCLASS(Config = Game, ClassGroup = (WoR), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UFieldMovementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFieldMovementComponent();

	/** The normal dash along the ground (velocity, else facing). Refused on cooldown or on a non-character pawn. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal Dash();

	/** Uses the active field skill: Dash dashes; Enhanced Sprint toggles. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal ActivateFieldSkill();

	/** Picks the active field skill (FieldSkillRules::CheckPick against the source's element now). Saved on the party
	 *  record when the pawn has one. Stops Enhanced Sprint when the choice changes. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal SetActiveFieldSkill(EFieldSkillSource Source, EFieldMovementType Type);

	UFUNCTION(BlueprintPure, Category = "Field")
	FFieldSkillChoice GetActiveFieldSkill() const;

	/** The element Source gives this pawn now (None when it has none). */
	UFUNCTION(BlueprintPure, Category = "Field")
	ESpellElement GetSourceElement(EFieldSkillSource Source) const;

	UFUNCTION(BlueprintPure, Category = "Field")
	bool IsEnhancedSprintActive() const { return bEnhancedSprintActive; }

	/** Enhanced Sprint's element multiplier while on (else NO_SPRINT_BOOST), times the seated evolution's always-on
	 *  bonus (B-214h). */
	UFUNCTION(BlueprintPure, Category = "Field")
	float GetSprintSpeedMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Field")
	bool IsDashReady() const;

	UFUNCTION(BlueprintCallable, Category = "Field")
	void StopEnhancedSprint();

	// Q-214a
	void DrainEnhancedSprint();

	/** The pawn's real ground speed is a sprint (FieldSkillRules::IsMovingAtSprintSpeed). */
	UFUNCTION(BlueprintPure, Category = "Field")
	bool IsMovingAtSprintSpeed() const;

	/** Glide on (in the air, paid once) or off. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal ToggleGlide();

	UFUNCTION(BlueprintPure, Category = "Field")
	bool IsGliding() const { return bGliding; }

	/** A high jump from the ground, or the one double jump in the air. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal HighJump();

	/** The air dash along the aim (Lightning: blinks), once per airtime. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal AirDash();

	UFUNCTION(BlueprintPure, Category = "Field")
	bool IsWallRunning() const { return bWallRunning; }

	void NotifyLanded();

	void ApplyWallRunStep(bool bWallBeside, const FVector &WallNormal);

	/** Flight on (paid one second, outside a no-fly zone) or off (it falls). */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal ToggleFlight();

	UFUNCTION(BlueprintPure, Category = "Field")
	bool IsFlying() const { return bFlying; }

	/** What effects lift (unlimited flight, no ceiling, no-fly ignored). Server. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	void SetFlightLimits(const FFieldFlightLimits &NewLimits);

	UFUNCTION(BlueprintPure, Category = "Field")
	FFieldFlightLimits GetFlightLimits() const { return FlightLimits; }

	/** Up (+1) or down (-1) while flying: movement input along the world's up. B-214g binds it to IA_Field_FlyVertical
	 *  (a 1D axis, Q-214g); the pawn's own move input stays flat. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	void AddFlightVerticalInput(float Value);

	void NudgeFlightVertical(float Direction);

	/** Inside a volume tagged Zone.NoFly. */
	UFUNCTION(BlueprintPure, Category = "Field")
	bool IsInNoFlyZone() const;

	void DrainFlight();

	void ApplyFlightStep();

	/** Uses Type if it is the active field skill: Teleport, PhaseStep, MarkAndRecall (mark, then recall), SuperLaunch,
	 *  Regroup. Server; a client uses ActivateFieldSkill. */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal UseAdvancedMove(EFieldMovementType Type);

	UFUNCTION(BlueprintPure, Category = "Field")
	bool HasRecallMark() const { return bHasRecallMark; }

	/** A swing ahead (bHeld: the attack was held). */
	UFUNCTION(BlueprintCallable, Category = "Field")
	EFieldSkillRefusal FieldAttack(bool bHeld);

	/** The stops of the field attack's cycle, its infusions. (D-217, Q-503l) */
	UFUNCTION(BlueprintPure, Category = "Field")
	TArray<FFieldAttackEntry> GetFieldAttackEntries() const;

	/** The stop in use, within GetFieldAttackEntries (FieldSkillRules::ClampFieldAttackIndex). */
	UFUNCTION(BlueprintPure, Category = "Field")
	int32 GetFieldAttackIndex() const;

	/** The entry in use; the plain swing (no name, no element) with nothing to cycle. */
	UFUNCTION(BlueprintPure, Category = "Field")
	FFieldAttackEntry GetFieldAttackEntry() const;

	/** Steps to the next stop, wrapping (IA_Field_SwitchSource: LB / R), and returns it. (D-217) */
	UFUNCTION(BlueprintCallable, Category = "Field")
	FFieldAttackEntry CycleFieldAttack(bool bHold = false);

	/** The wheel's pick: makes that stop (an index into GetFieldAttackEntries, clamped) the one in use, kept as CycleFieldAttack keeps it, and returns it. (D-217) */
	UFUNCTION(BlueprintCallable, Category = "Field")
	FFieldAttackEntry SelectFieldAttack(int32 Index);

	/** What a field hit now would carry: the entry in use's element and physical type
	 *  (FieldSkillRules::MakeFieldStrike). */
	UFUNCTION(BlueprintPure, Category = "Field")
	FFieldStrike GetFieldStrike(bool bHeld) const;

	/** The pulse's cast animation, one for every entry that isn't a weapon; its first Impact notify is the release. (D-215) */
	UPROPERTY(Config)
	TSoftObjectPtr<UAnimMontage> FieldPulseMontage;

	/** The pulse's burst, spawned at the hand facing the end point, with the user parameters PulseColor (linear colour) and PulseEnd (world position) set. */
	UPROPERTY(Config)
	TSoftObjectPtr<class UNiagaraSystem> FieldPulseVFX;

	const class UEvolutionItemData *GetSeatedEvolution() const;

	/** A field EP cost after the seated evolution's discount (FieldSkillRules::ApplyFieldEPDiscount). */
	UFUNCTION(BlueprintPure, Category = "Field")
	int32 GetFieldEPCost(int32 BaseCost) const;

	int32 GetEPForCostCheck(int32 BaseCost) const;

	FString GetEvolutionStateString() const;

	/** Flight's limits: the ones effects set (SetFlightLimits) and the seated evolution's, combined. */
	UFUNCTION(BlueprintPure, Category = "Field")
	FFieldFlightLimits GetEffectiveFlightLimits() const;

	void RefreshFromRecord();

	FString GetFieldStateString() const;

	UPROPERTY(BlueprintAssignable, Category = "Field")
	FOnEnhancedSprintChanged OnEnhancedSprintChanged;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION(Server, Reliable)
	void ServerDash();

	UFUNCTION(Server, Reliable)
	void ServerActivateFieldSkill();

	UFUNCTION(Server, Reliable)
	void ServerFieldAttack(bool bHeld);

	/** The swing, or the pulse's cast, on every machine (a look only: the host times the hit itself). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayFieldSwing(UAnimMontage *Montage);

	/** The pulse's look on every machine, from the hand to End in Colour: FieldPulseVFX, or a plain line and ball until it is authored. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayFieldPulse(FVector_NetQuantize Start, FVector_NetQuantize End, FLinearColor Colour);

	void ResolveFieldAttack(FFieldStrike Strike, bool bSwing);

	UFUNCTION(Server, Reliable)
	void ServerSetFieldAttackIndex(int32 Index);

	/** The host kept a different index than the owning client asked for (it clamps to its own reading of the loadout). */
	UFUNCTION(Client, Reliable)
	void ClientSetFieldAttackIndex(int32 Index);

	void StoreFieldAttackIndex(int32 Index);

	int32 GetKeptFieldAttackIndex() const;

	// D-218
	void ShowWeaponForFieldAttack() const;

	UFUNCTION(Server, Reliable)
	void ServerSetActiveFieldSkill(EFieldSkillSource Source, EFieldMovementType Type);

	UFUNCTION()
	void OnRep_EnhancedSprintActive();

	UFUNCTION()
	void OnRep_AirMoveState();

	UFUNCTION()
	void OnRep_Flying();

	void StopFlight();

	EFieldSkillRefusal DoTeleport(ACharacter &Character);
	EFieldSkillRefusal DoPhaseStep(ACharacter &Character);
	EFieldSkillRefusal DoRecall(ACharacter &Character);
	EFieldSkillRefusal DoSuperLaunch(ACharacter &Character);
	EFieldSkillRefusal DoRegroup(ACharacter &Character);

	AActor *FindRegroupTarget() const;

	bool IsFightRunning() const;

	void ApplyFlightMode();

	UFUNCTION()
	void HandleLanded(const FHitResult &Hit);

	EFieldSkillRefusal CheckActiveChoiceStillPickable(EFieldMovementType Type) const;

	void StepMoves();
	void UpdateMoveStepTimer();

	void ApplyAirMoveState();

	void SetGliding(bool bOn);
	void SetWallRunning(bool bOn);

	bool SpendFieldEP(int32 Amount);

	EFieldSkillRefusal StartEnhancedSprint();
	void SetEnhancedSprintActive(bool bActive);

	void ReapplySprintSpeed() const;

	bool HasAuthority() const;
	UCharacterDataComponent *GetCharacterData() const;
	const FPartyMember *FindRecord() const;

	/** The choice for a pawn with no party record, and the replicated mirror of the record's for the owning client. */
	UPROPERTY(Replicated)
	FFieldSkillChoice ActiveChoice;

	UPROPERTY(ReplicatedUsing = OnRep_EnhancedSprintActive)
	bool bEnhancedSprintActive = false;

	/** The element Enhanced Sprint started with (its speed); replicated so the client's sprint speed matches. */
	UPROPERTY(Replicated)
	ESpellElement EnhancedSprintElement = ESpellElement::None;

	UPROPERTY(ReplicatedUsing = OnRep_AirMoveState)
	bool bGliding = false;

	UPROPERTY(ReplicatedUsing = OnRep_AirMoveState)
	bool bWallRunning = false;

	bool bAirJumpUsed = false;
	bool bAirDashUsed = false;
	bool bWallRunSpent = false;
	float WallRunSeconds = 0.0f;

	float BaseGravityScale = 1.0f;
	float BaseAirControl = 0.0f;
	bool bHasBaseMovement = false;

	FTimerHandle MoveStepTimer;

	UPROPERTY(ReplicatedUsing = OnRep_Flying)
	bool bFlying = false;

	UPROPERTY(Replicated)
	FFieldFlightLimits FlightLimits;
	double FlightTakeOffGroundZ = 0.0;
	float BaseMaxFlySpeed = 0.0f;
	float BaseBrakingFlying = 0.0f;
	FTimerHandle FlightDrainTimer;

	/** Server: Mark and recall's mark (one at a time, this level only). */
	UPROPERTY(Replicated)
	bool bHasRecallMark = false;
	FVector RecallMark = FVector::ZeroVector;

	bool bSuperLaunchGlidePending = false;

	/** The field attack's stop for a pawn with no party record, and the replicated mirror of the record's (FPartyMember::FieldAttackIndex) for the owning client, which sets it at once when it cycles. (D-215) */
	UPROPERTY(Replicated)
	int32 FieldAttackIndex = FieldSkillRules::FIRST_FIELD_ATTACK_INDEX;

	double LastFieldAttackTime = -FieldSkillRules::FIELD_ATTACK_COOLDOWN_SECONDS;
	FTimerHandle FieldSwingTimer;

	TMap<EFieldMovementType, double> LastAdvancedUseTime;

	double LastDashTime = -FieldSkillRules::DASH_COOLDOWN_SECONDS;
	FTimerHandle DrainTimer;
	mutable TWeakObjectPtr<UCharacterDataComponent> CachedCharacterData;
	mutable TWeakObjectPtr<class ULoadoutComponent> CachedLoadout;
};
