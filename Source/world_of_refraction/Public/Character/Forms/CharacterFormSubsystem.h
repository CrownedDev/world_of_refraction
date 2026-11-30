// CharacterFormSubsystem.h
// B-279: the player's loadout-match meter per character form (Design/CharacterForms.md §1). Each
// fight won adds what the best-matching party member wore (CharacterFormMeter::GetFightFill); at 100%
// the form unlocks. Account state like the pool (saved through USaveSubsystem, D-059); it moves to
// the player state with the co-op plumbing.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Character/Forms/CharacterFormData.h"
#include "CharacterFormSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCharacterFormUnlocked, UCharacterFormData *, Form);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWornFormChanged, UCharacterFormData *, Form);

class UCharacterData;

UCLASS()
class WORLD_OF_REFRACTION_API UCharacterFormSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase &Collection) override;

    void RegisterForm(UCharacterFormData *Form);

    void RecordFightWon(const TArray<AActor *> &Fighters);

    void RecordFightWonWith(const TArray<TArray<FCharacterFormPiece>> &FighterPieces);

    // TODO: evolutions
    static TArray<FCharacterFormPiece> GatherEquippedPieces(const AActor &Fighter);

    UFUNCTION(BlueprintPure, Category = "Forms")
    float GetProgress(const UCharacterFormData *Form) const;

    UFUNCTION(BlueprintPure, Category = "Forms")
    bool IsUnlocked(const UCharacterFormData *Form) const;

    const TMap<FName, float> &GetProgressByName() const { return Progress; }
    void RestoreProgress(const TMap<FName, float> &InProgress);

    UPROPERTY(BlueprintAssignable, Category = "Forms")
    FOnCharacterFormUnlocked OnFormUnlocked;

    EFormSwitchRefusal TryWearForm(UCharacterFormData *Form);

    // D-238
    EFormSwitchRefusal CanWearForm(const UCharacterFormData *Form) const;

    UCharacterFormData *GetWornForm() const { return WornForm; }

    // Q-279b
    EPlayerBaseForm GetBaseForm() const { return BaseForm; }
    bool TrySetBaseForm(EPlayerBaseForm InBaseForm);

    void SetAtRestSpot(bool bInAtRestSpot) { bAtRestSpot = bInAtRestSpot; }

    // D-033
    // TODO: co-op reads each player's form from their PlayerState (B-228+).
    const UCharacterData *GetSkinCharacterFor(const UCharacterData *Wearer) const;

    const TArray<TObjectPtr<UCharacterFormData>> &GetForms() const { return Forms; }
    UCharacterFormData *FindFormByName(FName FormName) const;

    UCharacterFormData *FindFormForCharacter(const UCharacterData *Character) const;

    FName GetWornFormName() const { return WornForm ? WornForm->GetFName() : NAME_None; }
    void RestoreWorn(FName FormName, EPlayerBaseForm InBaseForm);

    UPROPERTY(BlueprintAssignable, Category = "Forms")
    FOnWornFormChanged OnWornFormChanged;

    // TODO: co-op replicates it as six ids on the PlayerState (B-228+).
    const FOutfitSet &GetCurrentOutfit() const { return CurrentOutfit; }

    bool TryWearOutfitPiece(UOutfitPieceData *Piece);

    bool TryClearOutfitSlot(EOutfitSlot Slot);

    void RestoreOutfit(const FOutfitSet &Outfit);

    FSimpleMulticastDelegate OnOutfitChanged;

    FString GetFormsString() const;

private:
    bool IsInFight() const;
    bool IsAtSwitchSpot() const;

    UPROPERTY()
    TArray<TObjectPtr<UCharacterFormData>> Forms;

    TMap<FName, float> Progress;

    UPROPERTY()
    TObjectPtr<UCharacterFormData> WornForm;

    EPlayerBaseForm BaseForm = EPlayerBaseForm::Manny;
    bool bAtRestSpot = false;

    UPROPERTY()
    FOutfitSet CurrentOutfit;
};
