
#include "Combat/Resistance/ClassInnateResistanceTable.h"

#include "GameFramework/Actor.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Combat/Resistance/ResistanceProfileData.h"

namespace
{
	bool ResolveClassInnateRow(const AActor *Target, ClassInnateResistanceTable::FResistanceRow &OutRow)
	{
		const UCharacterDataComponent *Comp = Target ? Target->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!Comp || !Comp->CharacterData)
		{
			return false;
		}

		const UCharacterData *Data = Comp->CharacterData;

		// S-79 (Q-S79b): a boss phase's element change moves its resistance row too; GetDisplayElement is GetElement with the fight's element
		const ESpellElement Element = Comp->GetDisplayElement();
		const UResistanceProfileData *Profiles = UResistanceProfileData::GetActive();
		OutRow = Profiles ? Profiles->ResolveRow(Data->CharacterClass, Element, Comp->IsBrokenDarkness())
						  : ClassInnateResistanceTable::ResolveRow(Data->CharacterClass, Element, Comp->IsBrokenDarkness());
		return true;
	}
}

namespace ClassInnateResistanceTable
{
	float GetClassInnateResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType)
	{
		FResistanceRow Row{};
		if (!ResolveClassInnateRow(Target, Row))
		{
			return 0.0f;
		}

		const float ElementTerm = GetElementColumn(Row, Element);
		const float PhysicalTerm = GetPhysicalColumn(Row, PhysicalType);

		return (ElementTerm + PhysicalTerm) / RESISTANCE_PERCENT_DIVISOR;
	}

	float GetClassIceResistance(AActor *Target)
	{
		FResistanceRow Row{};
		return ResolveClassInnateRow(Target, Row) ? Row.Ice / RESISTANCE_PERCENT_DIVISOR : 0.0f;
	}
}
