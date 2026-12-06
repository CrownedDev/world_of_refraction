// D-057

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "UI/WoRIcon.h"
#include "WoRIconTable.generated.h"

class UTexture2D;
struct FCrystalId;
enum class EItemEffectType : uint8;

/** An effect kind's icon: one for any element, and its variants in an element's colour ("Fire Amp", "Water resistance"). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWoREffectIcons
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TSoftObjectPtr<UTexture2D> Default;

	/** Used for an effect keyed to that element; an element without one here takes Default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TMap<ESpellElement, TSoftObjectPtr<UTexture2D>> ByElement;
};

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UWoRIconTable : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UWoRIconTable();

	/** A crystal (or evolution) of this element in a socket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets")
	TMap<ESpellElement, TSoftObjectPtr<UTexture2D>> ElementBadges;

	/** A crystal (or evolution) of this element in no socket: no frame. Unset: the element's badge. (D-256) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets")
	TMap<ESpellElement, TSoftObjectPtr<UTexture2D>> LooseGems;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets")
	TSoftObjectPtr<UTexture2D> EmptySocket;

	/** S-31c: a ring (adapter) on a shop's shelf. Unset: the empty socket's frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets")
	TSoftObjectPtr<UTexture2D> Ring;

	/** S-33i-b: an apparel piece's row (the Upgrade page). Unset: the empty socket's frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets")
	TSoftObjectPtr<UTexture2D> Apparel;

	/** An augment stone in a socket (it has no element). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sockets")
	TSoftObjectPtr<UTexture2D> StoneSocket;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tiers")
	TMap<EItemTier, TSoftObjectPtr<UTexture2D>> TierBadges;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	TMap<EWeaponType, TSoftObjectPtr<UTexture2D>> WeaponTypes;

	/** The icon beside an effect line, by the effect's first payload's type (and its element, where there is a variant). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TMap<ESkillEffectType, FWoREffectIcons> EffectKinds;

	/** The defend window's icon (a shield), shown in place of its text. Defaults to the shield effect's texture (T_Icon_Effect_Shield), so the saved table needs no edit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TSoftObjectPtr<UTexture2D> DefendPrompt;

	static const UWoRIconTable *GetActive();

	UTexture2D *GetElementBadge(ESpellElement Element) const;
	UTexture2D *GetLooseGem(ESpellElement Element) const;
	UTexture2D *GetEmptySocket() const;
	UTexture2D *GetStoneSocket() const;
	UTexture2D *GetTierBadge(EItemTier Tier) const;
	UTexture2D *GetWeaponType(EWeaponType Type) const;
	UTexture2D *GetEffectKind(ESkillEffectType Type, ESpellElement Element = ESpellElement::None) const;
	UTexture2D *GetDefendPrompt() const;

	FString GetIconTableString() const;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintIcons() const;
};

namespace WoRIcons
{
	WORLD_OF_REFRACTION_API UTexture2D *GetElementBadge(ESpellElement Element);
	WORLD_OF_REFRACTION_API UTexture2D *GetLooseGem(ESpellElement Element);
	WORLD_OF_REFRACTION_API UTexture2D *GetEmptySocket();
	WORLD_OF_REFRACTION_API UTexture2D *GetStoneSocket();
	WORLD_OF_REFRACTION_API UTexture2D *GetTierBadge(EItemTier Tier);
	WORLD_OF_REFRACTION_API UTexture2D *GetWeaponType(EWeaponType Type);
	WORLD_OF_REFRACTION_API UTexture2D *GetEffectKind(ESkillEffectType Type, ESpellElement Element = ESpellElement::None);
	WORLD_OF_REFRACTION_API UTexture2D *GetDefendPrompt();

	WORLD_OF_REFRACTION_API UTexture2D *Find(const FWoRIcon &Icon);

	// D-229
	WORLD_OF_REFRACTION_API UTexture2D *FindCentre(const FWoRIcon &Icon);

	// D-229
	WORLD_OF_REFRACTION_API FWoRIcon MakeAdapterIcon(ESpellElement SocketElement, const FText &Name);

	// D-256
	WORLD_OF_REFRACTION_API FWoRIcon AsLoose(FWoRIcon Icon);

	WORLD_OF_REFRACTION_API ESkillEffectType GetItemEffectKind(EItemEffectType Type);

	WORLD_OF_REFRACTION_API FWoRIcon MakeItemEffectIcon(const FCrystalId &Item);

	WORLD_OF_REFRACTION_API void SetActiveForTests(const UWoRIconTable *Table);
}
