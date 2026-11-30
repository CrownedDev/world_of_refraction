
#include "Equipment/Crystals/CrystalEffectTable.h"

namespace AmberConstants
{
    constexpr float DEFENSE_PERCENT[7] = {20, 25, 30, 35, 40, 45, 50};
}

namespace CrystalEffectTable
{
    float GetAmberDefensePercent(const FCrystalId &Id)
    {
        switch (Id.Type)
        {

        case ECrystalType::Amber:
            {
                const int32 i = TierHelpers::GetTierValue(Id.Tier);
                if (i < 0 || i >= 7)
                {
                    return 0.0f;
                }
                return AmberConstants::DEFENSE_PERCENT[i];
            }

        default:
            return 0.0f;
        }
    }
}
