
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponMeshComponent.generated.h"

class UCharacterDataComponent;
class ULoadoutComponent;
class UWeaponData;
class USkeletalMeshComponent;
class UMeshComponent;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UWeaponMeshComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UWeaponMeshComponent();

    /** Force update weapon mesh (call after weapon change) */
    UFUNCTION(BlueprintCallable, Category = "Weapon Mesh")
    void UpdateWeaponMesh();

    /** Clear all weapon meshes */
    UFUNCTION(BlueprintCallable, Category = "Weapon Mesh")
    void ClearWeaponMesh();

    // D-218
    void SetWeaponHidden(bool bHidden);
    bool IsWeaponHidden() const { return bWeaponHidden; }

    /** Get currently displayed weapon */
    UFUNCTION(BlueprintPure, Category = "Weapon Mesh")
    UWeaponData *GetDisplayedWeapon() const { return CachedWeapon; }

    /** Get the primary static mesh component (for VFX sampling) */
    UFUNCTION(BlueprintPure, Category = "Weapon Mesh")
    UStaticMeshComponent *GetPrimaryStaticMeshComp() const { return PrimaryStaticMeshComp; }

    UMeshComponent *GetWeaponVFXMesh() const;

    FSimpleMulticastDelegate OnWeaponMeshRebuilt;

    // D-242
    static const FName RIGHT_GRIP_SOCKET;
    static const FName LEFT_GRIP_SOCKET;
    static const FName LEFT_SHIELD_SOCKET;
    static const FName RIGHT_SHIELD_SOCKET;

    // D-242
    static FName GetGripSocket(bool bRightHand, bool bShield);

    static bool IsShieldInHand(const UWeaponData &Piece, bool bRightHand);

    // D-242
    static FName ChooseSocket(const UWeaponData &Piece, bool bRightHand, bool bUseGrip, TFunctionRef<bool(FName)> HasSocket, bool &bOutFellBack);

    static bool UsesGripSockets();

    void RefreshWeaponMesh();

    UFUNCTION(BlueprintCallable, Category = "Debug", CallInEditor)
    void DebugLogMeshState();

    // D-242
    FString GetSocketString() const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

    /** The mesh follows ULoadoutComponent::OnActiveWeaponChanged, no polling. */
    UFUNCTION()
    void HandleActiveWeaponChanged(UWeaponData *NewWeapon);

    void CacheReferences();
    bool bWeaponHidden = false;
    void ApplyWeaponHidden();
    void SpawnWeaponMesh(UWeaponData *Weapon);
    void SpawnDualWeaponMesh(UWeaponData *Weapon);

    // D-209
    UWeaponData *GetOffHandPiece(const UWeaponData *ActiveWeapon) const;
    void SpawnOffHandMesh(UWeaponData *OffHand);
    USkeletalMeshComponent *GetOwnerMesh() const;

    static FName GetRightSocketForWeapon(const UWeaponData *Weapon);

    static FName GetLeftSocketForWeapon(const UWeaponData *Weapon);

    // D-242
    FName ResolveSocket(const UWeaponData *Piece, bool bRightHand);
    FName RightSocketUsed;
    FName LeftSocketUsed;
    TSet<FName> WarnedMissingSockets;

    UPROPERTY()
    UCharacterDataComponent *CharacterDataComponent;

    UPROPERTY(Transient)
    TObjectPtr<ULoadoutComponent> LoadoutComponent;

    UPROPERTY()
    UWeaponData *CachedWeapon;

    UPROPERTY(Transient)
    TObjectPtr<UWeaponData> CachedOffHand;

    UPROPERTY()
    UStaticMeshComponent *PrimaryStaticMeshComp;

    UPROPERTY()
    UStaticMeshComponent *SecondaryStaticMeshComp;

    UPROPERTY()
    USkeletalMeshComponent *PrimarySkeletalMeshComp;

    UPROPERTY()
    USkeletalMeshComponent *SecondarySkeletalMeshComp;
};