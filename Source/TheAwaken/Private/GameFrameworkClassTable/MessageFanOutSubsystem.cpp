#include "GameFrameworkClassTable/MessageFanOutSubsystem.h"
#include "Engine/World.h"

void FAwakenFanOutHandle::Unregister(){
    if(UMessageFanOutSubsystem* strongRouter = router.Get()){
        strongRouter->unlisten(*this);
    }
    entryId = 0;
    router.Reset();
}

UMessageFanOutSubsystem* UMessageFanOutSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UMessageFanOutSubsystem>() : nullptr;
}

void UMessageFanOutSubsystem::Deinitialize(){
    // The handles unregister through the game instance's router (their own weak pointer), never by a lookup at teardown (SIM-AI-001).
    for(TPair<FGameplayTag, FS_FanOutChannel>& pair : channels){
        pair.Value.routerHandle.Unregister();
    }
    channels.Reset();
    Super::Deinitialize();
}

void UMessageFanOutSubsystem::unlisten(const FAwakenFanOutHandle& handle){
    FS_FanOutChannel* channelData = channels.Find(handle.channel);
    if(channelData == nullptr){
        return;
    }
    if(TArray<TSharedRef<FS_FanOutEntry>>* list = channelData->entries.Find(handle.key)){
        list->RemoveAll([&handle](const TSharedRef<FS_FanOutEntry>& entry){
            if(entry->entryId == handle.entryId){
                entry->isRemoved = true;
                return true;
            }
            return false;
        });
        if(list->Num() == 0){
            channelData->entries.Remove(handle.key);
        }
    }
    // The channel's one router listener stays: registering again for the next character would cost more than an idle listener.
}

int32 UMessageFanOutSubsystem::countEntries(FGameplayTag channel) const{
    const FS_FanOutChannel* channelData = channels.Find(channel);
    int32 count = 0;
    if(channelData != nullptr){
        for(const TPair<FS_FanOutKey, TArray<TSharedRef<FS_FanOutEntry>>>& pair : channelData->entries){
            count += pair.Value.Num();
        }
    }
    return count;
}

void UMessageFanOutSubsystem::dispatch(FGameplayTag channel, const FS_FanOutKey& key, const void* payload){
    if(!key.isSet()){
        return;   // a message about nobody in particular (no victim, an unloaded instigator): no entry waits for it
    }
    FS_FanOutChannel* channelData = channels.Find(channel);
    const TArray<TSharedRef<FS_FanOutEntry>>* list = channelData != nullptr ? channelData->entries.Find(key) : nullptr;
    if(list == nullptr){
        return;
    }
    // A copy of the (shared) entries first: a handler may unregister itself or another entry (endClimb drops the piece entry).
    const TArray<TSharedRef<FS_FanOutEntry>, TInlineAllocator<4>> snapshot(*list);
    for(const TSharedRef<FS_FanOutEntry>& entry : snapshot){
        if(!entry->isRemoved && entry->owner.IsValid()){
            deliveredCalls++;
            entry->call(channel, payload);
        }
    }
}
