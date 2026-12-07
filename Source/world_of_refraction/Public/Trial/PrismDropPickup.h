// D-160
// TODO(B-235 co-op): each player's own pickup.

#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialMapFeature.h"
#include "PrismDropPickup.generated.h"

class UTrialRunSubsystem;

UCLASS()
class WORLD_OF_REFRACTION_API APrismDropPickup : public ATrialMapFeature
{
	GENERATED_BODY()

public:
	APrismDropPickup();

	virtual void Interact(APawn *Pawn) override;
	virtual FInteractPrompt GetPrompt() const override;

	bool PickUp(APawn *Pawn = nullptr);

	static APrismDropPickup *PlaceForRun(UWorld *World, UTrialRunSubsystem &Run);

	static int32 CountIn(const UWorld *World);
	// Q-S85: true while Pawn is near an untaken pile, or for a short grace after the pile is taken
	static bool HoldsBackFight(const AActor *Pawn);
	bool IsTaken() const { return bTaken; }

protected:
	virtual void BeginPlay() override;
	virtual FString GetHintText() const override;

private:
	UFUNCTION()
	void OnPickupBeginOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor, UPrimitiveComponent *OtherComp,
							  int32 OtherBodyIndex, bool bFromSweep, const FHitResult &SweepResult);

	UFUNCTION()
	void OnPickupEndOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor, UPrimitiveComponent *OtherComp,
							int32 OtherBodyIndex);

	TSet<TWeakObjectPtr<APawn>> ArrivedInside;

	double PlacedTime = 0.0;
	bool bTaken = false;
};
