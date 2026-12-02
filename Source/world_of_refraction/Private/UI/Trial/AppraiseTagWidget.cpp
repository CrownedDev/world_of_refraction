
#include "UI/Trial/AppraiseTagWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "UI/WoRIconTable.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRAppraiseTag"

namespace AppraiseTagStyle
{
	// TODO: Crown's look pass (built unseen, run/enemy_sight/v1/1_enemy_tag.png).
	using namespace WoRMenuStyle;
	constexpr int32 ZOrder = 50;
	constexpr float TagPadding = 18.0f;
	constexpr float TileSize = 64.0f;
	constexpr float TileIconSize = 48.0f;
	constexpr float TileBadgeSize = 22.0f;
	constexpr float TileGap = 6.0f;
	constexpr float TileFramePadding = 3.0f;
	constexpr float LiftAboveHead = 30.0f;
	const FVector2D TagAlignment(0.5f, 1.0f);
	const FVector2D HintCorner(1.0f, 1.0f);
}

static TWeakObjectPtr<UAppraiseTagWidget> GOpenAppraiseTag;

UAppraiseTagWidget::UAppraiseTagWidget(const FObjectInitializer &ObjectInitializer) : Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

UAppraiseTagWidget *UAppraiseTagWidget::Open(APlayerController *PC, const FAppraiseTag &InTag, AActor *InEnemy)
{
	if (!PC || !InEnemy)
	{
		UE_LOG(LogWoRUI, Warning, TEXT("[Appraise] Tag not opened: no player controller or enemy"));
		return nullptr;
	}
	if (UAppraiseTagWidget *Old = GOpenAppraiseTag.Get())
	{
		Old->Close();
	}
	UAppraiseTagWidget *Widget = CreateWidget<UAppraiseTagWidget>(PC, UAppraiseTagWidget::StaticClass());
	if (!Widget)
	{
		return nullptr;
	}
	Widget->Tag = InTag;
	Widget->Enemy = InEnemy;
	Widget->AddToViewport(AppraiseTagStyle::ZOrder);
	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(Widget->TakeWidget());
	InputMode.SetHideCursorDuringCapture(true);
	PC->SetInputMode(InputMode);
	PC->SetShowMouseCursor(false);
	GOpenAppraiseTag = Widget;
	UE_LOG(LogWoRUI, Log, TEXT("[Appraise] Tag opened over %s: %s"), *GetNameSafe(InEnemy), *Widget->GetAppraiseTagWidgetString());
	return Widget;
}

void UAppraiseTagWidget::Close()
{
	// Another screen opened since owns the input mode; only hand input back to the game if the tag still has focus.
	APlayerController *PC = GetOwningPlayer();
	if (PC && HasAnyUserFocus())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
	if (GOpenAppraiseTag.Get() == this)
	{
		GOpenAppraiseTag.Reset();
	}
	RemoveFromParent();
	UE_LOG(LogWoRUI, Log, TEXT("[Appraise] Tag closed"));
}

UAppraiseTagWidget *UAppraiseTagWidget::GetOpen()
{
	return GOpenAppraiseTag.Get();
}

bool UAppraiseTagWidget::IsLookThroughLeftKey(const FKey &Key)
{
	// Not WoRMenuStyle::IsLeftKey: A and the stick walk.
	return Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left;
}

bool UAppraiseTagWidget::IsLookThroughRightKey(const FKey &Key)
{
	return Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right;
}

void UAppraiseTagWidget::MoveLit(int32 Step)
{
	const int32 Count = Tag.Tiles.Num();
	if (Count == 0)
	{
		return;
	}
	Lit = (Lit + Step + Count) % Count;
	RefreshLit();
}

TSharedRef<SWidget> UAppraiseTagWidget::RebuildWidget()
{
	using namespace AppraiseTagStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel *Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Screen"));
		WidgetTree->RootWidget = Canvas;

		UBorder *Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(PanelColor);
		Panel->SetPadding(FMargin(TagPadding));
		UVerticalBox *Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);

		UHorizontalBox *Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock *Name = MakeText(WidgetTree, RowFontSize, TextColor, true);
		Name->SetText(Tag.Name);
		AddToRow(Header, Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UTextBlock *ClassName = MakeText(WidgetTree, SmallFontSize, DimColor);
		ClassName->SetText(Tag.ClassName);
		AddToRow(Header, ClassName, FMargin(SectionGap, 0.0f, 0.0f, 0.0f));
		AddToColumn(Column, Header);
		UTextBlock *Pillars = MakeText(WidgetTree, SmallFontSize, DimColor);
		Pillars->SetText(Tag.PillarLine);
		AddToColumn(Column, Pillars, FMargin(0.0f, LineGap, 0.0f, 0.0f));

		UHorizontalBox *Tiles = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (const FAppraiseTile &Tile : Tag.Tiles)
		{
			UOverlay *Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UImage *Icon = MakeIcon(WidgetTree, TileIconSize);
			SetIcon(Icon, WoRIcons::Find(Tile.Icon));
			UOverlaySlot *IconSlot = Stack->AddChildToOverlay(Icon);
			IconSlot->SetHorizontalAlignment(HAlign_Center);
			IconSlot->SetVerticalAlignment(VAlign_Center);
			UImage *Badge = MakeIcon(WidgetTree, TileBadgeSize);
			SetIcon(Badge, WoRIcons::GetTierBadge(Tile.Tier));
			UOverlaySlot *BadgeSlot = Stack->AddChildToOverlay(Badge);
			BadgeSlot->SetHorizontalAlignment(HAlign_Right);
			BadgeSlot->SetVerticalAlignment(VAlign_Bottom);

			UBorder *Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Frame->SetPadding(FMargin(TileFramePadding));
			Frame->SetContent(MakeSized(WidgetTree, TileSize, TileSize, Stack));
			TileFrames.Add(Frame);
			AddToRow(Tiles, Frame, FMargin(0.0f, 0.0f, TileGap, 0.0f));
		}
		AddToColumn(Column, Tiles, FMargin(0.0f, SectionGap, 0.0f, 0.0f));

		LitName = MakeText(WidgetTree, RowFontSize, TextColor, true);
		AddToColumn(Column, LitName, FMargin(0.0f, LineGap, 0.0f, 0.0f));
		LitLine = MakeText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(Column, LitLine);
		LitCount = MakeText(WidgetTree, SmallFontSize, DimColor);
		AddToColumn(Column, LitCount);

		TagSlot = Canvas->AddChildToCanvas(Panel);
		TagSlot->SetAutoSize(true);
		TagSlot->SetAlignment(TagAlignment);

		UTextBlock *Hints = MakeHintBar(WidgetTree);
		WoRKeyHints::SetHint(Hints, LOCTEXT("Hints", "{Arrows}  Look through   {Back}  Back"));
		UCanvasPanelSlot *HintSlot = Canvas->AddChildToCanvas(Hints);
		HintSlot->SetAutoSize(true);
		HintSlot->SetAnchors(FAnchors(HintCorner.X, HintCorner.Y));
		HintSlot->SetAlignment(HintCorner);
		HintSlot->SetPosition(FVector2D(-ScreenPadding, -ScreenPadding));
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	RefreshLit();
	PlaceOverEnemy();
	return Built;
}

void UAppraiseTagWidget::RefreshLit()
{
	using namespace AppraiseTagStyle;
	if (!LitName)
	{
		return;
	}
	for (int32 Index = 0; Index < TileFrames.Num(); ++Index)
	{
		TileFrames[Index]->SetBrushColor(Index == Lit ? FocusColor : PlateColor);
	}
	if (!Tag.Tiles.IsValidIndex(Lit))
	{
		LitName->SetText(LOCTEXT("NoTiles", "Nothing it drops more often"));
		SetShown(LitLine, false);
		SetShown(LitCount, false);
		return;
	}
	LitName->SetText(Tag.Tiles[Lit].Name);
	LitLine->SetText(Tag.Tiles[Lit].Line);
	LitCount->SetText(FText::Format(LOCTEXT("Count", "{0} / {1}"), FText::AsNumber(Lit + 1), FText::AsNumber(Tag.Tiles.Num())));
}

bool UAppraiseTagWidget::PlaceOverEnemy()
{
	const AActor *Target = Enemy.Get();
	APlayerController *PC = GetOwningPlayer();
	const APawn *Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Target || Target->IsHidden() || !Pawn || !TagSlot
		|| FVector::Dist(Pawn->GetActorLocation(), Target->GetActorLocation()) > TrialKitSight::FIELD_RANGE)
	{
		return false;
	}
	FVector Origin;
	FVector Extent;
	Target->GetActorBounds(/*bOnlyCollidingComponents=*/true, Origin, Extent);
	const FVector OverHead = Origin + FVector(0.0f, 0.0f, Extent.Z + AppraiseTagStyle::LiftAboveHead);
	FVector2D Point;
	const bool bOnScreen = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, OverHead, Point,
																					 /*bPlayerViewportRelative=*/false);
	WoRMenuStyle::SetShown(TagSlot->Content, bOnScreen);
	if (bOnScreen)
	{
		TagSlot->SetPosition(Point);
	}
	return true;
}

void UAppraiseTagWidget::NativeTick(const FGeometry &MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!PlaceOverEnemy())
	{
		UE_LOG(LogWoRUI, Log, TEXT("[Appraise] The enemy is gone or out of range"));
		Close();
	}
}

FReply UAppraiseTagWidget::NativeOnKeyDown(const FGeometry &InGeometry, const FKeyEvent &InKeyEvent)
{
	// shortcut: a mouse click on the game takes keyboard focus off the tag (B and the D-pad then reach the game); re-take focus if that shows in PIE.
	const FKey Key = InKeyEvent.GetKey();
	if (WoRMenuStyle::IsBackKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			Close();
		}
		return FReply::Handled();
	}
	if (IsLookThroughLeftKey(Key) || IsLookThroughRightKey(Key))
	{
		MoveLit(IsLookThroughLeftKey(Key) ? -1 : 1);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FString UAppraiseTagWidget::GetAppraiseTagWidgetString() const
{
	return FString::Printf(TEXT("lit %d of %d; %s"), Lit + 1, Tag.Tiles.Num(), *TrialKitSight::GetAppraiseTagString(Tag));
}

#undef LOCTEXT_NAMESPACE
