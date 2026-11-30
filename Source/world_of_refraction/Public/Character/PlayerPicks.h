// D-228, D-227, D-234

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Character/Forms/CharacterFormData.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "PlayerPicks.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FPlayerPicks
{
	GENERATED_BODY()

	/** Empty: no picks (a character that has its own asset). (D-228) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	FString Name;

	/** The Starting spirit: Male Nobody (Manny) or Female Nobody (Quinn), D-234. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	EPlayerBaseForm Body = EPlayerBaseForm::Manny;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	ECharacterClass Class = ECharacterClass::Caster;

	/** Used only by a Refractor. The mockup's default: Darkness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	ESpellElement Element = ESpellElement::Darkness;

	/** A Refractor's Broken Darkness (Element is then Darkness). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	bool bBrokenDarkness = false;

	/** A Generic's two weapons, oldest first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	TArray<EWeaponType> Weapons;

	/** A Resonator's two crystal types, oldest first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	TArray<ECrystalType> Crystals;

	/** A hub recruit's fixed picks (UClassDefaultLoadoutData::Recruits), built under its own name. (D-238) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	bool bRecruit = false;

	/** A co-op guest's character, built on the host under a guest name of its own (never the host's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	bool bGuest = false;

	/** A guest's player name on the host (its online name), set when it joins: its build name in place of the typed name. (D-228) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Picks")
	FString GuestKey;

	bool IsSet() const { return !Name.IsEmpty(); }
};
