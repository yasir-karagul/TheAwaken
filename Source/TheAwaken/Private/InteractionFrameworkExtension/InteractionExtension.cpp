// Private/InteractionFrameworkExtension/InteractionExtension.cpp
#include "InteractionFrameworkExtension/InteractionExtension.h"
#include "InteractionFrameworkExtension/01Structs/S_InteractionFrameworkExtension.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"

namespace{
    template<typename TPayload>
    void raiseExtensionMessage(const UObject* worldContext, const FGameplayTag& channel, const TPayload& payload){
        const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
        if(messages == nullptr){
            return;
        }
        messages->BroadcastMessage(channel, payload);
    }

    void raiseCosmetic(const AActor* object, AActor* instigator, const FGameplayTag& eventTag, float magnitude){
        if(object == nullptr || !object->HasAuthority()){
            return;
        }
        UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(object);
        if(cosmetic == nullptr){
            return;
        }
        FS_CosmeticEvent event;
        event.eventTag = eventTag;
        event.location = object->GetActorLocation();
        event.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
        event.magnitude = magnitude;
        // The optional OwnerPlayer of Doc B21 A.3 is the VICTIM of an event, which a toggle or a grab does not have, so it stays empty (the player who pressed is inside the radius anyway).
        cosmetic->raiseCosmeticEvent(event, nullptr);
    }
}

void FInteractionExtension::raiseToggleChanged(const AActor* object, const FGuid& objectId, bool newState){
    FS_InteractionToggleMessage message;
    message.object = const_cast<AActor*>(object);
    message.objectId = objectId;
    message.newState = newState;
    raiseExtensionMessage(object, T_Interaction_ToggleStateChanged, message);
}

void FInteractionExtension::raiseToggleCosmetic(const AActor* object, AActor* instigator, const FGameplayTag& eventTag, bool newState){
    raiseCosmetic(object, instigator, eventTag, newState ? 1.0f : 0.0f);
}

void FInteractionExtension::raiseGrabMessage(const UObject* worldContext, const FGameplayTag& channel, AActor* object, AActor* instigator, E_InteractionGrabEndReason endReason){
    FS_InteractionGrabMessage message;
    message.object = object;
    message.instigator = instigator;
    message.endReason = endReason;
    raiseExtensionMessage(worldContext, channel, message);
}

void FInteractionExtension::raiseGrabCosmetic(const AActor* object, AActor* instigator, bool isBegin){
    raiseCosmetic(object, instigator, T_Cosmetic_Event_Interaction_Grab, isBegin ? 1.0f : 0.0f);
}
