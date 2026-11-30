
#include "UI/WoRActivatableWidget.h"

#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "Input/CommonUIActionRouterBase.h"
#include "TimerManager.h"

TOptional<FUIInputConfig> UWoRActivatableWidget::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu,
						  EMouseCaptureMode::NoCapture,
						  EMouseLockMode::DoNotLock,
						  /*bHideCursorDuringViewportCapture=*/false);
}

void UWoRActivatableWidget::ShowCursorNextTick()
{
	UWorld *World = GetWorld();
	if (!World)
	{
		return;
	}
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UCommonUIActionRouterBase *Router = IsActivated() ? UCommonUIActionRouterBase::Get(*this) : nullptr;
		if (Router)
		{
			Router->RefreshUIInputConfig();
		}
	}));
}
