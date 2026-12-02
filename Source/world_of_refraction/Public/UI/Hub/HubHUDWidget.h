// D-181, D-216, D-217
// OBSOLETE once this passes PIE: the old on-screen debug hints ("Press E to ...", WoRInteract::ShowHint).

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Currency/CurrencyTypes.h"
#include "UI/Hub/HubHUDModel.h"
#include "HubHUDWidget.generated.h"

class UBorder;
class UCurrencyComponent;
class UImage;
class USizeBox;
class UTextBlock;

/** B-503i (mockup hub/hud): a party strip card's frame: a dark fill and a thin light outline, the top-left corner cut.
 *  It only paints: put it behind the card's content in an overlay.
 *  OBSOLETE (B-503j): unused since the strip took the battle card's look (D-216); delete after B-503j's PIE pass. */
UCLASS()
class WORLD_OF_REFRACTION_API UHubHUDCardFrame : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetFillColor(const FLinearColor &Color)
	{
		FillColor = Color;
		InvalidateLayoutAndVolatility();
	}

	FLinearColor FillColor = FLinearColor::Black;
	FLinearColor OutlineColor = FLinearColor::White;

protected:
	virtual int32 NativePaint(const FPaintArgs &Args, const FGeometry &AllottedGeometry, const FSlateRect &MyCullingRect,
							  FSlateWindowElementList &OutDrawElements, int32 LayerId, const FWidgetStyle &InWidgetStyle,
							  bool bParentEnabled) const override;
};

/** B-503m5 (D-218, mockup hub/hud/v2/3_trial_wheel_open): the field wheel's round body: a dark disc, the picked slice
 *  lit, the lines between slices and the middle circle. It only paints: the names and the middle's text sit on top.
 *  OBSOLETE (B-514, D-222): the quick strip replaced the wheel and nothing builds this; delete after B-514's PIE pass. */
UCLASS()
class WORLD_OF_REFRACTION_API UHubHUDWheelRing : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetWheel(int32 InSliceCount, int32 InPickedSlice, float InHubRadius)
	{
		SliceCount = InSliceCount;
		PickedSlice = InPickedSlice;
		HubRadius = InHubRadius;
		InvalidateLayoutAndVolatility();
	}
	int32 GetSliceCount() const { return SliceCount; }

	FLinearColor FillColor = FLinearColor::Black;
	FLinearColor HubColor = FLinearColor::Black;
	FLinearColor LitColor = FLinearColor::White;
	FLinearColor LineColor = FLinearColor::White;

protected:
	virtual int32 NativePaint(const FPaintArgs &Args, const FGeometry &AllottedGeometry, const FSlateRect &MyCullingRect,
							  FSlateWindowElementList &OutDrawElements, int32 LayerId, const FWidgetStyle &InWidgetStyle,
							  bool bParentEnabled) const override;

private:
	int32 SliceCount = 0;
	int32 PickedSlice = INDEX_NONE;
	float HubRadius = 0.0f;
};

UCLASS()
class WORLD_OF_REFRACTION_API UHubHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Refresh();

	// D-217
	void ShowFieldAttack(const struct FFieldAttackEntry &Entry);

	// D-222, D-218
	bool ShowFieldAttackWheel(const TArray<struct FFieldAttackEntry> &Entries, int32 Picked, int32 InHand = INDEX_NONE);
	void HideFieldAttackWheel();
	int32 GetFieldWheelCapacity() const { return StripTiles.Num(); }
	int32 GetFieldWheelSliceUnderCursor(bool &bOnWheel) const;

	const FHubHUDPrompt &GetPrompt() const { return Prompt; }
	bool IsMoneyShown() const { return bMoneyShown; }

	/** S-61: a short player message over the party strip (a refusal, a chest found empty). False when no field HUD is up. */
	static bool ShowToast(const FText &Message);
	FText GetToastText() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry &MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void BindWallet();
	void PlacePrompt();

	UFUNCTION()
	void HandleCurrencyChanged(ECurrencyType Currency, uint8 SubKey, int32 NewBalance);

	FHubHUDPrompt Prompt;
	bool bMoneyShown = false;
	float MoneyChangedAtSeconds = -1.0f;
	FTimerHandle RefreshTimer;
	FTimerHandle QuestTimer;
	FTimerHandle ToastTimer;
	void RefreshQuestLine();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ToastBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ToastText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PromptBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptKey;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptVerb;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptWhat;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> MoneyBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyValue;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyLabel;
	/** The tracked quest's step, in a run. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> QuestBox;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QuestText;
	/** The field attack strip above each card, built at the Trial level only (none in the hub). (D-217) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> AttackStrips;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> AttackStripTexts;
	int32 AttackStripCard = INDEX_NONE;
	void SetFieldAttack(const struct FFieldAttackEntry &Entry);
	void RefreshFieldAttack();

	/** The quick strip, built once on every map (B-528: the hub too), shown while it is open. (D-222) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> StripTiles;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> StripTileGaps;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> StripTileRings;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USizeBox>> StripTileSizes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> StripTileFills;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> StripIcons;
	/** On an adapter's tile (its socket frame in StripIcons), its crystal's badge. (D-229) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> StripIconCentres;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> StripOffHandIcons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StripTileNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> StripInHandTags;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StripUpArrows;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StripDownArrows;
	/** The whole strip: one framed panel around the row and the text under it. */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> StripBox;
	/** The world dimmed behind the open strip (under the cards). */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> StripDim;
	/** Under the row: the piece's name; under it, quieter, its type and source. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StripName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StripReading;
	/** The strip's keys, bottom right, while it is open. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WheelHints;
	void BuildFieldAttackWheel(class UCanvasPanel *Canvas);

	/** The party strip's cards, built once (PartyConstants::MAX_PARTY_MEMBERS) at the map's level (B-503j), filled on Refresh. */
	UPROPERTY(Transient)
	TArray<FBattleHUDCard> PartyCards;
	/** Each card's column (its strip over it), shown and hidden whole so a hidden card leaves no gap. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> PartyColumns;
	void BuildPartyStrip(class UCanvasPanel *Canvas);
	void RefreshPartyStrip();

	TWeakObjectPtr<UCurrencyComponent> BoundWallet;
};
