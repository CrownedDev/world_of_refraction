
#pragma once

#include "AI/EAIDifficulty.h"
#include "Trial/TrialGate.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "Combat/Encounter/EFirstStrike.h"
#include "Field/FieldSkillTypes.h"
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Player/WoRCameraRules.h"
#include "EncounterComponent.generated.h"

class APlayerController;
class AStaticMeshActor;
class UCharacterData;
class UEncounterData;
class UMaterialInterface;
class UPartySessionSubsystem;
class USphereComponent;
class UTrialRunSubsystem;

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UEncounterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEncounterComponent();

	/** Radius of the runtime-created encounter trigger sphere. */
	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (ClampMin = 50.0))
	float TriggerRadius = 200.0f;

	/** Co-op join window: seconds between first contact and the level swap. */
	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (ClampMin = 0.0))
	float JoinWindowSeconds = 2.0f;

	/** ArenaSphere radius at first contact (one combatant pending). */
	UPROPERTY(EditAnywhere, Category = "Encounter|Arena", meta = (ClampMin = 100.0))
	float ArenaSphereMaxRadius = 800.0f;

	/** Radius lost per additional joiner. */
	UPROPERTY(EditAnywhere, Category = "Encounter|Arena", meta = (ClampMin = 0.0))
	float ArenaSphereShrinkPerCombatant = 100.0f;

	/** Radius floor regardless of joiner count. */
	UPROPERTY(EditAnywhere, Category = "Encounter|Arena", meta = (ClampMin = 100.0))
	float ArenaSphereMinRadius = 400.0f;

	/** Authored translucent arena material (Crown). Unset = engine
	 *  BasicShapeMaterial MID tinted Void — opaque, so only visible as a dome
	 *  from OUTSIDE (backface culling hides it from combatants within). */
	UPROPERTY(EditAnywhere, Category = "Encounter|Arena")
	TSoftObjectPtr<UMaterialInterface> ArenaSphereMaterial;

	/** Set to give this encounter its own AI tier; otherwise the trial difficulty picks it. (D-136, D-044) */
	UPROPERTY(EditAnywhere, Category = "Encounter")
	bool bOverrideAIDifficulty = false;

	/** The AI tier when bOverrideAIDifficulty is set (D-044). Per-encounter, not per-CharacterData. */
	UPROPERTY(EditAnywhere, Category = "Encounter", meta = (EditCondition = "bOverrideAIDifficulty"))
	EAIDifficulty Difficulty = EAIDifficulty::Medium;

	EAIDifficulty GetFightAIDifficulty(ETrialDifficulty TrialDifficulty) const;

	/** A normal fight can be fled; a mini-boss or boss can't. (D-091) */
	UPROPERTY(EditAnywhere, Category = "Encounter")
	EEncounterRank Rank = EEncounterRank::Normal;

	/** The enemy team this encounter fights (up to three); it replaces the pawn this component sits on, which stands for the team on the map. Unset or empty = the pawn fights alone. (Q-074) */
	UPROPERTY(EditAnywhere, Category = "Encounter")
	TObjectPtr<UEncounterData> EncounterData;

	/** B-185 first strike: half the width of the team's notice cone, in degrees, around the way it
	 *  faces (or walks). Touch it from outside the cone and the party strikes first. */
	UPROPERTY(EditAnywhere, Category = "Encounter|FirstStrike", meta = (ClampMin = 0.0, ClampMax = 180.0))
	float NoticeHalfAngleDegrees = 60.0f;

	// Q-185
	static EFirstStrike JudgeFirstStrike(const FVector &TeamLocation, const FVector &TeamFacing,
										 const FVector &PlayerLocation, const FVector &PlayerFacing,
										 float NoticeHalfAngle);

	// TODO: a runtime-spawned owner gets a new name each load, so it can't stay beaten.
	FName GetEncounterId() const;

	bool StrikeFromField(AActor *Attacker, const FFieldStrike &Strike);

	TArray<UCharacterData *> GetOwnTeam() const;

	// D-255
	void HoldEngagedPlayer(APlayerController *Player);

	// D-255
	void ReleaseEngagedPlayer();

	bool IsHoldingEngagedPlayer() const { return HeldPlayer.IsValid(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class FFledEncounterHoldSpec;

	/** Trigger-sphere contact: first player pawn opens the join window. */
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor,
					   UPrimitiveComponent *OtherComp, int32 OtherBodyIndex,
					   bool bFromSweep, const FHitResult &SweepResult);

	/** ArenaSphere contact during the join window: extra player pawns join LocalParty. */
	UFUNCTION()
	void HandleJoin(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor,
					UPrimitiveComponent *OtherComp, int32 OtherBodyIndex,
					bool bFromSweep, const FHitResult &SweepResult);

	void OnJoinWindowExpired();

	// S-83c: stepping out of a fled encounter's reach lets its walk-in start a fight again
	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor, UPrimitiveComponent *OtherComp, int32 OtherBodyIndex);

	void ReleaseFledHoldIfOutside();

	UTrialRunSubsystem *GetTrialRun() const;

	FTimerHandle FledHoldCheckTimer;

	TArray<UEncounterComponent *> GatherCaughtEncounters() const;

	/** The other encounter in this world whose join window is open (it holds every other back), or null. */
	const UEncounterComponent *FindAnotherOpenWindow() const;

	static bool IsPlayerCombatant(const AActor *Actor);

	void SpawnArenaSphere(const FVector &Center);

	void RearmEncounter();

	UPartySessionSubsystem *GetPartySession() const;

	TWeakObjectPtr<USphereComponent> Sphere;

	TWeakObjectPtr<AStaticMeshActor> ArenaSphere;

	TArray<TWeakObjectPtr<AActor>> PendingBattleParty;

	FTimerHandle JoinWindowTimer;

	FVector ArenaCenter = FVector::ZeroVector;

	EFirstStrike PendingFirstStrike = EFirstStrike::None;

	FFieldStrike PendingFieldStrike;

	bool bTriggered = false;

	// D-255
	TWeakObjectPtr<APlayerController> HeldPlayer;
	WoRCameraRules::FLookLimits HeldPlayerLimits;
};
