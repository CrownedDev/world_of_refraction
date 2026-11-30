// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TurnOrderStripWidget.generated.h"

class AActor;
class UTurnManager;
class UTurnStateComponent;
class UPanelWidget;
class UTurnOrderSlotWidget;

/** UTurnOrderStripWidget Native C++ base for WBP_TurnOrderStrip. */
UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UTurnOrderStripWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Spawn slots and bind to TurnManager::OnTurnStarted. */
	UFUNCTION(BlueprintCallable, Category = "Turn Order")
	void InitialiseForCombat();

	/** Unbind delegates and clear slot widgets. */
	UFUNCTION(BlueprintCallable, Category = "Turn Order")
	void TeardownStrip();

	/** Number of upcoming turns to display after current actor. Total slots = 1 + this. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn Order")
	int32 PreviewCount = 4;

	/** Slot widget class. Set in WBP defaults (e.g. WBP_TurnOrderSlot_New). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turn Order")
	TSubclassOf<UTurnOrderSlotWidget> SlotWidgetClass;

protected:
	virtual void NativeDestruct() override;
	virtual void BeginDestroy() override;

	/** Container that holds the slot widgets (typically a Horizontal Box). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UPanelWidget *SlotContainer;

	UFUNCTION()
	void HandleTurnStarted(AActor *Actor, int32 TurnNumber);
	/** The GameState's turn state changed (server refresh or client replication). */
	UFUNCTION()
	void HandleTurnStateChanged();

private:
	UPROPERTY()
	TArray<UTurnOrderSlotWidget *> Slots;

	TWeakObjectPtr<UTurnManager> CachedTurnManager;
	TWeakObjectPtr<UTurnStateComponent> CachedTurnState;

	bool bInitialised = false;

	int32 CurrentTurnNumber = 0;

	void SpawnSlots();

	void RefreshSlots();
};