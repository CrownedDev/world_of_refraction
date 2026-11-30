// D-024

#pragma once

#include "CommonButtonBase.h"
#include "CoreMinimal.h"
#include "WoRButtonBase.generated.h"

UENUM(BlueprintType)
enum class EWoRButtonJob : uint8
{
	Play UMETA(DisplayName = "Play"),
	Confirm UMETA(DisplayName = "Confirm"),
	Danger UMETA(DisplayName = "Danger"),
	Navigate UMETA(DisplayName = "Navigate")
};

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRButtonBase : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	/** Change the job and apply its style. */
	UFUNCTION(BlueprintCallable, Category = "WoR Button")
	void SetJob(EWoRButtonJob NewJob);

	UFUNCTION(BlueprintPure, Category = "WoR Button")
	EWoRButtonJob GetJob() const { return Job; }

	TSubclassOf<UCommonButtonStyle> GetStyleForJob(EWoRButtonJob ForJob) const;

	FString GetButtonString() const;

protected:
	virtual void NativePreConstruct() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WoR Button")
	EWoRButtonJob Job = EWoRButtonJob::Confirm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "WoR Button")
	TMap<EWoRButtonJob, TSubclassOf<UCommonButtonStyle>> JobStyles;

private:
	void ApplyJobStyle();

	/** The Style the button was authored with, used by jobs with no JobStyles entry. */
	UPROPERTY(Transient)
	TSubclassOf<UCommonButtonStyle> AuthoredStyle;

	bool bAuthoredStyleCaptured = false;
};
