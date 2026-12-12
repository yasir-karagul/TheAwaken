#include "BuildingFramework/BuildingSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "BuildingFramework/BPC_BuildComponent.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CraftingFramework/UCraftingStationComponent.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UContainerComponent.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "SaveFramework/SavePoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UBuildingSubsystem* UBuildingSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UBuildingSubsystem>() : nullptr;
}

bool UBuildingSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBuildingSubsystem::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    BUILD_LOG(Log, this, "Building framework started");
}

void UBuildingSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    // D7: debris is drawn locally on every machine from the collapse cosmetic event (the object form of RegisterListener: no raw this).
    if(UGameInstance* gameInstance = inWorld.GetGameInstance()){
        if(UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>()){
            cosmeticListener = router->RegisterListener(T_Cosmetic_Received.GetTag(), this, &UBuildingSubsystem::onCosmeticReceived);
        }
    }
}

void UBuildingSubsystem::Deinitialize(){
    cosmeticListener.Unregister();
    takedownQueue.Reset();
    graph.reset();
    pieceBoxes.Reset();
    index.Reset();
    indexCellsOf.Reset();
    pieceViews.Reset();
    keepOutSources.Reset();
    if(integrityTicker.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(integrityTicker);
        integrityTicker.Reset();
    }
    Super::Deinitialize();
}

bool UBuildingSubsystem::isServer() const{
    return UBFL_Inventory::isServerWorld(this);
}

UBuildingRegistryCarrierComponent* UBuildingSubsystem::getCarrier() const{
    if(cachedCarrier.IsValid()){
        return cachedCarrier.Get();
    }
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    UBuildingRegistryCarrierComponent* carrier = gameState != nullptr ? gameState->FindComponentByClass<UBuildingRegistryCarrierComponent>() : nullptr;
    if(carrier == nullptr){
        if(gameState == nullptr && (world == nullptr || !world->HasBegunPlay())){
            return nullptr;   // too early: the real GameState is not spawned yet. Never split the records over two carriers.
        }
        // Automation worlds have no AAwakenGameState: keep the records in a private carrier (BD1). It does not replicate.
        if(fallbackCarrier == nullptr){
            fallbackCarrier = NewObject<UBuildingRegistryCarrierComponent>(const_cast<UBuildingSubsystem*>(this));
        }
        return fallbackCarrier;
    }
    cachedCarrier = carrier;
    return carrier;
}

const UDA_BuildingPieceDefinition* UBuildingSubsystem::getPieceDefinition(FName pieceId) const{
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    return catalog != nullptr ? catalog->getPiece(pieceId) : nullptr;
}

const FS_PieceSaveRecord* UBuildingSubsystem::findPieceRecord(const FGuid& pieceId) const{
    const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    return carrier != nullptr ? carrier->pieces.Find(pieceId) : nullptr;
}

FS_PieceSaveRecord* UBuildingSubsystem::findPieceRecordMutable(const FGuid& pieceId){
    UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    return carrier != nullptr ? carrier->pieces.Find(pieceId) : nullptr;
}

ABuildingPieceActor* UBuildingSubsystem::findPieceActor(const FGuid& pieceId) const{
    const TWeakObjectPtr<ABuildingPieceActor>* found = pieceViews.Find(pieceId);
    return found != nullptr ? found->Get() : nullptr;
}

float UBuildingSubsystem::getIntegrityScore(const FGuid& pieceId) const{
    if(isServer()){
        const FS_BuildingSupportNode* node = graph.find(pieceId);
        return node != nullptr ? node->score : 0.0f;
    }
    // D8: a client has no replicated score. It uses the host's last answer (fresh for a few seconds) and asks for a new one; until the answer
    // comes (about one ping, accepted by the designer) the preview estimates from the replicated state. Placement is still checked by the host.
    const ABuildingPieceActor* actor = findPieceActor(pieceId);
    if(actor == nullptr){
        return 0.0f;
    }
    const UWorld* world = GetWorld();
    const double now = world != nullptr ? world->GetTimeSeconds() : 0.0;
    if(const FClientScore* cached = clientScores.Find(pieceId)){
        if(now - cached->time <= 2.0){
            return cached->score;
        }
    }
    pendingScoreRequests.Add(pieceId);
    if(!scoreRequestQueued && world != nullptr){
        scoreRequestQueued = true;
        const TWeakObjectPtr<const UBuildingSubsystem> weakThis(this);
        GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([weakThis](){
            if(const UBuildingSubsystem* self = weakThis.Get()){
                self->sendPendingScoreRequests();
            }
        }));
    }
    const UDA_BuildingPieceDefinition* definition = actor->findDefinition();
    if(const FClientScore* stale = clientScores.Find(pieceId)){
        return stale->score;   // an older answer is a better guess than the state alone
    }
    return actor->getIntegrityState() == E_PieceIntegrityState::Stable ? 100.0f
        : (definition != nullptr ? definition->collapseThreshold + definition->integrityFalloffPerHop : 0.0f);
}

void UBuildingSubsystem::sendPendingScoreRequests() const{
    scoreRequestQueued = false;
    if(pendingScoreRequests.IsEmpty()){
        return;
    }
    const UWorld* world = GetWorld();
    const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
    const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
    UBPC_BuildComponent* build = pawn != nullptr ? pawn->FindComponentByClass<UBPC_BuildComponent>() : nullptr;
    if(build != nullptr){
        TArray<FGuid> ids = pendingScoreRequests.Array();
        if(ids.Num() > 64){
            ids.SetNum(64);   // the host refuses more; the rest is asked for on a later frame
        }
        build->serverRequestIntegrityScores(ids);
    }
    pendingScoreRequests.Reset();
}

void UBuildingSubsystem::receiveClientScores(const TArray<FGuid>& pieceIds, const TArray<float>& scores){
    const double now = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0;
    for(int32 scoreIndex = 0; scoreIndex < pieceIds.Num() && scoreIndex < scores.Num(); scoreIndex++){
        FClientScore& entry = clientScores.FindOrAdd(pieceIds[scoreIndex]);
        entry.score = scores[scoreIndex];
        entry.time = now;
    }
}

void UBuildingSubsystem::forgetClientScore(const FGuid& pieceId){
    clientScores.Remove(pieceId);
}

const FBuildingSupportGraph& UBuildingSubsystem::getGraph() const{
    return graph;
}

int32 UBuildingSubsystem::getPieceCount() const{
    const UBuildingRegistryCarrierComponent* carrier = getCarrier();
    return carrier != nullptr ? carrier->pieces.Num() : 0;
}

FS_BuildingBox UBuildingSubsystem::makePieceBox(const UDA_BuildingPieceDefinition& definition, const FTransform& transform){
    return FBuildingGeometry::makeBox(transform, definition.supportBounds);
}

// ---------------------------------------------------------------- index

FIntVector UBuildingSubsystem::cellOf(const FVector& location) const{
    const float cellSize = UBuildingSettings::get()->indexCellSize;
    return FIntVector(FMath::FloorToInt32(location.X / cellSize), FMath::FloorToInt32(location.Y / cellSize), FMath::FloorToInt32(location.Z / cellSize));
}

void UBuildingSubsystem::addToIndex(const FGuid& id, const FS_BuildingBox& box){
    removeFromIndex(id);
    const FBox bounds = box.getAxisAlignedBounds();
    const FIntVector minCell = cellOf(bounds.Min);
    const FIntVector maxCell = cellOf(bounds.Max);
    TArray<FIntVector>& cells = indexCellsOf.Add(id);
    for(int32 x = minCell.X; x <= maxCell.X; x++){
        for(int32 y = minCell.Y; y <= maxCell.Y; y++){
            for(int32 z = minCell.Z; z <= maxCell.Z; z++){
                const FIntVector cell(x, y, z);
                index.FindOrAdd(cell).AddUnique(id);
                cells.Add(cell);
            }
        }
    }
    pieceBoxes.Add(id, box);
}

void UBuildingSubsystem::removeFromIndex(const FGuid& id){
    const TArray<FIntVector>* cells = indexCellsOf.Find(id);
    if(cells != nullptr){
        for(const FIntVector& cell : *cells){
            if(TArray<FGuid>* ids = index.Find(cell)){
                ids->Remove(id);
                if(ids->Num() == 0){
                    index.Remove(cell);
                }
            }
        }
        indexCellsOf.Remove(id);
    }
    pieceBoxes.Remove(id);
}

bool UBuildingSubsystem::hasPlayerBasePieceWithin(const FVector& location, float radiusCm) const{
    TArray<FGuid> candidates;
    queryIndex(FBox::BuildAABB(location, FVector(radiusCm)), candidates);
    const float radiusSquared = FMath::Square(radiusCm);
    for(const FGuid& id : candidates){
        const FS_PieceSaveRecord* record = findPieceRecord(id);
        const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
        if(definition != nullptr && definition->countsAsPlayerBase
            && FVector::DistSquared(record->transform.GetLocation(), location) <= radiusSquared){
            return true;
        }
    }
    return false;
}

void UBuildingSubsystem::queryIndex(const FBox& bounds, TArray<FGuid>& outIds) const{
    const FIntVector minCell = cellOf(bounds.Min);
    const FIntVector maxCell = cellOf(bounds.Max);
    for(int32 x = minCell.X; x <= maxCell.X; x++){
        for(int32 y = minCell.Y; y <= maxCell.Y; y++){
            for(int32 z = minCell.Z; z <= maxCell.Z; z++){
                if(const TArray<FGuid>* ids = index.Find(FIntVector(x, y, z))){
                    for(const FGuid& id : *ids){
                        outIds.AddUnique(id);
                    }
                }
            }
        }
    }
}

void UBuildingSubsystem::gatherNeighbours(const FS_BuildingBox& box, float padding, TArray<FS_BuildingNeighbour>& outNeighbours) const{
    TArray<FGuid> candidates;
    queryIndex(box.getAxisAlignedBounds().ExpandBy(padding), candidates);
    const bool onServer = isServer();
    for(const FGuid& id : candidates){
        const FS_BuildingBox* otherBox = pieceBoxes.Find(id);
        if(otherBox == nullptr || !FBuildingGeometry::intersects(box, *otherBox, padding)){
            continue;
        }
        const UDA_BuildingPieceDefinition* definition = nullptr;
        if(onServer){
            const FS_PieceSaveRecord* record = findPieceRecord(id);
            definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
        }else if(const ABuildingPieceActor* actor = findPieceActor(id)){
            definition = actor->findDefinition();
        }
        if(definition == nullptr){
            continue;
        }
        FS_BuildingNeighbour neighbour;
        neighbour.id = id;
        neighbour.box = *otherBox;
        neighbour.providesSupport = definition->providesSupport;
        neighbour.canHangBelow = definition->canHangBelow;
        neighbour.score = getIntegrityScore(id);
        outNeighbours.Add(neighbour);
    }
}

// ---------------------------------------------------------------- records and graph (host)

FS_BuildingSupportNode UBuildingSubsystem::makeNode(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition) const{
    FS_BuildingSupportNode node;
    node.id = record.pieceId;
    node.isAnchor = record.isAnchor || record.restsOnGround;   // BD35: resting on terrain means fully supported (3.12)
    node.providesSupport = definition.providesSupport;
    node.falloff = definition.integrityFalloffPerHop;
    node.collapseThreshold = definition.collapseThreshold;
    return node;
}

void UBuildingSubsystem::registerPieceRecord(const FS_PieceSaveRecord& record){
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    if(definition == nullptr || carrier == nullptr){
        BUILD_LOG(Warning, this, "Piece %s skipped: unknown definition %s", *record.pieceId.ToString(), *record.definitionId.ToString());
        return;
    }
    carrier->pieces.Add(record.pieceId, record);
    addToIndex(record.pieceId, makePieceBox(*definition, record.transform));
    graph.addNode(makeNode(record, *definition));
    connectEdges(record.pieceId);
    restoredOrBuilt = true;
}

void UBuildingSubsystem::unregisterPieceRecord(const FGuid& pieceId){
    if(UBuildingRegistryCarrierComponent* carrier = getCarrier()){
        carrier->pieces.Remove(pieceId);
    }
    removeFromIndex(pieceId);
}

void UBuildingSubsystem::connectEdges(const FGuid& pieceId){
    const FS_BuildingBox* box = pieceBoxes.Find(pieceId);
    const FS_PieceSaveRecord* record = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(box == nullptr || definition == nullptr){
        return;
    }
    const UBuildingSettings* settings = UBuildingSettings::get();
    TArray<FS_BuildingNeighbour> neighbours;
    gatherNeighbours(*box, settings->contactTolerance, neighbours);
    for(const FS_BuildingNeighbour& neighbour : neighbours){
        if(neighbour.id == pieceId){
            continue;
        }
        if(FBuildingGeometry::canSupport(neighbour.box, neighbour.providesSupport, *box, definition->canHangBelow, settings->supportVerticalTolerance)){
            graph.addEdge(neighbour.id, pieceId);
        }
        if(FBuildingGeometry::canSupport(*box, definition->providesSupport, neighbour.box, neighbour.canHangBelow, settings->supportVerticalTolerance)){
            graph.addEdge(pieceId, neighbour.id);
        }
    }
}

E_PieceIntegrityState UBuildingSubsystem::stateForScore(const UDA_BuildingPieceDefinition& definition, float score) const{
    return score < definition.strainedThreshold ? E_PieceIntegrityState::Strained : E_PieceIntegrityState::Stable;
}

void UBuildingSubsystem::syncIntegrityToActor(const FGuid& pieceId){
    ABuildingPieceActor* actor = findPieceActor(pieceId);
    const FS_BuildingSupportNode* node = graph.find(pieceId);
    const UDA_BuildingPieceDefinition* definition = actor != nullptr ? actor->findDefinition() : nullptr;
    if(actor == nullptr || node == nullptr || definition == nullptr){
        return;
    }
    actor->setIntegrity(node->score, stateForScore(*definition, node->score));
}

// ---------------------------------------------------------------- views

bool UBuildingSubsystem::isAreaLoaded(const FVector& location) const{
    return true;   // TEMPORARY (BD25): replace with the World Partition query of Doc02 18.1 when it exists
}

ABuildingPieceActor* UBuildingSubsystem::spawnViewFor(const FS_PieceSaveRecord& record){
    UWorld* world = GetWorld();
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
    if(world == nullptr || definition == nullptr || !isAreaLoaded(record.transform.GetLocation())){
        return nullptr;
    }
    removeView(record.pieceId);
    UClass* actorClass = definition->pieceActorClass.LoadSynchronous();
    if(actorClass == nullptr){
        actorClass = ABuildingPieceActor::StaticClass();
    }
    ABuildingPieceActor* actor = world->SpawnActorDeferred<ABuildingPieceActor>(actorClass, record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(actor == nullptr){
        return nullptr;
    }
    const FS_BuildingSupportNode* node = graph.find(record.pieceId);
    const float score = node != nullptr ? node->score : 0.0f;
    actor->initializeFromRecord(record, score, stateForScore(*definition, score));
    // BD13: a container's contents are found again by the piece id (Doc02 19.3 kind 2), so set it before its BeginPlay.
    if(UContainerComponent* container = actor->FindComponentByClass<UContainerComponent>()){
        container->containerId = record.pieceId;
    }
    actor->FinishSpawning(record.transform);
    if(UCraftingStationComponent* station = UCraftingStationComponent::findOn(actor)){
        station->setStationId(record.pieceId);   // Doc R02: "Building's id is kept"
    }
    if(UClass* companionClass = definition->companionActorClass.LoadSynchronous()){
        AActor* companion = world->SpawnActorDeferred<AActor>(companionClass, record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(ASavePoint* savePoint = Cast<ASavePoint>(companion)){
            savePoint->savePointId = record.pieceId;           // Doc R13: "read from the Building record"
            savePoint->placementOrder = record.placementNumber;
        }
        if(companion != nullptr){
            companion->FinishSpawning(record.transform);
            companion->AttachToActor(actor, FAttachmentTransformRules::KeepWorldTransform);
            actor->setCompanion(companion);
        }
    }
    pieceViews.Add(record.pieceId, actor);
    return actor;
}

void UBuildingSubsystem::removeView(const FGuid& pieceId){
    TWeakObjectPtr<ABuildingPieceActor> actor;
    if(pieceViews.RemoveAndCopyValue(pieceId, actor) && actor.IsValid()){
        actor->Destroy();
    }
}

void UBuildingSubsystem::registerClientView(ABuildingPieceActor* actor){
    const UDA_BuildingPieceDefinition* definition = actor != nullptr ? actor->findDefinition() : nullptr;
    if(definition == nullptr || isServer()){
        return;   // the host indexes records, never actors
    }
    pieceViews.Add(actor->getPieceId(), actor);
    addToIndex(actor->getPieceId(), makePieceBox(*definition, actor->GetActorTransform()));
}

void UBuildingSubsystem::unregisterClientView(ABuildingPieceActor* actor){
    if(actor == nullptr || isServer()){
        return;
    }
    pieceViews.Remove(actor->getPieceId());
    removeFromIndex(actor->getPieceId());
}

// ---------------------------------------------------------------- keep-out, messages, helpers

void UBuildingSubsystem::registerKeepOut(UObject* source){
    keepOutSources.AddUnique(source);
}

void UBuildingSubsystem::unregisterKeepOut(UObject* source){
    keepOutSources.Remove(source);
}

void UBuildingSubsystem::raiseCosmetic(const FGameplayTag& eventTag, const FVector& location, AActor* instigator) const{
    // B21's own raise function (no IBPI_CosmeticEventSink exists, as for R05, B07 and R02). Raised on the host only.
    UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this);
    if(cosmetics == nullptr || !eventTag.IsValid()){
        return;
    }
    FS_CosmeticEvent event;
    event.eventTag = eventTag;
    event.location = location;
    event.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
    event.magnitude = 1.0f;
    cosmetics->raiseCosmeticEvent(event);
}

APlayerState* UBuildingSubsystem::toPlayerState(const AActor* requester){
    if(requester == nullptr){
        return nullptr;
    }
    if(const APlayerState* player = Cast<APlayerState>(requester)){
        return const_cast<APlayerState*>(player);
    }
    if(const APawn* pawn = Cast<APawn>(requester)){
        return pawn->GetPlayerState();
    }
    if(const AController* controller = Cast<AController>(requester)){
        return controller->PlayerState;
    }
    return nullptr;
}

FGuid UBuildingSubsystem::getCharacterIdOf(const APlayerState* player){
    const UPlayerInventoryComponent* inventory = player != nullptr ? UPlayerInventoryComponent::findFor(player) : nullptr;
    return inventory != nullptr ? inventory->getCharacterId() : FGuid();
}

void UBuildingSubsystem::writeObjectState(const FGuid& pieceId, int32 newState){
    if(FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId)){
        record->objectState = newState;
    }
}
