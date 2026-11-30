
#pragma once

#include "Components/TextBlock.h"
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "WoRKeyHintText.generated.h"

class SBox;
class UCommonInputSubsystem;
class UWidget;
enum class ECommonInputType : uint8;

enum class EWoRKeyCapStyle : uint8
{
	Framed,
	FaceA,
	FaceB,
	FaceX,
	FaceY
};

struct FWoRKeyCap
{
	FText Text;
	EWoRKeyCapStyle Style = EWoRKeyCapStyle::Framed;
	FKey ClickKey;
};

struct FWoRKeyHint
{
	TArray<FWoRKeyCap> Caps;
	FText Label;
	FKey GetClickKey() const;
};

namespace WoRKeyHints
{
	WORLD_OF_REFRACTION_API bool IsGamepad(const UWidget *Context);

	WORLD_OF_REFRACTION_API FFormatNamedArguments GetKeyNames(bool bGamepad);

	WORLD_OF_REFRACTION_API FText Format(const FText &Pattern, bool bGamepad, const FFormatNamedArguments &Extra = FFormatNamedArguments());

	WORLD_OF_REFRACTION_API void SetHint(UTextBlock *Text, const FText &Pattern, const FFormatNamedArguments &Extra = FFormatNamedArguments());

	WORLD_OF_REFRACTION_API TArray<FWoRKeyHint> ParseHints(const FText &Pattern, bool bGamepad, const FFormatNamedArguments &Extra = FFormatNamedArguments());

	WORLD_OF_REFRACTION_API FString GetHintsString(const TArray<FWoRKeyHint> &Hints);

	WORLD_OF_REFRACTION_API FText Literal(const FText &PlayerText);

	WORLD_OF_REFRACTION_API FString GetKeyNamesString();
}

/** A text block that holds a key-hint pattern and follows the device in use. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRKeyHintText : public UTextBlock
{
	GENERATED_BODY()

public:
	void SetHint(const FText &InPattern, const FFormatNamedArguments &InExtra);

	void SetKeyCaps(bool bInKeyCaps, bool bInBar = false)
	{
		bKeyCaps = bInKeyCaps;
		bBar = bInBar;
	}
	bool HasKeyCaps() const { return bKeyCaps; }
	bool HasBar() const { return bBar; }
	TArray<FWoRKeyHint> GetHints() const;
	void ClickKey(FKey Key);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	void HandleInputMethodChanged(ECommonInputType NewInputType);
	void ShowHint();
	void BindInput();
	void UnbindInput();
	TSharedRef<SWidget> BuildCapsRow();

	bool bKeyCaps = false;
	bool bBar = false;
	TSharedPtr<SBox> CapsBox;

	FText Pattern;
	FFormatNamedArguments Extra;
	TWeakObjectPtr<UCommonInputSubsystem> BoundInput;
	FDelegateHandle InputChangedHandle;
};
