// LoadingScreenModel.h
// B-468 (D-203, Q-468; UIScreens #12, mockup screen_mockups/front/title/4_loading.png): what the loading screen
// shows, with no widget in it, so the specs read it headless. ULoadingScreenSubsystem draws it over a hub <-> trial
// travel (never over a fight: the battle transition covers that, D-212).
//
// One card: an item or lore entry the player has already met (the journal's read lore, which includes item
// descriptions), never one they haven't. With nothing read yet there is no card, only the nebula.
// Debug: wor.UI.PrintLoading logs GetLoadingString.

#pragma once

#include "CoreMinimal.h"

class UGameInstance;

/** What the screen reads beside the nebula. */
struct FLoadingCard
{
	FName Id;
	FText Title;
	/** The entry's own words (D-203). */
	FText Body;

	bool IsValid() const { return !Id.IsNone(); }
};

namespace WoRLoadingScreen
{
	/** The nebula's slow turn, in degrees a second (one turn a minute). */
	constexpr float SPIN_DEGREES_PER_SECOND = 6.0f;

	/** The screen stays at least this long once shown, so a quick load doesn't flash a card nobody can read. */
	constexpr float MIN_SHOW_SECONDS = 1.5f;

	/** Every card the player has met: the journal's read lore, with a body to read. Empty with no journal. */
	WORLD_OF_REFRACTION_API TArray<FLoadingCard> GatherMetCards(const UGameInstance *GameInstance);

	/** One of Cards chosen by Seed, never the one named LastShown while there is another (so two loads in a row
	 *  differ). An empty Cards gives an invalid card. */
	WORLD_OF_REFRACTION_API FLoadingCard PickCard(const TArray<FLoadingCard> &Cards, FName LastShown, uint32 Seed);

	/** The nebula's angle after Seconds, in degrees, wrapped to [0, 360). */
	WORLD_OF_REFRACTION_API float GetSpinAngle(float Seconds);

	/** The mark shown bottom left while the save writes (UIScreens #9, #10, #12: "Saving…"). */
	WORLD_OF_REFRACTION_API FText GetSavingText();

	WORLD_OF_REFRACTION_API FString GetLoadingString(const UGameInstance *GameInstance);
}
