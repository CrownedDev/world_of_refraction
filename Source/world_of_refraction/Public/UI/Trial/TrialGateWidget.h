// Q-183, D-024

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Trial/TrialGate.h"
#include "TrialGateWidget.generated.h"

class UButton;
class UTextBlock;
class UTrialData;

UCLASS()
class WORLD_OF_REFRACTION_API UTrialGateWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static UTrialGateWidget *Open(APlayerController *PC, UTrialData *Trial);

	void Refresh();

	FString GetTrialGateString() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleVariationClicked();

	UFUNCTION()
	void HandleDifficultyClicked();

	UFUNCTION()
	void HandleEnterClicked();

	UFUNCTION()
	void HandleCancelClicked();

	void Close();

	UPROPERTY()
	TObjectPtr<UTrialData> Trial;

	int32 VariationIndex = INDEX_NONE;
	ETrialDifficulty Difficulty = TrialGate::DEFAULT_DIFFICULTY;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY()
	TObjectPtr<UTextBlock> VariationText;

	UPROPERTY()
	TObjectPtr<UButton> VariationButton;

	UPROPERTY()
	TObjectPtr<UTextBlock> DifficultyText;
};
