#include "BuildingFramework/BlueprintSiteActor.h"
#include "GameFrameworkClassTable/AwakenNetWake.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

ABlueprintSiteActor::ABlueprintSiteActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(false);
    root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(root);
    previewMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Preview"));
    previewMesh->SetupAttachment(root);
    // Focusable by Doc B18's trace (interactionChannel, ECC_GameTraceChannel1 by default), blocks nothing else.
    previewMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    previewMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    previewMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);   // B18: "interactables must OVERLAP it"
    previewMesh->SetGenerateOverlapEvents(false);
}

void ABlueprintSiteActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABlueprintSiteActor, siteId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABlueprintSiteActor, definitionId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABlueprintSiteActor, hasSecondTransform, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABlueprintSiteActor, secondTransform, COND_InitialOnly);
    DOREPLIFETIME(ABlueprintSiteActor, stepIndex);
    DOREPLIFETIME(ABlueprintSiteActor, filledSlotKeys);
}

void ABlueprintSiteActor::applyRecord(const FS_BlueprintSiteRecord& record){
    AwakenNet::wakeForWrite(this);   // FIX-5: a deposit changes stepIndex and the filled slots of a dormant site
    siteId = record.siteId;
    definitionId = record.definitionId;
    hasSecondTransform = record.hasSecondTransform;
    secondTransform = record.secondTransform;
    stepIndex = record.stepIndex;
    filledSlotKeys.Reset();
    for(const FS_BlueprintFilledSlot& filled : record.filledSlots){
        filledSlotKeys.Add(UDA_BlueprintDefinition::makeSlotKey(filled.stepIndex, filled.slotIndex));
    }
    if(HasActorBegunPlay()){
        rebuildMeshes();   // the host's own view; clients rebuild in OnRep
    }
}

void ABlueprintSiteActor::BeginPlay(){
    Super::BeginPlay();
    AwakenNet::goDormantSoon(this, UBuildingSettings::get()->pieceCullDistanceCm);   // FIX-4
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->registerSiteView(this);   // a client's preview checks against loaded sites
    }
    if(const UDA_BlueprintDefinition* definition = findDefinition()){
        previewMesh->SetStaticMesh(definition->previewMesh.LoadSynchronous());
        if(UMaterialInterface* material = UBuildingSettings::get()->previewMaterial.LoadSynchronous()){
            previewMesh->SetMaterial(0, material);   // translucent: "the full preview of the finished structure" (3.8)
        }
    }
    rebuildMeshes();
}

void ABlueprintSiteActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->unregisterSiteView(this);
    }
    Super::EndPlay(EndPlayReason);
}

void ABlueprintSiteActor::OnRep_stepIndex(){
    rebuildMeshes();
}

void ABlueprintSiteActor::OnRep_filledSlotKeys(){
    rebuildMeshes();
}

void ABlueprintSiteActor::rebuildMeshes(){
    for(UStaticMeshComponent* component : filledMeshes){
        if(component != nullptr){
            component->DestroyComponent();
        }
    }
    filledMeshes.Reset();
    const UDA_BlueprintDefinition* definition = findDefinition();
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(definition == nullptr || catalog == nullptr){
        return;
    }
    for(const int32 key : filledSlotKeys){
        const FS_BlueprintSlot* slot = definition->findSlot(key / 1000, key % 1000);
        const UDA_BuildingPieceDefinition* piece = slot != nullptr ? catalog->getPiece(slot->pieceDefinitionId) : nullptr;
        if(piece == nullptr){
            continue;
        }
        UStaticMeshComponent* component = NewObject<UStaticMeshComponent>(this);
        component->SetStaticMesh(piece->mesh.LoadSynchronous());
        component->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // a filled slot is drawn; it is not a piece yet
        component->SetupAttachment(root);
        component->RegisterComponent();
        component->SetWorldTransform(definition->getSlotWorldTransform(*slot, GetActorTransform(), secondTransform));
        filledMeshes.Add(component);
    }
}

FGuid ABlueprintSiteActor::getSiteId() const{
    return siteId;
}

FName ABlueprintSiteActor::getDefinitionId() const{
    return definitionId;
}

const UDA_BlueprintDefinition* ABlueprintSiteActor::findDefinition() const{
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    return catalog != nullptr ? catalog->getBlueprint(definitionId) : nullptr;
}

FS_BlueprintRequirement ABlueprintSiteActor::getNextRequirement() const{
    const UDA_BlueprintDefinition* definition = findDefinition();
    return definition != nullptr ? definition->getRequirement(stepIndex, filledSlotKeys) : FS_BlueprintRequirement();
}

FGameplayTag ABlueprintSiteActor::getInteractionTag_Implementation() const{
    return T_Interaction_Deposit;
}

E_InteractionKind ABlueprintSiteActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;   // "press E on the blueprint" (3.8)
}

bool ABlueprintSiteActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(UBuildingSubsystem::toPlayerState(instigator));
    if(inventory == nullptr || !inventory->hasBag()){
        failReason = T_Interaction_FailReason_NotAllowedInState;   // a Bagless player cannot deposit (amendment Q1-Q21)
        return false;
    }
    return true;
}

FS_InteractionPrompt ABlueprintSiteActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Building.Prompt.Deposit");   // a text key (R10 3.3); Doc B17 shows getNextRequirement beside it
    prompt.objectName = definitionId;
    return prompt;
}

void ABlueprintSiteActor::interact_Implementation(AActor* instigator){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    APlayerState* player = UBuildingSubsystem::toPlayerState(instigator);
    if(building == nullptr || player == nullptr){
        return;
    }
    // B18 already checked range, line of sight, state and hands (Interaction.Deposit is allowed while carrying).
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;
    const FS_BuildCommandResult result = building->depositToBlueprint(player, siteId, NAME_None, options);
    if(!result.succeeded()){
        building->notifyRefusal(player, result.failReasonTag);
    }
}

E_InteractionLockPolicy ABlueprintSiteActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;
}

bool ABlueprintSiteActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ABlueprintSiteActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool ABlueprintSiteActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;
}
