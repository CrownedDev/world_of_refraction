
#pragma once

#include "CoreMinimal.h"

namespace EffectIdentity
{
    constexpr int32 EFFECT_ID_WINDOW = 100;
    constexpr int32 EFFECT_ID_SUBBAND_MAX = 9;

    constexpr int32 PackEffectID(int32 SourceID, int32 EffectIndex, int32 SubIndex)
    {
        return SourceID * EFFECT_ID_WINDOW + EffectIndex + SubIndex * 10;
    }

    // D-012
    // TODO: clear the sign bit on hash-based IDs (or retire them with B-042's identity struct).
    constexpr int32 STATUS_CAP_ID_BASE = -1000000;
    constexpr int32 STATUS_CAP_ELEMENT_SLOTS = 256;

    constexpr int32 MakeStatusCapEffectID(uint8 EffectType, uint8 Element)
    {
        return STATUS_CAP_ID_BASE - (EffectType * STATUS_CAP_ELEMENT_SLOTS + Element);
    }

    // D-012, D-053
    inline int32 MakeSourceKey(uint32 SourceObjectID, const FString &SourceName)
    {
        const int32 Key = static_cast<int32>(HashCombine(GetTypeHash(SourceObjectID), GetTypeHash(SourceName)));
        return Key != 0 ? Key : 1;
    }
}

static_assert(EffectIdentity::PackEffectID(12, 3, 4) == 1243, "pack parity");
static_assert(EffectIdentity::PackEffectID(0, 0, 0) == 0, "pack parity zero");
static_assert(EffectIdentity::PackEffectID(1234, 4, 9) == 123494, "pack parity max-band");
static_assert(EffectIdentity::MakeStatusCapEffectID(255, 255) < 0, "status cap band stays negative");
