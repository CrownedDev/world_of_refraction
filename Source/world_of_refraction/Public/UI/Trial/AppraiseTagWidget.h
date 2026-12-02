// S-48 (D-296.3, D-225): the Appraise tag (run/enemy_sight/v1)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Trial/TrialKitSight.h"
#include "AppraiseTagWidget.generated.h"

class APlayerController;
class UBorder;
class UCanvasPanelSlot;
class UTextBlock;

/**
 * A small tag over the appraised enemy: name, class, Mind / Body / Spirit, one tile per thing it can drop with the higher
 * chance. The player keeps moving: the tag takes only D-pad / arrow Left and Right (the lit tile) and B / Esc / Backspace (close);
 * every other key reaches the game.
 */
UCLASS()
class WORLD_OF_REFRACTION_API UAppraiseTagWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UAppraiseTagWidget(const FObjectInitializer &ObjectInitializer);

	/** Replaces a tag already open. Enemy: the actor the tag floats over. */
	static UAppraiseTagWidget *Open(APlayerController *PC, const FAppraiseTag &Tag, AActor *Enemy);

	/** S-49: the tag open now, else null (the Appraise key closes it; the hint hides under it). */
	static UAppraiseTagWidget *GetOpen();

	void Close();
	void MoveLit(int32 Step);
	int32 GetLit() const { return Lit; }
	const FAppraiseTag &GetTag() const { return Tag; }
	FString GetAppraiseTagWidgetString() const;

	/** The keys it takes; anything else goes on to the game. */
	static bool IsLookThroughLeftKey(const FKey &Key);
	static bool IsLookThroughRightKey(const FKey &Key);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry &MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent) override;

private:
	void RefreshLit();
	bool PlaceOverEnemy();

	FAppraiseTag Tag;
	TWeakObjectPtr<AActor> Enemy;
	int32 Lit = 0;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanelSlot> TagSlot;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> TileFrames;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LitName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LitLine;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LitCount;
};
