// D-203
// Never shown for a fight: the battle transition covers that.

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
	static constexpr float MAX_SHOW_SECONDS = 30.0f;

	/** S-7c: the longest a hold keeps the screen up past the map load. */
	static constexpr float MAX_HOLD_SECONDS = 3.0f;

	static ULoadingScreenSubsystem *Get(const UObject *WorldContext);

	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	void Show();

	void ShowForPreview();

	void Hide();

	bool IsShown() const { return Widget.IsValid(); }

	/** S-7c: keep the screen up past the map load (at most MAX_HOLD_SECONDS) until every Hold is Released, so work
	 *  that hitches (the battle preload's warm-up) runs while the arrival is still covered. */
	void Hold();
	void Release();
	FName GetLastShownCardId() const { return LastShown; }

private:
	void HandlePostLoadMap(UWorld *World);
	void ScheduleHide(float AfterSeconds);
	bool HandleHideTicker(float DeltaTime);

	TSharedPtr<SWidget> Widget;
	FTSTicker::FDelegateHandle HideHandle;
	double ShownAtSeconds = 0.0;
	double MapLoadedSeconds = 0.0;
	bool bMapLoaded = false;
	int32 Holds = 0;
	FName LastShown;
};
