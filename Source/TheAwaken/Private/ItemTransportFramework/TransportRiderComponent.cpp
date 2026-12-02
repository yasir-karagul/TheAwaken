#include "ItemTransportFramework/TransportRiderComponent.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemInventoryFramework/UInventoryRequestComponent.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UTransportRiderComponent::UTransportRiderComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);   // Server RPCs need a replicated component; it has no replicated properties
}

UTransportRiderComponent* UTransportRiderComponent::findOn(const AActor* actor){
    if(actor == nullptr){
        return nullptr;
    }
    if(const APlayerState* player = Cast<APlayerState>(actor)){
        actor = player->GetPawn();
    }
    return actor != nullptr ? actor->FindComponentByClass<UTransportRiderComponent>() : nullptr;
}

void UTransportRiderComponent::requestReleaseRide(){
    serverReleaseRide();
}

void UTransportRiderComponent::requestSendFromStorage(ATransportLinkActor* line, E_LineEnd fromEnd){
    serverSendFromStorage(line, fromEnd);
}

bool UTransportRiderComponent::isRiding() const{
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    return transport != nullptr && transport->isRiding(Cast<APawn>(GetOwner()));
}

void UTransportRiderComponent::serverReleaseRide_Implementation(){
    // No gate: letting go must never be refused for a rate limit. Not riding: nothing happens (jump is also a normal jump).
    if(UTransportSubsystem* transport = UTransportSubsystem::get(this)){
        transport->releaseRide(Cast<APawn>(GetOwner()));
    }
}

void UTransportRiderComponent::serverSendFromStorage_Implementation(ATransportLinkActor* line, E_LineEnd fromEnd){
    APawn* pawn = Cast<APawn>(GetOwner());
    APlayerState* player = pawn != nullptr ? pawn->GetPlayerState() : nullptr;
    // R01's gate: one rate limit for every request, and the player-state check (Doc02 19.6).
    if(UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(player)){
        const FGameplayTag blocked = requests->gate(false, false);
        if(blocked.IsValid()){
            requests->refuse(blocked, TEXT("TransportSend"));
            return;
        }
    }
    UTransportSubsystem* transport = UTransportSubsystem::get(this);
    if(transport == nullptr || line == nullptr){
        refuse(T_Inventory_FailReason_NotFound, TEXT("TransportSend"));
        return;
    }
    const FS_TransportResult result = transport->requestSendPacket(line->getLineId(), player, fromEnd);
    if(!result.succeeded()){
        refuse(result.failReason, TEXT("TransportSend"));
    }
}

void UTransportRiderComponent::refuse(const FGameplayTag& reason, const TCHAR* operation) const{
    const APawn* pawn = Cast<APawn>(GetOwner());
    UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(pawn != nullptr ? pawn->GetPlayerState() : nullptr);
    if(requests != nullptr){
        requests->refuse(reason, operation);
        return;
    }
    TRANSPORT_LOG(Log, this, "%s refused for %s: %s", operation, *GetNameSafe(GetOwner()), *reason.ToString());
}
