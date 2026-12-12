#include "CarryEncumbranceFramework/CarrySaveParticipant.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UCarrySaveParticipant::UCarrySaveParticipant(){
    saveKey = TEXT("Carry");   // never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::World;
    snapshotVersion = 1;
}

FS_CarrySaveRecord UCarrySaveParticipant::captureRecord() const{
    FS_CarrySaveRecord record;
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    if(gameState == nullptr){
        return record;
    }
    for(const TObjectPtr<APlayerState>& player : gameState->PlayerArray){
        const UCarryComponent* carry = UCarryComponent::findFor(player);
        const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
        if(carry == nullptr || pawn == nullptr){
            continue;
        }
        for(const FS_InventoryEntry& entry : carry->getCarriedEntriesForSave()){
            FS_CarriedLooseRecord item;
            item.entry = entry;
            item.location = pawn->GetActorLocation();   // the loose item settles to the ground from here
            record.items.Add(item);
        }
    }
    return record;
}

bool UCarrySaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    snapshot = FInstancedStruct::Make(captureRecord());
    return true;
}

bool UCarrySaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_CarrySaveRecord* record = snapshot.GetPtr<FS_CarrySaveRecord>();
    if(record == nullptr){
        return false;
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    if(services == nullptr){
        return record->items.IsEmpty();
    }
    for(const FS_CarriedLooseRecord& item : record->items){
        services->spawnLooseItem(nullptr, item.entry, item.location);   // nobody instigated it: the carrier may not be back yet
    }
    return true;
}
