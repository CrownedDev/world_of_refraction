
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

namespace WoRAuthority
{
    inline bool HasAuthority(const AActor *Actor)
    {
        return Actor && (Actor->GetNetMode() == NM_Standalone || Actor->HasAuthority());
    }
}
