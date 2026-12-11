#include "ProcessingFramework/ProcessingComponent.h"
#include "GameFrameworkClassTable/AwakenNetWake.h"   // FIX-5
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Net/UnrealNetwork.h"

UProcessingComponent::UProcessingComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UProcessingComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UProcessingComponent, jobView);
}

void UProcessingComponent::BeginPlay(){
    Super::BeginPlay();
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        if(UProcessingSubsystem* processing = UProcessingSubsystem::get(this)){
            processing->onStationLoaded(this);   // a restored or streamed-in station gets its job view and its uses
        }
    }
}

void UProcessingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        if(UProcessingSubsystem* processing = UProcessingSubsystem::get(this)){
            processing->onStationUnloaded(this);   // the record stays (3.5)
        }
    }
    Super::EndPlay(EndPlayReason);
}

UProcessingComponent* UProcessingComponent::findOn(const AActor* actor){
    return actor != nullptr ? actor->FindComponentByClass<UProcessingComponent>() : nullptr;
}

FGuid UProcessingComponent::getStationId() const{
    if(const ABuildingPieceActor* piece = Cast<ABuildingPieceActor>(GetOwner())){
        return piece->getPieceId();   // set from the record before BeginPlay (B01 BU4)
    }
    return stationId;
}

FS_ProcessingProgress UProcessingComponent::getJobProgress() const{
    const UProcessingSubsystem* processing = UProcessingSubsystem::get(this);
    return processing != nullptr ? processing->makeProgress(jobView, processing->now()) : FS_ProcessingProgress();
}

FS_ProcessingJobView UProcessingComponent::getJobView() const{
    return jobView;
}

void UProcessingComponent::setJobView(const FS_ProcessingJobView& newView){
    AwakenNet::wakeForWrite(this, true);   // FIX-5: the station's piece may be asleep; a late start time shows a wrong bar, so send it now
    jobView = newView;
    onJobChanged.Broadcast(this);
}

void UProcessingComponent::OnRep_jobView(const FS_ProcessingJobView& previousView){
    raiseLocalChanges(previousView);
    onJobChanged.Broadcast(this);
}

void UProcessingComponent::raiseLocalChanges(const FS_ProcessingJobView& previousView) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_ProcessingJobMessage message;
    message.recipeId = jobView.recipeId;
    message.hostActor = GetOwner();
    message.stationId = getStationId();
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(world);
    if(previousView.recipeId.IsNone() && !jobView.recipeId.IsNone()){
        router.BroadcastMessage(T_Processing_JobStarted, message);
    }
    const bool becameReady = jobView.stateTag == T_Processing_State_Ready && previousView.stateTag != T_Processing_State_Ready;
    if(!jobView.recipeId.IsNone() && (becameReady || jobView.completedUnits > previousView.completedUnits)){
        router.BroadcastMessage(T_Processing_JobReady, message);
    }
    if(jobView.stateTag == T_Processing_State_Paused && previousView.stateTag != T_Processing_State_Paused){
        message.reasonTag = jobView.pauseReasonTag;   // 3.3: "fire went out, needs refueling" (UI), no notice (A106 S3-F11)
        router.BroadcastMessage(T_Processing_JobInterrupted, message);
    }
}
