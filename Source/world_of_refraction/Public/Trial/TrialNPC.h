// D-186, Q-449
// OBSOLETE (B-502, D-214): rest points are the services now.

#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialMapFeature.h"
#include "TrialNPC.generated.h"

UCLASS()
class WORLD_OF_REFRACTION_API ATrialNPC : public ATrialMapFeature
{
	GENERATED_BODY()

public:
	ATrialNPC();

	virtual void Interact(APawn *Pawn) override;
	virtual FInteractPrompt GetPrompt() const override { return FInteractPrompt(EInteractVerb::Talk, DisplayName); }

	const FText &GetDisplayName() const { return DisplayName; }
	bool ExtractsParty() const { return bExtractsParty; }
	void SetIdentity(const FText &InDisplayName, bool bInExtractsParty)
	{
		DisplayName = InDisplayName;
		bExtractsParty = bInExtractsParty;
	}

protected:
	virtual FString GetHintText() const override;

	/** Who this is. The default is V, the only trial NPC Crown has named (Q-449). */
	UPROPERTY(EditInstanceOnly, Category = "Trial NPC")
	FText DisplayName;

	/** V's service: talking offers Extract. Off for any other character. */
	UPROPERTY(EditInstanceOnly, Category = "Trial NPC")
	bool bExtractsParty = true;
};

namespace WoRTrialNPC
{
	WORLD_OF_REFRACTION_API FText GetExtractRefusal(const UWorld *World);

	WORLD_OF_REFRACTION_API bool Extract(UWorld *World);

	WORLD_OF_REFRACTION_API FString GetTrialNPCsString(const UWorld *World);
}
