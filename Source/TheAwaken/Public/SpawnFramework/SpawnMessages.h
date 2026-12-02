// Public/SpawnFramework/SpawnMessages.h
// Guide problem 41: the one way R14 raises a message. Identical to B12's AIMessages: safe with no world, a world tearing down, or no game
// instance (a bare spec world).
#pragma once

#include "AINPCFramework/AIMessages.h"

namespace SpawnMessages{
    template<typename PayloadType>
    void raise(const UObject* worldContext, const FGameplayTag& channel, const PayloadType& payload){
        AIMessages::raise(worldContext, channel, payload);
    }

    inline UGameplayMessageSubsystem* findRouter(const UObject* worldContext){
        return AIMessages::findRouter(worldContext);
    }
}
