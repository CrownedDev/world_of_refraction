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

	static ULoadingScreenSubsystem *Get(const UObject *WorldContext);

	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	void Show();

	void ShowForPreview();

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
	FName LastShown;
};
