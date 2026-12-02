#include "ProcessingFramework/ProcessingRequestComponent.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ItemInventoryFramework/UInventoryRequestComponent.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UProcessingRequestComponent::UProcessingRequestComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);   // Server RPCs need a replicated component
}

APlayerState* UProcessingRequestComponent::getPlayerState() const{
    const APawn* pawn = Cast<APawn>(GetOwner());
    return pawn != nullptr ? pawn->GetPlayerState() : nullptr;
}

void UProcessingRequestComponent::requestInsert(AActor* stationActor, E_ProcessingInputSource source, const FS_ItemRef& ref, int32 quantity){
    serverInsert(stationActor, source, ref, quantity);
}

void UProcessingRequestComponent::requestCollect(AActor* stationActor){
    serverCollect(stationActor);
}

bool UProcessingRequestComponent::passGate(bool needsHands, const TCHAR* operation) const{
    UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(getPlayerState());
    if(requests == nullptr){
        return true;   // a test pawn without R01's request component
    }
    const FGameplayTag blocked = requests->gate(needsHands, false);
    if(blocked.IsValid()){
        requests->refuse(blocked, operation);
        return false;
    }
    return true;
}

void UProcessingRequestComponent::refuse(const FGameplayTag& reason, const TCHAR* operation) const{
    if(UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(getPlayerState())){
        requests->refuse(reason, operation);
        return;
    }
    PROCESSING_LOG(Log, this, "%s refused for %s: %s", operation, *GetNameSafe(GetOwner()), *reason.ToString());
}

void UProcessingRequestComponent::serverInsert_Implementation(AActor* stationActor, E_ProcessingInputSource source, const FS_ItemRef& ref, int32 quantity){
    // From the bag the hands must be free (B07 3.6: no bag while carrying); from the hands they are the source.
    if(!passGate(source == E_ProcessingInputSource::Bag, TEXT("ProcessingInsert"))){
        return;
    }
    UProcessingSubsystem* processing = UProcessingSubsystem::get(this);
    UProcessingComponent* station = UProcessingComponent::findOn(stationActor);
    if(processing == nullptr || station == nullptr){
        refuse(T_Inventory_FailReason_NotFound, TEXT("ProcessingInsert"));
        return;
    }
    // The host re-reads everything; the station is identified by the actor, the range is the host's (Doc02 19.6).
    const FS_ProcessingResult result = source == E_ProcessingInputSource::Hands
        ? processing->insertCarried(Cast<APawn>(GetOwner()), station)
        : processing->insertFromBag(getPlayerState(), station, ref, quantity);
    if(!result.succeeded()){
        refuse(result.failReason, TEXT("ProcessingInsert"));
    }
}

void UProcessingRequestComponent::serverCollect_Implementation(AActor* stationActor){
    if(!passGate(false, TEXT("ProcessingCollect"))){
        return;
    }
    UProcessingSubsystem* processing = UProcessingSubsystem::get(this);
    UProcessingComponent* station = UProcessingComponent::findOn(stationActor);
    if(processing == nullptr || station == nullptr){
        refuse(T_Inventory_FailReason_NotFound, TEXT("ProcessingCollect"));
        return;
    }
    const FS_ProcessingResult result = processing->collectJob(getPlayerState(), station);
    if(!result.succeeded()){
        refuse(result.failReason, TEXT("ProcessingCollect"));
    }
}
