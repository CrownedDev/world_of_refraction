
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/Camera/CombatCameraTypes.h"
#include "CombatCameraComponent.generated.h"

class ACameraActor;

UCLASS(ClassGroup = (Combat))
class WORLD_OF_REFRACTION_API UCombatCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ACameraActor *ShowView(ECombatCameraMode NewMode, const FTransform &View);

	void ReleaseCamera();

	ECombatCameraMode GetMode() const { return Mode; }
	ACameraActor *GetCameraActor() const { return CameraActor; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> CameraActor;

	ECombatCameraMode Mode = ECombatCameraMode::None;
};
