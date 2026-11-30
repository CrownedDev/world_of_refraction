// RestSpotMenuModel.cpp
// B-464: see RestSpotMenuModel.h. Written unbuilt in a cloud session.

#include "UI/Hub/RestSpotMenuModel.h"

#define LOCTEXT_NAMESPACE "RestSpotMenuModel"

namespace
{
	FRestMenuRow MakeRow(ERestMenuRow Row, const FText &Label, const FText &Badge = FText::GetEmpty())
	{
		FRestMenuRow Result;
		Result.Row = Row;
		Result.Label = Label;
		Result.Badge = Badge;
		return Result;
	}
}

FText WoRRestMenu::FormatPending(int32 Pending)
{
	return Pending > 0 ? FText::Format(LOCTEXT("Pending", "+{0}"), FText::AsNumber(Pending)) : FText::GetEmpty();
}

TArray<FRestMenuRow> WoRRestMenu::BuildRows(const FRestMenuInput &Input)
{
	TArray<FRestMenuRow> Rows;
	Rows.Add(MakeRow(ERestMenuRow::LevelUp, LOCTEXT("LevelUp", "Level up"), FormatPending(Input.PendingLevels)));
	Rows.Add(MakeRow(ERestMenuRow::Loadout, LOCTEXT("Loadout", "Loadout")));
	Rows.Add(MakeRow(ERestMenuRow::Inventory, LOCTEXT("Inventory", "Inventory")));
	if (Input.bCanReviveBoss)
	{
		Rows.Add(MakeRow(ERestMenuRow::ReviveBoss, LOCTEXT("ReviveBoss", "Revive boss"))); // D-182; Q-450 may reword
	}
	if (Input.bIsHost)
	{
		Rows.Add(MakeRow(ERestMenuRow::Invite, LOCTEXT("Invite", "Invite")));
		if (Input.bHasOtherPlayer)
		{
			Rows.Add(MakeRow(ERestMenuRow::HandOverHost, LOCTEXT("HandOver", "Hand over host")));
		}
	}
	if (Input.bAtBossRestSpot)
	{
		Rows.Add(MakeRow(ERestMenuRow::Extract, LOCTEXT("Extract", "Extract"))); // D-186
	}
	return Rows;
}

FText WoRRestMenu::BuildCurrencyStrip(const FRestMenuCurrencies &Currencies)
{
	return FText::Format(LOCTEXT("Strip", "GE {0}  SE {1}  EE {2}  G {3}  P {4}"), FText::AsNumber(Currencies.GearEssence),
						 FText::AsNumber(Currencies.SkillEssence), FText::AsNumber(Currencies.ElementalEssence),
						 FText::AsNumber(Currencies.Gold), FText::AsNumber(Currencies.Prisms));
}

FString WoRRestMenu::GetRestMenuString(const FRestMenuInput &Input, const FRestMenuCurrencies &Currencies)
{
	FString Line = TEXT("[RestMenu]");
	for (const FRestMenuRow &Row : BuildRows(Input))
	{
		Line += FString::Printf(TEXT(" %s%s |"), *Row.Label.ToString(), Row.Badge.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" (%s)"), *Row.Badge.ToString()));
	}
	return Line + TEXT(" ") + BuildCurrencyStrip(Currencies).ToString();
}

#undef LOCTEXT_NAMESPACE
