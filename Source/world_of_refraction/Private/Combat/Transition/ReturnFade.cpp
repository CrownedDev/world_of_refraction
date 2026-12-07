#include "Combat/Transition/ReturnFade.h"

#include "Camera/PlayerCameraManager.h"
#include "Combat/Mechanics/AreaWeatherData.h"
#include "Components/TimelineComponent.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "GameFramework/PlayerController.h"
#include "UI/Menus/LoadingScreenSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Layout/SBorder.h"
#include "WoRLog.h"

namespace
{
	// over the combat HUD, under the loading screen (1000) and the battle transition's picture (10000)
	constexpr int32 RETURN_FADE_Z_ORDER = 900;
}

void WoRReturnFade::FClock::Start(double Now)
{
	Phase = EPhase::FadingOut;
	PhaseStart = Now;
}

bool WoRReturnFade::FClock::MapLoaded(double Now)
{
	if (Phase != EPhase::Black)
	{
		return false;
	}
	Phase = EPhase::Settling;
	PhaseStart = Now;
	FramesStart = Now;
	UpdatesInPhase = 0;
	return true;
}

bool WoRReturnFade::FClock::TravelFailed(double Now)
{
	if (Phase != EPhase::Black)
	{
		return false;
	}
	Phase = EPhase::FadingIn;
	PhaseStart = Now;
	UpdatesInPhase = 0;
	return true;
}

bool WoRReturnFade::FClock::Update(double Now, bool bCardShown)
{
	const double InPhase = Now - PhaseStart;
	++UpdatesInPhase;
	EPhase Next = Phase;
	switch (Phase)
	{
	case EPhase::FadingOut:
		Next = InPhase >= FADE_OUT_SECONDS ? EPhase::Black : Phase;
		break;
	case EPhase::Black:
		Next = InPhase >= MAX_BLACK_SECONDS ? EPhase::FadingIn : Phase;
		break;
	case EPhase::Settling:
	{
		if (bCardShown)
		{
			// S-109c: exposure kept adapting for seconds after the card went; the cut and uncut frames run after it, under the black
			UpdatesInPhase = 0;
			FramesStart = Now;
			Next = InPhase >= MAX_CARD_WAIT_SECONDS ? EPhase::FadingIn : Phase;
			break;
		}
		// S-109b: enough uncut frames for the fog and lighting to build up, or the cap on slow frames
		const bool bFramesSettled = UpdatesInPhase >= ARRIVAL_SETTLE_MIN_FRAMES &&
									(UpdatesInPhase >= ARRIVAL_CAMERA_CUT_FRAMES + ARRIVAL_HISTORY_FRAMES || Now - FramesStart >= MAX_ARRIVAL_SETTLE_SECONDS);
		Next = InPhase >= ARRIVAL_SETTLE_SECONDS && bFramesSettled ? EPhase::FadingIn : Phase;
		break;
	}
	case EPhase::FadingIn:
		Next = InPhase >= FADE_IN_SECONDS ? EPhase::Idle : Phase;
		break;
	default:
		break;
	}
	if (Next == Phase)
	{
		return false;
	}
	Phase = Next;
	PhaseStart = Now;
	UpdatesInPhase = 0;
	return true;
}

float WoRReturnFade::FClock::GetBlackAlpha(double Now) const
{
	const float InPhase = static_cast<float>(Now - PhaseStart);
	switch (Phase)
	{
	case EPhase::FadingOut:
		return FMath::Clamp(InPhase / FADE_OUT_SECONDS, 0.0f, 1.0f);
	case EPhase::Black:
	case EPhase::Settling:
		return 1.0f;
	case EPhase::FadingIn:
		return 1.0f - FMath::Clamp(InPhase / FADE_IN_SECONDS, 0.0f, 1.0f);
	default:
		return 0.0f;
	}
}

const TCHAR *WoRReturnFade::GetPhaseName(EPhase Phase)
{
	switch (Phase)
	{
	case EPhase::FadingOut: return TEXT("fading out");
	case EPhase::Black: return TEXT("black");
	case EPhase::Settling: return TEXT("settling");
	case EPhase::FadingIn: return TEXT("fading in");
	default: return TEXT("idle");
	}
}

UReturnFadeSubsystem *UReturnFadeSubsystem::Get(const UObject *WorldContext)
{
	const UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UReturnFadeSubsystem>() : nullptr;
}

void UReturnFadeSubsystem::Initialize(FSubsystemCollectionBase &Collection)
{
	Super::Initialize(Collection);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UReturnFadeSubsystem::HandlePostLoadMap);
	if (GEngine)
	{
		GEngine->OnTravelFailure().AddUObject(this, &UReturnFadeSubsystem::HandleTravelFailure);
	}
}

void UReturnFadeSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	TickHandle.Reset();
	Finish();
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	if (GEngine)
	{
		GEngine->OnTravelFailure().RemoveAll(this);
	}
	Super::Deinitialize();
}

bool UReturnFadeSubsystem::FadeOutThen(TFunction<void()> OnBlack)
{
	UGameViewportClient *ViewportClient = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr;
	if (!ViewportClient || Clock.Phase != WoRReturnFade::EPhase::Idle)
	{
		UE_LOG(LogWoRUI, Log, TEXT("[ReturnFade] Not fading (%s): the return goes on uncovered"),
			   ViewportClient ? WoRReturnFade::GetPhaseName(Clock.Phase) : TEXT("no viewport"));
		return false;
	}
	const TWeakObjectPtr<const UReturnFadeSubsystem> WeakThis(this);
	Widget = SNew(SBorder)
				 .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				 .Padding(0.0f)
				 .Visibility(EVisibility::HitTestInvisible)
				 .BorderBackgroundColor_Lambda([WeakThis]()
				 {
					 const float Alpha = WeakThis.IsValid() ? WeakThis->Clock.GetBlackAlpha(FPlatformTime::Seconds()) : 0.0f;
					 return FSlateColor(FLinearColor(0.0f, 0.0f, 0.0f, Alpha));
				 });
	ViewportClient->AddViewportWidgetContent(Widget.ToSharedRef(), RETURN_FADE_Z_ORDER);
	PendingOnBlack = MoveTemp(OnBlack);
	Clock.Start(FPlatformTime::Seconds());
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UReturnFadeSubsystem::TickFade));
	UE_LOG(LogWoRUI, Log, TEXT("[ReturnFade] Fading to black over %.2f s"), WoRReturnFade::FADE_OUT_SECONDS);
	return true;
}

void UReturnFadeSubsystem::NoteMapLoaded()
{
	if (Clock.MapLoaded(FPlatformTime::Seconds()))
	{
		UE_LOG(LogWoRUI, Log, TEXT("[ReturnFade] Field loaded: black for %.2f s more, then a %.2f s fade in"),
			   WoRReturnFade::ARRIVAL_SETTLE_SECONDS, WoRReturnFade::FADE_IN_SECONDS);
	}
}

void UReturnFadeSubsystem::HandlePostLoadMap(UWorld *World)
{
	if (World && World->GetGameInstance() == GetGameInstance())
	{
		NoteMapLoaded();
	}
}

void UReturnFadeSubsystem::HandleTravelFailure(UWorld *World, ETravelFailure::Type /*FailureType*/, const FString &Reason)
{
	if ((!World || World->GetGameInstance() == GetGameInstance()) && Clock.TravelFailed(FPlatformTime::Seconds()))
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[ReturnFade] The travel failed (%s): fading back in"), *Reason);
	}
}

bool UReturnFadeSubsystem::TickFade(float /*DeltaSeconds*/)
{
	// every covered frame says so: the encounter-exit save and the field's map load run under the black
	if (Clock.IsCovering())
	{
		WoRHitchLog::Note(TEXT("covered: return fade"));
	}
	if (Clock.ShouldCutCamera())
	{
		CutCamera();
	}
	if (Clock.Phase == WoRReturnFade::EPhase::Settling)
	{
		FinishSkyWeatherBlend();
	}
	if (!Clock.Update(FPlatformTime::Seconds(), IsLoadingCardShown()))
	{
		return true;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[ReturnFade] %s"), WoRReturnFade::GetPhaseName(Clock.Phase));
	if (Clock.Phase == WoRReturnFade::EPhase::Black && PendingOnBlack)
	{
		const TFunction<void()> OnBlack = MoveTemp(PendingOnBlack);
		PendingOnBlack = nullptr;
		OnBlack();
	}
	if (Clock.Phase == WoRReturnFade::EPhase::Idle)
	{
		TickHandle.Reset();
		Finish();
		return false;
	}
	return true;
}

void UReturnFadeSubsystem::CutCamera() const
{
	const APlayerController *Controller = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	if (Controller && Controller->PlayerCameraManager)
	{
		Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
}

void UReturnFadeSubsystem::FinishSkyWeatherBlend()
{
	if (!bSkyLookedUp)
	{
		bSkyLookedUp = true;
		SettleSky = AreaWeather::FindSky(GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
	}
	const AActor *Sky = SettleSky.Get();
	if (!Sky)
	{
		return;
	}
	TInlineComponentArray<UTimelineComponent *> Timelines(Sky);
	for (UTimelineComponent *Timeline : Timelines)
	{
		// shortcut: the SoStylized sky's blend timeline is found by name (Weather Blend Timeline); a renamed one is not finished early
		if (Timeline && Timeline->IsPlaying() && Timeline->GetName().Contains(TEXT("Blend")))
		{
			Timeline->SetPlaybackPosition(Timeline->GetTimelineLength(), /*bFireEvents=*/false, /*bFireUpdate=*/true);  // checked every settle frame: a late blend too
			UE_LOG(LogWoRUI, Log, TEXT("[ReturnFade] %s's weather blend (%s) was still running under the black: set to its end"), *Sky->GetName(),
				   *Timeline->GetName());
		}
	}
}

bool UReturnFadeSubsystem::IsLoadingCardShown() const
{
	const ULoadingScreenSubsystem *Loading = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
	return Loading && Loading->IsShown();
}

void UReturnFadeSubsystem::Finish()
{
	if (Widget.IsValid())
	{
		if (UGameViewportClient *ViewportClient = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
		{
			ViewportClient->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
		Widget.Reset();
	}
	PendingOnBlack = nullptr;
	Clock = WoRReturnFade::FClock();
	SettleSky.Reset();
	bSkyLookedUp = false;
}

FString UReturnFadeSubsystem::GetStateString() const
{
	return FString::Printf(TEXT("[ReturnFade] %s, black %.2f, %s"), WoRReturnFade::GetPhaseName(Clock.Phase),
						   Clock.GetBlackAlpha(FPlatformTime::Seconds()), Widget.IsValid() ? TEXT("on screen") : TEXT("no widget"));
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GPreviewReturnFadeCommand(
	TEXT("wor.UI.PreviewReturnFade"),
	TEXT("S-106: play the battle-to-field return fade with no travel (fade out, a moment of black, settle, fade in)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		UReturnFadeSubsystem *Fade = UReturnFadeSubsystem::Get(World);
		if (!Fade)
		{
			return;
		}
		const TWeakObjectPtr<UReturnFadeSubsystem> WeakFade(Fade);
		Fade->FadeOutThen([WeakFade]()
		{
			if (WeakFade.IsValid())
			{
				WeakFade->NoteMapLoaded();  // stands in for the field's map load
			}
		});
	}));

static FAutoConsoleCommandWithWorld GPrintReturnFadeCommand(
	TEXT("wor.UI.PrintReturnFade"),
	TEXT("S-106: log the return fade's phase."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		if (const UReturnFadeSubsystem *Fade = UReturnFadeSubsystem::Get(World))
		{
			UE_LOG(LogWoRUI, Log, TEXT("%s"), *Fade->GetStateString());
		}
	}));
#endif
