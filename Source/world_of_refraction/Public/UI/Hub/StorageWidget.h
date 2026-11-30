// D-117, Q-321, D-024
// OBSOLETE (B-339, D-131): wor.UI.Inventory (UInventoryWidget) does this as one of its verbs; delete after Crown's PIE.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "StorageWidget.generated.h"

class UButton;
class UTextBlock;
class UPoolSubsystem;

UCLASS()
class WORLD_OF_REFRACTION_API UStorageWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UStorageWidget *Open(APlayerController *PC);

	void Refresh();

	FString GetStorageString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	struct FMember
	{
		FName Key;
		FText Name;
	};

	struct FStorageChoice
	{
		FGuid GearID;
		FCrystalId Item;
		int32 Count = 0;
		FText Label;
		bool bMine = false;
		bool IsGear() const { return GearID.IsValid(); }
	};

	TArray<FMember> GatherMembers() const;
	TArray<FStorageChoice> GatherChoices() const;
	UPoolSubsystem *GetPool() const;
	FName MemberKey() const;

	void MoveSelected(int32 Count);

	UFUNCTION()
	void HandleNextCharacterClicked();

	UFUNCTION()
	void HandleNextItemClicked();

	UFUNCTION()
	void HandleMoveOneClicked();

	UFUNCTION()
	void HandleMoveStackClicked();

	UFUNCTION()
	void HandleCloseClicked();

	int32 MemberIndex = 0;
	int32 SelectedIndex = 0;

	FText StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> MemberText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ItemText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLine;

	UPROPERTY()
	TObjectPtr<UButton> MoveOneButton;

	UPROPERTY()
	TObjectPtr<UButton> MoveStackButton;
};
