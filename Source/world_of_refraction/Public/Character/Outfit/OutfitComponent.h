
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

	/** S-5: puts an outfit on any actor (an enemy or NPC at spawn), adding the component when missing. Empty outfit: nothing added, nullptr. */
	static UOutfitComponent *WearOutfit(AActor &Wearer, const FOutfitSet &Outfit, USkeletalMeshComponent *Body);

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
