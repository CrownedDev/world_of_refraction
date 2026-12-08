// D-225, D-240

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "EnemyKit.generated.h"

class UCharacterData;
class USkillDataBase;
class USpellData;
class UWeaponData;
struct FEncounterZoneInfo;
struct FTrialTierRange;
enum class ECharacterClass : uint8;

/** A kind of gear an enemy may take from the pool. */
UENUM(BlueprintType)
enum class EEnemyKitKind : uint8
{
	Weapon,
	Adapter,
	Evolution,
	Apparel
};

/** One piece an enemy always has, at the tier it is given (it wins over the zone's range). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEnemyKitPiece
{
	GENERATED_BODY()

	/** A weapon, an adapter, a prebuilt find (arrives built), an evolution or apparel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit",
			  meta = (AllowedClasses = "/Script/world_of_refraction.EquipmentDataBase,/Script/world_of_refraction.PrebuiltFindData,/Script/world_of_refraction.EvolutionItemData"))
	TObjectPtr<UObject> Item = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kit")
	EItemTier Tier = EItemTier::F_Tier;
};

/** An enemy's kit, on its template. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEnemyKit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Always Has")
	TArray<FEnemyKitPiece> Pieces;

	/** Always slotted first; the rest are rolled from what its gear can use (D-224). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Always Has")
	TArray<TObjectPtr<USkillDataBase>> Skills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (InlineEditConditionToggle))
	bool bLimitGear = false;
	/** Most gear: weapons, adapters and an evolution together, the always-has ones included (apparel has its own
	 *  place). Its class decides which kinds fit and caps it. Unset: as many as its class carries. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (EditCondition = "bLimitGear", ClampMin = 0))
	int32 MostGear = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (InlineEditConditionToggle))
	bool bLimitSkillsPerPiece = false;
	/** How many skills each piece may hold, never more than its slots. Unset: every slot it has. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (EditCondition = "bLimitSkillsPerPiece", ClampMin = 0))
	int32 MostSkillsPerPiece = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (InlineEditConditionToggle))
	bool bLimitInnate = false;
	/** Its innate budget in points (each innate spell costs its tier, less its pillar discount, CL-34). (D-240) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (EditCondition = "bLimitInnate", ClampMin = 0))
	int32 MostInnate = 0;

	/** Which kinds of gear it may take (an evolution only when Evolution is listed). Empty: any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits")
	TArray<EEnemyKitKind> Kinds;

	/** Which weapon types it may take. Empty: any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits")
	TArray<EWeaponType> WeaponTypes;

	/** Which elements its crystals and spells may be. Empty: any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits")
	TArray<ESpellElement> Elements;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (InlineEditConditionToggle))
	bool bLimitTiers = false;
	/** The tiers it may take, inside its zone's range. Unset: any tier its zone holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (EditCondition = "bLimitTiers"))
	EItemTier MinTier = EItemTier::F_Tier;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (EditCondition = "bLimitTiers"))
	EItemTier MaxTier = EItemTier::S_Tier;
};

namespace EnemyKitRules
{
	// D-240; party members use the same math (ULoadoutComponent::GetSpellBudget, S-59)
	inline constexpr int32 INNATE_BUDGET_BASE = 3;
	inline constexpr int32 INNATE_BUDGET_PER_PILLAR_POINT = 1;
	inline constexpr int32 BD_BUDGET_PER_PILLAR_POINT = 2;
	inline constexpr int32 BD_BUDGET_TOP_PILLAR_POINT = 3;
	inline constexpr int32 PILLAR_TOP_LEVEL = 7;

	WORLD_OF_REFRACTION_API bool GetKind(const UObject *Item, EEnemyKitKind &OutKind);
	/** S-133: the first always-has weapon (a prebuilt find's piece too), shown by a map pawn that has no rolled kit; null if none,
	 *  or if the class or the kit's kinds allow no weapon. */
	WORLD_OF_REFRACTION_API UWeaponData *GetShownWeapon(const FEnemyKit &Kit, ECharacterClass Class);
	/** S-133b: the weapon a pawn holds. An enemy with no rolled kit (a map pawn; its inventory loadout is a shared placeholder)
	 *  shows its kit's weapon, or none if its kit has pieces but no weapon to show (S-144); with no kit pieces, a party member,
	 *  and an enemy on the battle stage (kit rolled), it keeps InventoryWeapon. */
	WORLD_OF_REFRACTION_API UWeaponData *GetPawnWeapon(UWeaponData *InventoryWeapon, const UCharacterData *Data, bool bHasRolledKit);
	/** S-133c: the off hand held with GetShownWeapon: the always-has weapon paired with it by the stage's rule
	 *  (EnemyKitRoll::FindPairedOffHand: a Generic with exactly two weapons that pair); null if none. */
	WORLD_OF_REFRACTION_API UWeaponData *GetShownOffHand(const FEnemyKit &Kit, ECharacterClass Class);
	/** S-133c: GetPawnWeapon's off hand: a map pawn with kit pieces shows that kit's off hand (or none, S-144); else InventoryOffHand. */
	WORLD_OF_REFRACTION_API UWeaponData *GetPawnOffHand(UWeaponData *InventoryOffHand, const UCharacterData *Data, bool bHasRolledKit);
	WORLD_OF_REFRACTION_API int32 GetMostGear(const FEnemyKit &Kit, ECharacterClass Class);
	WORLD_OF_REFRACTION_API int32 GetMostOfKind(const FEnemyKit &Kit, ECharacterClass Class, EEnemyKitKind Kind);
	WORLD_OF_REFRACTION_API bool AllowsKind(const FEnemyKit &Kit, EEnemyKitKind Kind);
	WORLD_OF_REFRACTION_API int32 GetMostSkillsOnPiece(const FEnemyKit &Kit, int32 PieceSlots);
	// D-240
	WORLD_OF_REFRACTION_API int32 GetInnateBudget(int32 Mind, int32 Body, int32 Spirit, bool bBrokenDarkness);
	// D-240
	WORLD_OF_REFRACTION_API int32 GetMostInnate(const UCharacterData &Enemy);
	WORLD_OF_REFRACTION_API TArray<USpellData *> FitInnateBudget(TConstArrayView<USpellData *> Spells, int32 Budget, int32 Discount, int32 &InOutSpent);
	WORLD_OF_REFRACTION_API bool AllowsWeaponType(const FEnemyKit &Kit, EWeaponType Type);
	WORLD_OF_REFRACTION_API bool AllowsElement(const FEnemyKit &Kit, ESpellElement Element);
	WORLD_OF_REFRACTION_API FTrialTierRange GetTierRange(const FEnemyKit &Kit, const FTrialTierRange &ZoneRange);

	WORLD_OF_REFRACTION_API TArray<FString> CheckAlwaysHas(const FEnemyKit &Kit, ECharacterClass Class);
	WORLD_OF_REFRACTION_API FString DescribeOutsideZoneRange(const FString &Label, const FEncounterZoneInfo &Zone, TConstArrayView<UCharacterData *> Roster);

	WORLD_OF_REFRACTION_API FString GetEnemyKitString(const FEnemyKit &Kit, ECharacterClass Class);
}
