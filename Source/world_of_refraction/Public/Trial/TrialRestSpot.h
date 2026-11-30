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

	WORLD_OF_REFRACTION_API const ATrialRestSpot *FindRestingSpot(const UWorld *World);

	WORLD_OF_REFRACTION_API bool GetServiceVendor(ERestService Service, EMerchantType &OutVendor);

	WORLD_OF_REFRACTION_API int32 PickShrineIndex(int32 RunSeed, int32 Count);

	WORLD_OF_REFRACTION_API const ATrialRestSpot *FindAwakeShrine(const UWorld *World);

	WORLD_OF_REFRACTION_API bool SellsPointsHere(const UWorld *World);

	WORLD_OF_REFRACTION_API FText TryBuyPointHere(UWorld *World, const FPartyMember &Member, UCurrencyComponent *Wallet = nullptr);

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

protected:
	virtual FString GetHintText() const override;

	/** What this rest point also is. Ignored on a mini-boss's rest spot. (D-214) */
	UPROPERTY(EditInstanceOnly, Category = "Rest Spot")
	ERestService Service = ERestService::None;

	/** A vendor rest point's stock (the Blacksmith's, the Spiritualist's or the Jeweler's merchant asset). In a
	 *  trial its Buy tab shows the run's rolled part of that list (ER-18). */
	UPROPERTY(EditInstanceOnly, Category = "Rest Spot", meta = (EditCondition = "Service == ERestService::Blacksmith || Service == ERestService::Spiritualist || Service == ERestService::Jeweler"))
	TObjectPtr<UMerchantData> ServiceMerchant;

private:
	FName MiniBossEncounterId;

	FText OpponentName;
};
