// D-117, D-024
// OBSOLETE (B-339, D-131): wor.UI.Inventory (UInventoryWidget) does this as one of its verbs; delete after Crown's PIE.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "GiveWidget.generated.h"

class UButton;
class UTextBlock;
class UPoolSubsystem;

UCLASS()
class WORLD_OF_REFRACTION_API UGiveWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UGiveWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetGiveString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	struct FMember
	{
		FName Key;
		FText Name;
	};

	struct FGiveChoice
	{
		FGuid GearID;
		FCrystalId Item;
		int32 Count = 0;
		TWeakObjectPtr<const UObject> Skill;
		FText Label;
		bool IsGear() const { return GearID.IsValid(); }
		bool IsSkill() const { return Skill.IsValid(); }
	};

	TArray<FMember> GatherMembers() const;
	TArray<FGiveChoice> GatherChoices() const;
	UPoolSubsystem *GetPool() const;

	FName GiverKey() const;
	FName ReceiverKey() const;

	void GiveSelected(int32 Count);

	UFUNCTION()
	void HandleNextGiverClicked();

	UFUNCTION()
	void HandleNextItemClicked();

	UFUNCTION()
	void HandleNextReceiverClicked();

	UFUNCTION()
	void HandleGiveOneClicked();

	UFUNCTION()
	void HandleGiveStackClicked();

	/** The receiver asks the giver for the chosen skill (WoRGive::TryRequestSkill). */
	UFUNCTION()
	void HandleRequestClicked();

	/** The giver's player teaches the chosen skill to the receiver, another player's character, for Mentor Tokens (WoRGive::TryTeachSkill). (D-154) */
	UFUNCTION()
	void HandleTeachClicked();

	UFUNCTION()
	void HandleCloseClicked();

	int32 GiverIndex = 0;
	int32 ReceiverIndex = 1;
	int32 SelectedIndex = 0;

	FText StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> GiverText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ItemText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ReceiverText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	UPROPERTY()
	TObjectPtr<UButton> GiveOneButton;

	UPROPERTY()
	TObjectPtr<UButton> GiveStackButton;

	UPROPERTY()
	TObjectPtr<UButton> RequestButton;

	UPROPERTY()
	TObjectPtr<UButton> TeachButton;
};
