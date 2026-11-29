#include "ProcessingFramework/ProcessingStationPieceActor.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "GameFramework/Pawn.h"

AProcessingStationPieceActor::AProcessingStationPieceActor(){
    processing = CreateDefaultSubobject<UProcessingComponent>(TEXT("Processing"));
}

UProcessingComponent* AProcessingStationPieceActor::getProcessing() const{
    return processing;
}

FGameplayTag AProcessingStationPieceActor::getInteractionTag_Implementation() const{
    return T_Interaction_Machine;   // Doc B11's tag for machines and stations. Add it to allowedWhileCarrying (PR13.3)
}

E_InteractionKind AProcessingStationPieceActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

bool AProcessingStationPieceActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    // Read-only (B18 3.2). The client checks with what it sees; the host checks again with everything.
    const UProcessingSubsystem* subsystem = UProcessingSubsystem::get(this);
    failReason = subsystem != nullptr ? subsystem->checkStationPress(processing, Cast<APawn>(instigator)) : T_Interaction_FailReason_NotAllowedInState.GetTag();
    return !failReason.IsValid();
}

FS_InteractionPrompt AProcessingStationPieceActor::getPrompt_Implementation(AActor* instigator) const{
    // PLACEHOLDER keys: Doc R10 adds the String Table rows. B18 stamps key, isHold, holdProgress and blockedReason.
    FS_InteractionPrompt prompt;
    const FS_ProcessingJobView view = processing != nullptr ? processing->getJobView() : FS_ProcessingJobView();
    const bool isPlot = processing != nullptr && processing->stationTags.HasTag(T_Station_SoilPlot);
    if(view.completedUnits > 0){
        prompt.verbText = isPlot ? FName(TEXT("Processing.Prompt.Harvest")) : FName(TEXT("Processing.Prompt.Collect"));
    }else{
        prompt.verbText = isPlot ? FName(TEXT("Processing.Prompt.Plant")) : FName(TEXT("Processing.Prompt.Insert"));
    }
    prompt.objectName = getDefinitionId();
    return prompt;
}

void AProcessingStationPieceActor::interact_Implementation(AActor* instigator){
    // Host only (B18). check 6 already ran canInteract; this is the safety net for a change in the same frame.
    APawn* pawn = Cast<APawn>(instigator);
    UProcessingSubsystem* subsystem = UProcessingSubsystem::get(this);
    if(subsystem == nullptr || pawn == nullptr){
        return;
    }
    const FS_ProcessingResult result = subsystem->handleStationPress(processing, pawn);
    if(!result.succeeded()){
        if(UInteractionComponent* interaction = pawn->FindComponentByClass<UInteractionComponent>()){
            interaction->clientInteractRefused(this, result.failReason);
        }
    }
}

E_InteractionLockPolicy AProcessingStationPieceActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // a press, served in order (PD15)
}

bool AProcessingStationPieceActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 AProcessingStationPieceActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool AProcessingStationPieceActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;   // a station is shared: anyone may collect (PD15)
}
