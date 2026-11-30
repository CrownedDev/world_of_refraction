// YesNoBox.cpp
// B-660: see YesNoBox.h.

#include "UI/Menus/YesNoBox.h"

#include "MenuScreenStyle.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRYesNoBox"

namespace YesNoBoxStyle
{
	constexpr float AnswerWidth = 120.0f;
	constexpr float AnswerHeight = 44.0f;
	constexpr float AnswerGap = 12.0f;
	constexpr float BoxPadding = 18.0f;
}

void UWoRYesNoBox::Ask(const FText &InQuestion, FOnAnswer OnAnswer)
{
	Question = InQuestion;
	PendingAnswer = MoveTemp(OnAnswer);
	bOpen = true;
	bYesLit = false; // No first, so a stray press never destroys (B-546)
	PushToWidgets();
}

void UWoRYesNoBox::Close()
{
	bOpen = false;
	PendingAnswer = nullptr;
	PushToWidgets();
}

void UWoRYesNoBox::Move()
{
	if (bOpen)
	{
		bYesLit = !bYesLit;
		PushToWidgets();
	}
}

void UWoRYesNoBox::Choose(bool bYes)
{
	if (!bOpen)
	{
		return;
	}
	FOnAnswer OnAnswer = MoveTemp(PendingAnswer);
	Close(); // first: the answer may ask again
	UE_LOG(LogWoRUI, Log, TEXT("[YesNoBox] %s: %s"), *Question.ToString(), bYes ? TEXT("Yes") : TEXT("No"));
	if (OnAnswer)
	{
		OnAnswer(bYes);
	}
}

bool UWoRYesNoBox::HandleKey(const FKey &Key)
{
	using namespace WoRMenuStyle;
	if (!bOpen)
	{
		return false;
	}
	if (IsLeftKey(Key) || IsRightKey(Key))
	{
		Move();
	}
	else if (IsConfirmKey(Key))
	{
		Answer();
	}
	else if (IsBackKey(Key))
	{
		Choose(false);
	}
	return true;
}

FString UWoRYesNoBox::GetBoxString() const
{
	return bOpen ? FString::Printf(TEXT("[YesNoBox] open: %s (%s lit)"), *Question.ToString(), bYesLit ? TEXT("Yes") : TEXT("No"))
				 : FString(TEXT("[YesNoBox] closed"));
}

TSharedRef<SWidget> UWoRYesNoBox::RebuildWidget()
{
	using namespace WoRMenuStyle;
	using namespace YesNoBoxStyle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		ClearFlags(RF_Transactional); // TransBuffer rule: built once, data pushed after
		UBorder *Plate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("YesNoPlate"));
		Plate->SetBrushColor(PanelColor);
		Plate->SetPadding(FMargin(BoxPadding));
		WidgetTree->RootWidget = Plate;
		UVerticalBox *Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Plate->SetContent(Column);
		QuestionText = MakeWrappedText(WidgetTree, LineFontSize, TextColor);
		AddToColumn(Column, QuestionText, FMargin(0.0f, 0.0f, 0.0f, SectionGap));
		UHorizontalBox *Answers = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		const auto AddAnswer = [this, Answers](const FText &Word, float LeftGap)
		{
			UBorder *Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Box->SetHorizontalAlignment(HAlign_Center);
			Box->SetVerticalAlignment(VAlign_Center);
			UTextBlock *Label = MakeText(WidgetTree, LineFontSize, TextColor, true);
			Label->SetText(Word);
			Box->SetContent(Label);
			AddToRow(Answers, MakeSized(WidgetTree, AnswerWidth, AnswerHeight, Box), FMargin(LeftGap, 0.0f, 0.0f, 0.0f));
			return Box;
		};
		YesBox = AddAnswer(LOCTEXT("Yes", "Yes"), 0.0f);
		NoBox = AddAnswer(LOCTEXT("No", "No"), AnswerGap);
		AddToColumn(Column, Answers)->SetHorizontalAlignment(HAlign_Right);
		HintText = MakeHintBar(WidgetTree, SmallFontSize, DimColor, /*bBar=*/false);
		AddToColumn(Column, HintText, FMargin(0.0f, LineGap, 0.0f, 0.0f))->SetHorizontalAlignment(HAlign_Right);
	}
	return Super::RebuildWidget();
}

void UWoRYesNoBox::NativeConstruct()
{
	Super::NativeConstruct();
	PushToWidgets();
}

void UWoRYesNoBox::PushToWidgets()
{
	using namespace WoRMenuStyle;
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (!QuestionText)
	{
		return; // not built yet: NativeConstruct pushes
	}
	QuestionText->SetText(Question);
	YesBox->SetBrushColor(bYesLit ? FocusColor : PlateColor);
	NoBox->SetBrushColor(bYesLit ? PlateColor : FocusColor);
	WoRKeyHints::SetHint(HintText, LOCTEXT("Hints", "{Arrows}  Yes / No        {Confirm}  Choose        {Back}  No")); // as the title's (B-546)
}

int32 UWoRYesNoBox::FindAnswerUnder(const FPointerEvent &MouseEvent) const
{
	const FVector2D Where = MouseEvent.GetScreenSpacePosition();
	if (YesBox && YesBox->GetCachedGeometry().IsUnderLocation(Where))
	{
		return 1;
	}
	if (NoBox && NoBox->GetCachedGeometry().IsUnderLocation(Where))
	{
		return 0;
	}
	return INDEX_NONE;
}

FReply UWoRYesNoBox::NativeOnMouseButtonDown(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (bOpen && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		if (const int32 Answered = FindAnswerUnder(InMouseEvent); Answered != INDEX_NONE)
		{
			Choose(Answered == 1);
		}
		return FReply::Handled(); // a click on the box never reaches the screen under it
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UWoRYesNoBox::NativeOnMouseMove(const FGeometry &InGeometry, const FPointerEvent &InMouseEvent)
{
	if (bOpen && !InMouseEvent.GetCursorDelta().IsZero())
	{
		const int32 Under = FindAnswerUnder(InMouseEvent);
		if (Under != INDEX_NONE && (Under == 1) != bYesLit)
		{
			bYesLit = Under == 1;
			PushToWidgets();
		}
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

#undef LOCTEXT_NAMESPACE
