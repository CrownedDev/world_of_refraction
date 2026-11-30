// InfusionLookDebug.cpp

#include "Debug/Infusion/InfusionLookDebug.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Presentation/ImpactVisualDefaults.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Infusion/InfusionLookData.h"
#include "Pool/PoolSubsystem.h"
#include "WoRLog.h"

namespace
{
	UPoolSubsystem *FindPool(UWorld *World)
	{
		UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
	}

	FName FindPlayedCharacterKey(UWorld *World)
	{
		const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
		const APawn *Pawn = PC ? PC->GetPawn() : nullptr;
		const UCharacterDataComponent *Data = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		return Data ? UPoolSubsystem::GetCharacterKey(Data) : NAME_None;
	}

	bool IsDefaultLook(const UInfusionLookData *Look)
	{
		const UImpactVisualDefaults *Defaults = UImpactVisualDefaults::Get();
		if (!Defaults || !Look)
		{
			return false;
		}
		const FSoftObjectPath Path(Look);
		if (Defaults->DefaultIceInfusionLook.ToSoftObjectPath() == Path || Defaults->DefaultRawInfusionLook.ToSoftObjectPath() == Path) // B-654: Raw's too
		{
			return true;
		}
		for (const TPair<ESpellElement, TSoftObjectPtr<UInfusionLookData>> &Row : Defaults->DefaultInfusionLooks)
		{
			if (Row.Value.ToSoftObjectPath() == Path)
			{
				return true;
			}
		}
		return false;
	}

#if !UE_BUILD_SHIPPING
	FAutoConsoleCommandWithWorld GInfusionLooksCmd(
		TEXT("wor.Debug.InfusionLooks"),
		TEXT("DEBUG (B-626c): the default infusion looks, the owned ones and the played character's picks."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World) { UE_LOG(LogWoR, Display, TEXT("%s"), *WoRInfusionLookDebug::GetInfusionLooksString(World)); }));

	FAutoConsoleCommandWithWorldAndArgs GGiveInfusionLookCmd(
		TEXT("wor.Debug.GiveInfusionLook"),
		TEXT("DEBUG (B-626c): wor.Debug.GiveInfusionLook <AssetName> gives that cosmetic infusion look to the party (pick it in the "
			 "Loadout's Cosmetics tab)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString> &Args, UWorld *World)
			{ UE_LOG(LogWoR, Display, TEXT("%s"), *WoRInfusionLookDebug::GiveLook(World, Args.IsEmpty() ? NAME_None : FName(*Args[0]))); }));

	FAutoConsoleCommandWithWorld GGiveAllInfusionLooksCmd(
		TEXT("wor.Debug.GiveAllInfusionLooks"),
		TEXT("DEBUG (B-626c): gives the party every cosmetic infusion look there is (the defaults are never items)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World) { UE_LOG(LogWoR, Display, TEXT("%s"), *WoRInfusionLookDebug::GiveAllLooks(World)); }));
#endif
}

TArray<UInfusionLookData *> WoRInfusionLookDebug::FindCosmeticLooks()
{
	TArray<FAssetData> Found;
	IAssetRegistry::GetChecked().GetAssetsByClass(UInfusionLookData::StaticClass()->GetClassPathName(), Found, /*bSearchSubClasses=*/true);
	TArray<UInfusionLookData *> Looks;
	for (const FAssetData &Asset : Found)
	{
		UInfusionLookData *Look = Cast<UInfusionLookData>(Asset.GetAsset());
		if (Look && !IsDefaultLook(Look))
		{
			Looks.Add(Look);
		}
	}
	return Looks;
}

FString WoRInfusionLookDebug::GiveLook(UWorld *World, FName AssetName)
{
	UPoolSubsystem *Pool = FindPool(World);
	if (!Pool || AssetName.IsNone())
	{
		return TEXT("[InfusionLooks] give: no pool, or no asset name");
	}
	for (UInfusionLookData *Look : FindCosmeticLooks())
	{
		if (Look->GetFName() == AssetName)
		{
			return FString::Printf(TEXT("[InfusionLooks] %s: %s"), *AssetName.ToString(), Pool->GiveInfusionLook(Look) ? TEXT("given") : TEXT("already owned"));
		}
	}
	return FString::Printf(TEXT("[InfusionLooks] %s: no cosmetic look of that name (a default can't be given)"), *AssetName.ToString());
}

FString WoRInfusionLookDebug::GiveAllLooks(UWorld *World)
{
	UPoolSubsystem *Pool = FindPool(World);
	if (!Pool)
	{
		return TEXT("[InfusionLooks] give all: no pool");
	}
	TArray<FString> Given;
	for (UInfusionLookData *Look : FindCosmeticLooks())
	{
		if (Pool->GiveInfusionLook(Look))
		{
			Given.Add(Look->GetName());
		}
	}
	return FString::Printf(TEXT("[InfusionLooks] given: %s"), Given.IsEmpty() ? TEXT("none (all owned, or none made yet)") : *FString::Join(Given, TEXT(", ")));
}

FString WoRInfusionLookDebug::GetInfusionLooksString(UWorld *World)
{
	FString Out = TEXT("[InfusionLooks]");
	const UImpactVisualDefaults *Defaults = UImpactVisualDefaults::Get();
	Out += Defaults ? FString::Printf(TEXT("\n  Defaults: %d element(s), Ice %s, Raw %s, hand on %s"), Defaults->DefaultInfusionLooks.Num(),
									  Defaults->DefaultIceInfusionLook.IsNull() ? TEXT("(none)") : *Defaults->DefaultIceInfusionLook.GetAssetName(),
									  Defaults->DefaultRawInfusionLook.IsNull() ? TEXT("(none: the Raw glow)") : *Defaults->DefaultRawInfusionLook.GetAssetName(),
									  *Defaults->InfusionHandSocket.ToString())
					: FString(TEXT("\n  Defaults: no DA_ImpactVisualDefaults"));
	if (Defaults)
	{
		for (const TPair<ESpellElement, TSoftObjectPtr<UInfusionLookData>> &Row : Defaults->DefaultInfusionLooks)
		{
			Out += FString::Printf(TEXT("\n    %s: %s"), *UEnum::GetDisplayValueAsText(Row.Key).ToString(), Row.Value.IsNull() ? TEXT("(none)") : *Row.Value.GetAssetName());
		}
	}
	const UPoolSubsystem *Pool = FindPool(World);
	if (!Pool)
	{
		return Out + TEXT("\n  no pool");
	}
	Out += FString::Printf(TEXT("\n  Owned: %d"), Pool->GetOwnedInfusionLookPaths().Num());
	for (const FSoftObjectPath &Path : Pool->GetOwnedInfusionLookPaths())
	{
		Out += FString::Printf(TEXT("\n    %s"), *Path.GetAssetName());
	}
	const FName Character = FindPlayedCharacterKey(World);
	const FPoolLookPicks *Picks = Pool->GetAllInfusionLookPicks().Find(Character);
	Out += FString::Printf(TEXT("\n  %s's picks: %s"), *Character.ToString(), !Picks || Picks->IsEmpty() ? TEXT("none (every element the default)") : TEXT(""));
	if (Picks)
	{
		for (const EInfusionLookKind Place : {EInfusionLookKind::Weapon, EInfusionLookKind::Ring, EInfusionLookKind::Aura}) // D-279
		{
			for (const TPair<FName, FSoftObjectPath> &Pick : *Picks->ForPlace(Place))
			{
				Out += FString::Printf(TEXT("\n    %s %s: %s"), *UEnum::GetDisplayValueAsText(Place).ToString(), *Pick.Key.ToString(), *Pick.Value.GetAssetName());
			}
		}
	}
	return Out;
}
