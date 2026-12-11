#include "BuildingFramework/BuildingLightPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "Components/PointLightComponent.h"
#include "Net/UnrealNetwork.h"

ABuildingLightPieceActor::ABuildingLightPieceActor(){
    light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
    light->SetupAttachment(GetRootComponent());
    light->SetVisibility(false);
}

void ABuildingLightPieceActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABuildingLightPieceActor, isLit);
    DOREPLIFETIME(ABuildingLightPieceActor, fuelAtReference);
    DOREPLIFETIME(ABuildingLightPieceActor, referenceGameTime);
}

void ABuildingLightPieceActor::initializeFromRecord(const FS_PieceSaveRecord& record, float integrityScore, E_PieceIntegrityState state){
    Super::initializeFromRecord(record, integrityScore, state);
    isLit = record.isLit;
    fuelAtReference = record.currentFuelRemaining;
    referenceGameTime = record.savedGameTime;
}

void ABuildingLightPieceActor::BeginPlay(){
    Super::BeginPlay();
    applyLightLook();
}

void ABuildingLightPieceActor::applyLightLook(){
    if(const UDA_BuildingPieceDefinition* definition = findDefinition()){
        light->SetAttenuationRadius(definition->lightRadius);
        light->SetIntensity(definition->lightIntensity);
        light->SetLightColor(definition->lightColor);
        light->SetCastShadows(definition->lightCastsShadows);   // FIX-23
    }
    light->SetVisibility(isLit);
}

void ABuildingLightPieceActor::setLightState(bool lit, float fuel, int64 time){
    wakeForChange();
    const bool wasLit = isLit;
    isLit = lit;
    fuelAtReference = fuel;
    referenceGameTime = time;
    light->SetVisibility(isLit);
    if(wasLit != isLit){
        onLightChanged(isLit);   // the host's own flame; clients call it from OnRep. Doc R15 / R09 listen to the message
    }
}

float ABuildingLightPieceActor::getFuelRemainingNow() const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(building == nullptr || definition == nullptr){
        return 0.0f;
    }
    return UBuildingSubsystem::computeFuelRemaining(isLit, definition->requiresFuel, fuelAtReference, referenceGameTime, building->getGameTimeNow());
}

bool ABuildingLightPieceActor::getIsLit() const{
    return isLit;
}

void ABuildingLightPieceActor::OnRep_isLit(bool wasLit){
    light->SetVisibility(isLit);
    if(wasLit == isLit){
        return;
    }
    onLightChanged(isLit);
    // Local on every machine from replicated state (Doc02 19.2): VFX, Audio and Doc B10 on that machine.
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        FS_BuildLightMessage message;
        message.pieceId = getPieceId();
        message.isInfinite = definition != nullptr && definition->isInfiniteLight();
        building->broadcast(isLit ? T_Building_Light_Lit : T_Building_Light_Extinguished, message);
    }
}

void ABuildingLightPieceActor::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const{
    Super::GetOwnedGameplayTags(TagContainer);
    TagContainer.AddTag(isLit ? T_Building_Light_Lit : T_Building_Light_Extinguished);
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition != nullptr){
        TagContainer.AddTag(definition->requiresFuel ? T_Building_Light_Fueled : T_Building_Light_Infinite);
    }
}

FGameplayTag ABuildingLightPieceActor::getInteractionTag_Implementation() const{
    return T_Interaction_FireSource;   // Doc B11's tag for fires and lights
}

E_InteractionKind ABuildingLightPieceActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

bool ABuildingLightPieceActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(!isLit && definition != nullptr && definition->requiresFuel && getFuelRemainingNow() <= 0.0f){
        failReason = T_Building_FailReason_NoFuel;   // the prompt shows why; refuel first
        return false;
    }
    return true;
}

FS_InteractionPrompt ABuildingLightPieceActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = isLit ? TEXT("Building.Prompt.Extinguish") : TEXT("Building.Prompt.Light");   // text keys (R10 3.3)
    prompt.objectName = getDefinitionId();
    return prompt;
}

void ABuildingLightPieceActor::interact_Implementation(AActor* instigator){
    FGameplayTag failReason;
    if(!requestToggle_Implementation(instigator, failReason)){
        if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
            building->notifyRefusal(UBuildingSubsystem::toPlayerState(instigator), failReason);
        }
    }
}

E_InteractionLockPolicy ABuildingLightPieceActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;
}

bool ABuildingLightPieceActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ABuildingLightPieceActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool ABuildingLightPieceActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;
}

bool ABuildingLightPieceActor::getCurrentState_Implementation() const{
    return isLit;
}

bool ABuildingLightPieceActor::requestToggle_Implementation(AActor* instigator, FGameplayTag& failReason){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !HasAuthority()){
        return false;
    }
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;   // Doc B18 already checked range, line of sight and state
    const FS_BuildCommandResult result = building->setLightLit(UBuildingSubsystem::toPlayerState(instigator), getPieceId(), !isLit, options);
    failReason = result.failReasonTag;
    return result.succeeded();
}
