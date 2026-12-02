// Private/AINPCFramework/AwarenessRegistry.cpp
#include "AINPCFramework/AwarenessRegistry.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"

bool UAwarenessRegistry::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    if(world == nullptr || !Super::ShouldCreateSubsystem(outer)){
        return false;
    }
    // Clients have no registry and cannot answer: the gates are server checks (3.22).
    return world->IsGameWorld() && world->GetNetMode() != NM_Client;
}

UAwarenessRegistry* UAwarenessRegistry::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UAwarenessRegistry>() : nullptr;
}

// ---------- updates ----------

void UAwarenessRegistry::addAwareness(ABaseAICharacter* npc, AActor* target){
    if(npc == nullptr || target == nullptr){
        return;
    }
    removeAwareness(npc);   // one target per NPC
    awareByTarget.FindOrAdd(target).Add(npc);
    targetByNpc.Add(npc, target);
    // Essential (3.21, Step 16 item 5): combat is pushed, not sampled. A hostile that acquires an Essential NPC restarts its hour.
    if(const ABaseAICharacter* targetNpc = Cast<ABaseAICharacter>(target)){
        if(targetNpc->getWounded() != nullptr && targetNpc->getProfile() != nullptr && targetNpc->getProfile()->essential){
            targetNpc->getWounded()->noteCombat();
        }
    }
}

void UAwarenessRegistry::removeAwareness(ABaseAICharacter* npc){
    const TWeakObjectPtr<AActor>* target = targetByNpc.Find(npc);
    if(target == nullptr){
        return;
    }
    if(FNpcSet* set = awareByTarget.Find(*target)){
        set->Remove(npc);
        if(set->Num() == 0){
            awareByTarget.Remove(*target);
        }
    }
    targetByNpc.Remove(npc);
}

void UAwarenessRegistry::addRemembered(ABaseAICharacter* npc, AActor* target){
    if(npc == nullptr || target == nullptr){
        return;
    }
    rememberedByTarget.FindOrAdd(target).Add(npc);
    rememberedByNpc.FindOrAdd(npc).Add(target);
}

void UAwarenessRegistry::removeRemembered(ABaseAICharacter* npc, AActor* target){
    const TWeakObjectPtr<AActor> key(target);
    if(FNpcSet* set = rememberedByTarget.Find(key)){
        set->Remove(npc);
        if(set->Num() == 0){
            rememberedByTarget.Remove(key);
        }
    }
    if(TSet<TWeakObjectPtr<AActor>>* targets = rememberedByNpc.Find(npc)){
        targets->Remove(key);
    }
}

void UAwarenessRegistry::removeNpc(ABaseAICharacter* npc){
    removeAwareness(npc);
    if(TSet<TWeakObjectPtr<AActor>>* targets = rememberedByNpc.Find(npc)){
        for(const TWeakObjectPtr<AActor>& target : *targets){
            if(FNpcSet* set = rememberedByTarget.Find(target)){
                set->Remove(npc);
                if(set->Num() == 0){
                    rememberedByTarget.Remove(target);
                }
            }
        }
        rememberedByNpc.Remove(npc);
    }
}

TArray<ABaseAICharacter*> UAwarenessRegistry::getNpcsAwareOf(const AActor* target) const{
    TArray<ABaseAICharacter*> result;
    if(const FNpcSet* set = awareByTarget.Find(TWeakObjectPtr<AActor>(const_cast<AActor*>(target)))){
        for(const TWeakObjectPtr<ABaseAICharacter>& npc : *set){
            if(npc.IsValid()){
                result.Add(npc.Get());
            }
        }
    }
    return result;
}

// ---------- queries ----------

bool UAwarenessRegistry::isPlayerDetected(const APlayerState* player, const FVector& referenceLocation, bool hasReference) const{
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;   // the sets are keyed by the pawn: perception senses the pawn
    if(pawn == nullptr){
        return false;
    }
    const FVector reference = hasReference ? referenceLocation : pawn->GetActorLocation();
    const float nearbySquared = FMath::Square(UAINPCSettings::get()->nearbyDistanceCm);
    auto isNearHostile = [&](const TWeakObjectPtr<ABaseAICharacter>& weakNpc){
        const ABaseAICharacter* npc = weakNpc.Get();
        return npc != nullptr && !npc->isDeadNow() && UAINPCLibrary::isHostileToPlayers(npc)
            && FVector::DistSquared(npc->GetActorLocation(), reference) <= nearbySquared;   // exactly 30 m counts (S5-F36)
    };
    if(const FNpcSet* aware = awareByTarget.Find(pawn)){
        for(const TWeakObjectPtr<ABaseAICharacter>& npc : *aware){
            if(isNearHostile(npc)){
                return true;
            }
        }
    }
    if(const FNpcSet* remembered = rememberedByTarget.Find(pawn)){
        for(const TWeakObjectPtr<ABaseAICharacter>& npc : *remembered){
            if(isNearHostile(npc)){
                return true;   // a fresh memory record counts (S5-F24)
            }
        }
    }
    return false;
}

bool UAwarenessRegistry::isPlayerHunted(const APlayerState* player) const{
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    const FNpcSet* aware = pawn != nullptr ? awareByTarget.Find(pawn) : nullptr;
    if(aware == nullptr){
        return false;
    }
    for(const TWeakObjectPtr<ABaseAICharacter>& npc : *aware){
        if(npc.IsValid() && !npc->isDeadNow() && UAINPCLibrary::isHostileToPlayers(npc.Get())){
            return true;   // any distance (S5-F02)
        }
    }
    return false;
}

bool UAwarenessRegistry::isActorThreatened(const AActor* actor) const{
    const FNpcSet* aware = actor != nullptr ? awareByTarget.Find(TWeakObjectPtr<AActor>(const_cast<AActor*>(actor))) : nullptr;
    if(aware == nullptr){
        return false;
    }
    const float nearbySquared = FMath::Square(UAINPCSettings::get()->nearbyDistanceCm);
    for(const TWeakObjectPtr<ABaseAICharacter>& weakNpc : *aware){
        const ABaseAICharacter* npc = weakNpc.Get();
        if(npc != nullptr && !npc->isDeadNow() && UAINPCLibrary::isHostileRelation(UAINPCLibrary::getRelation(npc, actor))
            && FVector::DistSquared(npc->GetActorLocation(), actor->GetActorLocation()) <= nearbySquared){
            return true;
        }
    }
    return false;
}

float UAwarenessRegistry::getNearestAwareHostileDistance(const APlayerState* player) const{
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr){
        return -1.0f;
    }
    float best = -1.0f;
    auto consider = [&](const FNpcSet* set){
        if(set == nullptr){
            return;
        }
        for(const TWeakObjectPtr<ABaseAICharacter>& npc : *set){
            if(npc.IsValid() && UAINPCLibrary::isHostileToPlayers(npc.Get())){
                const float distance = FVector::Dist(npc->GetActorLocation(), pawn->GetActorLocation());
                best = best < 0.0f ? distance : FMath::Min(best, distance);
            }
        }
    };
    consider(awareByTarget.Find(pawn));
    consider(rememberedByTarget.Find(pawn));
    return best;
}
