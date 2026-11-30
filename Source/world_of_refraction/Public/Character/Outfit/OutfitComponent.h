// OutfitComponent.h
// B-279c (Design/CharacterCustomisation.md §4): wears an FOutfitSet on a pawn. One skeletal mesh component per slot,
// attached to the body mesh and following it by Leader Pose (no mesh merging unless profiling asks for it). Each
// piece's material gets its colour keys through a dynamic instance. Event-driven: ApplyOutfit runs when the outfit or
// the body changes, never per tick. Debug: GetOutfitString, wor.Outfit.Print.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/Outfit/OutfitPieceData.h"
#include "OutfitComponent.generated.h"

class USkeletalMeshComponent;

UCLASS(ClassGroup = (Character), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UOutfitComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOutfitComponent();

	int32 ApplyOutfit(const FOutfitSet &Outfit, USkeletalMeshComponent *Body);

	const UOutfitPieceData *GetWornPiece(EOutfitSlot Slot) const;

	bool HidesHair() const;

	FString GetOutfitString() const;

private:
	/** Indexed by EOutfitSlot. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<const UOutfitPieceData>> WornPieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> SlotMeshes;
};
