
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Skills/Definitions/SkillVFXEntry.h"
#include "CombatNotify.generated.h"

/** The four tag-matched skill arrays (four-array model): Impact / Cast / VFX / SFX. */
UENUM(BlueprintType)
enum class ECombatNotifyFamily : uint8
{
	Impact,
	Cast,
	VFX,
	SFX
};

/** Self-identifying montage notify: carries its family + index as picked fields (index-by-position authoring — nothing typed, array position IS identity). */
UCLASS(meta = (DisplayName = "Combat Notify"))
class WORLD_OF_REFRACTION_API UCombatNotify : public UAnimNotify
{
	GENERATED_BODY()

public:
	UCombatNotify();

	/** Which skill array this notify indexes into. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	ECombatNotifyFamily Family = ECombatNotifyFamily::Impact;

	/** Position within the family's array — array position IS identity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = 0))
	int32 Index = 0;

	/** Telegraph "incoming!" tell — a VFX played TelegraphLeadSeconds (wall-clock) BEFORE this notify fires. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Telegraph")
	FSkillVFXEntry Telegraph;

	/** Wall-clock seconds before this notify to play Telegraph. 0 = no telegraph. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Telegraph", meta = (ClampMin = "0.0"))
	float TelegraphLeadSeconds = 0.0f;

	virtual void Notify(USkeletalMeshComponent *MeshComp, UAnimSequenceBase *Animation,
						const FAnimNotifyEventReference &EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent &PropertyChangedEvent) override;
#endif

private:
	static const TCHAR *FamilyToString(ECombatNotifyFamily InFamily);

#if WITH_EDITORONLY_DATA
	void RefreshNotifyColor();
#endif
};
