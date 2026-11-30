// D-264, Q-590

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "TurnHexWidget.generated.h"

class AActor;
class UTexture;
class UTextureRenderTarget2D;

namespace TurnHexFace
{
	constexpr int32 CAPTURE_SIZE = 168;

	WORLD_OF_REFRACTION_API UTextureRenderTarget2D *Capture(AActor *Fighter, UObject *Outer, const FVector &ViewFrom,
															const TArray<AActor *> &OthersHidden);
}

UCLASS()
class WORLD_OF_REFRACTION_API UTurnHexWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetHex(UTexture *InPortrait, const FLinearColor &InBorder, float InBorderThickness);

	UTexture *GetPortrait() const { return Portrait; }
	const FLinearColor &GetBorder() const { return Border; }

protected:
	virtual int32 NativePaint(const FPaintArgs &Args, const FGeometry &AllottedGeometry, const FSlateRect &MyCullingRect,
							  FSlateWindowElementList &OutDrawElements, int32 LayerId, const FWidgetStyle &InWidgetStyle,
							  bool bParentEnabled) const override;

private:
	/** Held so the texture stays loaded while it is drawn. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture> Portrait;

	FSlateBrush PortraitBrush;
	FLinearColor Border = FLinearColor::White;
	float BorderThickness = 1.0f;
};
