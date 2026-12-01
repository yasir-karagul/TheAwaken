// Public/AINPCFramework/AIMessages.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"

namespace AIMessages{

    // The router of this world, or null: no world, a world tearing down, or no game instance (a bare spec world).
    inline UGameplayMessageSubsystem* findRouter(const UObject* worldContext){
        const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
        if(world == nullptr || world->bIsTearingDown){
            return nullptr;
        }
        const UGameInstance* gameInstance = world->GetGameInstance();
        return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    }

    // The one way B12 raises a message. Safe during EndPlay and in spec worlds with no game (guide problem 44): it never
    // calls UGameplayMessageSubsystem::HasInstance, which asserts on a world with no game instance.
    template<typename PayloadType>
    void raise(const UObject* worldContext, const FGameplayTag& channel, const PayloadType& payload){
        if(UGameplayMessageSubsystem* router = findRouter(worldContext)){
            router->BroadcastMessage(channel, payload);
        }
    }
}
