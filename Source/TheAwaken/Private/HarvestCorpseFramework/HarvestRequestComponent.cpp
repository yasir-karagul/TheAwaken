#include "HarvestCorpseFramework/HarvestRequestComponent.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "ItemInventoryFramework/UInventoryRequestComponent.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UHarvestRequestComponent::UHarvestRequestComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

UHarvestRequestComponent* UHarvestRequestComponent::findOn(const AActor* actor){
    return actor != nullptr ? actor->FindComponentByClass<UHarvestRequestComponent>() : nullptr;
}

void UHarvestRequestComponent::requestCarryCorpse(AHarvestableCorpseActor* corpse){
    serverRequestCarryCorpse(corpse);   // on the host this runs locally
}

void UHarvestRequestComponent::serverRequestCarryCorpse_Implementation(AHarvestableCorpseActor* corpse){
    handleCarryCorpseRequest(corpse);
}

FGameplayTag UHarvestRequestComponent::handleCarryCorpseRequest(AHarvestableCorpseActor* corpse){
    APawn* pawn = Cast<APawn>(GetOwner());
    APlayerState* player = pawn != nullptr ? pawn->GetPlayerState() : nullptr;
    UInventoryRequestComponent* gate = UInventoryRequestComponent::findFor(player);
    FGameplayTag reason;
    if(pawn == nullptr || !pawn->HasAuthority()){
        return T_Inventory_FailReason_NotServer;
    }
    if(!IsValid(corpse)){
        reason = T_Inventory_FailReason_InvalidRequest;
    }else if(gate != nullptr){
        // One rate limit for every request of this player (R01). Hands are checked by B07 itself (HD25).
        reason = gate->gate(false, false);
    }
    if(!reason.IsValid()){
        // Doc02 19.6: from the host's own eye, never a client position.
        const UHarvestSettings* settings = UHarvestSettings::get();
        const float distance = FVector::Dist(pawn->GetPawnViewLocation(), corpse->GetActorLocation());
        if(distance > settings->carryRequestRange + settings->rangeSlack){
            reason = T_Inventory_FailReason_OutOfRange;
        }
    }
    if(!reason.IsValid()){
        reason = corpse->beginCarryCorpse(pawn).failReason;
    }
    if(reason.IsValid()){
        HARVEST_LOG(Log, this, "carry corpse refused for %s: %s", *GetNameSafe(pawn), *reason.ToString());
        if(gate != nullptr){
            gate->refuse(reason, TEXT("CarryCorpse"));   // R01 tells the requesting client only
        }
    }
    return reason;
}

void UHarvestRequestComponent::clientHarvestCompleted_Implementation(const FS_HarvestCompletedMessage& message){
    UWorld* world = GetWorld();
    if(world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_Completed, message);
    }
}
