#include "Debug/UI/LoadoutV6Debug.h"
#include "UI/Menus/LoadoutV6Model.h"
#include "Character/CharacterDataComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "WoRLog.h"

namespace
{
	constexpr float LOADOUT_V6_SCREEN_SECONDS = 10.0f;

	FAutoConsoleCommandWithWorld GPrintLoadoutV6Cmd(
		TEXT("wor.Loadout.PrintV6"),
		TEXT("DEBUG (S-58): per character, the v6 loadout overview as its model builds it (entries, each set, Items, the skills view's tabs)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World) { LoadoutV6Debug::PrintOverviews(World); }));
}

void LoadoutV6Debug::PrintOverviews(UWorld *World)
{
	if (!World)
	{
		return;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const ULoadoutComponent *Loadout = It->FindComponentByClass<ULoadoutComponent>();
		if (!Loadout)
		{
			continue;
		}
		const FCombatLoadout &Active = Loadout->GetActiveLoadout();
		const ECharacterClass Class = Loadout->GetCharacterClass();
		const UCharacterDataComponent *Character = It->FindComponentByClass<UCharacterDataComponent>();
		const bool bBrokenDarkness = Character && Character->IsBrokenDarkness();
		const FLoadoutV2WeaponsPage Weapons = WoRLoadoutV2::BuildWeaponsPage(Active, Class);
		// Discount and learned spells only change the points line, which the overview doesn't print
		const FLoadoutV2SkillsPage Skills = WoRLoadoutV2Skills::Build(WoRLoadoutSkills::BuildSkillsPage(Active, Class, 0, {}), Weapons);
		const FString Text = WoRLoadoutV6::GetOverviewString(Active, Class, bBrokenDarkness, Weapons, Skills);
		UE_LOG(LogWoRUI, Display, TEXT("[LoadoutV6] %s:\n%s"), *GetNameSafe(*It), *Text);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, LOADOUT_V6_SCREEN_SECONDS, FColor::Cyan, FString::Printf(TEXT("%s: %s"), *GetNameSafe(*It), *Text));
		}
	}
}
