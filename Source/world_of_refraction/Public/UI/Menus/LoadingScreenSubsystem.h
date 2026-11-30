// LoadingScreenSubsystem.h
// B-468 (D-203): the loading screen over a hub <-> trial travel. Shown by UTrialRunSubsystem::TravelTo's hub and
// trial callers just before the level change, drawn as a Slate widget on the game viewport (above the level, so
// OpenLevel and seamless travel can't remove it), and taken down once the new map has loaded and
// WoRLoadingScreen::MIN_SHOW_SECONDS have passed. Never shown for a fight: the battle transition covers that.
// A travel that never happens (a client's, a refused one) is cleared by MAX_SHOW_SECONDS.
// No Tick: a one-shot core ticker takes it down.
// Debug: wor.UI.ShowLoading shows it for MIN_SHOW_SECONDS without a travel; wor.UI.PrintLoading logs the cards.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UI/Menus/LoadingScreenModel.h"
#include "LoadingScreenSubsystem.generated.h"

class SWidget;
class UWorld;

UCLASS()
class WORLD_OF_REFRACTION_API ULoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** A shown screen that no map load ends is taken down after this long. */
	static constexpr float MAX_SHOW_SECONDS = 30.0f;

	/** Null-safe lookup from any object with a world. */
	static ULoadingScreenSubsystem *Get(const UObject *WorldContext);

	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	/** Puts the screen up with a card the player has met (none if nothing is read yet). Does nothing when it is
	 *  already up or the machine has no local view. */
	void Show();

	/** Debug: Show, then down after MIN_SHOW_SECONDS with no travel. */
	void ShowForPreview();

	/** Takes it down at once. */
	void Hide();

	bool IsShown() const { return Widget.IsValid(); }
	FName GetLastShownCardId() const { return LastShown; }

private:
	void HandlePostLoadMap(UWorld *World);
	void ScheduleHide(float AfterSeconds);
	bool HandleHideTicker(float DeltaTime);

	TSharedPtr<SWidget> Widget;
	FTSTicker::FDelegateHandle HideHandle;
	double ShownAtSeconds = 0.0;
	bool bMapLoaded = false;
	/** The last card shown, so the next screen differs. Lives with the game instance, not the world. */
	FName LastShown;
};
