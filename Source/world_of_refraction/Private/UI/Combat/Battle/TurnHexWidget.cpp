
#include "UI/Combat/Battle/TurnHexWidget.h"

#include "Combat/Camera/CombatCameraDirector.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Texture.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "UI/Combat/Battle/BattleHUDView.h"
#include "WoRLog.h"

namespace TurnHexFaceShot
{
	// TODO: tune in PIE (B-590 QA 3, judged against the mockup I_hex_row_small.png).
	const FName HeadBones[] = {TEXT("head"), TEXT("J_Bip_C_Head")};
	constexpr float FaceAboveHeadBone = 8.0f;
	constexpr float FaceBelowTop = 0.08f;
	constexpr float FramedHeightOfBody = 0.32f;
	constexpr float MinFramedHeight = 50.0f;
	constexpr float AimBelowFace = 0.2f;
	constexpr float FieldOfView = 30.0f;
	constexpr float SettleSeconds = 1.0f;
}

UTextureRenderTarget2D *TurnHexFace::Capture(AActor *Fighter, UObject *Outer, const FVector &ViewFrom, const TArray<AActor *> &OthersHidden)
{
	using namespace TurnHexFaceShot;
	UWorld *World = Fighter ? Fighter->GetWorld() : nullptr;
	USkeletalMeshComponent *Mesh = Fighter ? Fighter->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
	if (!World || !World->Scene || !Mesh || !Mesh->GetSkeletalMeshAsset() || !FApp::CanEverRender() || !Outer)
	{
		return nullptr;
	}
	FVector Feet;
	float Height = 0.0f;
	UCombatCameraDirector::GetTargetShape(Fighter, Feet, Height);
	FVector Face = Feet + FVector::UpVector * Height * (1.0f - FaceBelowTop);
	bool bHeadBone = false;
	for (const FName &Bone : HeadBones)
	{
		if (Mesh->DoesSocketExist(Bone))
		{
			Face = Mesh->GetSocketLocation(Bone) + FVector::UpVector * FaceAboveHeadBone;
			bHeadBone = true;
			break;
		}
	}
	const float Framed = FMath::Max(Height * FramedHeightOfBody, MinFramedHeight);
	const FVector Aim = Face - FVector::UpVector * Framed * AimBelowFace;
	const float Distance = Framed * 0.5f / FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5f));
	const FVector Fallback = Fighter->GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Back = (ViewFrom - Aim).GetSafeNormal(UE_SMALL_NUMBER, Fallback);

	UTextureRenderTarget2D *Target = NewObject<UTextureRenderTarget2D>(Outer, MakeUniqueObjectName(Outer, UTextureRenderTarget2D::StaticClass(),
																								   *FString::Printf(TEXT("FaceCapture_%s"), *Fighter->GetName())));
	Target->InitCustomFormat(CAPTURE_SIZE, CAPTURE_SIZE, PF_B8G8R8A8, /*bInForceLinearGamma=*/false);
	Target->UpdateResourceImmediate(true);

	USceneCaptureComponent2D *Camera = NewObject<USceneCaptureComponent2D>(Fighter);
	Camera->bCaptureEveryFrame = true;
	Camera->bCaptureOnMovement = false;
	Camera->bAlwaysPersistRenderingState = true;
	Camera->FOVAngle = FieldOfView;
	Camera->TextureTarget = Target;
	Camera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	for (AActor *Other : OthersHidden)
	{
		if (Other && Other != Fighter)
		{
			Camera->HiddenActors.Add(Other);
		}
	}
	Camera->ShowFlags.SetMotionBlur(false);
	Camera->SetWorldLocationAndRotation(Aim + Back * Distance, (-Back).Rotation());
	Camera->RegisterComponentWithWorld(World);
	Camera->CaptureScene();
	FTimerHandle Settle;
	World->GetTimerManager().SetTimer(Settle, FTimerDelegate::CreateWeakLambda(Camera, [Camera]()
	{
		Camera->bCaptureEveryFrame = false;
		Camera->DestroyComponent();
	}), SettleSeconds, false);
	UE_LOG(LogWoRUI, Log, TEXT("[TurnHex] Face captured: %s (%s, %s, %.0f cm framed, %.0f cm away)"), *Fighter->GetName(),
		   bHeadBone ? TEXT("head bone") : TEXT("body top"), ViewFrom.IsZero() ? TEXT("facing") : TEXT("from Intel's side"), Framed, Distance);
	return Target;
}

void UTurnHexWidget::SetHex(UTexture *InPortrait, const FLinearColor &InBorder, float InBorderThickness)
{
	if (Portrait != InPortrait)
	{
		Portrait = InPortrait;
		PortraitBrush = FSlateBrush();
		if (Portrait)
		{
			PortraitBrush.SetResourceObject(Portrait);
		}
	}
	Border = InBorder;
	BorderThickness = InBorderThickness;
	InvalidateLayoutAndVolatility();
}

int32 UTurnHexWidget::NativePaint(const FPaintArgs &Args, const FGeometry &AllottedGeometry, const FSlateRect &MyCullingRect,
								  FSlateWindowElementList &OutDrawElements, int32 LayerId, const FWidgetStyle &InWidgetStyle,
								  bool bParentEnabled) const
{
	const FVector2f Box = AllottedGeometry.GetLocalSize();
	const float Size = FMath::Min(Box.X, Box.Y);
	if (Size <= 0.0f || !FSlateApplication::IsInitialized())
	{
		return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	}
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
	const TArray<FVector2f> Corners = BattleHUDView::GetTurnHexCorners(Size);

	const bool bPortrait = Portrait != nullptr;
	const FSlateBrush *Fill = bPortrait ? &PortraitBrush : FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	const FColor Colour = ((bPortrait ? FLinearColor::White : BattleHUDView::TURN_HEX_PLACEHOLDER_COLOUR) * Tint).ToFColor(true);
	const FSlateRenderTransform &Transform = AllottedGeometry.GetAccumulatedRenderTransform();
	const FVector2f Middle(Size * 0.5f, Size * 0.5f);
	const auto Uv = [bPortrait, Size](const FVector2f &Point) { return bPortrait ? Point / Size : FVector2f(0.5f, 0.5f); };
	TArray<FSlateVertex> Verts;
	TArray<SlateIndex> Indices;
	Verts.Add(FSlateVertex::Make(Transform, Middle, Uv(Middle), Colour));
	for (const FVector2f &Corner : Corners)
	{
		Verts.Add(FSlateVertex::Make(Transform, Corner, Uv(Corner), Colour));
	}
	for (int32 Index = 0; Index < Corners.Num(); ++Index)
	{
		Indices.Append({0, static_cast<SlateIndex>(Index + 1), static_cast<SlateIndex>((Index + 1) % Corners.Num() + 1)});
	}
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Fill), Verts, Indices,
									   nullptr, 0, 0, bPortrait ? ESlateDrawEffect::IgnoreTextureAlpha : ESlateDrawEffect::None);

	const float Half = BorderThickness * 0.5f;
	TArray<FVector2f> Edge;
	for (const FVector2f &Corner : Corners)
	{
		Edge.Add(Middle + (Corner - Middle) * ((Size * 0.5f - Half) / (Size * 0.5f)));
	}
	const FVector2f First = Edge[0];
	Edge.Add(First);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), MoveTemp(Edge), ESlateDrawEffect::None,
								 Border * Tint, /*bAntialias=*/true, BorderThickness);
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
}
