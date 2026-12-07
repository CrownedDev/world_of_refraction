// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "Combat/Defense/EDefenseType.h"
#include "DefensePromptWidget.generated.h"

class AActor;
class UBorder;
class UDefenseSystem;
class UImage;
class UTextBlock;
struct FDefenseResult;

/** UDefensePromptWidget Shows the defense prompt when the local player's character must block / parry / dodge. */
UCLASS()
class WORLD_OF_REFRACTION_API UDefensePromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Bind to UDefenseSystem delegates. */
	UFUNCTION(BlueprintCallable, Category = "Defense Prompt")
	void InitialiseForCombat();

	/** Unbind delegates. */
	UFUNCTION(BlueprintCallable, Category = "Defense Prompt")
	void TeardownPrompt();

	FString GetPromptStateString() const;

	bool IsShowingIcon() const;
	FText GetShownText() const;

	/** Seconds the outcome text stays up after a window closes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Defense Prompt", meta = (ClampMin = 0))
	float ResultDisplaySeconds = 0.8f;

	/** Cosmetic hook, once per impact (S-17). Native default: the shield (or DEFEND!) until the impact, TimeUntilWindow seconds away. */
	UFUNCTION(BlueprintNativeEvent, Category = "Defense Prompt")
	void ShowCue(AActor* Defender, float TimeUntilWindow);
	virtual void ShowCue_Implementation(AActor* Defender, float TimeUntilWindow);

	/** Cosmetic hook. Native default: clears the prompt; the impacts' cues show the shield (S-17). */
	UFUNCTION(BlueprintNativeEvent, Category = "Defense Prompt")
	void ShowPrompt(AActor* Defender, float WindowDuration, float AttackSize);
	virtual void ShowPrompt_Implementation(AActor* Defender, float WindowDuration, float AttackSize);

	/** Cosmetic hook. Native default: show the outcome, then auto-hide. */
	UFUNCTION(BlueprintNativeEvent, Category = "Defense Prompt")
	void HidePrompt(const FDefenseResult& Result);
	virtual void HidePrompt_Implementation(const FDefenseResult& Result);

	/** S-93: what the window's close shows, from its impacts' real outcomes when any were judged (a late press took the hit:
	 *  not a success, though the close counted the press); else the close's own result. */
	static FDefenseResult GetShownResult(const FDefenseResult& CloseResult, int32 ImpactsJudged, int32 ImpactsDefended, EDefenseType LastDefended);

	/** S-93: per impact, from UDefenseSystem::OnDefenseResolved (None: the hit landed). */
	UFUNCTION() void HandleDefenseResolved(AActor* Defender, AActor* Attacker, EDefenseType DefenseType, bool bPerfect, int32 ImpactIndex, float AttackEnergyCost);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual void BeginDestroy() override;

	UFUNCTION() void HandleDefenseCueTriggered(AActor* Defender, float TimeUntilWindow);
	UFUNCTION() void HandleDefenseWindowOpened(AActor* Defender, float AttackSize, float WindowDuration);
	UFUNCTION() void HandleDefenseWindowClosed(AActor* Defender, const FDefenseResult& Result);

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PromptText;

	/** The window's shield on its dark plate (B-604c). A WBP skin without them keeps the text. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UBorder> IconPlate;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UImage> ShieldIcon;

private:
	UPROPERTY()
	TWeakObjectPtr<UDefenseSystem> CachedDefenseSystem;

	FTimerHandle HideTimerHandle;

	bool bBound = false;

	// S-93: the open window's impacts, judged
	int32 ImpactsJudged = 0;
	int32 ImpactsDefended = 0;
	EDefenseType LastDefended = EDefenseType::None;

	bool IsLocallyControlledDefender(const AActor* Defender) const;
	void SetPromptText(const FText& Text);
	bool ShowShield();
	/** S-17c: over the defender's head on screen, kept inside the screen edge, so the eye is where the hit lands. */
	void PlaceOverDefender(const AActor* Defender, float ExtraLiftPixels = 0.0f);
	void HideNow();
	void ClearHideTimer();
};
