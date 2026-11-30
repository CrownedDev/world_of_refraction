// D-004, D-045, D-042, D-043, Q-076, D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Party/Party.h"
#include "PartyControlWidget.generated.h"

class UButton;
class UTextBlock;
class UParty;

UCLASS()
class WORLD_OF_REFRACTION_API UPartyControlWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UPartyControlWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetPartyControlString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	static_assert(PartyConstants::MAX_PARTY_MEMBERS == 3, "Add a slot handler per party slot");

	UFUNCTION()
	void HandleSlot1Clicked();

	UFUNCTION()
	void HandleSlot2Clicked();

	UFUNCTION()
	void HandleSlot0FormationClicked();

	UFUNCTION()
	void HandleSlot1FormationClicked();

	UFUNCTION()
	void HandleSlot2FormationClicked();

	UFUNCTION()
	void HandleFallSettingClicked();

	UFUNCTION()
	void HandleReviveFallenClicked();

	/** Step a run-only member's weapon or ring through the armoury. (Q-076) */
	UFUNCTION()
	void HandleSlot1RunWeaponClicked();

	UFUNCTION()
	void HandleSlot2RunWeaponClicked();

	UFUNCTION()
	void HandleSlot1RunRingClicked();

	UFUNCTION()
	void HandleSlot2RunRingClicked();

	/** Pay Gold to repair the party's carried gear, as at a rest spot. */
	UFUNCTION()
	void HandleRepairGearClicked();

	/** Closes this screen and opens the field skill picker (UFieldSkillPickerWidget). */
	UFUNCTION()
	void HandleFieldSkillClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UFUNCTION()
	void HandlePartyChanged(UParty *Party);

	void ToggleSlot(int32 SlotIndex);

	void CycleFormation(int32 SlotIndex);

	void CycleRunGear(int32 SlotIndex, bool bWeapon);

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SlotTexts;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> SlotButtons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> FormationTexts;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> FormationButtons;

	/** Per slot; shown only for run-only members. */
	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> RunWeaponTexts;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> RunWeaponButtons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> RunRingTexts;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> RunRingButtons;

	UPROPERTY()
	TObjectPtr<UTextBlock> FallSettingText;

	UPROPERTY()
	TObjectPtr<UTextBlock> RepairGearText;

	/** The repair button, greyed out when the wallet has no authority (a co-op guest). */
	UPROPERTY(Transient)
	TObjectPtr<UButton> RepairGearButton;

	/** Shared gear another member wears, taken out of a loadout. (Q-091) */
	UPROPERTY()
	TObjectPtr<UTextBlock> GearClashText;
};
