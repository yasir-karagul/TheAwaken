// Private/AINPCFramework/AIServices.cpp
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AwarenessRegistry.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/BossPhaseComponent.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "AINPCFramework/03Interfaces/BPI_AIPopulationService.h"
#include "AINPCFramework/Stubs/AIStubs.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "SaveFramework/SaveSubsystem.h"
#include "Perception/AISense_Hearing.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void UAIServices::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UInventoryServices>();
    collection.InitializeDependency<UGameplayMessageSubsystem>();
    collection.InitializeDependency<USaveSubsystem>();

    UInventoryServices* registry = GetGameInstance()->GetSubsystem<UInventoryServices>();   // as UCombatServices::getRegistry does
    if(registry == nullptr){
        AI_LOG(Error, this, "UInventoryServices is missing: B12 seams not registered");
        return;
    }
    // registerSeam replaces whatever is there; Combat and Checkpoint register their stubs only when nothing is registered, so the order in
    // which the subsystems start does not matter.
    registry->registerSeam(UBPI_CombatFaction::StaticClass(), this);            // replaces UStubCombatFaction
    registry->registerSeam(UBPI_CombatNoise::StaticClass(), this);              // replaces UStubCombatNoise
    registry->registerSeam(UBPI_CheckpointGuardService::StaticClass(), this);   // replaces UStubCheckpointGuardService
    if(registry->getSeam(UBPI_AIPopulationService::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_AIPopulationService::StaticClass(), NewObject<UStubAIPopulationService>(this));   // TEMPORARY, owner R14
    }
    // 3.22: the save gate. Asked on the server only; registering once per game instance is the same as once per world.
    if(USaveSubsystem* save = GetGameInstance()->GetSubsystem<USaveSubsystem>()){
        save->registerGateSource(this);
        isGateRegistered = true;
    }
    registerListeners();
    AI_LOG(Log, this, "AI & NPC framework started");
}

void UAIServices::Deinitialize(){
    unregisterListeners();
    if(isGateRegistered){
        if(USaveSubsystem* save = GetGameInstance()->GetSubsystem<USaveSubsystem>()){
            save->unregisterGateSource(this);
        }
        isGateRegistered = false;
    }
    loadedByNpcId.Reset();
    Super::Deinitialize();
}

UAIServices* UAIServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = worldContext != nullptr ? UGameplayStatics::GetGameInstance(worldContext) : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UAIServices>() : nullptr;
}

void UAIServices::registerListeners(){
    UGameplayMessageSubsystem* router = GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
    if(router == nullptr){
        return;
    }
    // One listener for all AI (cheaper than one per pawn). Combat raises both on the server only; each handler checks authority again.
    deathHandle = router->RegisterListener<FS_DeathMessage>(T_Combat_Death, [this](FGameplayTag, const FS_DeathMessage& message){
        handleDeath(message.victim, message.instigator, message.damageTypeTag);
    });
    damageHandle = router->RegisterListener<FS_DamageEvent>(T_Combat_DamageApplied, [this](FGameplayTag, const FS_DamageEvent& message){
        handleDamageApplied(message);
    });
}

void UAIServices::unregisterListeners(){
    UGameplayMessageSubsystem* router = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(router != nullptr){
        if(deathHandle.IsValid()){
            router->UnregisterListener(deathHandle);
        }
        if(damageHandle.IsValid()){
            router->UnregisterListener(damageHandle);
        }
    }
    deathHandle = FGameplayMessageListenerHandle();
    damageHandle = FGameplayMessageListenerHandle();
}

// ---------- IBPI_CombatFaction (problem 7) ----------

bool UAIServices::isFriendlyNpc_Implementation(AActor* actor){
    return UAINPCLibrary::isFriendlyNpc(actor);
}

bool UAIServices::isEnemy_Implementation(AActor* actor){
    return UAINPCLibrary::isHostileToPlayers(actor);
}

// ---------- IBPI_CombatNoise: the one hearing entry point of the project ----------

void UAIServices::reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator){
    UWorld* world = instigator != nullptr ? instigator->GetWorld() : nullptr;
    if(world == nullptr || world->GetNetMode() == NM_Client){
        return;   // server only (B18 3.9, R03 3.4a)
    }
    const float radiusCm = UAINPCSettings::get()->findNoiseRadius(noiseTag);
    if(radiusCm <= 0.0f){
        if(!warnedNoiseTags.Contains(noiseTag)){
            warnedNoiseTags.Add(noiseTag);
            AI_LOG(Warning, world, "noise %s has no row in the noise list: not heard", *noiseTag.ToString());
        }
        return;
    }
    const float heardRangeCm = radiusCm * FMath::Max(0.0f, loudness);
    if(heardRangeCm <= 0.0f){
        return;
    }
    UAISense_Hearing::ReportNoiseEvent(world, location, 1.0f, instigator, heardRangeCm, noiseTag.GetTagName());
    AI_LOG(Verbose, world, "noise %s by %s at %s, range %.0f", *noiseTag.ToString(), *GetNameSafe(instigator), *location.ToCompactString(), heardRangeCm);
}

// ---------- IBPI_CheckpointGuardService (problem 28) ----------

bool UAIServices::isZoneClear_Implementation(FName zoneId){
    // B02 asks on the host. The record answers, never a loaded actor (3.23). Any world of this game instance holds it.
    const UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    const UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(world);
    return zones != nullptr && zones->isZoneClear(zoneId);
}

int32 UAIServices::requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation){
    UObject* population = getPopulationService();
    if(population == nullptr || count <= 0){
        return 0;
    }
    return IBPI_AIPopulationService::Execute_requestGuards(population, checkpointId, zoneId, player, count, aroundLocation);
}

UObject* UAIServices::getPopulationService() const{
    const UInventoryServices* registry = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UInventoryServices>() : nullptr;
    return registry != nullptr ? registry->getSeam(UBPI_AIPopulationService::StaticClass()) : nullptr;
}

// ---------- IBPI_SaveGateSource (3.22) ----------

FGameplayTag UAIServices::getSaveRefusalReason_Implementation(APlayerState* requester) const{
    // Measured from the player who asks (3.22).
    return UAINPCLibrary::isPlayerDetected(requester) ? T_Interaction_FailReason_EnemyAware.GetTag() : FGameplayTag();
}

bool UAIServices::shouldKeepPreviousCharacterFile_Implementation(APlayerState* player) const{
    return false;   // B12 has no opinion
}

// ---------- the server listeners (Step 5 item 7) ----------

void UAIServices::handleDeath(AActor* victim, AActor* instigator, const FGameplayTag& damageTypeTag){
    if(victim == nullptr || !victim->HasAuthority()){
        return;
    }
    // Every NPC that had the victim acquired loses it (Step 7 item 4).
    if(UAwarenessRegistry* registry = UAwarenessRegistry::get(victim)){
        for(ABaseAICharacter* npc : registry->getNpcsAwareOf(victim)){
            ABaseAIController* controller = npc != nullptr ? npc->getAIController() : nullptr;
            if(controller != nullptr && controller->getMemory() != nullptr){
                controller->getMemory()->forgetSubject(victim);
            }
        }
    }
    if(ABaseAICharacter* character = Cast<ABaseAICharacter>(victim)){
        character->onDeathConfirmed(instigator);   // R16's ANPC_Base ends its conversation here
        character->handleDeath(instigator);
    }
    // 3.8 outcomes: a killer in a group records a win.
    (void)damageTypeTag;
}

void UAIServices::handleDamageApplied(const FS_DamageEvent& damageEvent){
    AActor* victim = damageEvent.victim;
    if(victim == nullptr || !victim->HasAuthority()){
        return;
    }
    if(ABaseAICharacter* character = Cast<ABaseAICharacter>(victim)){
        if(character->isAIInitialized() && !character->isDeadNow()){
            if(UWoundedComponent* wounded = character->getWounded()){
                wounded->noteCombat();
                wounded->evaluateFromHealth();
            }
            ABaseAIController* controller = character->getAIController();
            if(controller != nullptr && controller->getMemory() != nullptr && damageEvent.instigator != nullptr && damageEvent.instigator != victim){
                controller->getMemory()->noteDamagedBy(damageEvent.instigator);   // an unseen attacker becomes a located record (Step 15 item 7)
            }
            if(UGoalComponent* goal = character->getGoal()){
                if(goal->getFearState() != nullptr && damageEvent.damageTypeTag.IsValid()){
                    goal->getFearState()->addSource(damageEvent.damageTypeTag, character->GetWorld()->GetTimeSeconds());   // DamageType.Burning = fire
                }
            }
            if(UBossPhaseComponent* boss = character->getBossPhases()){
                boss->onOwnerDamaged();
            }
            if(controller != nullptr){
                controller->sendEvent(T_AI_Event_Damaged);
            }
        }
    }
    // Essential (3.21): damage DEALT by an Essential NPC also restarts its hour.
    if(ABaseAICharacter* attacker = Cast<ABaseAICharacter>(damageEvent.instigator)){
        if(attacker->getWounded() != nullptr){
            attacker->getWounded()->noteCombat();
        }
    }
}

// ---------- the npcId lookup (problem 4) ----------

void UAIServices::registerLoadedAI(ABaseAICharacter* character){
    UAIServices* services = character != nullptr ? get(character) : nullptr;
    if(services == nullptr || !character->getNpcId().IsValid()){
        return;
    }
    // Never overwrite an entry that points at a spawned copy: a placed copy that destroys itself must not hide R14's spawned NPC.
    if(const TWeakObjectPtr<ABaseAICharacter>* existing = services->loadedByNpcId.Find(character->getNpcId())){
        const ABaseAICharacter* other = existing->Get();
        if(other != nullptr && other != character && other->isSpawnPendingNow() && !character->isSpawnPendingNow()){
            return;
        }
    }
    services->loadedByNpcId.Add(character->getNpcId(), character);
}

void UAIServices::unregisterLoadedAI(ABaseAICharacter* character){
    UAIServices* services = character != nullptr ? get(character) : nullptr;
    if(services == nullptr){
        return;
    }
    // Only when the entry points at this actor.
    if(const TWeakObjectPtr<ABaseAICharacter>* existing = services->loadedByNpcId.Find(character->getNpcId())){
        if(existing->Get() == character || !existing->IsValid()){
            services->loadedByNpcId.Remove(character->getNpcId());
        }
    }
}

ABaseAICharacter* UAIServices::findLoadedAI(const FGuid& npcId) const{
    const TWeakObjectPtr<ABaseAICharacter>* found = loadedByNpcId.Find(npcId);
    return found != nullptr ? found->Get() : nullptr;
}

TArray<ABaseAICharacter*> UAIServices::getLoadedAI() const{
    TArray<ABaseAICharacter*> result;
    for(const TPair<FGuid, TWeakObjectPtr<ABaseAICharacter>>& pair : loadedByNpcId){
        if(ABaseAICharacter* character = pair.Value.Get()){
            result.Add(character);
        }
    }
    return result;
}
