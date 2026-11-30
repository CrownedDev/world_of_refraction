
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UI/Coop/HostHandOverModel.h"
#include "HostLostCardWidget.generated.h"

class UBorder;
class UTextBlock;
struct FActorsInitializedParams;

UCLASS()
class WORLD_OF_REFRACTION_API UHostLostCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UHostLostCardWidget(const FObjectInitializer &ObjectInitializer);

	void Refresh(const FHostLostCard &InCard);
	const FHostLostCard &GetCard() const { return Card; }

	void PressStop();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	FHostLostCard Card;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HostText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> KeptText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Pips;
};

/** Shows and hides the host-lost card as the hand-over moves on, in whichever world is up. */
UCLASS()
class WORLD_OF_REFRACTION_API UHostLostCardPresenter : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	UHostLostCardWidget *GetCard() const { return Card.Get(); }

	void Sync();

private:
	void HandleWorldActorsInitialized(const FActorsInitializedParams &Params);
	void Hide();

	TWeakObjectPtr<UHostLostCardWidget> Card;
	int32 PlayerRetries = 0;
	FDelegateHandle StepChangedHandle;
	FDelegateHandle WorldInitHandle;
};
