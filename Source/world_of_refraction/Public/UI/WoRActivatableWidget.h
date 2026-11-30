
#pragma once

#include "CommonActivatableWidget.h"
#include "CoreMinimal.h"
#include "WoRActivatableWidget.generated.h"

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRActivatableWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	// D-233
	void ShowCursorNextTick();
};
