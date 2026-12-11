#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "CraftingFramework/UCraftingStationComponent.h"
#include "InteractionCoreFramework/InteractionLockComponent.h"
#include "ItemInventoryFramework/UContainerComponent.h"
#include "ItemInventoryFramework/UContainerViewComponent.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"

ABuildingPieceActor::ABuildingPieceActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(false);   // a placed piece never moves; its debris is a separate actor (BD19)
    mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(mesh);
    mesh->SetMobility(EComponentMobility::Movable);   // spawned at run time (so not Static); it never moves while placed
}

void ABuildingPieceActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, pieceId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, definitionId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, owningPlayerId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, attachedParentPieceId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, isAnchorPiece, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, placedServerSeconds, COND_InitialOnly);
    DOREPLIFETIME(ABuildingPieceActor, currentDurability);
    DOREPLIFETIME(ABuildingPieceActor, integrityState);
    DOREPLIFETIME(ABuildingPieceActor, objectState);
}

void ABuildingPieceActor::initializeFromRecord(const FS_PieceSaveRecord& record, float integrityScore, E_PieceIntegrityState state){
    pieceId = record.pieceId;
    definitionId = record.definitionId;
    owningPlayerId = record.owningPlayerId;
    attachedParentPieceId = record.parentPieceId;
    isAnchorPiece = record.isAnchor;
    currentDurability = record.currentDurability;
    currentIntegrityScore = integrityScore;
    integrityState = state;
    objectState = record.objectState;
    const AGameStateBase* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState() : nullptr;
    placedServerSeconds = gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : 0.0;
}

void ABuildingPieceActor::setCompanion(AActor* companion){
    companionActor = companion;
}

void ABuildingPieceActor::BeginPlay(){
    Super::BeginPlay();
    applyDefinitionLook();
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition != nullptr && mesh != nullptr){
        mesh->SetCanEverAffectNavigation(definition->affectsNavigation);   // FIX-23
    }
    if(building != nullptr && definition != nullptr && !definition->keepOutExtent.IsNearlyZero()){
        building->registerKeepOut(this);   // on every machine, so the client's preview is red there too
    }
    if(HasAuthority()){
        SetNetCullDistanceSquared(FMath::Square(UBuildingSettings::get()->pieceCullDistanceCm));   // D3 (FIX-4): a long distance, a late base pops
        SetNetUpdateFrequency(UBuildingSettings::get()->pieceNetUpdateFrequency);   // FIX-22 follow-up: 1 Hz; wakeForChange forces the update
        SetMinNetUpdateFrequency(FMath::Min(GetMinNetUpdateFrequency(), GetNetUpdateFrequency()));
        goDormant();
        return;
    }
    if(building != nullptr){
        building->registerClientView(this);
        // BD27: "Changes to placed pieces are raised locally from replicated state" (A89), but a late joiner gets no dust puff per wall.
        const AGameStateBase* gameState = GetWorld()->GetGameState();
        const double now = gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : 0.0;
        if(placedServerSeconds > 0.0 && now - placedServerSeconds <= UBuildingSettings::get()->placedMessageFreshSeconds){
            FS_BuildPieceMessage message;
            message.pieceId = pieceId;
            message.definitionId = definitionId;
            message.owningPlayerId = owningPlayerId;
            message.location = GetActorLocation();
            building->broadcast(T_Building_Piece_Placed, message);
        }
    }
}

void ABuildingPieceActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->unregisterClientView(this);
        building->unregisterKeepOut(this);
    }
    if(HasAuthority() && companionActor.IsValid()){
        companionActor->Destroy();
    }
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(dormancyTimer);
    }
    Super::EndPlay(EndPlayReason);
}

void ABuildingPieceActor::applyDefinitionLook(){
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition == nullptr){
        BUILD_LOG(Warning, this, "Piece actor %s has unknown definition %s", *GetName(), *definitionId.ToString());
        return;
    }
    if(UStaticMesh* loadedMesh = definition->mesh.LoadSynchronous()){
        mesh->SetStaticMesh(loadedMesh);
    }
    if(!isCollapsing()){
        mesh->SetCollisionProfileName(UBuildingSettings::get()->placedCollisionProfile);
    }
}

const UDA_BuildingPieceDefinition* ABuildingPieceActor::findDefinition() const{
    if(!cachedDefinition.IsValid()){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        cachedDefinition = catalog != nullptr ? catalog->getPiece(definitionId) : nullptr;
    }
    return cachedDefinition.Get();
}

FS_BuildingBox ABuildingPieceActor::getSupportBox() const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    return definition != nullptr ? UBuildingSubsystem::makePieceBox(*definition, GetActorTransform()) : FS_BuildingBox();
}

FGuid ABuildingPieceActor::getPieceId() const{
    return pieceId;
}

FName ABuildingPieceActor::getDefinitionId() const{
    return definitionId;
}

E_PieceIntegrityState ABuildingPieceActor::getIntegrityState() const{
    return integrityState;
}

int32 ABuildingPieceActor::getObjectState() const{
    return objectState;
}

bool ABuildingPieceActor::isCollapsing() const{
    return integrityState == E_PieceIntegrityState::Collapsing || integrityState == E_PieceIntegrityState::Collapsed;
}

// ---------------------------------------------------------------- interfaces

E_BuildPieceCategory ABuildingPieceActor::getPieceCategory_Implementation() const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    return definition != nullptr ? definition->pieceCategory : E_BuildPieceCategory::Decoration;
}

const UDA_BuildingPieceDefinition* ABuildingPieceActor::getDefinition_Implementation() const{
    return findDefinition();
}

float ABuildingPieceActor::getCurrentDurability_Implementation() const{
    return currentDurability;
}

void ABuildingPieceActor::applyDamage_Implementation(float amount, FGameplayTag sourceTag){
    if(!HasAuthority()){
        return;   // server only (6.1)
    }
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->damagePiece(pieceId, amount, sourceTag);
    }
}

TArray<FGuid> ABuildingPieceActor::getSupportedBy_Implementation() const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_BuildingSupportNode* node = building != nullptr ? building->getGraph().find(pieceId) : nullptr;
    return node != nullptr ? node->supporters : TArray<FGuid>();
}

TArray<FGuid> ABuildingPieceActor::getSupporting_Implementation() const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_BuildingSupportNode* node = building != nullptr ? building->getGraph().find(pieceId) : nullptr;
    return node != nullptr ? node->supported : TArray<FGuid>();
}

bool ABuildingPieceActor::isAnchor_Implementation() const{
    return isAnchorPiece;
}

float ABuildingPieceActor::getIntegrityScore_Implementation() const{
    return currentIntegrityScore;
}

bool ABuildingPieceActor::isBoxKeptOut_Implementation(FVector boxCenter, FVector boxExtent, float boxYawDegrees) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition == nullptr || definition->keepOutExtent.IsNearlyZero()){
        return false;
    }
    FS_BuildingBox keepOut;
    keepOut.center = GetActorLocation();
    keepOut.extent = definition->keepOutExtent;
    keepOut.yawDegrees = GetActorRotation().Yaw;
    FS_BuildingBox query;
    query.center = boxCenter;
    query.extent = boxExtent;
    query.yawDegrees = boxYawDegrees;
    return FBuildingGeometry::intersects(keepOut, query, 0.0f);
}

void ABuildingPieceActor::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition != nullptr){
        TagContainer.AddTag(definition->getCategoryTag());
        if(definition->countsAsPlayerBase){
            TagContainer.AddTag(T_Building_Flag_PlayerBase);   // read generically by Doc B12 (§1.2, §16: one player side)
        }
    }
    switch(integrityState){
        case E_PieceIntegrityState::Stable:
            TagContainer.AddTag(T_Building_State_Placed);
            break;
        case E_PieceIntegrityState::Strained:
            TagContainer.AddTag(T_Building_State_Strained);
            break;
        case E_PieceIntegrityState::Collapsing:
            TagContainer.AddTag(T_Building_State_Collapsing);
            break;
        case E_PieceIntegrityState::Collapsed:
            TagContainer.AddTag(T_Building_State_Collapsed);
            break;
    }
}

// ---------------------------------------------------------------- host updates

void ABuildingPieceActor::wakeForChange(){
    FlushNetDormancy();   // B01-07: dormant until durability or state changes
    ForceNetUpdate();     // the piece runs at a low net rate (FIX-22 follow-up): send this change now, not at the next 1 Hz slot
    goDormant();
}

void ABuildingPieceActor::goDormant(){
    // A short delay first, so the change reaches every client before the channel sleeps again.
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().SetTimer(dormancyTimer, FTimerDelegate::CreateWeakLambda(this, [this](){
            SetNetDormancy(DORM_DormantAll);
        }), 2.0f, false);
    }
}

void ABuildingPieceActor::setIntegrity(float score, E_PieceIntegrityState state){
    if(FMath::IsNearlyEqual(score, currentIntegrityScore) && state == integrityState){
        return;
    }
    // D8: only a change of state wakes the piece for every guest. A score change alone stays on the host (it used to wake every piece above a
    // changed one in a large base, for every guest).
    if(state != integrityState){
        wakeForChange();
    }
    const E_PieceIntegrityState previous = integrityState;
    currentIntegrityScore = score;
    integrityState = state;
    if(previous != state){
        onIntegrityStateChanged(state);   // the host's own presentation; clients get OnRep
    }
}

void ABuildingPieceActor::setDurability(float value){
    if(FMath::IsNearlyEqual(value, currentDurability)){
        return;
    }
    wakeForChange();
    currentDurability = value;
}

void ABuildingPieceActor::setObjectState(int32 newState){
    if(!HasAuthority() || newState == objectState){
        return;
    }
    wakeForChange();
    objectState = newState;
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->writeObjectState(pieceId, newState);   // header addition below
    }
    onObjectStateChanged(newState);
}

void ABuildingPieceActor::OnRep_currentDurability(){
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building != nullptr && definition != nullptr){
        FS_BuildDurabilityMessage message;
        message.pieceId = pieceId;
        message.newDurability = currentDurability;
        message.maxDurability = definition->maxDurability;
        building->broadcast(T_Building_Piece_DurabilityChanged, message);   // local on every machine (Doc02 19.2)
    }
}

void ABuildingPieceActor::OnRep_integrityState(E_PieceIntegrityState previousState){
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->forgetClientScore(pieceId);   // D8: the state changed, so a cached score from the host is stale
    }
    onIntegrityStateChanged(integrityState);
}

void ABuildingPieceActor::OnRep_objectState(){
    onObjectStateChanged(objectState);
}

// ---------------------------------------------------------------- use registry (BD12)

void ABuildingPieceActor::registerUse(FGameplayTag useTag, AActor* user){
    if(!HasAuthority() || !useTag.IsValid()){
        return;
    }
    uses.RemoveAll([](const FS_PieceUse& use){
        return !use.user.IsValid();
    });
    FS_PieceUse use;
    use.useTag = useTag;
    use.user = user;
    uses.Add(use);
}

void ABuildingPieceActor::unregisterUse(FGameplayTag useTag, AActor* user){
    uses.RemoveAll([&useTag, user](const FS_PieceUse& use){
        return !use.user.IsValid() || (use.useTag == useTag && use.user.Get() == user);
    });
}

void ABuildingPieceActor::setHolding(FGameplayTag holdTag, bool isHolding){
    if(isHolding){
        holdingTags.Add(holdTag);
    }else{
        holdingTags.Remove(holdTag);
    }
}

bool ABuildingPieceActor::findUse(FGameplayTag& outUseTag) const{
    for(const FS_PieceUse& use : uses){
        if(use.user.IsValid()){
            outUseTag = use.useTag;   // a sleeper (R12), a climber (R07), a job (B10), a rider (B09)...
            return true;
        }
    }
    // A grabbed piece, a Save Point hold, an Exclusive station (Doc B18 3.7).
    if(const UInteractionLockComponent* lock = FindComponentByClass<UInteractionLockComponent>()){
        if(lock->isInUse){
            outUseTag = T_Interaction_FailReason_InUse;
            return true;
        }
    }
    if(companionActor.IsValid()){
        if(const UInteractionLockComponent* lock = companionActor->FindComponentByClass<UInteractionLockComponent>()){
            if(lock->isInUse){
                outUseTag = T_Interaction_FailReason_InUse;   // a player holding the key at the Save Point
                return true;
            }
        }
    }
    // An open crafting session (Doc R02).
    if(const UCraftingStationComponent* station = UCraftingStationComponent::findOn(this)){
        if(station->isInUse()){
            outUseTag = T_Interaction_FailReason_InUse;
            return true;
        }
    }
    // An open container screen (Doc R01): any player viewing this container.
    if(FindComponentByClass<UContainerComponent>() != nullptr){
        if(const AGameStateBase* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState() : nullptr){
            for(const APlayerState* player : gameState->PlayerArray){
                const UContainerViewComponent* view = UContainerViewComponent::findFor(player);
                if(view != nullptr && view->getViewedContainerId() == pieceId){
                    outUseTag = T_Interaction_FailReason_InUse;
                    return true;
                }
            }
        }
    }
    return false;
}

bool ABuildingPieceActor::holdsItems() const{
    if(holdingTags.Num() > 0){
        return true;   // a station's fuel or products (Doc B10) via setHolding
    }
    const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    const UInventoryData* contents = registry != nullptr ? registry->findInventory(pieceId) : nullptr;
    return contents != nullptr && !contents->isEmpty();
}

bool ABuildingPieceActor::getClimbRoute(FVector& bottom, FVector& top, FVector& facing) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition == nullptr || !definition->isClimbable()){
        return false;
    }
    bottom = GetActorTransform().TransformPosition(definition->bottomAnchor);
    top = GetActorTransform().TransformPosition(definition->topAnchor);
    facing = GetActorForwardVector();   // the climbing side is +X of the mesh, where the climb space was checked
    return true;
}
