// D-181

#pragma once

#include "CoreMinimal.h"
#include "Hub/InteractPrompt.h"
#include "UI/Combat/Battle/BattleHUDCard.h"
#include "UI/WoRIcon.h"

class APawn;
class UParty;
class UTexture2D;
class UWorld;
struct FFieldAttackEntry;
enum class ECurrencyType : uint8;

struct FHubHUDPrompt
{
	bool bShown = false;
	FText Verb;
	FText What;
	FVector WorldLocation = FVector::ZeroVector;
	bool bNearVendor = false;
	/** S-49: the Appraise hint over an enemy (its own key), shown when nothing is in reach to interact with. */
	bool bAppraise = false;
};

// OBSOLETE (B-503k, D-217): the strip above the card replaced the chip; delete with BuildFieldAttackChip after PIE.
struct FHubHUDFieldAttackChip
{
	FText Name;
	UTexture2D *OwnIcon = nullptr;
	FWoRIcon Icon;
	FText IconText;
	bool bElemental = false;
	FText ElementName;
	FLinearColor ElementColor = FLinearColor::White;
};

struct FHubHUDMoney
{
	ECurrencyType Currency = ECurrencyType(0);
	FText Value;
	FText Label;
};

namespace WoRHubHUD
{
	// TODO: tune
	inline constexpr float MONEY_SHOWN_SECONDS = 4.0f;

	// TODO: tune per interactable (a head height)
	inline constexpr float PROMPT_HEIGHT_CM = 110.0f;

	WORLD_OF_REFRACTION_API FHubHUDPrompt BuildPrompt(APawn *Pawn);

	WORLD_OF_REFRACTION_API FText GetInteractKeyLabel(bool bGamepad);
	/** S-49: the prompt's key: Appraise's for the Appraise hint, else Interact's. */
	WORLD_OF_REFRACTION_API FText GetPromptKeyLabel(const FHubHUDPrompt &Prompt, bool bGamepad);

	// D-213
	WORLD_OF_REFRACTION_API FText FormatPromptLine(const FInteractPrompt &Prompt, bool bGamepad = false);

	// D-159
	WORLD_OF_REFRACTION_API FHubHUDMoney BuildMoney(const UWorld *World);

	WORLD_OF_REFRACTION_API bool ShouldShowMoney(bool bNearVendor, float SecondsSinceChange);

	WORLD_OF_REFRACTION_API FText BuildQuestLine(const UWorld *World);

	// D-216, D-217, D-229, D-254
	WORLD_OF_REFRACTION_API TArray<FBattleHUDCard> BuildPartyStrip(const UParty *Party, int32 PlayedSlot = INDEX_NONE,
																   const UWorld *World = nullptr);

	WORLD_OF_REFRACTION_API int32 FindPlayedMemberSlot(const APawn *Pawn);

	// D-216
	WORLD_OF_REFRACTION_API EBattleCardLevel GetCardLevel(const UWorld *World);

	// D-217, D-216
	inline bool ShowsFieldAttackStrip(EBattleCardLevel Level) { return Level == EBattleCardLevel::Trial; }

	// D-217
	WORLD_OF_REFRACTION_API int32 GetFieldAttackCardIndex(const UParty *Party, int32 MemberSlot);

	WORLD_OF_REFRACTION_API int32 FindFieldAttackCard(const APawn *Pawn);

	inline constexpr float FIELD_ATTACK_CHIP_MIN_WIDTH = 207.0f;
	inline constexpr float FIELD_ATTACK_CHIP_MAX_WIDTH = 360.0f;
	inline constexpr float PARTY_STRIP_GAP = 18.0f;
	inline constexpr float HUD_LAYOUT_WIDTH = 1920.0f;

	WORLD_OF_REFRACTION_API float GetPartyStripMaxWidth(int32 Cards);

	// OBSOLETE (B-503k): no caller but its spec; delete after B-503k's PIE pass.
	WORLD_OF_REFRACTION_API FHubHUDFieldAttackChip BuildFieldAttackChip(const FFieldAttackEntry &Entry);

	WORLD_OF_REFRACTION_API FString GetHubHUDString(const UWorld *World);
}
