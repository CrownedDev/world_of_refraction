// S-106, Q-S103: the battle-to-field return is covered by a fade to black, held through the save and the map load.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ReturnFade.generated.h"

class SWidget;
class UWorld;

namespace WoRReturnFade
{
	constexpr float FADE_OUT_SECONDS = 0.3f;
	constexpr float FADE_IN_SECONDS = 0.3f;
	/** Black stays this long after the field has loaded, over its first frames. */
	constexpr float ARRIVAL_SETTLE_SECONDS = 0.25f;
	/** ...and at least this many frames, so a hitch on the field's first frames can't use the settle up. */
	constexpr int32 ARRIVAL_SETTLE_MIN_FRAMES = 3;
	/** S-109b: the camera is cut on only these first settle frames (the cut sets exposure at once), ... */
	constexpr int32 ARRIVAL_CAMERA_CUT_FRAMES = 3;
	/** ...then this many uncut frames rebuild what a cut clears (volumetric fog, Lumen lighting, temporal AA), still under black:
	 *  a cut on the last black frame left the weather's fog and light to build up during the fade in. */
	constexpr int32 ARRIVAL_HISTORY_FRAMES = 20;
	/** S-109b: on slow frames the frame wait gives way after this long since the load. */
	constexpr float MAX_ARRIVAL_SETTLE_SECONDS = 1.5f;
	/** S-109: the settle waits for the loading card at most this long after the load (the card's own longest stay after a load is
	 *  its 1.5 s minimum plus a 3 s hold). */
	constexpr float MAX_CARD_WAIT_SECONDS = 6.0f;
	/** A return whose map never loads (a refused travel) fades back in after this long. */
	constexpr float MAX_BLACK_SECONDS = 15.0f;

	enum class EPhase : uint8
	{
		Idle,
		FadingOut,
		Black,
		Settling,
		FadingIn
	};

	/** The fade's timing on a given clock (seconds): pure, so a spec can drive it. */
	struct WORLD_OF_REFRACTION_API FClock
	{
		EPhase Phase = EPhase::Idle;
		double PhaseStart = 0.0;
		int32 UpdatesInPhase = 0;
		/** S-109c: when the settle's frames started counting (the load, or the loading card going). */
		double FramesStart = 0.0;

		void Start(double Now);

		/** The field has loaded: settle, then fade in. False unless the screen is black. */
		bool MapLoaded(double Now);

		/** Moves on by time (called once a frame); true when the phase changed. S-109: while bCardShown (the loading card is
		 *  up, as at a run's end) the settle waits, so the fade in starts as the card goes, not behind it. S-109c: its cut and
		 *  uncut frames start over as the card goes, so exposure lands on the hub's frames just before the fade in. */
		bool Update(double Now, bool bCardShown = false);

		/** The travel failed: fade back in now. False unless the screen is black. */
		bool TravelFailed(double Now);

		float GetBlackAlpha(double Now) const;

		bool IsCovering() const { return Phase == EPhase::Black || Phase == EPhase::Settling; }

		/** S-109b: cut the camera on this frame (the first ARRIVAL_CAMERA_CUT_FRAMES settle frames only). */
		bool ShouldCutCamera() const { return Phase == EPhase::Settling && UpdatesInPhase < ARRIVAL_CAMERA_CUT_FRAMES; }
	};

	WORLD_OF_REFRACTION_API const TCHAR *GetPhaseName(EPhase Phase);
}

/** Holds the black over the viewport across the map change (a viewport widget outlives the world). Solo and host only:
 *  the results flow runs on the server's game mode, so a co-op guest's screen isn't faded (TODO: D-103 co-op). */
UCLASS()
class WORLD_OF_REFRACTION_API UReturnFadeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UReturnFadeSubsystem *Get(const UObject *WorldContext);

	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	/** Fades to black, then runs OnBlack (the save and travel). False, with OnBlack not run, when there's no viewport or a
	 *  fade is already running: the caller goes on uncovered. */
	bool FadeOutThen(TFunction<void()> OnBlack);

	/** The field has loaded (the map-load hook; wor.UI.PreviewReturnFade calls it with no travel). */
	void NoteMapLoaded();

	WoRReturnFade::EPhase GetPhase() const { return Clock.Phase; }

	FString GetStateString() const;

private:
	void HandlePostLoadMap(UWorld *World);
	void HandleTravelFailure(UWorld *World, ETravelFailure::Type FailureType, const FString &Reason);
	bool TickFade(float DeltaSeconds);
	void Finish();
	/** S-109: a camera cut on the black frames sets the field's exposure at once, so the fade in doesn't show it adapt. */
	void CutCamera() const;
	/** S-109b: a weather blend still running on the field's sky (its BP timeline) jumps to its end, so the fade in shows the
	 *  area's weather, not a blend toward it. */
	void FinishSkyWeatherBlend();
	TWeakObjectPtr<AActor> SettleSky;  // looked up once per return
	bool bSkyLookedUp = false;
	bool IsLoadingCardShown() const;

	WoRReturnFade::FClock Clock;
	TFunction<void()> PendingOnBlack;
	TSharedPtr<SWidget> Widget;
	FTSTicker::FDelegateHandle TickHandle;
};
