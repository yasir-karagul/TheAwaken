// Public/GameFrameworkClassTable/AwakenNetWake.h
// FIX-5 (wake before write). One helper for every write to a replicated value on an actor that may be network dormant (placed pieces, loose
// items, corpses, bags, lines, Save Points). A write while the channel sleeps is never sent, so other players keep the old value. Call it
// FIRST, then change the value. FlushNetDormancy sends the actor once and leaves its dormancy as it was, so it goes back to sleep by itself.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace AwakenNet{
    /** Host only. Wakes a dormant actor for one update before a replicated value changes. sendNow also asks for the update this frame. */
    inline void wakeForWrite(AActor* actor, bool sendNow = false){
        if(actor == nullptr || !actor->HasAuthority()){
            return;
        }
        if(actor->NetDormancy > DORM_Awake){
            actor->FlushNetDormancy();
        }
        if(sendNow){
            actor->ForceNetUpdate();
        }
    }

    /** FIX-4: a placed, rarely changing actor (a line, a Save Point, a climb point, a blueprint site) goes network dormant a moment after it
     *  spawns, as a placed piece does (B01-07). Every later write must use wakeForWrite first. cullDistanceCm 0 = keep the actor's. */
    inline void goDormantSoon(AActor* actor, float cullDistanceCm = 0.0f, float delaySeconds = 2.0f){
        if(actor == nullptr || !actor->HasAuthority() || actor->GetWorld() == nullptr){
            return;
        }
        if(cullDistanceCm > 0.0f){
            actor->SetNetCullDistanceSquared(FMath::Square(cullDistanceCm));
        }
        FTimerHandle handle;
        actor->GetWorld()->GetTimerManager().SetTimer(handle, FTimerDelegate::CreateWeakLambda(actor, [actor](){
            actor->SetNetDormancy(DORM_DormantAll);
        }), delaySeconds, false);
    }

    /** The same for a replicated value on a component: its owner's channel is the one that sleeps. */
    inline void wakeForWrite(UActorComponent* component, bool sendNow = false){
        wakeForWrite(component != nullptr ? component->GetOwner() : nullptr, sendNow);
    }
}
