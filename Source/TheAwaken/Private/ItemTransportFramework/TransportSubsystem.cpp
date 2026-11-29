#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "ItemTransportFramework/DefaultRideMovement.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

// ---------------------------------------------------------------- lifecycle

UTransportSubsystem* UTransportSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UTransportSubsystem>() : nullptr;
}

bool UTransportSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTransportSubsystem::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    // Building's subsystem first: its two delegates are how Transport hears lines go (TD17).
    UBuildingSubsystem* building = Collection.InitializeDependency<UBuildingSubsystem>();
    if(building != nullptr){
        lineRemovedHandle = building->onLineRemoved.AddUObject(this, &UTransportSubsystem::onLineRemoved);
        linesClearedHandle = building->onLinesCleared.AddUObject(this, &UTransportSubsystem::onLinesCleared);
    }
    loadAllDefinitions();
    ensureRideListeners();
    TRANSPORT_LOG(Log, this, "Transport framework started (%d line type(s))", definitions.Num());
}

void UTransportSubsystem::Deinitialize(){
    damageHandle.Unregister();
    depletedHandle.Unregister();
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(dueTimer);
    }
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->onLineRemoved.Remove(lineRemovedHandle);
        building->onLinesCleared.Remove(linesClearedHandle);
    }
    runtimes.Reset();
    riderLines.Reset();
    Super::Deinitialize();
}

bool UTransportSubsystem::isServer() const{
    const UWorld* world = GetWorld();
    return world != nullptr && world->GetNetMode() != NM_Client;
}

// ---------------------------------------------------------------- definitions

void UTransportSubsystem::loadAllDefinitions(){
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(UDA_TransportLinkDefinition::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerDefinition(Cast<UDA_TransportLinkDefinition>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
}

void UTransportSubsystem::registerDefinition(UDA_TransportLinkDefinition* definition){
    if(definition == nullptr || definition->lineDefinitionId.IsNone()){
        TRANSPORT_LOG(Error, this, "A transport definition without lineDefinitionId was not registered (%s)", *GetNameSafe(definition));
        return;
    }
    if(definitions.Contains(definition->lineDefinitionId)){
        TRANSPORT_LOG(Error, this, "Duplicate transport definition %s: %s was not registered", *definition->lineDefinitionId.ToString(), *definition->GetName());
        return;
    }
    definitions.Add(definition->lineDefinitionId, definition);
}

void UTransportSubsystem::resetDefinitionsForTest(){
    definitions.Reset();
}

const UDA_TransportLinkDefinition* UTransportSubsystem::getDefinition(FName lineDefinitionId) const{
    const TObjectPtr<UDA_TransportLinkDefinition>* found = definitions.Find(lineDefinitionId);
    return found != nullptr ? found->Get() : nullptr;
}

void UTransportSubsystem::validateDefinitions(TArray<FString>& outErrors) const{
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(catalog == nullptr){
        outErrors.Add(TEXT("Transport: no building catalog, nothing can be checked"));
        return;
    }
    for(const TPair<FName, TObjectPtr<UDA_TransportLinkDefinition>>& pair : definitions){
        const UDA_TransportLinkDefinition* definition = pair.Value;
        const UDA_BuildingPieceDefinition* piece = catalog->getPiece(pair.Key);
        if(definition == nullptr){
            continue;
        }
        if(piece == nullptr || !piece->isTwoPoint()){
            outErrors.Add(FString::Printf(TEXT("transport %s: there is no TwoPoint B01 piece with that id (TD2)"), *pair.Key.ToString()));
            continue;
        }
        if(!FMath::IsNearlyEqual(piece->maxLineDistance, definition->maxDistance, 1.0f)){
            outErrors.Add(FString::Printf(TEXT("transport %s: maxDistance %.0f differs from the B01 piece's maxLineDistance %.0f (TD2)"), *pair.Key.ToString(), definition->maxDistance, piece->maxLineDistance));
        }
        UClass* actorClass = piece->lineActorClass.LoadSynchronous();
        if(actorClass == nullptr || !actorClass->IsChildOf(ATransportLinkActor::StaticClass())){
            outErrors.Add(FString::Printf(TEXT("transport %s: the B01 piece's lineActorClass must be TransportLinkActor or a child (TD1)"), *pair.Key.ToString()));
        }
    }
    for(const TPair<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& pair : catalog->getAllPieces()){
        if(pair.Value != nullptr && pair.Value->isTwoPoint() && !definitions.Contains(pair.Key)){
            outErrors.Add(FString::Printf(TEXT("B01 line piece %s has no transport definition: it would be a line that moves nothing"), *pair.Key.ToString()));
        }
    }
}

// ---------------------------------------------------------------- shape

bool UTransportSubsystem::makeShape(const FGuid& lineId, FName definitionId, const FVector& pointA, const FVector& pointB, const FGuid& endPieceIdA, const FGuid& endPieceIdB, FS_TransportLineShape& outShape) const{
    const UDA_TransportLinkDefinition* definition = getDefinition(definitionId);
    if(definition == nullptr){
        return false;
    }
    outShape.lineId = lineId;
    outShape.definitionId = definitionId;
    outShape.definition = definition;
    outShape.pointA = pointA;
    outShape.pointB = pointB;
    outShape.endPieceIdA = endPieceIdA;
    outShape.endPieceIdB = endPieceIdB;
    outShape.length = FVector::Dist(pointA, pointB);
    outShape.fullDuration = definition->getTraversalDuration(outShape.length);   // 3.1, A104
    outShape.bothWays = FTransportMath::runsBothWays(pointA, pointB, definition->runsBothWays, UTransportSettings::get()->bothWaysHeightMargin);
    outShape.lowerEnd = FTransportMath::getLowerEnd(pointA, pointB);
    return true;
}

bool UTransportSubsystem::describeLine(const FGuid& lineId, FS_TransportLineShape& outShape) const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_LineRecord* record = building != nullptr ? building->findLineRecord(lineId) : nullptr;
    if(record == nullptr){
        return false;
    }
    return makeShape(record->lineId, record->definitionId, record->pointA, record->pointB, record->endPieceIdA, record->endPieceIdB, outShape);
}

// ---------------------------------------------------------------- queries

FS_TransportLinkState UTransportSubsystem::getLinkState(const FGuid& lineId) const{
    FS_TransportLinkState state;
    state.lineId = lineId;
    state.stateTag = T_Transport_State_Idle;
    FS_TransportLineShape shape;
    if(!describeLine(lineId, shape)){
        return state;
    }
    state.definitionId = shape.definitionId;
    state.runsBothWays = shape.bothWays;
    state.lowerEnd = shape.lowerEnd;
    state.length = shape.length;
    state.traversalDuration = shape.fullDuration;
    state.hasStorageA = findEndStorage(shape, E_LineEnd::A) != nullptr;
    state.hasStorageB = findEndStorage(shape, E_LineEnd::B) != nullptr;
    getTraffic(lineId, nullptr, state.packets, state.ride);
    state.direction = directionOf(state.packets, state.ride);
    if(state.packets.Num() > 0 || state.ride.isActive()){
        state.stateTag = T_Transport_State_InTransit;
    }
    return state;
}

E_LineDirection UTransportSubsystem::directionOf(const TArray<FS_TransportPacket>& packets, const FS_TransportRide& ride){
    if(ride.isActive()){
        return ride.getDirection();
    }
    // The lock (S4-F14) keeps every packet on a two-way line going the same way, so the first one says it.
    return packets.Num() > 0 ? packets[0].getDirection() : E_LineDirection::Free;
}

bool UTransportSubsystem::isRiding(const APawn* pawn) const{
    if(pawn == nullptr){
        return false;
    }
    if(isServer()){
        return riderLines.Contains(TWeakObjectPtr<APawn>(const_cast<APawn*>(pawn)));
    }
    const UAbilitySystemComponent* abilitySystem = findAbilitySystem(pawn);
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Transport_State_Riding);
}

int32 UTransportSubsystem::getPacketsInTransitTotal() const{
    int32 total = 0;
    for(const TPair<FGuid, FS_TransportLineRuntime>& pair : runtimes){
        total += pair.Value.packets.Num();
    }
    return total;
}

UInventoryData* UTransportSubsystem::findEndStorage(const FS_TransportLineShape& shape, E_LineEnd end) const{
    const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    const FGuid& pieceId = shape.pieceOf(end);
    if(registry == nullptr || !pieceId.IsValid()){
        return nullptr;
    }
    // TD8: a container piece's inventory id is its piece id (B01 BD13). The data is reachable while unloaded (3.10).
    UInventoryData* storage = registry->findInventory(pieceId);
    if(storage == nullptr || storage->getInventoryType() != E_InventoryType::Container || storage->isDeathBag()){
        return nullptr;   // A110 (XQ-S2-06): a death bag is never a line end
    }
    return storage;
}

FVector UTransportSubsystem::getLandingSpot(const FS_TransportLineShape& shape, E_LineEnd end, const AActor* ignoreActor) const{
    const FVector endPoint = shape.pointOf(end);
    const FVector inward = (shape.pointOf(FTransportMath::otherEnd(end)) - endPoint).GetSafeNormal();
    const float inset = shape.definition != nullptr ? FMath::Min(shape.definition->landingInset, shape.length * 0.5f) : 0.0f;
    const FVector start = endPoint + inward * inset;
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return start;
    }
    FCollisionQueryParams params(SCENE_QUERY_STAT(TransportLanding), false);
    if(ignoreActor != nullptr){
        params.AddIgnoredActor(ignoreActor);   // never land on the line itself
    }
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    FHitResult hit;
    if(world->LineTraceSingleByObjectType(hit, start, start - FVector(0.0f, 0.0f, UTransportSettings::get()->landingTraceDepth), objects, params)){
        return hit.ImpactPoint + FVector(0.0f, 0.0f, 5.0f);
    }
    return start;   // nothing below within the depth: it falls from under the line
}

FVector UTransportSubsystem::getRiderPlacement(const FS_TransportLineShape& shape, E_LineEnd end, const ACharacter* rider, const AActor* ignoreActor) const{
    const float halfHeight = (rider != nullptr && rider->GetCapsuleComponent() != nullptr) ? rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
    return getLandingSpot(shape, end, ignoreActor) + FVector(0.0f, 0.0f, halfHeight + 2.0f);
}

// ---------------------------------------------------------------- the clock (TD3)

double UTransportSubsystem::now() const{
    if(testNow >= 0.0){
        return testNow;
    }
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return 0.0;
    }
    // Synchronised on every client by the engine, so a client computes the same position as the host (3.3).
    const AGameStateBase* gameState = world->GetGameState();
    return gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : world->GetTimeSeconds();
}

void UTransportSubsystem::setTestNow(double newTestNow){
    testNow = newTestNow;
    scheduleNext();
}

void UTransportSubsystem::processDue(){
    processDueAt(now());
}

void UTransportSubsystem::devFinishAll(){
    processDueAt(TNumericLimits<double>::Max());
}

void UTransportSubsystem::scheduleNext(){
    UWorld* world = GetWorld();
    if(world == nullptr || !isServer()){
        return;
    }
    FTimerManager& timers = world->GetTimerManager();
    timers.ClearTimer(dueTimer);
    double earliest = TNumericLimits<double>::Max();
    for(const TPair<FGuid, FS_TransportLineRuntime>& pair : runtimes){
        for(const FS_TransportPacket& packet : pair.Value.packets){
            earliest = FMath::Min(earliest, packet.getArrivalTime());
        }
        if(pair.Value.ride.isActive()){
            earliest = FMath::Min(earliest, pair.Value.ride.getArrivalTime());
        }
    }
    if(earliest == TNumericLimits<double>::Max() || testNow >= 0.0){
        return;   // nothing in transit: no timer at all (§2). A frozen test clock: the test calls processDue.
    }
    const float delay = FMath::Max(0.01f, static_cast<float>(earliest - now()));
    timers.SetTimer(dueTimer, this, &UTransportSubsystem::processDue, delay, false);
}

void UTransportSubsystem::processDueAt(double time){
    if(!isServer()){
        return;
    }
    struct FDue{
        FGuid lineId;
        FGuid packetId;
        bool isRide = false;
    };
    TArray<FDue> due;
    for(const TPair<FGuid, FS_TransportLineRuntime>& pair : runtimes){
        for(const FS_TransportPacket& packet : pair.Value.packets){
            if(packet.getArrivalTime() <= time + 0.001){
                due.Add({pair.Key, packet.packetId, false});
            }
        }
        if(pair.Value.ride.isActive() && pair.Value.ride.getArrivalTime() <= time + 0.001){
            due.Add({pair.Key, FGuid(), true});
        }
    }
    // Each step looks its line up again: a message listener may have changed the map in between.
    for(const FDue& item : due){
        FS_TransportLineRuntime* runtime = runtimes.Find(item.lineId);
        FS_TransportLineShape shape;
        if(runtime == nullptr || !describeLine(item.lineId, shape)){
            discardRuntime(item.lineId);   // a runtime whose record vanished must never linger (it would re-arm the timer)
            continue;
        }
        if(item.isRide){
            if(runtime->ride.isActive()){
                endRide(*runtime, shape, E_RideEndReason::Arrived);
            }
        }else{
            deliverPacket(*runtime, shape, item.packetId);
        }
    }
    pruneIdle();
    scheduleNext();
}

// ---------------------------------------------------------------- the busy-line state

FS_TransportLineRuntime& UTransportSubsystem::findOrAddRuntime(const FGuid& lineId){
    FS_TransportLineRuntime* found = runtimes.Find(lineId);
    if(found != nullptr){
        return *found;
    }
    FS_TransportLineRuntime& added = runtimes.Add(lineId);
    added.lineId = lineId;
    return added;
}

const FS_TransportLineRuntime* UTransportSubsystem::findRuntime(const FGuid& lineId) const{
    return runtimes.Find(lineId);
}

void UTransportSubsystem::getTraffic(const FGuid& lineId, const ATransportLinkActor* line, TArray<FS_TransportPacket>& outPackets, FS_TransportRide& outRide) const{
    if(isServer()){
        const FS_TransportLineRuntime* runtime = findRuntime(lineId);
        outPackets = runtime != nullptr ? runtime->packets : TArray<FS_TransportPacket>();
        outRide = runtime != nullptr ? runtime->ride : FS_TransportRide();
        return;
    }
    outPackets = line != nullptr ? line->getPackets() : TArray<FS_TransportPacket>();
    outRide = line != nullptr ? line->getRide() : FS_TransportRide();
}

void UTransportSubsystem::pruneIdle(){
    for(auto iterator = runtimes.CreateIterator(); iterator; ++iterator){
        if(!iterator->Value.isBusy() && !iterator->Value.usesRegistered){
            iterator.RemoveCurrent();
        }
    }
}

void UTransportSubsystem::afterChange(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape){
    updateUses(runtime, shape);
    syncActor(runtime);
    scheduleNext();
}

void UTransportSubsystem::updateUses(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape){
    const bool isBusy = runtime.isBusy();
    if(isBusy == runtime.usesRegistered){
        return;
    }
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    AActor* user = isBusy ? static_cast<AActor*>(findLineActor(runtime.lineId)) : runtime.useUser.Get();
    if(building != nullptr && user != nullptr){
        for(const FGuid& pieceId : {shape.endPieceIdA, shape.endPieceIdB}){
            ABuildingPieceActor* piece = building->findPieceActor(pieceId);
            if(piece == nullptr){
                continue;   // an end that is gone or not loaded
            }
            if(isBusy){
                piece->registerUse(T_Transport_State_InTransit, user);   // S4-F16: hand demolition of an end is refused, InUse
            }else{
                piece->unregisterUse(T_Transport_State_InTransit, user);
            }
        }
    }else if(isBusy){
        TRANSPORT_LOG(Warning, this, "Line %s is busy but has no loaded actor: its ends are not marked in use", *runtime.lineId.ToString());
    }
    runtime.useUser = user;
    runtime.usesRegistered = isBusy;
}

void UTransportSubsystem::syncActor(const FS_TransportLineRuntime& runtime) const{
    if(ATransportLinkActor* line = findLineActor(runtime.lineId)){
        line->setTransitState(runtime.packets, runtime.ride);
    }
}

ATransportLinkActor* UTransportSubsystem::findLineActor(const FGuid& lineId) const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    return building != nullptr ? Cast<ATransportLinkActor>(building->findLineActor(lineId)) : nullptr;
}

// ---------------------------------------------------------------- shared checks

FGameplayTag UTransportSubsystem::checkPlayerNear(const APawn* pawn, const FVector& point, float range) const{
    if(pawn == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    const APlayerState* player = pawn->GetPlayerState();
    if(services != nullptr && player != nullptr && services->isIncapacitated(player)){
        return T_Interaction_FailReason_NotAllowedInState;   // Downed, Restrained, Arriving, a scene (Doc02 19.6)
    }
    // TEMPORARY eye, the same one Doc B18's host checks use; Doc B04 3.1's stance eye height replaces it in both places.
    if(FVector::Dist(pawn->GetPawnViewLocation(), point) > range){
        return T_Interaction_FailReason_OutOfRange;   // inclusive: exactly the range is allowed (S4-F35)
    }
    return FGameplayTag();
}

FGameplayTag UTransportSubsystem::checkCap(const FS_TransportLineShape& shape, int32 packetsOnLine) const{
    if(shape.definition != nullptr && packetsOnLine >= shape.definition->maxPacketsInTransit){
        return T_Transport_FailReason_CapReached;
    }
    if(isServer() && getPacketsInTransitTotal() >= UTransportSettings::get()->maxPacketsInTransitTotal){
        return T_Transport_FailReason_CapReached;
    }
    return FGameplayTag();
}

int32 UTransportSubsystem::countInTransitTo(const FGuid& lineId, E_LineEnd end, FName itemId) const{
    const FS_TransportLineRuntime* runtime = findRuntime(lineId);
    if(runtime == nullptr){
        return 0;
    }
    int32 total = 0;
    for(const FS_TransportPacket& packet : runtime->packets){
        if(packet.getDestination() != end){
            continue;
        }
        if(const TArray<FS_InventoryEntry>* entries = runtime->cargo.Find(packet.packetId)){
            for(const FS_InventoryEntry& entry : *entries){
                if(entry.itemId == itemId){
                    total += entry.totalQuantity;
                }
            }
        }
    }
    return total;
}

// ---------------------------------------------------------------- helpers

void UTransportSubsystem::spawnLoose(const FS_InventoryEntry& entry, const FVector& location) const{
    const UInventoryServices* services = UInventoryServices::get(this);
    if(services == nullptr || entry.itemId.IsNone() || entry.totalQuantity < 1){
        return;
    }
    // 3.10 ST-06: a line end has no player, so not grantOrDrop. Loose items are never saved (3.9) and follow Doc02 19.7.
    services->spawnLooseItem(nullptr, entry, location);
    TRANSPORT_LOG(Log, this, "%s x%d left loose at %s", *entry.itemId.ToString(), entry.totalQuantity, *location.ToCompactString());
}

void UTransportSubsystem::broadcastPacket(const FGameplayTag& channel, const FS_TransportPacket& packet, E_PacketEndReason reason, const FVector& location) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_TransportPacketMessage message;
    message.lineId = packet.lineId;
    message.packet = packet;
    message.endReason = reason;
    message.location = location;
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);   // server only (TD20)
}

void UTransportSubsystem::broadcastRide(const FGameplayTag& channel, const FGuid& lineId, const FS_TransportRide& ride, E_RideEndReason reason) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_TransportRideMessage message;
    message.lineId = lineId;
    message.rider = ride.rider;
    message.startTime = ride.startTime;
    message.duration = ride.duration;
    message.reason = reason;
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);   // server only (TD20)
}

void UTransportSubsystem::raiseCosmetic(const FGameplayTag& eventTag, const FVector& location, const AActor* instigator) const{
    UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this);
    if(cosmetics == nullptr){
        return;
    }
    FS_CosmeticEvent event;
    event.eventTag = eventTag;
    event.location = location;
    event.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
    event.magnitude = 1.0f;
    cosmetics->raiseCosmeticEvent(event);   // after the result is applied (B21 A.1)
}

UAbilitySystemComponent* UTransportSubsystem::findAbilitySystem(const APawn* pawn){
    if(pawn == nullptr){
        return nullptr;
    }
    // A player's Ability System Component is on the PlayerState (decision D5); AAwakenCharacter answers for it.
    UAbilitySystemComponent* abilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn);
    return abilitySystem != nullptr ? abilitySystem : UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn->GetPlayerState());
}

UObject* UTransportSubsystem::getRideMovement() const{
    const UInventoryServices* services = UInventoryServices::get(this);
    return services != nullptr ? services->getSeam(UBPI_RideMovement::StaticClass()) : nullptr;
}

void UTransportSubsystem::ensureRideListeners(){
    // TD14: the default RopeRide mover, unless Doc R07 (or a test) registered one first. Outer: the game-instance services.
    if(UInventoryServices* services = UInventoryServices::get(this)){
        if(services->getSeam(UBPI_RideMovement::StaticClass()) == nullptr){
            services->registerSeam(UBPI_RideMovement::StaticClass(), NewObject<UDefaultRideMovement>(services));
        }
    }
    // TD16: what ends a ride. Combat raises both messages on the host (R03 7).
    UWorld* world = GetWorld();
    if(damageHandle.IsValid() || world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(world);
    damageHandle = router.RegisterListener(T_Combat_DamageApplied.GetTag(), this, &UTransportSubsystem::onDamageApplied);
    depletedHandle = router.RegisterListener(T_Combat_HPDepleted.GetTag(), this, &UTransportSubsystem::onHealthDepleted);
}
