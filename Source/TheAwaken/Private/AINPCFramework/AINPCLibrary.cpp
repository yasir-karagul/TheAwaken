// Private/AINPCFramework/AINPCLibrary.cpp
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/FactionComponent.h"
#include "AINPCFramework/FactionRelationshipSubsystem.h"
#include "AINPCFramework/AwarenessRegistry.h"
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "SessionHandshakeFramework/PlayerIdentityComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagAssetInterface.h"
#include "Engine/World.h"

// ---- factions ----

bool UAINPCLibrary::isPlayerPawn(const AActor* actor){
    const APawn* pawn = Cast<APawn>(actor);
    return pawn != nullptr && (pawn->GetPlayerState() != nullptr || pawn->IsPlayerControlled());
}

bool UAINPCLibrary::isPlayerBasePiece(const AActor* actor){
    const IGameplayTagAssetInterface* tagged = Cast<IGameplayTagAssetInterface>(actor);
    return tagged != nullptr && tagged->HasMatchingGameplayTag(T_Building_Flag_PlayerBase);
}

FGameplayTag UAINPCLibrary::getFactionOf(const AActor* actor){
    if(actor == nullptr){
        return FGameplayTag();
    }
    if(const ABaseAICharacter* character = Cast<ABaseAICharacter>(actor)){
        const UFactionComponent* faction = character->getFaction();
        if(faction != nullptr && faction->getFactionTag().IsValid()){
            return faction->getFactionTag();
        }
        // Before initialization (or on a client): the profile's faction.
        return character->getProfile() != nullptr ? character->getProfile()->factionTag : FGameplayTag();
    }
    // 3.5: one Player faction for players and everything they built, never per player.
    if(isPlayerPawn(actor) || isPlayerBasePiece(actor)){
        return UAINPCSettings::get()->getPlayerFaction();
    }
    return FGameplayTag();
}

E_FactionRelationship UAINPCLibrary::getFactionRelation(const UObject* worldContext, const FGameplayTag& factionA, const FGameplayTag& factionB){
    if(!factionA.IsValid() || !factionB.IsValid()){
        return E_FactionRelationship::Neutral;
    }
    if(factionA == factionB){
        return E_FactionRelationship::Friendly;
    }
    const UFactionRelationshipSubsystem* factions = UFactionRelationshipSubsystem::get(worldContext);
    return factions != nullptr ? factions->getRelation(factionA, factionB) : E_FactionRelationship::Neutral;
}

E_FactionRelationship UAINPCLibrary::getRelation(const AActor* from, const AActor* to){
    if(from == nullptr || to == nullptr){
        return E_FactionRelationship::Neutral;
    }
    return getFactionRelation(from, getFactionOf(from), getFactionOf(to));
}

E_FactionRelationship UAINPCLibrary::getRelationToPlayers(const AActor* actor){
    if(actor == nullptr){
        return E_FactionRelationship::Neutral;
    }
    return getFactionRelation(actor, getFactionOf(actor), UAINPCSettings::get()->getPlayerFaction());
}

bool UAINPCLibrary::isHostileToPlayers(const AActor* actor){
    return isHostileRelation(getRelationToPlayers(actor));
}

bool UAINPCLibrary::isFactionHostileToPlayers(const UObject* worldContext, const FGameplayTag& factionTag){
    return isHostileRelation(getFactionRelation(worldContext, factionTag, UAINPCSettings::get()->getPlayerFaction()));
}

bool UAINPCLibrary::isFriendlyFaction(const UObject* worldContext, const FGameplayTag& factionTag){
    return isFriendlyRelation(getFactionRelation(worldContext, factionTag, UAINPCSettings::get()->getPlayerFaction()));
}

bool UAINPCLibrary::isFriendlyNpc(const AActor* actor){
    return Cast<ABaseAICharacter>(actor) != nullptr && isFriendlyRelation(getRelationToPlayers(actor));
}

// ---- awareness ----

bool UAINPCLibrary::isPlayerDetected(const APlayerState* player, const FVector& referenceLocation, bool hasReference){
    const UAwarenessRegistry* registry = UAwarenessRegistry::get(player);
    return registry != nullptr && registry->isPlayerDetected(player, referenceLocation, hasReference);
}

bool UAINPCLibrary::isPlayerDetected(const APlayerState* player){
    return isPlayerDetected(player, FVector::ZeroVector, false);
}

bool UAINPCLibrary::isPlayerHunted(const APlayerState* player){
    const UAwarenessRegistry* registry = UAwarenessRegistry::get(player);
    return registry != nullptr && registry->isPlayerHunted(player);
}

bool UAINPCLibrary::isActorThreatened(const AActor* actor){
    const UAwarenessRegistry* registry = UAwarenessRegistry::get(actor);
    return registry != nullptr && registry->isActorThreatened(actor);
}

// ---- ids ----

ABaseAICharacter* UAINPCLibrary::findByNpcId(const UObject* worldContext, const FGuid& npcId){
    const UAIServices* services = UAIServices::get(worldContext);
    return services != nullptr ? services->findLoadedAI(npcId) : nullptr;
}

FString UAINPCLibrary::getPlayerIdentity(const APlayerState* player){
    const AAwakenPlayerState* awakenState = Cast<AAwakenPlayerState>(player);
    const UPlayerIdentityComponent* identity = awakenState != nullptr ? awakenState->getIdentityComponent() : nullptr;
    if(identity != nullptr && identity->hasIdentity()){
        return identity->getIdentity().primaryId;
    }
    return player != nullptr ? player->GetPlayerName() : FString();
}

APlayerState* UAINPCLibrary::findPlayerByIdentity(const UObject* worldContext, const FString& identity){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    if(gameState == nullptr || identity.IsEmpty()){
        return nullptr;
    }
    for(const TObjectPtr<APlayerState>& player : gameState->PlayerArray){
        if(player != nullptr && getPlayerIdentity(player) == identity){
            return player;
        }
    }
    return nullptr;
}

// ---- combat ----

bool UAINPCLibrary::findHitZoneFor(const AActor* victim, FName bone, const USkeletalMeshComponent* mesh, E_HitZone& outZone){
    const ABaseAICharacter* character = Cast<ABaseAICharacter>(victim);
    const UDA_NPCProfile* profile = character != nullptr ? character->getProfile() : nullptr;
    if(profile == nullptr || profile->hitZoneMap.Num() == 0){
        return false;
    }
    // The same walk as R03's getZoneForBone: the nearest listed ancestor, and Torso when none is listed (8.1).
    FName current = bone;
    for(int32 depth = 0; depth < 32 && !current.IsNone(); depth++){
        if(const E_HitZone* found = profile->hitZoneMap.Find(current)){
            outZone = *found;
            return true;
        }
        current = mesh != nullptr ? mesh->GetParentBone(current) : FName();
    }
    outZone = E_HitZone::Torso;
    return true;
}
