
#include "Equipment/Crystals/FEvolutionAttachment.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/EBreakability.h"

bool FEvolutionAttachment::IsBroken() const
{
    // Q-159, D-083
    return Item && Item->Breakability != EBreakability::Unbreakable && CurrentDurability <= 0;
}

bool FEvolutionAttachment::ApplyWear(int32 Amount, bool bForceWear)
{
    if (!Item || Amount <= 0 || CurrentDurability <= 0)
    {
        return false;
    }
    switch (Item->Breakability)
    {
    case EBreakability::Unbreakable:  return false;
    case EBreakability::Breakable:    break;
    case EBreakability::BDBreakable:  if (!bForceWear) return false; break;
    }

    const int32 Before = CurrentDurability;
    CurrentDurability = FMath::Max(0, CurrentDurability - Amount);

    return Before > 0 && CurrentDurability == 0;
}

int32 FEvolutionAttachment::RepairBetweenCombats(int32 Amount)
{
    if (!Item || Amount <= 0 || Item->Breakability == EBreakability::Unbreakable)
    {
        return 0;
    }

    const int32 MaxDur = Item->MaxDurability;
    const int32 Before = CurrentDurability;
    CurrentDurability = FMath::Min(MaxDur, CurrentDurability + Amount);

    return CurrentDurability - Before;
}
