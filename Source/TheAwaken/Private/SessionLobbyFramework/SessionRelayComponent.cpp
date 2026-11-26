#include "SessionLobbyFramework/SessionRelayComponent.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "GameFramework/PlayerController.h"

USessionRelayComponent::USessionRelayComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

APlayerController* USessionRelayComponent::getOwnerController() const{
    return Cast<APlayerController>(GetOwner());
}

// ---- guest to host: the owner is the controller of the machine that sent the call ----

void USessionRelayComponent::serverAnnounceLeave_Implementation(){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->noteLeaveAnnounced(getOwnerController());
    }
}

void USessionRelayComponent::serverSendChat_Implementation(const FString& text){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleChatRequest(getOwnerController(), text);
    }
}

void USessionRelayComponent::serverRespondHandover_Implementation(bool accept){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleHandoverResponse(getOwnerController(), accept);
    }
}

void USessionRelayComponent::serverHandoverReady_Implementation(bool hasRoom){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleHandoverReady(getOwnerController(), hasRoom);
    }
}

void USessionRelayComponent::serverHandoverAck_Implementation(int32 fileIndex, int32 nextOffset){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleHandoverAck(getOwnerController(), fileIndex, nextOffset);
    }
}

void USessionRelayComponent::serverHandoverDone_Implementation(bool verified){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleHandoverDone(getOwnerController(), verified);
    }
}

// ---- host to guest ----

void USessionRelayComponent::clientPlayerRestoreFinished_Implementation(){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->notifyRestoreFinished();
    }
}

void USessionRelayComponent::clientReceiveChat_Implementation(const FString& senderName, const FString& text){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->raiseChat(senderName, text);
    }
}

void USessionRelayComponent::clientHandoverRequested_Implementation(const FString& fromIdentityId, const FString& fromDisplayName){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleHandoverRequested(fromIdentityId, fromDisplayName);
    }
}

void USessionRelayComponent::clientHandoverOffer_Implementation(const FS_HandoverManifest& manifest){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleHandoverOffer(manifest);
    }
}

void USessionRelayComponent::clientHandoverChunk_Implementation(int32 fileIndex, int32 offset, const TArray<uint8>& bytes){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleHandoverChunk(fileIndex, offset, bytes);
    }
}
