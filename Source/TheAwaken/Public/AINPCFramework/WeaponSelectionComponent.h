// Public/AINPCFramework/WeaponSelectionComponent.h
// Doc B12 3.12, guide Step 14. Always ends in a usable weapon: R01's Unarmed entry, exactly as the player.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "WeaponSelectionComponent.generated.h"

class APlayerState;
class UDA_ItemDefinition;
class UDA_NPCProfile;

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UWeaponSelectionComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UWeaponSelectionComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;

    void initialize(const UDA_NPCProfile& profile);

    // Server, §9. The first candidate of the active list that passes every check, else Unarmed. Never null while the catalog exists.
    const UDA_ItemDefinition* selectWeapon();
    // Any machine: the selected definition (Unarmed when nothing is selected). R03's getResolvedWeapon reads it for an NPC.
    const UDA_ItemDefinition* getSelectedDefinition() const;
    FName getSelectedWeaponItemId() const{
        return selectedWeaponItemId;
    }

    // Host-validated like requestOrder. Empty tag = accepted.
    FGameplayTag requestWeaponPriority(APlayerState* orderingPlayer, const FS_WeaponPriorityList& list);
    void clearPlayerPriority();
    const FS_WeaponPriorityList& getPlayerPriority() const{
        return playerPriority;
    }
    // Step 23: a saved player list, applied without the request checks (it was checked when it was given).
    void restorePlayerPriority(const FS_WeaponPriorityList& list);

    // Ammunition (problem 19): the R03 edit for NPC ranged attacks calls this on a confirmed shot.
    void consumeAmmo(FName itemId);
    int32 getAmmo(FName itemId) const;

    // Version one: no NPC ranged attack path in R03 yet (problem 19), so every ranged entry is skipped.
    static bool allowsRangedNpcAttacks(){
        return false;
    }
    static bool isRanged(const UDA_ItemDefinition& definition);

    // Tests: the target distance the "too close for ranged" check uses (the memory's target otherwise).
    void setTargetDistanceOverrideForTest(float distanceCm){
        targetDistanceOverride = distanceCm;
    }

private:
    const FS_CarriedWeapon* findCarried(FName itemId) const;
    bool isTooCloseForRanged(const FS_CarriedWeapon& carried) const;
    void applySelection(const UDA_ItemDefinition* chosen);

    UPROPERTY(Replicated, VisibleInstanceOnly, Category = "Awaken|AI") FName selectedWeaponItemId;
    UPROPERTY() FS_WeaponPriorityList defaultPriority;
    UPROPERTY() FS_WeaponPriorityList playerPriority;
    UPROPERTY() TArray<FS_CarriedWeapon> carriedWeapons;
    float targetDistanceOverride = -1.0f;
};
