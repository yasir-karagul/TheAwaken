#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "SaveFramework/SaveSubsystem.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Engine/GameInstance.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "InteractionCoreFramework/01Structs/S_InteractionCoreFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

bool UHarvestSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UHarvestSubsystem* UHarvestSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UHarvestSubsystem>() : nullptr;
}

bool UHarvestSubsystem::isServer() const{
    return UBFL_Inventory::isServerWorld(this);
}

void UHarvestSubsystem::OnWorldBeginPlay(UWorld& InWorld){
    Super::OnWorldBeginPlay(InWorld);
    if(isServer()){
        registerListeners(InWorld);
        regrowStream.GenerateNewSeed();
        registerWithSave(InWorld);
        scheduleNextDay();
    }
}

void UHarvestSubsystem::Deinitialize(){
    unregisterListeners();
    if(UWorld* world = GetWorld()){
        if(UGameInstance* gameInstance = world->GetGameInstance()){
            if(USaveSubsystem* save = gameInstance->GetSubsystem<USaveSubsystem>()){
                save->unregisterParticipant(this);
            }
        }
        if(UTimeSubsystem* time = UTimeSubsystem::get(world)){
            time->cancelTimer(dayTimer);
        }
    }
    Super::Deinitialize();
}

void UHarvestSubsystem::registerListeners(UWorld& world){
    // Rule 8 of "How to use": the bare automation world has no router; tests call the handle* functions directly.
    if(!UGameplayMessageSubsystem::HasInstance(&world)){
        HARVEST_LOG(Verbose, this, "no message router in %s: Harvest listens to nothing (tests drive it directly)", *world.GetName());
        return;
    }
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(&world);
    deathListener = messages.RegisterListener<FS_DeathMessage>(T_Combat_Death, [this](FGameplayTag, const FS_DeathMessage& message){
        handleDeath(message.victim, message.instigator);
    });
    holdStartedListener = messages.RegisterListener<FS_InteractionHoldMessage>(T_Interaction_HoldStarted, [this](FGameplayTag, const FS_InteractionHoldMessage& message){
        handleHoldStarted(message.player, message.target);
    });
    holdCancelledListener = messages.RegisterListener<FS_InteractionHoldMessage>(T_Interaction_HoldCancelled, [this](FGameplayTag, const FS_InteractionHoldMessage& message){
        handleHoldCancelled(message.player, message.target);
    });
}

void UHarvestSubsystem::unregisterListeners(){
    deathListener.Unregister();
    holdStartedListener.Unregister();
    holdCancelledListener.Unregister();
}

// ---------- Death -> corpse (HD2 to HD4) ----------

AHarvestableCorpseActor* UHarvestSubsystem::handleDeath(AActor* victim, AActor* instigator){
    UWorld* world = GetWorld();
    if(world == nullptr || !isServer() || !IsValid(victim)){
        return nullptr;
    }
    // A110 (XQ-S2-15): a dead player's ragdoll is visual only and belongs to Doc B02. The bag is the only loot.
    if(UCombatLibrary::isPlayerActor(victim)){
        return nullptr;
    }
    const UHarvestSourceComponent* source = UHarvestSourceComponent::findOn(victim);
    const UHarvestServices* services = UHarvestServices::get(this);
    const UDA_HarvestProfile* profile = (source != nullptr && services != nullptr) ? services->findProfile(source->archetypeTag) : nullptr;
    if(profile == nullptr){
        HARVEST_LOG(Verbose, this, "%s died with no harvest profile (%s): no corpse", *victim->GetName(), source != nullptr ? *source->archetypeTag.ToString() : TEXT("no UHarvestSourceComponent"));
        return nullptr;
    }

    // HD4: the corpse takes the victim's body where it fell.
    const USkeletalMeshComponent* victimMesh = victim->FindComponentByClass<USkeletalMeshComponent>();
    const FTransform transform = victimMesh != nullptr ? victimMesh->GetComponentTransform() : victim->GetActorTransform();
    USkeletalMesh* meshAsset = victimMesh != nullptr ? victimMesh->GetSkeletalMeshAsset() : nullptr;
    const FVector velocity = victim->GetVelocity();

    AHarvestableCorpseActor* corpse = spawnCorpse(profile, source->archetypeTag, meshAsset, transform, source->carriedWeaponItemId, velocity);
    if(corpse == nullptr){
        return nullptr;
    }
    HARVEST_LOG(Log, this, "%s died (killed by %s): corpse %s with profile %s", *victim->GetName(), *GetNameSafe(instigator), *corpse->GetName(), *profile->GetName());

    if(source->removeVictimOnCorpse){
        // Hide it now, so the body is not seen twice, and destroy it after every other Combat.Death listener has run.
        victim->SetActorHiddenInGame(true);
        victim->SetActorEnableCollision(false);
        destroyVictimNextTick(victim);
    }
    return corpse;
}

AHarvestableCorpseActor* UHarvestSubsystem::spawnCorpse(const UDA_HarvestProfile* profile, const FGameplayTag& archetypeTag, USkeletalMesh* meshAsset,
                                                        const FTransform& transform, FName carriedWeaponItemId, const FVector& velocity){
    UWorld* world = GetWorld();
    if(world == nullptr || !isServer() || profile == nullptr){
        return nullptr;
    }
    UClass* corpseClass = UHarvestSettings::get()->corpseActorClass.LoadSynchronous();
    if(corpseClass == nullptr){
        corpseClass = AHarvestableCorpseActor::StaticClass();
    }
    AHarvestableCorpseActor* corpse = world->SpawnActorDeferred<AHarvestableCorpseActor>(corpseClass, transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(corpse == nullptr){
        HARVEST_LOG(Error, this, "could not spawn a corpse (%s)", *archetypeTag.ToString());
        return nullptr;
    }
    corpse->initializeCorpse(profile, archetypeTag, meshAsset, carriedWeaponItemId, velocity);
    UGameplayStatics::FinishSpawningActor(corpse, transform);
    return corpse;
}

void UHarvestSubsystem::destroyVictimNextTick(AActor* victim){
    UWorld* world = victim->GetWorld();
    if(world == nullptr){
        return;
    }
    TWeakObjectPtr<AActor> weakVictim = victim;
    world->GetTimerManager().SetTimerForNextTick([weakVictim](){
        if(AActor* actor = weakVictim.Get()){
            actor->Destroy();
        }
    });
}

// ---------- Hold forwarding (HD8) ----------

void UHarvestSubsystem::handleHoldStarted(AActor* player, AActor* target){
    if(!isServer()){
        return;
    }
    if(AHarvestableCorpseActor* corpse = Cast<AHarvestableCorpseActor>(target)){
        corpse->beginHarvestInteraction(player);
    }
}

void UHarvestSubsystem::handleHoldCancelled(AActor* player, AActor* target){
    if(!isServer()){
        return;
    }
    if(AHarvestableCorpseActor* corpse = Cast<AHarvestableCorpseActor>(target)){
        corpse->endHarvestInteraction(player);
    }
}
