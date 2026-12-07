
#include "Combat/Resistance/ResistanceProfileData.h"
#include "Combat/Resistance/ResistanceColumns.h"
#include "UObject/SoftObjectPath.h"
#include "Misc/PackageName.h"
#include "Engine/World.h"
#include "WoRLog.h"

namespace
{
	const TCHAR *RESISTANCE_PROFILE_ASSET_PATH = TEXT("/Game/Data/Combat/DA_ResistanceProfile_Class.DA_ResistanceProfile_Class");

	const ESpellElement PROFILE_CASTER_ELEMENTS[] = {
		ESpellElement::Fire, ESpellElement::Water, ESpellElement::Earth, ESpellElement::Wind, ESpellElement::Light,
		ESpellElement::Darkness, ESpellElement::Lightning, ESpellElement::Void, ESpellElement::Reality};

	FString ProfileRowString(const ClassInnateResistanceTable::FResistanceRow &R)
	{
		return ResistanceColumns::ToString(R);
	}

	bool ProfileRowsEqual(const ClassInnateResistanceTable::FResistanceRow &A, const ClassInnateResistanceTable::FResistanceRow &B)
	{
		return ResistanceColumns::Equal(A, B);
	}

	FString ProfileElementName(ESpellElement Element)
	{
		FString Name = UEnum::GetValueAsString(Element);
		Name.RemoveFromStart(TEXT("ESpellElement::"));
		return Name;
	}
}

ClassInnateResistanceTable::FResistanceRow FResistanceProfileRow::ToTableRow() const
{
	return ResistanceColumns::Convert<ClassInnateResistanceTable::FResistanceRow>(*this);
}

FResistanceProfileRow FResistanceProfileRow::FromTableRow(const ClassInnateResistanceTable::FResistanceRow &Row)
{
	return ResistanceColumns::Convert<FResistanceProfileRow>(Row);
}

UResistanceProfileData::UResistanceProfileData()
{
	FillFromCodeTable();
}

void UResistanceProfileData::ResetToCodeTable()
{
	Modify();
	FillFromCodeTable();
}

void UResistanceProfileData::FillFromCodeTable()
{
	using ClassInnateResistanceTable::GetElementRow;
	BrokenDarkness = FResistanceProfileRow::FromTableRow(ClassInnateResistanceTable::ResolveRow(ECharacterClass::Caster, ESpellElement::None, true));
	GenericClass = FResistanceProfileRow::FromTableRow(ClassInnateResistanceTable::ResolveRow(ECharacterClass::Generic, ESpellElement::None, false));
	ResonatorClass = FResistanceProfileRow::FromTableRow(ClassInnateResistanceTable::ResolveRow(ECharacterClass::Resonator, ESpellElement::None, false));
	CasterByInnateElement.Reset();
	for (const ESpellElement Element : PROFILE_CASTER_ELEMENTS)
	{
		CasterByInnateElement.Add(Element, FResistanceProfileRow::FromTableRow(GetElementRow(Element)));
	}
}

ClassInnateResistanceTable::FResistanceRow UResistanceProfileData::ResolveRow(ECharacterClass Class, ESpellElement InnateElement, bool bIsBrokenDarkness) const
{
	if (bIsBrokenDarkness)
	{
		return BrokenDarkness.ToTableRow();
	}
	if (Class == ECharacterClass::Generic)
	{
		return GenericClass.ToTableRow();
	}
	if (Class == ECharacterClass::Resonator)
	{
		return ResonatorClass.ToTableRow();
	}
	const FResistanceProfileRow *Row = CasterByInnateElement.Find(InnateElement);
	return Row ? Row->ToTableRow() : FResistanceProfileRow().ToTableRow();
}

const UResistanceProfileData *UResistanceProfileData::GetActive()
{
	static TWeakObjectPtr<const UResistanceProfileData> Cached;
	static bool bMissing = false;
	static bool bResetBound = false;
	if (!bResetBound)
	{
		bResetBound = true;
		FWorldDelegates::OnPostWorldInitialization.AddLambda([](UWorld *, const UWorld::InitializationValues) { bMissing = false; });
	}
	if (Cached.IsValid())
	{
		return Cached.Get();
	}
	if (bMissing)
	{
		return nullptr;
	}
	// S-101: ask the package store first, so a game with no asset doesn't load-warn for it
	const FSoftObjectPath AssetPath(RESISTANCE_PROFILE_ASSET_PATH);
	const UResistanceProfileData *Loaded =
		FPackageName::DoesPackageExist(AssetPath.GetLongPackageName()) ? Cast<UResistanceProfileData>(AssetPath.TryLoad()) : nullptr;
	if (!Loaded)
	{
		bMissing = true;
		UE_LOG(LogWoRCombat, Log, TEXT("[ResistanceProfile] No asset at %s; using the C++ class table"), RESISTANCE_PROFILE_ASSET_PATH);
		return nullptr;
	}
	if (!GIsEditor)
	{
		const_cast<UResistanceProfileData *>(Loaded)->AddToRoot();
	}
	Cached = Loaded;
	return Loaded;
}

FString UResistanceProfileData::GetResistanceProfileString() const
{
	FString Out = FString::Printf(TEXT("=== Resistance profiles (%s) ===\n"), *GetName());
	Out += FString::Printf(TEXT("  Broken Darkness  %s\n"), *ProfileRowString(BrokenDarkness.ToTableRow()));
	Out += FString::Printf(TEXT("  Generic          %s\n"), *ProfileRowString(GenericClass.ToTableRow()));
	Out += FString::Printf(TEXT("  Resonator        %s\n"), *ProfileRowString(ResonatorClass.ToTableRow()));
	for (const ESpellElement Element : PROFILE_CASTER_ELEMENTS)
	{
		Out += FString::Printf(TEXT("  Caster %-9s %s\n"), *ProfileElementName(Element),
							   *ProfileRowString(ResolveRow(ECharacterClass::Caster, Element, false)));
	}
	return Out;
}

void UResistanceProfileData::PrintProfiles() const
{
	UE_LOG(LogWoRCombat, Log, TEXT("%s"), *GetResistanceProfileString());
}

void UResistanceProfileData::CompareWithCodeTable() const
{
	using namespace ClassInnateResistanceTable;
	int32 Differ = 0;
	auto Check = [&Differ](const FString &Label, const FResistanceRow &Asset, const FResistanceRow &Code)
	{
		if (!ProfileRowsEqual(Asset, Code))
		{
			++Differ;
			UE_LOG(LogWoRCombat, Warning, TEXT("[ResistanceProfile] %s differs\n  asset %s\n  code  %s"), *Label, *ProfileRowString(Asset), *ProfileRowString(Code));
		}
	};
	Check(TEXT("Broken Darkness"), ResolveRow(ECharacterClass::Caster, ESpellElement::None, true), ClassInnateResistanceTable::ResolveRow(ECharacterClass::Caster, ESpellElement::None, true));
	Check(TEXT("Generic"), ResolveRow(ECharacterClass::Generic, ESpellElement::None, false), ClassInnateResistanceTable::ResolveRow(ECharacterClass::Generic, ESpellElement::None, false));
	Check(TEXT("Resonator"), ResolveRow(ECharacterClass::Resonator, ESpellElement::None, false), ClassInnateResistanceTable::ResolveRow(ECharacterClass::Resonator, ESpellElement::None, false));
	for (const ESpellElement Element : PROFILE_CASTER_ELEMENTS)
	{
		Check(FString::Printf(TEXT("Caster %s"), *ProfileElementName(Element)), ResolveRow(ECharacterClass::Caster, Element, false), GetElementRow(Element));
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[ResistanceProfile] %s: %d profile(s) differ from the C++ table"), *GetName(), Differ);
}
