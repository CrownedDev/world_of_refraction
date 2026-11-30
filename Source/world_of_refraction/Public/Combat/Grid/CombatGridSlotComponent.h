
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/Grid/FCombatGridPosition.h"
#include "CombatGridSlotComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGridSlotChanged, AActor *, Actor);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UCombatGridSlotComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatGridSlotComponent();

	void SetSlot(const FCombatGridPosition &Position);

	void ClearSlot();

	bool GetSlot(FCombatGridPosition &OutPosition) const;

	/** Fired on every machine when the slot changes (a client: when it arrives). */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Grid")
	FOnGridSlotChanged OnSlotChanged;

	static UCombatGridSlotComponent *Find(const AActor *Actor);

	FString GetDebugString() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Slot();

	UPROPERTY(ReplicatedUsing = OnRep_Slot)
	FCombatGridPosition Slot;

	UPROPERTY(ReplicatedUsing = OnRep_Slot)
	bool bOnGrid = false;
};
