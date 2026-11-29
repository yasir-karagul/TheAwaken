#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ProcessingFramework/01Structs/S_ProcessingFramework.h"
#include "ProcessingComponent.generated.h"

// B10 §4.1: the processing station on any station or plot actor (PD3: a Blueprint child of a B01 piece actor carries it).
// The host registry (UProcessingSubsystem) owns the job; this component is its entry point and its replicated view.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UProcessingComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UProcessingComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    static UProcessingComponent* findOn(const AActor* actor);

    // PD2: the owning Building piece's id, or stationId for a station that is not a piece.
    UFUNCTION(BlueprintPure, Category = "Awaken|Processing") FGuid getStationId() const;
    // §4.1 GetJobProgress: current progress and Ready/InProgress/Paused, on any machine, from the view and the game clock.
    UFUNCTION(BlueprintPure, Category = "Awaken|Processing") FS_ProcessingProgress getJobProgress() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Processing") FS_ProcessingJobView getJobView() const;
    // Host, from the subsystem.
    void setJobView(const FS_ProcessingJobView& newView);

    // ---- station data (PD3). Copied into the record when a job starts, so an unloaded station keeps them ----
    // 3.1: what this station satisfies (Station.HeatSource, DryingRack, SoilPlot, Sawmill, Furnace).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (Categories = "Station")) FGameplayTagContainer stationTags;
    // 3.3: a heat source. The OWNING piece must be a B01 light piece; its lit state and fuel gate the job.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") bool requiresLitHost = false;
    // PD9: the most input units a repeat job holds (a furnace's feed).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = "1")) int32 inputCapacity = 10;
    // PD8 (3.4): finished units waiting before a repeat job idles. A single-shot job always holds one.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = "1")) int32 outputCapacity = 10;
    // PD2: ONLY for a station that is not a Building piece (designer-placed, Doc02 19.3 kind 1). Set in the editor.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FGuid stationId;

    // Every machine, after the view changed.
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Processing") FD_ProcessingJobChanged onJobChanged;

protected:
    UFUNCTION()
    void OnRep_jobView(const FS_ProcessingJobView& previousView);

    // PD17: JobStarted, JobReady, JobInterrupted raised on this machine from the change of the view.
    void raiseLocalChanges(const FS_ProcessingJobView& previousView) const;

    UPROPERTY(ReplicatedUsing = OnRep_jobView) FS_ProcessingJobView jobView;
};
