
#pragma once

#include "CoreMinimal.h"
#include "UI/WoRActivatableWidget.h"
#include "WoRTestScreen.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API UWoRTestScreen : public UWoRActivatableWidget
{
	GENERATED_BODY()

public:
	UWoRTestScreen(const FObjectInitializer &ObjectInitializer);

	void PressBack() { HandleBackAction(); }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
};
