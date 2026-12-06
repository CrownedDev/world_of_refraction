
#include "Trial/TrialDoor.h"
#include "Player/WoRInteract.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Infusion/ElementColors.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "WoRLog.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Hub/HubHUDModel.h"
#include "UI/Trial/GateScreenWidget.h"
#include "UI/Trial/TrialGateWidget.h"
#include "UObject/ConstructorHelpers.h"

namespace TrialDoorConstants
{
    const FVector DEFAULT_INTERACTION_EXTENT(200.0f, 200.0f, 100.0f);
}

ATrialDoor::ATrialDoor()
{
    PrimaryActorTick.bCanEverTick = false;

    DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
    RootComponent = DoorMesh;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded())
    {
        DoorMesh->SetStaticMesh(CubeFinder.Object);
    }

    InteractionTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionTrigger"));
    InteractionTrigger->SetupAttachment(RootComponent);
    InteractionTrigger->SetBoxExtent(TrialDoorConstants::DEFAULT_INTERACTION_EXTENT);
    InteractionTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionTrigger->SetCollisionObjectType(ECC_WorldDynamic);
    InteractionTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
}

void ATrialDoor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    WoRInteract::HideHint(*this);
    PawnInRange.Reset();
    Super::EndPlay(EndPlayReason);
}

void ATrialDoor::BeginPlay()
{
    Super::BeginPlay();

    InteractionTrigger->OnComponentBeginOverlap.AddDynamic(this, &ATrialDoor::OnTriggerBeginOverlap);
    InteractionTrigger->OnComponentEndOverlap.AddDynamic(this, &ATrialDoor::OnTriggerEndOverlap);

    const ESpellElement TintElement = Trial ? Trial->Element : ESpellElement::Generic;
    UMaterialInterface *BaseMat = DoorMesh->GetMaterial(0);
    UMaterialInstanceDynamic *DoorMID = DoorMesh->CreateDynamicMaterialInstance(0);
    UE_LOG(LogWoR, Verbose, TEXT("[TrialDoor] Tint: Element=%s Colour=%s Mat=%s MID=%s"),
           *UEnum::GetValueAsString(TintElement),
           *ElementColors::GetColorForElement(TintElement).ToString(),
           BaseMat ? *BaseMat->GetName() : TEXT("NULL"),
           DoorMID ? TEXT("VALID") : TEXT("NULL"));
    if (DoorMID)
    {
        DoorMID->SetVectorParameterValue(TEXT("Color"), ElementColors::GetColorForElement(TintElement));
    }

}

void ATrialDoor::Interact()
{
    APawn *Pawn = PawnInRange.Get();
    if (!Pawn)
    {
        UE_LOG(LogTemp, Warning, TEXT("TrialDoor '%s': Interact with no pawn in range — ignored."), *GetName());
        return;
    }

    UGameInstance *GI = GetGameInstance();
    UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
    if (!TrialRun)
    {
        UE_LOG(LogTemp, Warning, TEXT("TrialDoor '%s': TrialRunSubsystem unavailable — ignored."), *GetName());
        return;
    }

    if (Trial)
    {
        // D-192
        APlayerController *PC = Cast<APlayerController>(Pawn->GetController());
        if (!UGateScreenWidget::Open(PC, Trial) && !UTrialGateWidget::Open(PC, Trial))
        {
            TrialRun->SetGateChoice(Trial->Variations.IsEmpty() ? INDEX_NONE : 0, TrialGate::DEFAULT_DIFFICULTY);
            TrialRun->EnterTrial(Trial);
        }
    }
    else
    {
        TrialRun->ExitTrial();
    }
}

ATrialDoor *ATrialDoor::FindNearestInRange(APawn *Pawn)
{
    return WoRInteract::FindNearestOverlapping<ATrialDoor>(Pawn);
}

void ATrialDoor::OnTriggerBeginOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
                                       UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/,
                                       bool /*bFromSweep*/, const FHitResult & /*SweepResult*/)
{
    APawn *Pawn = Cast<APawn>(OtherActor);
    if (!Pawn || !Pawn->IsPlayerControlled())
    {
        return;
    }

    PawnInRange = Pawn;
    WoRInteract::ShowHint(*this, FColor::Cyan, GetHintText());
}

void ATrialDoor::OnTriggerEndOverlap(UPrimitiveComponent * /*OverlappedComponent*/, AActor *OtherActor,
                                     UPrimitiveComponent * /*OtherComp*/, int32 /*OtherBodyIndex*/)
{
    if (OtherActor != PawnInRange.Get())
    {
        return;
    }

    PawnInRange = nullptr;
    WoRInteract::HideHint(*this);
}

FString ATrialDoor::GetHintText() const
{
    // D-213
    return WoRHubHUD::FormatPromptLine(Trial ? FInteractPrompt(EInteractVerb::Enter, Trial->Name) : FInteractPrompt(EInteractVerb::Return)).ToString();
}
