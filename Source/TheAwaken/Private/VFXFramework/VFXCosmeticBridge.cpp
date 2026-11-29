#include "VFXFramework/VFXCosmeticBridge.h"

#include "Engine/World.h"
#include "VFXFramework/DA_VFXEffectDefinition.h"
#include "VFXFramework/VFXLog.h"
#include "VFXFramework/VFXSubsystem.h"

#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
// ADAPT: confirm the file name of the cosmetic event subsystem header.
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"

bool UVFXCosmeticBridge::ShouldCreateSubsystem(UObject* outer) const{
    if(!Super::ShouldCreateSubsystem(outer)){
        return false;
    }

    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_DedicatedServer;
}

void UVFXCosmeticBridge::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);

    // Both subsystems must exist first.
    collection.InitializeDependency<UVFXSubsystem>();
    collection.InitializeDependency<UCosmeticEventSubsystem>();

    // Integration fix (INTEGRATION_CHANGES_Mohamed.md): a game world with no game instance (the bare worlds automation specs
    // create) has no message router, and Get() asserts. There is nothing to listen to in such a world.
    if(!UGameplayMessageSubsystem::HasInstance(this)){
        return;
    }

    // Doc02 19.2: a message is local to the machine. Cosmetic.Received is raised on every machine by the channel.
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    listenerHandle = messages.RegisterListener<FS_CosmeticEvent>(T_Cosmetic_Received.GetTag(), this, &UVFXCosmeticBridge::onCosmeticReceived);
}

void UVFXCosmeticBridge::Deinitialize(){
    listenerHandle.Unregister();

    Super::Deinitialize();
}

void UVFXCosmeticBridge::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& cosmeticEvent){
    UWorld* world = GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    UCosmeticEventSubsystem* cosmetic = world != nullptr ? world->GetSubsystem<UCosmeticEventSubsystem>() : nullptr;
    if(vfx == nullptr){
        return;
    }

    TArray<UDA_VFXEffectDefinition*> matching;
    vfx->getCosmeticDefinitions(cosmeticEvent.eventTag, matching);

    for(const UDA_VFXEffectDefinition* definition : matching){
        for(const FS_VFXCosmeticTrigger& trigger : definition->cosmeticTriggers){
            if(trigger.eventTag != cosmeticEvent.eventTag){
                continue;
            }

            AActor* attachTarget = nullptr;
            if(trigger.attachToInstigator && cosmetic != nullptr){
                attachTarget = cosmetic->findInstigatorActor(cosmeticEvent);
            }

            // Attached: the offset is zero, the effect plays at the attach point.
            // Not attached (or the instigator is not loaded here): play at the event location (Doc B21 A.5).
            FTransform transform = FTransform(cosmeticEvent.location);
            if(attachTarget != nullptr){
                transform = FTransform::Identity;
            }

            // One-shots have no owner: nobody cleans them up, they remove themselves.
            const FS_EffectHandle handle = vfx->spawnEffect(definition, transform, attachTarget, NAME_None, trigger.sourceTag, nullptr);

            if(handle.isValid() && !definition->magnitudeParameter.IsNone()){
                vfx->setEffectFloat(handle, definition->magnitudeParameter, cosmeticEvent.magnitude);
            }
        }
    }
}
