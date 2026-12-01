// Private/AINPCFramework/WeaponSelectionComponent.cpp
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

UWeaponSelectionComponent::UWeaponSelectionComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UWeaponSelectionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UWeaponSelectionComponent, selectedWeaponItemId);   // COND_None: animation on every machine
}

void UWeaponSelectionComponent::initialize(const UDA_NPCProfile& profile){
    defaultPriority = profile.defaultWeaponPriority;
    defaultPriority.isPlayerAssigned = false;
    carriedWeapons = profile.carriedWeapons;
    selectWeapon();
}

bool UWeaponSelectionComponent::isRanged(const UDA_ItemDefinition& definition){
    return definition.weaponType == E_WeaponType::Bow || definition.weaponType == E_WeaponType::Crossbow
        || definition.weaponType == E_WeaponType::Thrown || definition.weaponType == E_WeaponType::Firearm;
}

const FS_CarriedWeapon* UWeaponSelectionComponent::findCarried(FName itemId) const{
    return carriedWeapons.FindByPredicate([itemId](const FS_CarriedWeapon& weapon){
        return weapon.itemId == itemId;
    });
}

bool UWeaponSelectionComponent::isTooCloseForRanged(const FS_CarriedWeapon& carried) const{
    float distance = targetDistanceOverride;
    if(distance < 0.0f){
        const ABaseAICharacter* owner = Cast<ABaseAICharacter>(GetOwner());
        const ABaseAIController* controller = owner != nullptr ? owner->getAIController() : nullptr;
        const AActor* target = controller != nullptr && controller->getMemory() != nullptr ? controller->getMemory()->getAcquiredTarget() : nullptr;
        if(target == nullptr){
            return false;
        }
        distance = FVector::Dist(owner->GetActorLocation(), target->GetActorLocation());
    }
    return distance < carried.minRangeCm;
}

const UDA_ItemDefinition* UWeaponSelectionComponent::selectWeapon(){
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    if(catalog == nullptr || GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return nullptr;
    }
    // 3.12: the player-assigned list if one exists, otherwise the default list. The first candidate that passes every check wins.
    const FS_WeaponPriorityList& list = playerPriority.isPlayerAssigned ? playerPriority : defaultPriority;
    const UDA_ItemDefinition* chosen = nullptr;
    for(const FName& itemId : list.orderedItemIds){
        const FS_CarriedWeapon* carried = findCarried(itemId);                                    // 1. availability
        const UDA_ItemDefinition* definition = carried != nullptr ? catalog->getDefinition(itemId) : nullptr;
        if(definition == nullptr || definition->weaponType == E_WeaponType::Firearm){             // 2. never a firearm (A116)
            continue;
        }
        if(isRanged(*definition)){
            if(!allowsRangedNpcAttacks() || carried->ammoCount == 0 || isTooCloseForRanged(*carried)){   // 3. ammunition, 4. usability
                continue;
            }
        }
        chosen = definition;   // 5. durability: none in version one (problem 19)
        break;
    }
    if(chosen == nullptr){
        chosen = catalog->getUnarmedDefinition();   // R01 3.8 / R03 3.1: the same guaranteed fallback as the player
    }
    applySelection(chosen);
    return chosen;
}

void UWeaponSelectionComponent::applySelection(const UDA_ItemDefinition* chosen){
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* unarmed = catalog != nullptr ? catalog->getUnarmedDefinition() : nullptr;
    const FName newId = (chosen == nullptr || chosen == unarmed) ? NAME_None : chosen->itemId;
    if(newId == selectedWeaponItemId){
        return;
    }
    selectedWeaponItemId = newId;
    // Problem 23: B08 drops the carried weapon with the corpse. Unarmed writes None.
    if(UHarvestSourceComponent* harvest = UHarvestSourceComponent::findOn(GetOwner())){
        harvest->carriedWeaponItemId = newId;
    }
    AI_LOG(Log, this, "%s selected weapon %s", *GetNameSafe(GetOwner()), newId.IsNone() ? TEXT("Unarmed") : *newId.ToString());
}

const UDA_ItemDefinition* UWeaponSelectionComponent::getSelectedDefinition() const{
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    if(catalog == nullptr){
        return nullptr;
    }
    const UDA_ItemDefinition* definition = selectedWeaponItemId.IsNone() ? nullptr : catalog->getDefinition(selectedWeaponItemId);
    return definition != nullptr ? definition : catalog->getUnarmedDefinition();   // never null while the catalog exists
}

FGameplayTag UWeaponSelectionComponent::requestWeaponPriority(APlayerState* orderingPlayer, const FS_WeaponPriorityList& list){
    AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_AI_FailReason_NotServer.GetTag();
    }
    if(!UAINPCLibrary::isFriendlyNpc(owner)){
        return T_AI_FailReason_NotFriendly.GetTag();
    }
    const UInventoryServices* inventoryServices = UInventoryServices::get(this);
    if(orderingPlayer == nullptr || (inventoryServices != nullptr && inventoryServices->isIncapacitated(orderingPlayer))){
        return T_Interaction_FailReason_NotAllowedInState.GetTag();
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    for(const FName& itemId : list.orderedItemIds){
        const UDA_ItemDefinition* definition = catalog != nullptr ? catalog->getDefinition(itemId) : nullptr;
        if(definition == nullptr){
            return T_AI_FailReason_NotCarried.GetTag();
        }
        if(definition->weaponType == E_WeaponType::Firearm){
            AI_LOG(Log, this, "%s weapon priority refused: %s (A116)", *GetNameSafe(owner), *T_AI_FailReason_FirearmNotAllowed.GetTag().ToString());
            return T_AI_FailReason_FirearmNotAllowed.GetTag();
        }
    }
    playerPriority = list;
    playerPriority.isPlayerAssigned = true;
    selectWeapon();
    AI_LOG(Log, this, "%s weapon priority set by %s (%d entries)", *GetNameSafe(owner), *UAINPCLibrary::getPlayerIdentity(orderingPlayer), list.orderedItemIds.Num());
    return FGameplayTag();
}

void UWeaponSelectionComponent::clearPlayerPriority(){
    playerPriority = FS_WeaponPriorityList();
    selectWeapon();
}

void UWeaponSelectionComponent::restorePlayerPriority(const FS_WeaponPriorityList& list){
    if(!list.isPlayerAssigned){
        return;
    }
    playerPriority = list;
    selectWeapon();
}

void UWeaponSelectionComponent::consumeAmmo(FName itemId){
    FS_CarriedWeapon* carried = carriedWeapons.FindByPredicate([itemId](const FS_CarriedWeapon& weapon){
        return weapon.itemId == itemId;
    });
    if(carried == nullptr || carried->ammoCount < 0){
        return;   // -1 = unlimited (grey-box)
    }
    carried->ammoCount = FMath::Max(0, carried->ammoCount - 1);
    if(carried->ammoCount == 0){
        selectWeapon();   // 3.12: the selection runs when ammunition runs out
    }
}

int32 UWeaponSelectionComponent::getAmmo(FName itemId) const{
    const FS_CarriedWeapon* carried = findCarried(itemId);
    return carried != nullptr ? carried->ammoCount : 0;
}
