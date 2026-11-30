// D-216

#pragma once

#include "CoreMinimal.h"
#include "BattleHUDCard.generated.h"

class UBorder;
class UCharacterDataComponent;
class UHorizontalBox;
class ULoadoutComponent;
class UProgressBar;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UWidgetTree;

// D-216
enum class EBattleCardLevel : uint8
{
	Hub,
	Trial,
	Battle,
};

struct FBattleCardParts
{
	bool bHPBar = false;
	bool bHPLine = false;
	bool bEPLine = false;
	bool bBuildupBar = false;
	bool bBuildupLine = false;
	bool bActions = false;
	bool bStatus = false;
	bool bTier = false;
	bool bFixedWidth = false;
};

namespace BattleCardStyle
{
	// TODO: style pass (placeholder until the CommonUI screens, D-024).
	inline constexpr float CardWidth = 260.0f;
	inline constexpr float CompactCardWidth = 190.0f;
	inline constexpr float BarHeight = 10.0f;
	inline constexpr float CardPadding = 6.0f;
	inline constexpr float RowPadding = 2.0f;
	inline constexpr int32 NameFontSize = 16;
	inline constexpr int32 LineFontSize = 13;
	inline constexpr float DownedCardOpacity = 0.4f;

	inline const FLinearColor CardColor(0.0f, 0.0f, 0.0f, 0.55f);
	inline const FLinearColor TextColor = FLinearColor::White;
	inline constexpr float ActingFrameWidth = 3.0f;
	inline const FLinearColor PartyHPColor(0.45f, 0.04f, 0.06f);
	inline const FLinearColor LowHPColor(0.95f, 0.12f, 0.38f);
	inline const FLinearColor EnemyHPColor(0.55f, 0.1f, 0.1f);

	// Q-111
	inline constexpr float BuildupBarHeight = 6.0f; // OBSOLETE (B-585): as tall as the HP bar now; delete after checkpoint 6
	inline constexpr float CrackWidth = 2.0f;
	inline const FLinearColor CrackColor(0.0f, 0.0f, 0.0f, 0.85f);

	inline constexpr float NumberBarHeight = 18.0f;
	inline constexpr int32 BarFontSize = 11;
	inline constexpr int32 BarTextOutlineSize = 1;
	inline const FLinearColor BarTextOutlineColor(0.0f, 0.0f, 0.0f, 0.9f);
	inline const FLinearColor EmptyBarColor(1.0f, 1.0f, 1.0f, 0.15f);
	inline const FLinearColor EPBarColor(0.06f, 0.18f, 0.5f);
	// shortcut: no stripes yet (a texture), until the style pass.
	inline const FLinearColor HPGhostColor(0.2f, 0.03f, 0.04f);
	inline const FLinearColor HPGhostKillColor(1.0f, 0.06f, 0.06f);
	// OBSOLETE (B-585, D-257): the build-up bar's label; delete the three after checkpoint 6.
	inline constexpr int32 BuildupLabelFontSize = 10;
	inline constexpr float BuildupLabelGap = 4.0f;
	inline const FLinearColor BuildupLabelColor(1.0f, 1.0f, 1.0f, 0.55f);
}

/** One combatant's card: what it shows (plain data) and, once built, its text blocks. */
USTRUCT()
struct FBattleHUDCard
{
	GENERATED_BODY()

	TWeakObjectPtr<AActor> Actor;
	TWeakObjectPtr<UCharacterDataComponent> CharData;
	bool bParty = false;
	bool bActing = false;
	FLinearColor ActingOutline = FLinearColor::Transparent;
	bool bAlive = true;
	bool bShowEP = true;
	bool bBrokenDarkness = false;
	FLinearColor EPColour = FLinearColor::White;
	float HPFraction = 0.0f;
	bool bLowHP = false;
	float EPFraction = 0.0f;
	float HPGhostFraction = 0.0f;
	bool bHPGhostKills = false;
	FText Name;
	// OBSOLETE (B-581, D-254): the line under the name (D-229, D-241).
	FText DetailLine;
	FText HPLine;
	FText EPLine;
	FText ActionsLine;
	FText StatusLine;
	FText TierLine;

	// Q-391
	float BuildupFraction = 0.0f;
	int32 CracksShown = 0;
	FLinearColor BuildupColour = FLinearColor::White;
	FText BuildupLine;

	TWeakObjectPtr<ULoadoutComponent> Loadout;
	FText GearLine;

	UPROPERTY()
	TObjectPtr<UBorder> Frame;

	UPROPERTY()
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY()
	TObjectPtr<UProgressBar> HPBar;

	/** Drawn on HPBar. */
	UPROPERTY()
	TObjectPtr<UTextBlock> HPText;

	/** Over HPBar (party cards): a lead spacer, HPGhost, a tail spacer, weighted by Push. */
	UPROPERTY()
	TObjectPtr<UHorizontalBox> HPGhostRow;

	UPROPERTY()
	TObjectPtr<UBorder> HPGhost;

	UPROPERTY()
	TObjectPtr<UProgressBar> EPBar;

	/** Drawn on EPBar. */
	UPROPERTY()
	TObjectPtr<UTextBlock> EPText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ActionsText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> TierText;

	UPROPERTY()
	TObjectPtr<UProgressBar> BuildupBar;

	/** One mark per BattleHUDView::GetCrackPositions, built once; shown as the bar passes each. */
	UPROPERTY()
	TArray<TObjectPtr<UWidget>> CrackMarks;

	UPROPERTY()
	TObjectPtr<UTextBlock> BuildupText;

	/** Holds the card's width (full or compact). */
	UPROPERTY()
	TObjectPtr<USizeBox> WidthBox;

	/** The EP bar's row, collapsed on a compact card. */
	UPROPERTY()
	TObjectPtr<UWidget> EPRow;
};

namespace BattleHUDCard
{
	// D-216, Q-391
	WORLD_OF_REFRACTION_API FBattleCardParts GetParts(EBattleCardLevel Level, bool bParty);

	WORLD_OF_REFRACTION_API UBorder *Build(UWidgetTree *Tree, FBattleHUDCard &Card, EBattleCardLevel Level);

	WORLD_OF_REFRACTION_API void Push(const FBattleHUDCard &Card);

	WORLD_OF_REFRACTION_API void SetCompact(const FBattleHUDCard &Card, bool bCompact);

	WORLD_OF_REFRACTION_API void SetHPPulse(const FBattleHUDCard &Card, float Opacity);

	WORLD_OF_REFRACTION_API UTextBlock *AddText(UWidgetTree *Tree, UVerticalBox *Box, int32 FontSize);
}
