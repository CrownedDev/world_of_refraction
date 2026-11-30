
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Equipment/Crystals/FBrokenCrystalPayload.h"
#include "DurabilityHeaderWidget.generated.h"

class UTextBlock;
class URingData;
class UEvolutionItemData;
class UCrystalManager;
class UWeaponData;

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UDurabilityHeaderWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Refresh the header for the given actor. Reads class-specific
	 *  durability state (ring, weapon) and populates the lines.
	 *  Called by CombatCommandMenuWidget on each menu open. */
	UFUNCTION(BlueprintCallable, Category = "Durability Header")
	void RefreshForActor(AActor *InActor);

	/** Hide all lines and reset bound state. */
	UFUNCTION(BlueprintCallable, Category = "Durability Header")
	void Hide();

	/** Show the header (visibility flip — content is set by Refresh). */
	UFUNCTION(BlueprintCallable, Category = "Durability Header")
	void Show();

protected:
	virtual void NativeConstruct() override;
	virtual void BeginDestroy() override;

	/** Slot 1 durability — primary resource. */
	UPROPERTY(meta = (BindWidget))
	UTextBlock *Slot1DurText = nullptr;

	/** Slot 2 durability — secondary resource. */
	UPROPERTY(meta = (BindWidgetOptional))
	UTextBlock *Slot2DurText = nullptr;

private:
	TWeakObjectPtr<AActor> BoundActor;

	TWeakObjectPtr<UCrystalManager> BoundCrystalManager;

	void UpdateSlot1FromRing();

	void UpdateSlot1FromWeapon();

	void UpdateSlot2FromWeapon();

	void HideSlot1();

	void HideSlot2();

	void BindCrystalManager(UCrystalManager *CrystalMgr);
	void UnbindCrystalManager();

	/** Delegate handler for UCrystalManager::OnCrystalDurabilityChanged.
	 *  Routes weapon vs ring crystal updates to the right slot by holder type. */
	UFUNCTION()
	void HandleCrystalDurabilityChanged(AActor *Actor, UObject *Holder, int32 NewDurability, int32 MaxDurability);

	/** Delegate handler for UCrystalManager::OnCrystalBroken.
	 *  Re-detects resources after a break — auto-switch may change which
	 *  slot displays what. */
	UFUNCTION()
	void HandleCrystalBroken(AActor *Actor, UObject *Holder, FBrokenCrystalPayload Payload);
};
