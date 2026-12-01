// D-043, D-097, Q-187, D-155, Q-187b, D-214, Q-502

#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialMapFeature.h"
#include "TrialRestSpot.generated.h"

class ATrialRestSpot;
class UCurrencyComponent;
class UMerchantData;
class UWorld;
class AWoRPlayerState;
struct FPartyMember;

/** What a placed rest point also is. (D-214) */
UENUM(BlueprintType)
enum class ERestService : uint8
{
	None UMETA(DisplayName = "None (rest only)"),
	Blacksmith UMETA(DisplayName = "Blacksmith (an anvil)"),
	PillarShrine UMETA(DisplayName = "Pillar shrine (one of the shrines sells points each run)"),
	Extract UMETA(DisplayName = "Extract (V, or V's mirror)"),
	Spiritualist UMETA(DisplayName = "Spiritualist (a ritual tree)"),
	Jeweler UMETA(DisplayName = "Jeweler (a crystal pedestal)")
};

enum class EMerchantType : uint8;

namespace WoRRestSpot
{
	// D-214

	// D-155
	WORLD_OF_REFRACTION_API const ATrialRestSpot *FindLastRestSpot(const UWorld *World);

	WORLD_OF_REFRACTION_API const ATrialRestSpot *FindRestSpot(const UWorld *World, FName RestSpotId);

	WORLD_OF_REFRACTION_API const ATrialRestSpot *FindRestingSpot(const UWorld *World);

	WORLD_OF_REFRACTION_API bool GetServiceVendor(ERestService Service, EMerchantType &OutVendor);

	// OBSOLETE (D-289, S-16): the one awake shrine per run is replaced by every found rest spot selling points; delete after Crown's PIE pass.
	WORLD_OF_REFRACTION_API int32 PickShrineIndex(int32 RunSeed, int32 Count);

	// OBSOLETE (D-289, S-16): see PickShrineIndex.
	WORLD_OF_REFRACTION_API const ATrialRestSpot *FindAwakeShrine(const UWorld *World);

	/** D-289: the rest spot rested at is one the party found (not one a beaten mini-boss left): it sells points, at FOUND_SPOT_PRICE_SCALE;
	 *  the starting rest area sells RUN_START_SPOT_POINTS_FOR_SALE per hero at RUN_START_SPOT_POINT_PRICE (S-19). */
	WORLD_OF_REFRACTION_API bool SellsPointsHere(const UWorld *World);

	WORLD_OF_REFRACTION_API int32 GetPointPriceHere(const UWorld *World, const FPartyMember &Member);

	WORLD_OF_REFRACTION_API FText TryBuyPointHere(UWorld *World, const FPartyMember &Member, UCurrencyComponent *Wallet = nullptr);

	/** D-289: the first rest at a beaten mini-boss's rest spot, or at the starting rest area, gives each party member 1 point to place. Returns how many got one. */
	WORLD_OF_REFRACTION_API int32 GiveFreePoints(UWorld *World, FName RestSpotId);

	WORLD_OF_REFRACTION_API FString GetRestSpotsString(const UWorld *World);

	// Q-187d
	WORLD_OF_REFRACTION_API int32 Rest(UWorld *World, FName RestSpotId, const AWoRPlayerState *Presser = nullptr);

	// Q-187d
	WORLD_OF_REFRACTION_API bool RestsMember(const FPartyMember &Member, const AWoRPlayerState *Presser, bool bPresserIsHost,
											 const TArray<const AWoRPlayerState *> &Players);

	// D-186, ER-09c, D-214
	WORLD_OF_REFRACTION_API bool CanExtractHere(const UWorld *World);

	// D-186
	WORLD_OF_REFRACTION_API bool LeaveRun(UWorld *World);

	WORLD_OF_REFRACTION_API void StepAway(UWorld *World);

	WORLD_OF_REFRACTION_API FText GetLeaveConfirmText();

	// Q-187b
	WORLD_OF_REFRACTION_API bool ReviveMiniBoss(UWorld *World);

	WORLD_OF_REFRACTION_API bool CanReviveHere(const UWorld *World);

	WORLD_OF_REFRACTION_API int32 GetNextRevivalNumber(const UWorld *World);

	// Q-450, D-187
	WORLD_OF_REFRACTION_API FText GetReviveOpponentName(const UWorld *World);

	WORLD_OF_REFRACTION_API FText MakeReviveRowText(const FText &OpponentName, int32 RevivalNumber);

	constexpr float CLIENT_REVIVE_REACH_CM = 600.f;

	// D-289: a found rest spot's points cost this many times the rising price. TODO: tune.
	constexpr int32 FOUND_SPOT_PRICE_SCALE = 2;

	// D-289
	constexpr int32 FREE_POINTS_PER_MEMBER = 1;

	// D-289 (refined): the starting rest area sells each hero this many.
	constexpr int32 RUN_START_SPOT_POINTS_FOR_SALE = 1;

	// S-19: at this flat price in the run's Prisms (D-159). TODO: tune.
	constexpr int32 RUN_START_SPOT_POINT_PRICE = 20;
}

UCLASS()
class WORLD_OF_REFRACTION_API ATrialRestSpot : public ATrialMapFeature
{
	GENERATED_BODY()

public:
	virtual void Interact(APawn *Pawn) override;
	virtual FInteractPrompt GetPrompt() const override;

	ERestService GetService() const { return MiniBossEncounterId.IsNone() ? Service : ERestService::None; }
	void SetService(ERestService InService);
	UMerchantData *GetServiceMerchant() const { return ServiceMerchant; }

	// Q-450
	static ATrialRestSpot *SpawnForMiniBoss(UWorld *World, const FTransform &Where, FName EncounterId,
											const FText &OpponentName = FText::GetEmpty());

	const FText &GetOpponentName() const { return OpponentName; }

	FName GetRestSpotId() const { return MiniBossEncounterId.IsNone() ? GetFeatureId() : MiniBossEncounterId; }

	/** Q-450: left where a mini-boss fell (SpawnForMiniBoss), not placed in the map. */
	bool IsMiniBossSpot() const { return !MiniBossEncounterId.IsNone(); }

	bool IsRunStartSpot() const { return bRunStartSpot && !IsMiniBossSpot(); }
	void SetRunStartSpot(bool bInRunStartSpot) { bRunStartSpot = bInRunStartSpot; }

protected:
	virtual FString GetHintText() const override;

	/** What this rest point also is. Ignored on a mini-boss's rest spot. (D-214) */
	UPROPERTY(EditInstanceOnly, Category = "Rest Spot")
	ERestService Service = ERestService::None;

	/** A vendor rest point's stock (the Blacksmith's, the Spiritualist's or the Jeweler's merchant asset). In a
	 *  trial its Buy tab shows the run's rolled part of that list (ER-18). */
	UPROPERTY(EditInstanceOnly, Category = "Rest Spot", meta = (EditCondition = "Service == ERestService::Blacksmith || Service == ERestService::Spiritualist || Service == ERestService::Jeweler"))
	TObjectPtr<UMerchantData> ServiceMerchant;

	/** D-289 (refined): the trial's starting rest area. Its first rest gives each hero a free point, and it sells each hero one more at the normal price (not a found spot's high one). */
	UPROPERTY(EditInstanceOnly, Category = "Rest Spot")
	bool bRunStartSpot = false;

private:
	FName MiniBossEncounterId;

	FText OpponentName;
};
