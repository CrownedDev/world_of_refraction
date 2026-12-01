
#pragma once

#include "CoreMinimal.h"
#include "AI/EAIDifficulty.h"
#include "GameFramework/Actor.h"
#include "Hub/InteractPrompt.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "GameplayTagContainer.h"
#include "TrialMapFeature.generated.h"

class UBoxComponent;
class UCharacterData;
class UStaticMeshComponent;
class UTrialRunSubsystem;

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API ATrialMapFeature : public AActor
{
	GENERATED_BODY()

public:
	ATrialMapFeature();

	virtual void Interact(APawn *Pawn) PURE_VIRTUAL(ATrialMapFeature::Interact, );

	virtual FInteractPrompt GetPrompt() const { return FInteractPrompt(); }

	static ATrialMapFeature *FindNearestInRange(APawn *Pawn);

	static void ShowMessage(const FText &Message);

	static void ShowMessageTo(const APawn *Pawn, const FText &Message);

	FName GetFeatureId() const;

	virtual void RefreshFromRun() { RefreshHint(); }
	bool IsWithinReach(const APawn *Pawn) const;

	// D-103
	FName GetFeatureIdFor(const APawn *Pawn) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual FString GetHintText() const PURE_VIRTUAL(ATrialMapFeature::GetHintText, return FString(););

	void RefreshHint();

	UTrialRunSubsystem *GetTrialRun() const;


	UPROPERTY(VisibleAnywhere, Category = "Feature")
	TObjectPtr<UStaticMeshComponent> FeatureMesh;

	UPROPERTY(VisibleAnywhere, Category = "Feature")
	TObjectPtr<UBoxComponent> InteractionTrigger;

private:
	UFUNCTION()
	void OnTriggerBeginOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor,
							   UPrimitiveComponent *OtherComp, int32 OtherBodyIndex,
							   bool bFromSweep, const FHitResult &SweepResult);

	UFUNCTION()
	void OnTriggerEndOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor,
							 UPrimitiveComponent *OtherComp, int32 OtherBodyIndex);

	TWeakObjectPtr<APawn> PawnInRange;
};

/** Opens once per run and gives one item rolled from its loot pool (Q-188). */
UCLASS()
class WORLD_OF_REFRACTION_API ATrialChest : public ATrialMapFeature
{
	GENERATED_BODY()

public:
	virtual void Interact(APawn *Pawn) override;
	virtual FInteractPrompt GetPrompt() const override;

	FGameplayTag GetLootPool() const;

	bool IsOpenedForLocalPlayer() const;

protected:
	virtual FString GetHintText() const override;

	/** Optional: a pool of its own, overriding the zone's (a special chest). */
	UPROPERTY(EditInstanceOnly, Category = "Chest", meta = (Categories = "Source"))
	FGameplayTag LootPool;
};

/** Read once and its entry goes into the run's found list: the placeholder journal (Q-188). */
UCLASS()
class WORLD_OF_REFRACTION_API ATrialLoreObject : public ATrialMapFeature
{
	GENERATED_BODY()

public:
	ATrialLoreObject();

	virtual void Interact(APawn *Pawn) override;
	virtual FInteractPrompt GetPrompt() const override;

protected:
	virtual FString GetHintText() const override;

	UPROPERTY(EditInstanceOnly, Category = "Lore")
	FText Title;

	UPROPERTY(EditInstanceOnly, Category = "Lore", meta = (MultiLine = true))
	FText Body;

	/** What it is, shown in the journal ("Note", "Overheard"). */
	UPROPERTY(EditInstanceOnly, Category = "Lore")
	ELoreKind Kind = ELoreKind::Inscription;
};

/** The way into the boss fight: pressing interact is the player's choice to start it (Q-188). */
UCLASS()
class WORLD_OF_REFRACTION_API ABossArenaTrigger : public ATrialMapFeature
{
	GENERATED_BODY()

public:
	virtual void Interact(APawn *Pawn) override;
	virtual FInteractPrompt GetPrompt() const override;

	UCharacterData *GetBoss() const;

protected:
	virtual FString GetHintText() const override;

	/** Fought when the run has no variation boss (a trial without variations). The fight needs an
	 *  active trial, so enter through the trial door. */
	UPROPERTY(EditInstanceOnly, Category = "Boss")
	TObjectPtr<UCharacterData> FallbackBoss;

	/** Set to give this boss its own AI tier; otherwise the trial difficulty picks it (bosses still harden by phase, B-193). (D-136, Q-344) */
	UPROPERTY(EditInstanceOnly, Category = "Boss")
	bool bOverrideAIDifficulty = false;

	UPROPERTY(EditInstanceOnly, Category = "Boss", meta = (EditCondition = "bOverrideAIDifficulty"))
	EAIDifficulty Difficulty = EAIDifficulty::Hard;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// S-12 (D-212): the battle transition breaks the frame before the travel, as a field fight's join window lets it
	void ChallengeBoss();

	TArray<UCharacterData *> GetLivingParty() const;

	FTimerHandle ChallengeTimer;
};
