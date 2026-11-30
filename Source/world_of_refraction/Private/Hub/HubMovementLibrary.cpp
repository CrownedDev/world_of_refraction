// HubMovementLibrary.cpp

#include "Hub/HubMovementLibrary.h"
#include "Character/CharacterDataComponent.h"
#include "Field/FieldMovementComponent.h"
#include "GameFramework/Pawn.h"

namespace HubMovement
{
    constexpr float ACTIONSPEED_MULT_MIN = 1.0f;
    constexpr float ACTIONSPEED_MULT_MAX = 2.0f;
    constexpr float SPRINT_SPEED_MIN = 800.0f;
    constexpr float SPRINT_SPEED_MAX = 1800.0f;
}

float UHubMovementLibrary::ComputeHubSprintSpeed(APawn *Pawn)
{
    using namespace HubMovement;

    if (!Pawn)
    {
        return SPRINT_SPEED_MIN;
    }

    UCharacterDataComponent *Comp = Pawn->FindComponentByClass<UCharacterDataComponent>();
    if (!Comp)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[HubMovement] %s has no CharacterDataComponent; sprint -> %.0f (band min)"),
               *Pawn->GetName(), SPRINT_SPEED_MIN);
        return SPRINT_SPEED_MIN;
    }

    const float Mult = FMath::Clamp(Comp->GetEffectiveActionSpeed(), ACTIONSPEED_MULT_MIN, ACTIONSPEED_MULT_MAX);
    const float Alpha = (Mult - ACTIONSPEED_MULT_MIN) / (ACTIONSPEED_MULT_MAX - ACTIONSPEED_MULT_MIN);
    const UFieldMovementComponent *FieldMovement = Pawn->FindComponentByClass<UFieldMovementComponent>();
    const float FieldMultiplier = FieldMovement ? FieldMovement->GetSprintSpeedMultiplier() : FieldSkillRules::NO_SPRINT_BOOST;
    const float SprintSpeed = FMath::Lerp(SPRINT_SPEED_MIN, SPRINT_SPEED_MAX, Alpha) * FieldMultiplier;

    UE_LOG(LogTemp, Verbose, TEXT("[HubMovement] %s ActionSpeed x%.3f, field x%.2f -> sprint %.0f"),
           *Pawn->GetName(), Mult, FieldMultiplier, SprintSpeed);

    return SprintSpeed;
}

float UHubMovementLibrary::GetSprintSpeedMin()
{
    return HubMovement::SPRINT_SPEED_MIN;
}
