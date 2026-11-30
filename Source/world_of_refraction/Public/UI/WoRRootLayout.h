
#pragma once

#include "CommonUserWidget.h"
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "WoRRootLayout.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;

/** The root layout's layer stacks, bottom to top (B-103). */
UENUM(BlueprintType)
enum class EWoRUILayer : uint8
{
	Game UMETA(DisplayName = "Game"),
	Menu UMETA(DisplayName = "Menu"),
	Modal UMETA(DisplayName = "Modal")
};

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRRootLayout : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	/** Push a widget onto the menu layer and activate it. */
	UFUNCTION(BlueprintCallable, Category = "Root Layout")
	UCommonActivatableWidget *PushToMenu(TSubclassOf<UCommonActivatableWidget> WidgetClass);

	/** Remove the top widget from the menu layer. No-op when the layer is empty.
	 *  The stack re-activates the entry beneath automatically. */
	UFUNCTION(BlueprintCallable, Category = "Root Layout")
	void PopMenu();

	/** Push onto any layer (same pooling caveat as PushToMenu). A missing ModalLayer
	 *  falls back to MenuLayer with a warning. */
	UFUNCTION(BlueprintCallable, Category = "Root Layout")
	UCommonActivatableWidget *PushToLayer(EWoRUILayer Layer, TSubclassOf<UCommonActivatableWidget> WidgetClass);

	/** Remove the top widget of a layer. No-op when it is empty. */
	UFUNCTION(BlueprintCallable, Category = "Root Layout")
	void PopLayer(EWoRUILayer Layer);

	UCommonActivatableWidgetStack *GetLayerStack(EWoRUILayer Layer) const;

	FString GetRootLayoutString() const;

	bool HasActiveScreen() const;

	void RunWhenAllClosed(TFunction<void()> Action);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

	void HandleDisplayedWidgetChanged(UCommonActivatableWidget *Displayed);

	/** Persistent gameplay HUD layer. Present but EMPTY for now — the existing
	 *  viewport-added HUD (party strip, combat panels) moves here in a later
	 *  cluster, not this one. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	UCommonActivatableWidgetStack *GameLayer;

	/** Menu layer — the party menu and anything else non-modal pushes here. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	UCommonActivatableWidgetStack *MenuLayer;

	/** Modal layer — confirm dialogs and anything that sits above menus (B-103).
	 *  TODO: add a ModalLayer stack to the root layout WBP (editor), above MenuLayer. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	UCommonActivatableWidgetStack *ModalLayer;

private:
	TFunction<void()> WhenAllClosed;

	void SetPartyStripHidden(bool bHidden);
	TArray<TPair<TWeakObjectPtr<UWidget>, ESlateVisibility>> HiddenStrips;
	// OBSOLETE with those hints (after B-443's PIE pass).
	bool bPausedScreenMessages = false;
};
