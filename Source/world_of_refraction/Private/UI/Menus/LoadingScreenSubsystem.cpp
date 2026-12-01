
#include "UI/Menus/LoadingScreenSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreDelegates.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/Texture2D.h"
#include "Misc/PackageName.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRLoadingScreen"

namespace
{
	constexpr int32 LOADING_Z_ORDER = 1000;
	constexpr float CARD_MAX_WIDTH = 720.0f;
	constexpr float CARD_BOTTOM_MARGIN = 120.0f;
	constexpr float TITLE_BODY_GAP = 12.0f;
	constexpr float NEBULA_SIZE = 1400.0f;
	constexpr float NEBULA_OPACITY = 0.55f;
	constexpr float NEBULA_PIVOT = 0.5f;
	constexpr float HIDE_RECHECK_SECONDS = 0.1f;
	// TODO: the nebula texture is an editor step (B-467b imports it; SourceArt/UI/Title/title_nebula.png).
	const TCHAR *NEBULA_TEXTURE_PATH = TEXT("/Game/UI/Title/T_TitleNebula");

	TSharedRef<SWidget> BuildScreen(const FLoadingCard &Card, double StartSeconds)
	{
		using namespace WoRMenuStyle;
		const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", NameFontSize);
		const FSlateFontInfo BodyFont = FCoreStyle::GetDefaultFontStyle("Regular", LineFontSize);

		TSharedRef<SOverlay> Screen = SNew(SOverlay);
		Screen->AddSlot()[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FrontBackdropColor).Padding(0.0f)];

		const FSoftObjectPath NebulaPath(NEBULA_TEXTURE_PATH);
		UTexture2D *Nebula = FPackageName::DoesPackageExist(NebulaPath.GetLongPackageName())
								 ? Cast<UTexture2D>(NebulaPath.TryLoad())
								 : nullptr;
		if (Nebula)
		{
			const TSharedRef<FDeferredCleanupSlateBrush> Brush = FDeferredCleanupSlateBrush::CreateBrush(Nebula);
			Screen->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(NEBULA_SIZE).HeightOverride(NEBULA_SIZE)
				.RenderTransformPivot(FVector2D(NEBULA_PIVOT, NEBULA_PIVOT))
				.RenderTransform_Lambda([StartSeconds]()
				{
					const float Seconds = static_cast<float>(FPlatformTime::Seconds() - StartSeconds);
					return FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(WoRLoadingScreen::GetSpinAngle(Seconds))));
				})
				[
					SNew(SImage).Image_Lambda([Brush]() { return Brush->GetSlateBrush(); })
						.ColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, NEBULA_OPACITY))
				]
			];
		}

		if (Card.IsValid())
		{
			Screen->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(ScreenPadding, 0.0f, ScreenPadding, CARD_BOTTOM_MARGIN)
			[
				SNew(SBox).MaxDesiredWidth(CARD_MAX_WIDTH)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, TITLE_BODY_GAP)
					[
						SNew(STextBlock).Text(Card.Title).Font(TitleFont).ColorAndOpacity(TextColor)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(Card.Body).Font(BodyFont).ColorAndOpacity(DimColor).AutoWrapText(true).Justification(ETextJustify::Center)
					]
				]
			];
		}
		return Screen;
	}
}

ULoadingScreenSubsystem *ULoadingScreenSubsystem::Get(const UObject *WorldContext)
{
	const UWorld *World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
}

void ULoadingScreenSubsystem::Initialize(FSubsystemCollectionBase &Collection)
{
	Super::Initialize(Collection);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ULoadingScreenSubsystem::HandlePostLoadMap);
}

void ULoadingScreenSubsystem::Deinitialize()
{
	Hide();
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	Super::Deinitialize();
}

void ULoadingScreenSubsystem::Show()
{
	UGameViewportClient *ViewportClient = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr;
	if (IsShown() || !ViewportClient)
	{
		return;
	}
	const FLoadingCard Card = WoRLoadingScreen::PickCard(WoRLoadingScreen::GatherMetCards(GetGameInstance()), LastShown,
														 static_cast<uint32>(FPlatformTime::Cycles()));
	LastShown = Card.Id;
	ShownAtSeconds = FPlatformTime::Seconds();
	bMapLoaded = false;
	Holds = 0;
	Widget = BuildScreen(Card, ShownAtSeconds);
	ViewportClient->AddViewportWidgetContent(Widget.ToSharedRef(), LOADING_Z_ORDER);
	ScheduleHide(MAX_SHOW_SECONDS);
	UE_LOG(LogWoRUI, Log, TEXT("[Loading] Shown with card '%s'"), Card.IsValid() ? *Card.Id.ToString() : TEXT("<none>"));
}

void ULoadingScreenSubsystem::ShowForPreview()
{
	Show();
	ScheduleHide(WoRLoadingScreen::MIN_SHOW_SECONDS);
}

void ULoadingScreenSubsystem::Hide()
{
	FTSTicker::GetCoreTicker().RemoveTicker(HideHandle);
	HideHandle.Reset();
	if (Widget.IsValid())
	{
		if (UGameViewportClient *ViewportClient = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
		{
			ViewportClient->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
		Widget.Reset();
	}
}

void ULoadingScreenSubsystem::HandlePostLoadMap(UWorld *World)
{
	if (!IsShown() || !World || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	bMapLoaded = true;
	MapLoadedSeconds = FPlatformTime::Seconds();
	const float Held = static_cast<float>(MapLoadedSeconds - ShownAtSeconds);
	ScheduleHide(FMath::Max(WoRLoadingScreen::MIN_SHOW_SECONDS - Held, 0.0f));
}

void ULoadingScreenSubsystem::Hold()
{
	++Holds;
}

void ULoadingScreenSubsystem::Release()
{
	Holds = FMath::Max(0, Holds - 1);
	if (Holds == 0 && bMapLoaded && IsShown())
	{
		const float Held = static_cast<float>(FPlatformTime::Seconds() - ShownAtSeconds);
		ScheduleHide(FMath::Max(WoRLoadingScreen::MIN_SHOW_SECONDS - Held, 0.0f));
	}
}

void ULoadingScreenSubsystem::ScheduleHide(float AfterSeconds)
{
	FTSTicker::GetCoreTicker().RemoveTicker(HideHandle);
	HideHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ULoadingScreenSubsystem::HandleHideTicker),
													  FMath::Max(AfterSeconds, HIDE_RECHECK_SECONDS));
}

bool ULoadingScreenSubsystem::HandleHideTicker(float /*DeltaTime*/)
{
	HideHandle.Reset();
	const double HeldSeconds = bMapLoaded ? FPlatformTime::Seconds() - MapLoadedSeconds : 0.0;
	if (Holds > 0 && bMapLoaded && HeldSeconds < MAX_HOLD_SECONDS)
	{
		ScheduleHide(HIDE_RECHECK_SECONDS);
		return false;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[Loading] Hidden (%s%s), %.2f s after the map load"),
		   bMapLoaded ? TEXT("map loaded") : TEXT("timed out: no map load followed"),
		   Holds > 0 ? TEXT("; a hold ran past its limit") : TEXT(""), HeldSeconds);
	Holds = 0;
	Hide();
	return false;
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommand GLoadingShowCommand(
	TEXT("wor.UI.ShowLoading"),
	TEXT("B-468: show the loading screen for a moment, with no travel."),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		const UGameInstance *GameInstance = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameInstance() : nullptr;
		ULoadingScreenSubsystem *Subsystem = GameInstance ? GameInstance->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
		if (Subsystem)
		{
			Subsystem->ShowForPreview();
		}
	}));
#endif

#undef LOCTEXT_NAMESPACE
