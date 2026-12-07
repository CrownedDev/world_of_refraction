#include "Debug/Hub/VoidMarketDebug.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Hub/VoidMarketData.h"
#include "Hub/VoidMarketSubsystem.h"
#include "WoRLog.h"

namespace
{
	constexpr float MARKET_SCREEN_SECONDS = 8.0f;

	FAutoConsoleCommandWithWorld GPrintMarketCmd(
		TEXT("wor.VoidMarket.Print"),
		TEXT("DEBUG (D-288): print the Void Market's upgrades, what is bought, and the totals a run reads."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World) { UVoidMarketDebug::PrintVoidMarket(World); }));

	FAutoConsoleCommandWithWorldAndArgs GGrantCmd(
		TEXT("wor.VoidMarket.Grant"),
		TEXT("DEBUG (D-288): keep an upgrade without paying. Usage: wor.VoidMarket.Grant <Id>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString> &Args, UWorld *World)
			{
				UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(World);
				if (!Market || Args.Num() == 0 || !Market->GrantForDebug(FName(*Args[0])))
				{
					UE_LOG(LogWoR, Warning, TEXT("[VoidMarket] wor.VoidMarket.Grant: no upgrade '%s'"), Args.Num() > 0 ? *Args[0] : TEXT(""));
					return;
				}
				UVoidMarketDebug::PrintVoidMarket(World);
			}));

	FAutoConsoleCommandWithWorld GResetCmd(
		TEXT("wor.VoidMarket.Reset"),
		TEXT("DEBUG (D-288): forget every bought upgrade (no refund). Saved at the next save."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				if (UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(World))
				{
					Market->ResetForDebug();
				}
				UVoidMarketDebug::PrintVoidMarket(World);
			}));
}

FString UVoidMarketDebug::GetVoidMarketString(const UObject *WorldContextObject)
{
	const UWorld *World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UVoidMarketSubsystem *Market = UVoidMarketSubsystem::Get(World);
	const UVoidMarketData *Data = Market ? Market->GetData() : nullptr;
	if (!Data)
	{
		return Market ? TEXT("[VoidMarket] no market asset (VoidMarketSubsystem MarketData in DefaultGame.ini)") : TEXT("[VoidMarket] no game instance");
	}
	FString Out = FString::Printf(TEXT("[VoidMarket] %s: %d upgrade(s)"), *Data->GetName(), Data->Upgrades.Num());
	const UEnum *KindEnum = StaticEnum<EVoidUpgradeKind>();
	for (const FVoidMarketUpgrade &Upgrade : Data->Upgrades)
	{
		Out += FString::Printf(TEXT("\n  [%s] %s  %s  cost %d  amount %d  target %s%s"), Market->IsBought(Upgrade.Id) ? TEXT("x") : TEXT(" "),
							   *Upgrade.Id.ToString(), *KindEnum->GetNameStringByValue(static_cast<int64>(Upgrade.Kind)), Upgrade.Cost,
							   Upgrade.Amount, Upgrade.Target ? *Upgrade.Target->GetName() : TEXT("-"),
							   Upgrade.Requires.IsNone() ? TEXT("") : *FString::Printf(TEXT("  needs %s"), *Upgrade.Requires.ToString()));
	}
	constexpr float SHARE_TO_PERCENT = 100.0f;
	Out += FString::Printf(TEXT("\n  run payout +%.0f%%, fight gold +%.0f%%, starter items +%d, starting cells +%d, Broken Darkness start EP %.0f%%"),
						   Market->GetRunPayoutPercent(), Market->GetFightGoldPercent(), Market->GetExtraItemSupply(), Market->GetExtraStartCells(),
						   Market->GetBrokenDarknessStartEPShare() * SHARE_TO_PERCENT);
	return Out;
}

void UVoidMarketDebug::PrintVoidMarket(const UObject *WorldContextObject)
{
	const FString State = GetVoidMarketString(WorldContextObject);
	UE_LOG(LogWoR, Display, TEXT("%s"), *State);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, MARKET_SCREEN_SECONDS, FColor::Cyan, State);
	}
}
