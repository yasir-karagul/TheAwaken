#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "MessageFanOutSubsystem.generated.h"

class UMessageFanOutSubsystem;

// FIX-9 (OPT-ALL-001): what a fan-out entry waits for. An actor (the victim, the player's pawn) or an id (a building piece).
struct THEAWAKEN_API FS_FanOutKey{
    FObjectKey object;
    FGuid id;

    static FS_FanOutKey ofObject(const UObject* object){
        FS_FanOutKey key;
        key.object = FObjectKey(object);
        return key;
    }
    static FS_FanOutKey ofId(const FGuid& id){
        FS_FanOutKey key;
        key.id = id;
        return key;
    }
    bool isSet() const{
        return id.IsValid() || object != FObjectKey();
    }
    friend bool operator==(const FS_FanOutKey& a, const FS_FanOutKey& b){
        return a.object == b.object && a.id == b.id;
    }
    friend uint32 GetTypeHash(const FS_FanOutKey& key){
        return HashCombine(GetTypeHash(key.object), GetTypeHash(key.id));
    }
};

// Returned by UMessageFanOutSubsystem::listen. Used like FGameplayMessageListenerHandle: Unregister in EndPlay.
struct THEAWAKEN_API FAwakenFanOutHandle{
    FGameplayTag channel;
    FS_FanOutKey key;
    int32 entryId = 0;
    TWeakObjectPtr<UMessageFanOutSubsystem> router;

    bool IsValid() const{
        return entryId != 0;
    }
    // Safe after the world is gone (the router is a weak pointer, SIM-CARRY-001).
    void Unregister();
};

// FIX-9: one listener per channel per world instead of one per character. The router registers ONCE with the Gameplay Message
// router, works out the key of each message (its victim, its player's pawn, its piece id) and calls only the entries waiting for
// that key, in the order they registered. A message about one character no longer runs a call on every character.
// One key rule per channel: every caller of a channel passes the same keyOf (the first one wins; see the call sites).
// Local messages only (Doc02 19.2): nothing here replicates.
UCLASS()
class THEAWAKEN_API UMessageFanOutSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UMessageFanOutSubsystem* get(const UObject* worldContext);

    virtual void Deinitialize() override;

    template<typename TPayload, typename TOwner>
    FAwakenFanOutHandle listen(FGameplayTag channel, const FS_FanOutKey& key, TOwner* owner, void (TOwner::*function)(FGameplayTag, const TPayload&),
        TFunction<FS_FanOutKey(const TPayload&)> keyOf){
        FAwakenFanOutHandle handle;
        if(owner == nullptr || !key.isSet() || !channel.IsValid()){
            return handle;
        }
        FS_FanOutChannel* channelData = channels.Find(channel);
        if(channelData == nullptr){
            if(!UGameplayMessageSubsystem::HasInstance(this)){
                return handle;
            }
            channelData = &channels.Add(channel);
            TWeakObjectPtr<UMessageFanOutSubsystem> weakThis(this);
            channelData->routerHandle = UGameplayMessageSubsystem::Get(this).RegisterListener<TPayload>(channel,
                [weakThis, keyOf](FGameplayTag tag, const TPayload& payload){
                    if(UMessageFanOutSubsystem* self = weakThis.Get()){
                        self->dispatch(tag, keyOf(payload), &payload);
                    }
                });
        }
        TWeakObjectPtr<TOwner> weakOwner(owner);
        TSharedRef<FS_FanOutEntry> entry = MakeShared<FS_FanOutEntry>();
        entry->entryId = ++lastEntryId;
        entry->owner = owner;
        entry->call = [weakOwner, function](FGameplayTag tag, const void* payload){
            if(TOwner* strongOwner = weakOwner.Get()){
                (strongOwner->*function)(tag, *static_cast<const TPayload*>(payload));
            }
        };
        channelData->entries.FindOrAdd(key).Add(entry);
        handle.channel = channel;
        handle.key = key;
        handle.entryId = lastEntryId;
        handle.router = this;
        return handle;
    }

    void unlisten(const FAwakenFanOutHandle& handle);

    // Tests and the dev counter: how many entries wait on a channel (all keys), and how many calls were made since start.
    int32 countEntries(FGameplayTag channel) const;
    int64 getDeliveredCalls() const{
        return deliveredCalls;
    }

private:
    struct FS_FanOutEntry{
        int32 entryId = 0;
        bool isRemoved = false;   // set by unlisten, so a dispatch already under way skips it
        TWeakObjectPtr<UObject> owner;
        TFunction<void(FGameplayTag, const void*)> call;
    };
    struct FS_FanOutChannel{
        FGameplayMessageListenerHandle routerHandle;
        TMap<FS_FanOutKey, TArray<TSharedRef<FS_FanOutEntry>>> entries;
    };

    void dispatch(FGameplayTag channel, const FS_FanOutKey& key, const void* payload);

    TMap<FGameplayTag, FS_FanOutChannel> channels;
    int32 lastEntryId = 0;
    int64 deliveredCalls = 0;
};
