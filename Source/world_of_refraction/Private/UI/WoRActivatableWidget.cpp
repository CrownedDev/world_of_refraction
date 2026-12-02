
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

FReply UWoRActivatableWidget::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	const FReply Reply = Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	if (Reply.IsEventHandled())
	{
		return Reply;
	}
	// S-31c: a click on empty screen space would bubble to the game viewport, which takes keyboard focus and the arrows stop working
	UWidget *Target = GetDesiredFocusTarget();
	return FReply::Handled().SetUserFocus(Target ? Target->TakeWidget() : TakeWidget(), EFocusCause::Mouse);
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
