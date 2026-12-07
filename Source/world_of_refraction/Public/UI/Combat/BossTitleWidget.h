// S-88

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BossTitleWidget.generated.h"

class UTextBlock;

/** The boss's name over the code-built entrance (no OpeningSequence): a plain C++ placeholder until a CommonUI title (D-024). */
UCLASS()
class WORLD_OF_REFRACTION_API UBossTitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetBossName(const FText &Name);
	FText GetBossName() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FText BossName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;
};
