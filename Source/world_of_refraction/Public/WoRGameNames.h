// D-062, D-095

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Equipment/Rings/EAdapterForm.h"

enum class EDefenseType : uint8;
enum class EDefenseAttemptResult : uint8;
enum class ECombatRow : uint8;
enum class EFieldMovementType : uint8;
enum class ESpellSchool : uint8;
enum class EMerchantType : uint8;
enum class EEssenceType : uint8;
enum class EInventoryVerb : uint8;
enum class ECurrencyType : uint8;
enum class EQuestKind : uint8;
enum class ECrystalType : uint8;
enum class EWeaponType : uint8;
enum class EWeaponWieldMode : uint8;
enum class EItemTier : uint8;
enum class EInfusionSourceOption : uint8;
class UWeaponData;
class URingData;
struct FRuntimeAttachedItem;
enum class ESubStat : uint8;
enum class EWorldPillar : uint8;
enum class EInteractVerb : uint8;
enum class EVendorService : uint8;
enum class ERestService : uint8;
enum class EPlayerBaseForm : uint8;

namespace WoRGameNames
{
    WORLD_OF_REFRACTION_API FText GetElementName(ESpellElement Element);

    WORLD_OF_REFRACTION_API FText GetSkillEffectTypeName(ESkillEffectType EffectType);

    WORLD_OF_REFRACTION_API FText GetElementBreakName(ESpellElement Element);

    WORLD_OF_REFRACTION_API FText GetElementDoTName(ESpellElement Element);

    // D-061, D-062
    WORLD_OF_REFRACTION_API FText FormatBreakName(const FText &ElementName);
    WORLD_OF_REFRACTION_API FText FormatDoTName(const FText &ElementName);

    // D-029
    WORLD_OF_REFRACTION_API FText GetIceName();

    WORLD_OF_REFRACTION_API FText GetCharacterClassName(ECharacterClass CharacterClass);

    // D-234
    WORLD_OF_REFRACTION_API FText GetBaseFormName(EPlayerBaseForm Form);

    WORLD_OF_REFRACTION_API FText GetDefenseTypeName(EDefenseType DefenseType);

    // S-10: the word over a defender that stopped a hit ("Dodged", "Guarded", "Perfect Guard"); empty for None
    WORLD_OF_REFRACTION_API FText GetDefendedName(EDefenseType DefenseType, bool bPerfect);

    // S-118: one impact's defence result for its defender ("Perfect Guard", "Guarded", "Dodged", "Too early", "Too late", "No defence")
    WORLD_OF_REFRACTION_API FText GetDefenseAttemptName(EDefenseAttemptResult Result);

    // S-152: an undefended impact on a fighter holding Defend's damage cut ("Guarding"), in place of "No defence"
    WORLD_OF_REFRACTION_API FText GetGuardingName();

    // D-158
    WORLD_OF_REFRACTION_API FText GetFlawlessParryName();

    WORLD_OF_REFRACTION_API FText GetCombatRowName(ECombatRow Row);

    WORLD_OF_REFRACTION_API FText GetFieldMovementName(EFieldMovementType Type);

    // D-163
    WORLD_OF_REFRACTION_API FText GetSpellSchoolName(ESpellSchool School);

    WORLD_OF_REFRACTION_API FText GetMerchantTypeName(EMerchantType MerchantType);

    // D-107
    WORLD_OF_REFRACTION_API FText GetAdapterWord();
    WORLD_OF_REFRACTION_API FText GetWeaponWord();
    WORLD_OF_REFRACTION_API FText GetAdapterWordPlural();
    WORLD_OF_REFRACTION_API FText GetActiveAdapterWord();
    WORLD_OF_REFRACTION_API FText GetInfusionSourceWord(EInfusionSourceOption Source);
    WORLD_OF_REFRACTION_API FText GetYourselfWord();
    WORLD_OF_REFRACTION_API FText GetActionsWord();
    WORLD_OF_REFRACTION_API FText GetEndTurnVerb();
    WORLD_OF_REFRACTION_API FText GetInventoryVerbName(EInventoryVerb Verb);
    WORLD_OF_REFRACTION_API FText GetInventoryVerbName(EInventoryVerb Verb, ECurrencyType ConvertPays);
    WORLD_OF_REFRACTION_API FText GetAdapterFormName(EAdapterForm Form);

    // D-105, D-095
    // OBSOLETE (B-333): typed essences retire (D-125); use GetCurrencyName.
    WORLD_OF_REFRACTION_API FText GetEssenceName(EEssenceType Essence);

    // D-125
    WORLD_OF_REFRACTION_API FText GetCurrencyName(ECurrencyType Currency);

    // D-236
    WORLD_OF_REFRACTION_API FText GetHubPlaceName();

    // D-241
    WORLD_OF_REFRACTION_API FText FormatSpiritOf(const FText &What);
    // D-241
    WORLD_OF_REFRACTION_API FText FormatBodyOf(const FText &Look);

    // D-229
    WORLD_OF_REFRACTION_API FText GetYouWord();
    // D-229
    WORLD_OF_REFRACTION_API FText GetYourTurnText();

    // D-196
    WORLD_OF_REFRACTION_API FText GetQuestKindName(EQuestKind Kind);

    WORLD_OF_REFRACTION_API FText GetCrystalTypeName(ECrystalType Type);

    WORLD_OF_REFRACTION_API FText GetWeaponTypeName(EWeaponType Type);

    // Q-513, D-209
    WORLD_OF_REFRACTION_API FText GetHeldWeaponTypeName(const UWeaponData *Weapon, const UWeaponData *OffHand = nullptr);

    WORLD_OF_REFRACTION_API FText GetHeldPiecesName(const UWeaponData *MainHand, const UWeaponData *OffHand = nullptr);

    // D-223, D-226
    WORLD_OF_REFRACTION_API FText GetAdapterName(const URingData *Adapter, const FRuntimeAttachedItem &Socket);

    // D-223
    WORLD_OF_REFRACTION_API void NumberRepeatedNames(TArray<FText> &Names, TConstArrayView<EItemTier> Tiers = {}, bool bTierLetter = false);

    // D-180
    WORLD_OF_REFRACTION_API FText GetWieldModeName(EWeaponWieldMode Mode);

    WORLD_OF_REFRACTION_API FText GetTierLetter(EItemTier Tier);

    // D-190, Q-453f
    WORLD_OF_REFRACTION_API FText GetElementLetter(ESpellElement Element);

    WORLD_OF_REFRACTION_API FText GetVendorServiceName(EVendorService Service);

    WORLD_OF_REFRACTION_API FText GetInteractVerbName(EInteractVerb Verb);

    // D-214
    WORLD_OF_REFRACTION_API FText GetRestServiceName(ERestService Service);

    WORLD_OF_REFRACTION_API FText GetSubStatName(ESubStat Stat);

    WORLD_OF_REFRACTION_API FText GetPillarName(EWorldPillar Pillar);
}
