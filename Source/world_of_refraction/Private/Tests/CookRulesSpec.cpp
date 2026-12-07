
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/AssetManagerSettings.h"

namespace
{
	const TCHAR *const COOK_RULE_TYPES[] = {
		TEXT("StoryLinesData"),
		TEXT("BossData"),
		TEXT("ReactionTriggerData"),
		TEXT("MemoryData"),
		TEXT("ResistanceProfileData"),
		TEXT("CombatTuningData"),
		TEXT("TrialData"),
		TEXT("CharacterForm"),
		TEXT("WeaponData"), TEXT("RingData"), TEXT("ApparelData"), TEXT("EvolutionItemData"),
		TEXT("SpellData"), TEXT("AbilityData"),
		TEXT("PrebuiltFindData"),
		TEXT("CharacterData"),  // S-101: a save names party members by path (DA_Character_BrokenDarkness was dropped)
	};
}

BEGIN_DEFINE_SPEC(FCookRulesSpec, "WoR.Packaging.CookRules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FCookRulesSpec)

void FCookRulesSpec::Define()
{
	It("always cooks every data asset type found by scan or path", [this]()
	{
		const UAssetManagerSettings *Settings = GetDefault<UAssetManagerSettings>();
		if (!TestNotNull(TEXT("Asset Manager settings"), Settings))
		{
			return;
		}
		for (const TCHAR *Type : COOK_RULE_TYPES)
		{
			const FPrimaryAssetTypeInfo *Rule = Settings->PrimaryAssetTypesToScan.FindByPredicate(
				[Type](const FPrimaryAssetTypeInfo &Info) { return Info.PrimaryAssetType == FName(Type); });
			if (TestNotNull(FString::Printf(TEXT("%s has a rule"), Type), Rule))
			{
				TestEqual(FString::Printf(TEXT("%s is always cooked"), Type), Rule->Rules.CookRule, EPrimaryAssetCookRule::AlwaysCook);
				TestFalse(FString::Printf(TEXT("%s is not editor-only"), Type), Rule->bIsEditorOnly);
			}
		}
	});
}

#endif
