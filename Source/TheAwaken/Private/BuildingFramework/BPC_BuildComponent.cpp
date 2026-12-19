#include "BuildingFramework/BPC_BuildComponent.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildPreviewActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UInventoryRequestComponent.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

UBPC_BuildComponent::UBPC_BuildComponent(){
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;   // ticks only in build mode, on the owning client (Doc02 §5)
    SetIsReplicatedByDefault(true);                        // for the RPCs
}

UBPC_BuildComponent* UBPC_BuildComponent::findFor(const APlayerState* player){
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    return pawn != nullptr ? pawn->FindComponentByClass<UBPC_BuildComponent>() : nullptr;
}

APlayerState* UBPC_BuildComponent::getPlayerState() const{
    return UBuildingSubsystem::toPlayerState(GetOwner());
}

bool UBPC_BuildComponent::isLocalOwner() const{
    const APawn* pawn = Cast<APawn>(GetOwner());
    return pawn != nullptr && pawn->IsLocallyControlled();
}

// ---------------------------------------------------------------- input

void UBPC_BuildComponent::bindInput(UInputComponent* playerInputComponent){
    UEnhancedInputComponent* input = Cast<UEnhancedInputComponent>(playerInputComponent);
    const UBuildingSettings* settings = UBuildingSettings::get();
    if(input == nullptr){
        BUILD_LOG(Warning, this, "bindInput: no Enhanced Input component, build input is not bound");
        return;
    }
    // Started only, never Triggered: Triggered fires every frame and would flood the host (the B18 3.4 rule).
    if(UInputAction* action = settings->toggleBuildModeAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::toggleBuildMode);
    }
    if(UInputAction* action = settings->confirmAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::confirmPlacement);
    }
    if(UInputAction* action = settings->cancelAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::cancelAction);
    }
    if(UInputAction* action = settings->rotateAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::onRotateInput);
    }
    if(UInputAction* action = settings->nextPieceAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::selectNext);
    }
    if(UInputAction* action = settings->demolishAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::demolishTarget);
    }
    if(UInputAction* action = settings->repairAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::repairTarget);
    }
}

void UBPC_BuildComponent::onRotateInput(const FInputActionValue& value){
    rotatePreview(value.Get<float>() >= 0.0f ? 1.0f : -1.0f);
}

void UBPC_BuildComponent::setMappingContext(bool active){
    const APawn* pawn = Cast<APawn>(GetOwner());
    const APlayerController* controller = pawn != nullptr ? Cast<APlayerController>(pawn->GetController()) : nullptr;
    const ULocalPlayer* localPlayer = controller != nullptr ? controller->GetLocalPlayer() : nullptr;
    UEnhancedInputLocalPlayerSubsystem* inputSubsystem = localPlayer != nullptr ? localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    UInputMappingContext* context = UBuildingSettings::get()->buildMappingContext.LoadSynchronous();
    if(inputSubsystem == nullptr || context == nullptr){
        return;
    }
    if(active){
        inputSubsystem->AddMappingContext(context, UBuildingSettings::get()->buildMappingPriority);
    }else{
        inputSubsystem->RemoveMappingContext(context);
    }
}

// ---------------------------------------------------------------- build mode

void UBPC_BuildComponent::enterBuildMode(){
    if(buildMode || !isLocalOwner()){
        return;
    }
    const APlayerState* player = getPlayerState();
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    const UInventoryServices* services = UInventoryServices::get(this);
    if(inventory == nullptr || !inventory->hasBag() || (services != nullptr && services->isIncapacitated(player))){
        clientBuildRefused_Implementation(T_Interaction_FailReason_NotAllowedInState);   // a Bagless player cannot build (Doc R01 3.8)
        return;
    }
    buildMode = true;
    if(selectedPieceId.IsNone() && selectedBlueprintId.IsNone()){
        selectNext();
    }
    ensurePreviewActor();
    setMappingContext(true);
    SetComponentTickEnabled(true);
    onBuildModeChanged.Broadcast(true);
}

void UBPC_BuildComponent::exitBuildMode(){
    if(!buildMode){
        return;
    }
    buildMode = false;
    hasBlueprintStart = false;
    if(hasLineStart){
        hasLineStart = false;
        serverCancelLineStart();
    }
    SetComponentTickEnabled(false);
    setMappingContext(false);
    destroyPreviewActor();
    onBuildModeChanged.Broadcast(false);
}

void UBPC_BuildComponent::toggleBuildMode(){
    if(buildMode){
        exitBuildMode();
    }else{
        enterBuildMode();
    }
}

bool UBPC_BuildComponent::isInBuildMode() const{
    return buildMode;
}

TArray<FName> UBPC_BuildComponent::getBuildablePieces() const{
    TArray<FName> result;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(catalog == nullptr || building == nullptr){
        return result;
    }
    for(const TPair<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& piece : catalog->getAllPieces()){
        // A slot-only piece (BD38) never shows here, whatever is unlocked.
        if(piece.Value != nullptr && piece.Value->manuallyBuildable && building->isUnlocked(piece.Value->requiredBlueprintTag)){
            result.Add(piece.Key);
        }
    }
    result.Sort([&catalog](const FName& first, const FName& second){
        const UDA_BuildingPieceDefinition* a = catalog->getPiece(first);
        const UDA_BuildingPieceDefinition* b = catalog->getPiece(second);
        return a->pieceCategory != b->pieceCategory ? a->pieceCategory < b->pieceCategory : first.LexicalLess(second);
    });
    return result;
}

TArray<FName> UBPC_BuildComponent::getBuildableBlueprints() const{
    TArray<FName> result;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(catalog == nullptr || building == nullptr){
        return result;
    }
    for(const TPair<FName, TObjectPtr<UDA_BlueprintDefinition>>& blueprint : catalog->getAllBlueprints()){
        if(blueprint.Value != nullptr && building->isUnlocked(blueprint.Value->requiredBlueprintTag)){
            result.Add(blueprint.Key);
        }
    }
    result.Sort([](const FName& first, const FName& second){
        return first.LexicalLess(second);
    });
    return result;
}

TArray<FS_BuildTierRef> UBPC_BuildComponent::getUnlockedTiers(FName familyId) const{
    TArray<FS_BuildTierRef> result;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(catalog == nullptr || building == nullptr){
        return result;
    }
    for(const FS_BuildTierRef& tier : catalog->getFamilyTiers(familyId)){
        // The unlock test reads the live definition, the same tag placement checks (isUnlocked in requestPlacePiece and
        // requestPlaceBlueprint), not the copy in the tier ref: a stale copy must never let a locked tier reach the UI.
        FGameplayTag requiredTag;
        if(tier.isBlueprint){
            const UDA_BlueprintDefinition* blueprint = catalog->getBlueprint(tier.definitionId);
            if(blueprint == nullptr){
                continue;
            }
            requiredTag = blueprint->requiredBlueprintTag;
        }else{
            const UDA_BuildingPieceDefinition* piece = catalog->getPiece(tier.definitionId);
            // A slot-only piece (BD38) is never a tier the player can pick.
            if(piece == nullptr || !piece->manuallyBuildable){
                continue;
            }
            requiredTag = piece->requiredBlueprintTag;
        }
        if(!building->isUnlocked(requiredTag)){
            continue;
        }
        result.Add(tier);
    }
    return result;
}

TArray<FName> UBPC_BuildComponent::getBuildableFamilies() const{
    TArray<FName> result;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(catalog == nullptr){
        return result;
    }
    for(const FName& familyId : catalog->getAllFamilyIds()){
        if(getUnlockedTiers(familyId).Num() > 0){
            result.Add(familyId);
        }
    }
    result.Sort([](const FName& first, const FName& second){
        return first.LexicalLess(second);
    });
    return result;
}

void UBPC_BuildComponent::selectPiece(FName definitionId){
    selectedPieceId = definitionId;
    selectedBlueprintId = NAME_None;
    hasLineStart = false;
    if(previewActor != nullptr){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        const UDA_BuildingPieceDefinition* piece = catalog != nullptr ? catalog->getPiece(definitionId) : nullptr;
        previewActor->setPreviewMesh(piece != nullptr ? piece->mesh.LoadSynchronous() : nullptr);
    }
}

void UBPC_BuildComponent::selectBlueprint(FName blueprintId){
    selectedBlueprintId = blueprintId;
    selectedPieceId = NAME_None;
    hasLineStart = false;
    hasBlueprintStart = false;
    if(previewActor != nullptr){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(blueprintId) : nullptr;
        previewActor->setPreviewMesh(blueprint != nullptr ? blueprint->previewMesh.LoadSynchronous() : nullptr);
    }
}

void UBPC_BuildComponent::selectNext(){
    TArray<FName> choices = getBuildablePieces();
    const int32 pieceCount = choices.Num();
    choices.Append(getBuildableBlueprints());
    if(choices.Num() == 0){
        return;
    }
    const FName current = selectedPieceId.IsNone() ? selectedBlueprintId : selectedPieceId;
    const int32 next = (choices.IndexOfByKey(current) + 1) % choices.Num();
    if(next < pieceCount){
        selectPiece(choices[next]);
    }else{
        selectBlueprint(choices[next]);
    }
}

void UBPC_BuildComponent::rotatePreview(float steps){
    previewYaw = FRotator::NormalizeAxis(previewYaw + steps * UBuildingSettings::get()->previewYawStep);   // yaw only (BD4)
}

// ---------------------------------------------------------------- the preview (owning client)

void UBPC_BuildComponent::ensurePreviewActor(){
    if(previewActor != nullptr || GetWorld() == nullptr){
        return;
    }
    FActorSpawnParameters parameters;
    parameters.Owner = GetOwner();
    previewActor = GetWorld()->SpawnActor<ABuildPreviewActor>(ABuildPreviewActor::StaticClass(), FTransform::Identity, parameters);
    if(!selectedPieceId.IsNone()){
        selectPiece(selectedPieceId);
    }else if(!selectedBlueprintId.IsNone()){
        selectBlueprint(selectedBlueprintId);
    }
}

void UBPC_BuildComponent::destroyPreviewActor(){
    if(previewActor != nullptr){
        previewActor->Destroy();
        previewActor = nullptr;
    }
}

bool UBPC_BuildComponent::computeAim(FVector& outPoint) const{
    const AActor* owner = GetOwner();
    const UFirstPersonCameraComponent* camera = owner != nullptr ? owner->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
    UWorld* world = GetWorld();
    if(camera == nullptr || world == nullptr){
        return false;
    }
    // Doc B04 3.1: the one aim origin and direction; first person, from the head (B01 0.2).
    const FVector origin = camera->getAimTraceOrigin();
    const FVector end = origin + camera->getAimTraceDirection() * UBuildingSettings::get()->previewTraceDistance;
    FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingPreviewAim), false, owner);
    if(previewActor != nullptr){
        params.AddIgnoredActor(previewActor);
    }
    FHitResult hit;
    outPoint = world->LineTraceSingleByChannel(hit, origin, end, ECC_Visibility, params) ? hit.ImpactPoint : end;
    return true;
}

void UBPC_BuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction){
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if(buildMode && isLocalOwner()){
        updatePreview();
    }
}

void UBPC_BuildComponent::updatePreview(){
    FVector aimPoint;
    if(previewActor == nullptr || !computeAim(aimPoint)){
        return;
    }
    const APawn* pawn = Cast<APawn>(GetOwner());
    const float yaw = (pawn != nullptr ? pawn->GetActorRotation().Yaw : 0.0f) + previewYaw;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BuildingPieceDefinition* piece = catalog != nullptr && !selectedPieceId.IsNone() ? catalog->getPiece(selectedPieceId) : nullptr;
    FVector location = aimPoint;
    if(piece != nullptr && piece->supportBounds.IsValid && !piece->isTwoPoint()){
        location.Z -= piece->supportBounds.Min.Z;   // the piece's bottom rests on the aimed surface
    }
    const FTransform transform(FRotator(0.0f, yaw, 0.0f), location);
    previewActor->SetActorTransform(transform);

    // canPlaceAt is not cheap: run it every previewCheckInterval, not every frame (real time, Doc02 19.4 short timer).
    const double now = GetWorld()->GetRealTimeSeconds();
    if(now - lastCheckSeconds < UBuildingSettings::get()->previewCheckInterval){
        return;
    }
    lastCheckSeconds = now;
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr){
        return;
    }
    if(piece != nullptr){
        previewRequest = FS_BuildPlacementRequest();
        previewRequest.definitionId = selectedPieceId;
        previewRequest.proposedTransform = transform;
        if(piece->isTwoPoint() && hasLineStart){
            previewRequest.proposedTransform = FTransform(lineStart);
            previewRequest.hasSecondTransform = true;
            previewRequest.secondTransform = FTransform(aimPoint);
        }
        previewResult = piece->isTwoPoint() && !hasLineStart ? FS_BuildValidationResult() : building->canPlaceAt(getPlayerState(), previewRequest);
        previewResult.isValid = previewResult.isValid || (piece->isTwoPoint() && !hasLineStart);   // the first point: any piece will do
        previewActor->setValid(previewResult.isValid);
    }else if(const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(selectedBlueprintId) : nullptr){
        previewRequest = FS_BuildPlacementRequest();
        previewRequest.proposedTransform = transform;
        previewResult = FS_BuildValidationResult();
        if(blueprint->isLine && !hasBlueprintStart){
            previewResult.isValid = building->isUnlocked(blueprint->requiredBlueprintTag);   // the first part: checked with the second
            previewActor->setValid(previewResult.isValid);
            return;
        }
        const FTransform first = hasBlueprintStart ? blueprintStart : transform;
        const FGameplayTag reason = building->checkBlueprintSite(*blueprint, first, transform);
        previewResult.isValid = !reason.IsValid() && building->isUnlocked(blueprint->requiredBlueprintTag);
        previewResult.failReasonTag = reason;
        previewActor->setValid(previewResult.isValid);
    }
}

FS_BuildValidationResult UBPC_BuildComponent::getPreviewResult() const{
    return previewResult;
}

ABuildingPieceActor* UBPC_BuildComponent::findTargetedPiece() const{
    const AActor* owner = GetOwner();
    const UFirstPersonCameraComponent* camera = owner != nullptr ? owner->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
    if(camera == nullptr || GetWorld() == nullptr){
        return nullptr;
    }
    const FVector origin = camera->getAimTraceOrigin();
    const FVector end = origin + camera->getAimTraceDirection() * UBuildingSettings::get()->useRange;
    FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingTarget), false, owner);
    FHitResult hit;
    if(GetWorld()->LineTraceSingleByChannel(hit, origin, end, ECC_Visibility, params)){
        return Cast<ABuildingPieceActor>(hit.GetActor());
    }
    return nullptr;
}

// ---------------------------------------------------------------- local actions → requests

void UBPC_BuildComponent::confirmPlacement(){
    if(!buildMode){
        return;
    }
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(!selectedBlueprintId.IsNone()){
        const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(selectedBlueprintId) : nullptr;
        if(blueprint != nullptr && blueprint->isLine && !hasBlueprintStart){
            hasBlueprintStart = true;   // 3.13: "the player places the first part and then the other part"
            blueprintStart = previewRequest.proposedTransform;
            return;
        }
        if(hasBlueprintStart){
            serverPlaceBlueprint(selectedBlueprintId, blueprintStart, true, previewRequest.proposedTransform);
            hasBlueprintStart = false;
        }else{
            serverPlaceBlueprint(selectedBlueprintId, previewRequest.proposedTransform, false, previewRequest.proposedTransform);
        }
        return;
    }
    const UDA_BuildingPieceDefinition* piece = catalog != nullptr ? catalog->getPiece(selectedPieceId) : nullptr;
    if(piece == nullptr){
        return;
    }
    if(piece->isTwoPoint() && !hasLineStart){
        FVector aimPoint;
        if(computeAim(aimPoint)){
            serverFixLineStart(selectedPieceId, aimPoint);   // 3.13: one press with the rope tool fixes the first end
        }
        return;
    }
    // A red preview is still sent: the host's answer is the one the player sees (and the client view may be stale).
    serverPlacePiece(previewRequest);
}

void UBPC_BuildComponent::cancelAction(){
    if(hasBlueprintStart){
        hasBlueprintStart = false;   // only local: nothing was sent
        return;
    }
    if(hasLineStart){
        hasLineStart = false;
        serverCancelLineStart();   // nothing was spent (3.13)
        return;
    }
    exitBuildMode();
}

void UBPC_BuildComponent::demolishTarget(){
    if(ABuildingPieceActor* target = findTargetedPiece()){
        serverDemolishPiece(target->getPieceId());
    }
}

void UBPC_BuildComponent::repairTarget(){
    if(ABuildingPieceActor* target = findTargetedPiece()){
        serverRepairPiece(target->getPieceId());
    }
}

// ---------------------------------------------------------------- host side

bool UBPC_BuildComponent::passGate(){
    APlayerState* player = getPlayerState();
    UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(player);
    if(requests == nullptr){
        clientBuildRefused(T_Interaction_FailReason_NotAllowedInState);
        return false;
    }
    // One rate limit for bag, carry, crafting and building requests (R01's gate). Hands may be full: a carried log is a
    // building material (3.4), so needsHands is false; Downed / Restrained are refused.
    const FGameplayTag reason = requests->gate(false, false);
    if(reason.IsValid()){
        clientBuildRefused(reason);
        return false;
    }
    return true;
}

void UBPC_BuildComponent::serverPlacePiece_Implementation(const FS_BuildPlacementRequest& request){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    FGuid newId;
    const FS_BuildValidationResult result = building->requestPlacePiece(getPlayerState(), request, newId);
    if(!result.isValid){
        clientBuildRefused(result.failReasonTag);   // sent back only to the requester (§12)
    }
}

void UBPC_BuildComponent::serverFixLineStart_Implementation(FName definitionId, FVector_NetQuantize10 point){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->fixLineStart(getPlayerState(), definitionId, point);
    if(result.succeeded()){
        clientLineStartAccepted(point);
    }else{
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverCancelLineStart_Implementation(){
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->cancelLineStart(getPlayerState());
    }
}

void UBPC_BuildComponent::serverDemolishPiece_Implementation(FGuid pieceId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->requestDemolishPiece(getPlayerState(), pieceId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverRepairPiece_Implementation(FGuid pieceId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->requestRepairPiece(getPlayerState(), pieceId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverPlaceBlueprint_Implementation(FName blueprintId, const FTransform& transform, bool hasSecondTransform, const FTransform& secondTransform){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->requestPlaceBlueprint(getPlayerState(), blueprintId, transform, hasSecondTransform, secondTransform);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverCancelBlueprint_Implementation(FGuid siteId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->cancelBlueprint(getPlayerState(), siteId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverDepositToBlueprint_Implementation(FGuid siteId, FName itemId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->depositToBlueprint(getPlayerState(), siteId, itemId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverRequestIntegrityScores_Implementation(const TArray<FGuid>& pieceIds){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const UWorld* world = GetWorld();
    const APawn* pawn = Cast<APawn>(GetOwner());
    if(building == nullptr || world == nullptr || pawn == nullptr || pieceIds.Num() == 0 || pieceIds.Num() > 64){
        return;   // the host validates everything: a malformed request is ignored
    }
    const double now = world->GetTimeSeconds();
    if(lastScoreRequestTime >= 0.0 && now - lastScoreRequestTime < 0.05){
        return;
    }
    lastScoreRequestTime = now;
    const UBuildingSettings* settings = UBuildingSettings::get();
    const float rangeSquared = FMath::Square(settings->placeRange + settings->previewTraceDistance + settings->rangeSlack);
    TArray<FGuid> ids;
    TArray<float> scores;
    for(const FGuid& id : pieceIds){
        const FS_PieceSaveRecord* record = building->findPieceRecord(id);
        if(record == nullptr || FVector::DistSquared(record->transform.GetLocation(), pawn->GetActorLocation()) > rangeSquared){
            continue;   // unknown, or farther than any preview can reach
        }
        ids.Add(id);
        scores.Add(building->getIntegrityScore(id));
    }
    if(ids.Num() > 0){
        clientIntegrityScores(ids, scores);
    }
}

void UBPC_BuildComponent::clientIntegrityScores_Implementation(const TArray<FGuid>& pieceIds, const TArray<float>& scores){
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->receiveClientScores(pieceIds, scores);
    }
}

void UBPC_BuildComponent::serverRefuelLight_Implementation(FGuid pieceId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->refuelLight(getPlayerState(), pieceId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::clientBuildRefused_Implementation(FGameplayTag reason){
    BUILD_LOG(Log, this, "Build refused: %s", *reason.ToString());   // Doc B22 3.6: the same tag the UI uses
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        FS_BuildRejectedMessage message;
        message.failReasonTag = reason;
        building->broadcast(T_Building_Placement_Rejected, message);   // local: Doc B17 tints the preview and shows the text (R10)
    }
}

void UBPC_BuildComponent::clientLineStartAccepted_Implementation(FVector_NetQuantize10 point){
    hasLineStart = true;
    lineStart = point;
}

void UBPC_BuildComponent::EndPlay(const EEndPlayReason::Type EndPlayReason){
    // Death (a new pawn), disconnect, travel: the held first point is discarded (S4-F33) and the preview goes. On a disconnect
    // the PlayerState may already be gone: cancelLineStart also drops starts whose player no longer exists. Downed keeps the
    // pawn, so Doc B02 calls cancelLineStart itself (Appendix C).
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
            building->cancelLineStart(getPlayerState());
        }
    }
    exitBuildMode();
    Super::EndPlay(EndPlayReason);
}
