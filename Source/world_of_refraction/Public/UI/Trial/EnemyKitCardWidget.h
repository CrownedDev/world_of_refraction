// D-225, D-187

#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialPoolLook.h"
#include "UI/WoRActivatableWidget.h"
#include "EnemyKitCardWidget.generated.h"

class APlayerController;
class UTextBlock;

// OBSOLETE (S-48): the field use opens UAppraiseTagWidget; remove this card after Crown's PIE pass of the tag (wor.UI.PreviewKitCard still opens it).
UCLASS()
class WORLD_OF_REFRACTION_API UEnemyKitCardWidget : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UEnemyKitCardWidget(const FObjectInitializer &ObjectInitializer);

	static UEnemyKitCardWidget *Open(APlayerController *PC, const FEnemyKitCard &Card);

	void SetCard(const FEnemyKitCard &InCard);
	const FEnemyKitCard &GetCard() const { return Card; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual UWidget *NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	void Refresh();

	FEnemyKitCard Card;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ClassText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PiecesText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkillsText;
};
