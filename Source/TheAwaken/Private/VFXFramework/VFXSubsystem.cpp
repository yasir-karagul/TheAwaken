#include "VFXFramework/VFXSubsystem.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/03Interfaces/BPI_VFXAttachProvider.h"
#include "VFXFramework/BFL_VFXDatabase.h"
#include "VFXFramework/DA_VFXEffectDefinition.h"
#include "VFXFramework/VFXLog.h"

bool UVFXSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    if(!Super::ShouldCreateSubsystem(outer)){
        return false;
    }

    // Game and play-in-editor worlds only. Never an editor preview world.
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld();
}

void UVFXSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);

    // The subsystem exists on every machine (Doc B19), but does nothing on a dedicated server.
    if(isDedicatedServer()){
        UE_LOG(LogAwakenVFX, Log, TEXT("[%s] VFX subsystem is inert on a dedicated server."), *getRoleName());
        return;
    }

    buildIndexes();
}

void UVFXSubsystem::Deinitialize(){
    // World teardown: cleanup by tag alone is allowed here (Doc R15 3.1).
    for(TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        stopEffect(pair.Value, true);
    }

    activeEffects.Reset();
    definitions.Reset();
    cosmeticIndex.Reset();
    definitionsHandle.Reset();

    Super::Deinitialize();
}

// ---------------------------------------------------------------- commands

FS_EffectHandle UVFXSubsystem::requestEffect(FGameplayTag effectTag, const FTransform& transform, AActor* attachTarget, FName socket, FGameplayTag sourceTag, UObject* owner){
    if(isDedicatedServer()){
        return FS_EffectHandle();
    }

    const UDA_VFXEffectDefinition* definition = getDefinition(effectTag);
    if(definition == nullptr){
        return refuse(T_VFX_FailReason_UnregisteredEffectTag, effectTag, sourceTag);
    }

    return spawnEffect(definition, transform, attachTarget, socket, sourceTag, owner);
}

FS_EffectHandle UVFXSubsystem::spawnEffect(const UDA_VFXEffectDefinition* definition, const FTransform& transform, AActor* attachTarget, FName socket, FGameplayTag sourceTag, UObject* owner){
    if(isDedicatedServer()){
        return FS_EffectHandle();
    }

    UWorld* world = GetWorld();
    if(world == nullptr || definition == nullptr){
        return refuse(T_VFX_FailReason_UnregisteredEffectTag, FGameplayTag(), sourceTag);
    }

    // Validate everything first, change state last (Doc02 section 6).
    if(wouldExceedBudget(*definition)){
        return refuse(T_VFX_FailReason_EffectBudgetExceeded, definition->effectTag, sourceTag);
    }

    UNiagaraSystem* system = definition->niagaraSystem.LoadSynchronous();
    if(system == nullptr){
        return refuse(T_VFX_FailReason_NiagaraSystemUnresolved, definition->effectTag, sourceTag);
    }

    if(!sourceTag.IsValid()){
        UE_LOG(LogAwakenVFX, Warning, TEXT("[%s] effect %s requested without a source tag. Cleanup by source will not find it."), *getRoleName(), *definition->effectTag.ToString());
    }

    pruneInactive();

    const bool autoDestroy = definition->lifetimeMode == E_EffectLifetimeMode::Temporary;

    // Attach: the caller's socket, then the provider's, then the definition's default.
    FName useSocket = socket;
    USceneComponent* attachComponent = nullptr;
    if(attachTarget != nullptr){
        attachComponent = resolveAttachComponent(attachTarget, definition->effectTag, useSocket);
    }

    if(useSocket.IsNone()){
        useSocket = definition->defaultSocket;
    }

    if(attachComponent != nullptr && !useSocket.IsNone() && !attachComponent->DoesSocketExist(useSocket)){
        UE_LOG(LogAwakenVFX, Warning, TEXT("[%s] socket %s does not exist on %s. Attaching to the component origin."), *getRoleName(), *useSocket.ToString(), *attachComponent->GetName());
        useSocket = NAME_None;
    }

    UNiagaraComponent* component = nullptr;
    if(attachComponent != nullptr){
        // The transform is an offset relative to the attach point.
        component = UNiagaraFunctionLibrary::SpawnSystemAttached(system, attachComponent, useSocket, transform.GetLocation(), transform.Rotator(), transform.GetScale3D(), EAttachLocation::KeepRelativeOffset, autoDestroy, ENCPoolMethod::None, true, autoDestroy);
    }else{
        // The transform is in world space.
        component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(world, system, transform.GetLocation(), transform.Rotator(), transform.GetScale3D(), autoDestroy, true, ENCPoolMethod::None, autoDestroy);
    }

    if(component == nullptr){
        // A one-shot that the engine culled before it started (too far, not visible). Not an error.
        UE_LOG(LogAwakenVFX, Verbose, TEXT("[%s] effect %s was not spawned (culled)."), *getRoleName(), *definition->effectTag.ToString());
        return FS_EffectHandle();
    }

    FS_ActiveEffect active;
    active.id = nextEffectId;
    nextEffectId++;
    active.component = component;
    active.effectTag = definition->effectTag;
    active.sourceTag = sourceTag;
    active.owner = owner;
    active.hasOwner = owner != nullptr;
    active.lifetimeMode = definition->lifetimeMode;

    // An attached effect is tied to the actor it is attached to (see onAttachedActorEndPlay).
    if(attachComponent != nullptr){
        bindAttachedActor(active, attachComponent->GetOwner());
    }

    activeEffects.Add(active.id, active);

    UE_LOG(LogAwakenVFX, Verbose, TEXT("[%s] effect %s started (id %d, source %s)."), *getRoleName(), *definition->effectTag.ToString(), active.id, *sourceTag.ToString());

    FS_EffectHandle handle;
    handle.id = active.id;
    handle.component = component;
    return handle;
}

void UVFXSubsystem::destroyEffect(const FS_EffectHandle& handle, bool immediate){
    if(isDedicatedServer() || !handle.isValid()){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr){
        return;
    }

    stopEffect(*active, immediate);
    activeEffects.Remove(handle.id);
}

void UVFXSubsystem::attachEffect(const FS_EffectHandle& handle, AActor* target, FName socket){
    if(isDedicatedServer() || !handle.isValid() || target == nullptr){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr || !active->component.IsValid()){
        return;
    }

    FName useSocket = socket;
    USceneComponent* attachComponent = resolveAttachComponent(target, active->effectTag, useSocket);
    if(attachComponent == nullptr){
        UE_LOG(LogAwakenVFX, Warning, TEXT("[%s] attachEffect: %s has nothing to attach to."), *getRoleName(), *target->GetName());
        return;
    }

    if(useSocket.IsNone()){
        const UDA_VFXEffectDefinition* definition = getDefinition(active->effectTag);
        if(definition != nullptr){
            useSocket = definition->defaultSocket;
        }
    }

    if(!useSocket.IsNone() && !attachComponent->DoesSocketExist(useSocket)){
        useSocket = NAME_None;
    }

    active->component->AttachToComponent(attachComponent, FAttachmentTransformRules::KeepWorldTransform, useSocket);

    // An effect attached later is not owned by the target actor, so tie it to the actor here.
    bindAttachedActor(*active, attachComponent->GetOwner());
}

void UVFXSubsystem::detachEffect(const FS_EffectHandle& handle){
    if(isDedicatedServer() || !handle.isValid()){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr || !active->component.IsValid()){
        return;
    }

    active->component->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    active->attachedActor.Reset();
}

int32 UVFXSubsystem::destroyAllForSource(FGameplayTag sourceTag, UObject* owner){
    if(isDedicatedServer()){
        return 0;
    }

    TArray<int32> matching;
    for(const TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        const FS_ActiveEffect& active = pair.Value;

        if(active.sourceTag != sourceTag){
            continue;
        }

        if(owner == nullptr){
            // nullptr means "the effects that have no owner". Effects of an owner are never touched.
            if(active.hasOwner){
                continue;
            }
        }else if(active.owner.Get() != owner){
            continue;
        }

        matching.Add(pair.Key);
    }

    for(const int32 id : matching){
        stopEffect(activeEffects[id], false);
        activeEffects.Remove(id);
    }

    return matching.Num();
}

int32 UVFXSubsystem::destroyAllForSourceTag(FGameplayTag sourceTag, bool immediate){
    if(isDedicatedServer()){
        return 0;
    }

    TArray<int32> matching;
    for(const TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        if(pair.Value.sourceTag == sourceTag){
            matching.Add(pair.Key);
        }
    }

    for(const int32 id : matching){
        stopEffect(activeEffects[id], immediate);
        activeEffects.Remove(id);
    }

    return matching.Num();
}

void UVFXSubsystem::setEffectFloat(const FS_EffectHandle& handle, FName parameterName, float value){
    if(isDedicatedServer() || !handle.isValid()){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr || !active->component.IsValid()){
        return;
    }

    active->component->SetVariableFloat(parameterName, value);
}

void UVFXSubsystem::setEffectVector(const FS_EffectHandle& handle, FName parameterName, FVector value){
    if(isDedicatedServer() || !handle.isValid()){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr || !active->component.IsValid()){
        return;
    }

    active->component->SetVariableVec3(parameterName, value);
}

// ---------------------------------------------------------------- queries

bool UVFXSubsystem::isEffectActive(const FS_EffectHandle& handle) const{
    if(!handle.isValid()){
        return false;
    }

    const FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr){
        return false;
    }

    const UNiagaraComponent* component = active->component.Get();
    return component != nullptr && component->IsActive();
}

int32 UVFXSubsystem::getRegisteredEffectCount() const{
    return definitions.Num();
}

int32 UVFXSubsystem::getActiveEffectCount() const{
    int32 count = 0;
    for(const TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        if(pair.Value.component.IsValid()){
            count++;
        }
    }

    return count;
}

UDA_VFXEffectDefinition* UVFXSubsystem::getDefinition(FGameplayTag effectTag) const{
    if(!effectTag.IsValid()){
        return nullptr;
    }

    const TObjectPtr<UDA_VFXEffectDefinition>* found = definitions.Find(effectTag);
    return found != nullptr ? found->Get() : nullptr;
}

void UVFXSubsystem::getCosmeticDefinitions(FGameplayTag eventTag, TArray<UDA_VFXEffectDefinition*>& outDefinitions) const{
    outDefinitions.Reset();

    TArray<TWeakObjectPtr<UDA_VFXEffectDefinition>> found;
    cosmeticIndex.MultiFind(eventTag, found);

    for(const TWeakObjectPtr<UDA_VFXEffectDefinition>& entry : found){
        UDA_VFXEffectDefinition* definition = entry.Get();
        if(definition != nullptr){
            outDefinitions.Add(definition);
        }
    }
}

// ---------------------------------------------------------------- private

bool UVFXSubsystem::isDedicatedServer() const{
    const UWorld* world = GetWorld();
    return world != nullptr && world->GetNetMode() == NM_DedicatedServer;
}

FString UVFXSubsystem::getRoleName() const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return TEXT("Offline");
    }

    switch(world->GetNetMode()){
        case NM_DedicatedServer:
            return TEXT("Server");
        case NM_ListenServer:
            return TEXT("Host");
        case NM_Client:
            return TEXT("Client");
        default:
            return TEXT("Offline");
    }
}

FS_EffectHandle UVFXSubsystem::refuse(FGameplayTag reason, FGameplayTag effectTag, FGameplayTag sourceTag) const{
    // A refusal always logs its reason tag (Doc B22 3.6).
    UE_LOG(LogAwakenVFX, Warning, TEXT("[%s] request refused: reason %s, effect %s, source %s."), *getRoleName(), *reason.ToString(), *effectTag.ToString(), *sourceTag.ToString());

    FS_EffectHandle handle;
    handle.failReason = reason;
    return handle;
}

bool UVFXSubsystem::wouldExceedBudget(const UDA_VFXEffectDefinition& definition) const{
    // INERT HOOK (Doc R15 section 8). No effect budget is designed, so nothing is ever refused here.
    // If a budget is set one day, count the running effects of definition.budgetGroup and compare.
    // A refused request fails with EffectBudgetExceeded, running effects are not removed,
    // and the owner may ask again from its state callback. No numbers are added.
    return false;
}

USceneComponent* UVFXSubsystem::resolveAttachComponent(AActor* target, FGameplayTag effectTag, FName& socket) const{
    USceneComponent* component = nullptr;

    // 1. The target says where (Doc R15 BPI_VFXAttachProvider).
    if(target->GetClass()->ImplementsInterface(UBPI_VFXAttachProvider::StaticClass())){
        component = IBPI_VFXAttachProvider::Execute_getVFXAttachComponent(target, effectTag);

        if(socket.IsNone()){
            const FName providedSocket = IBPI_VFXAttachProvider::Execute_getVFXAttachSocket(target, effectTag);
            if(!providedSocket.IsNone()){
                socket = providedSocket;
            }
        }
    }

    // 2. A character attaches to its mesh.
    if(component == nullptr){
        const ACharacter* character = Cast<ACharacter>(target);
        if(character != nullptr){
            component = character->GetMesh();
        }
    }

    // 3. Anything else attaches to its root.
    if(component == nullptr){
        component = target->GetRootComponent();
    }

    return component;
}

void UVFXSubsystem::pruneInactive(){
    // Temporary effects destroy their own component when they finish.
    // An effect whose attached actor ended play is removed by onAttachedActorEndPlay.
    // Anything else that lost its component leaves a stale record. Remove it.
    for(auto iterator = activeEffects.CreateIterator(); iterator; ++iterator){
        if(!iterator.Value().component.IsValid()){
            iterator.RemoveCurrent();
        }
    }
}

void UVFXSubsystem::stopEffect(FS_ActiveEffect& active, bool immediate){
    UNiagaraComponent* component = active.component.Get();
    if(component == nullptr){
        return;
    }

    if(immediate){
        component->DeactivateImmediate();
        component->DestroyComponent();
        return;
    }

    // Graceful: stop emitting, let the particles fade, then the component removes itself.
    component->SetAutoDestroy(true);
    component->Deactivate();
}

void UVFXSubsystem::bindAttachedActor(FS_ActiveEffect& active, AActor* actor){
    active.attachedActor = actor;

    if(actor != nullptr){
        actor->OnEndPlay.AddUniqueDynamic(this, &UVFXSubsystem::onAttachedActorEndPlay);
    }
}

void UVFXSubsystem::onAttachedActorEndPlay(AActor* actor, EEndPlayReason::Type endPlayReason){
    // The actor is going away. Every effect attached to it goes with it, whoever started the effect.
    TArray<int32> matching;
    for(const TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        if(pair.Value.attachedActor.Get() == actor){
            matching.Add(pair.Key);
        }
    }

    for(const int32 id : matching){
        stopEffect(activeEffects[id], true);
        activeEffects.Remove(id);
    }
}

void UVFXSubsystem::buildIndexes(){
    definitions.Reset();
    cosmeticIndex.Reset();

    TArray<UDA_VFXEffectDefinition*> loaded;
    UBFL_VFXDatabase::loadDefinitions(loaded, definitionsHandle);

    for(UDA_VFXEffectDefinition* definition : loaded){
        if(!definition->effectTag.IsValid()){
            UE_LOG(LogAwakenVFX, Error, TEXT("[%s] definition %s has no effectTag. Skipped."), *getRoleName(), *definition->GetName());
            continue;
        }

        if(definitions.Contains(definition->effectTag)){
            UE_LOG(LogAwakenVFX, Error, TEXT("[%s] duplicate effectTag %s in %s. Skipped."), *getRoleName(), *definition->effectTag.ToString(), *definition->GetName());
            continue;
        }

        definitions.Add(definition->effectTag, definition);

        for(const FS_VFXCosmeticTrigger& trigger : definition->cosmeticTriggers){
            if(trigger.eventTag.IsValid()){
                cosmeticIndex.AddUnique(trigger.eventTag, TWeakObjectPtr<UDA_VFXEffectDefinition>(definition));
            }
        }
    }

    UE_LOG(LogAwakenVFX, Log, TEXT("[%s] %d effect definitions registered."), *getRoleName(), definitions.Num());
}
