// Public/GameFrameworkClassTable/BuildingRegistryCarrierComponent.h
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingRegistryCarrierComponent.generated.h"

// Doc02 19.1, B01 3.14: the building registry's carrier on the GameState (shell by Doc B19, filled by the B01 guide).
// The records are host-only state: clients see pieces as replicated actors. Only the material totals of 3.11 replicate.
// UBuildingSubsystem is the API and the logic; nothing else writes these maps.
UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UBuildingRegistryCarrierComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UBuildingRegistryCarrierComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- host only (never replicated, saved by Doc R13 through the subsystem) ----
    UPROPERTY() TMap<FGuid, FS_PieceSaveRecord> pieces;
    UPROPERTY() TMap<FGuid, FS_BlueprintSiteRecord> sites;
    UPROPERTY() TMap<FGuid, FS_LineRecord> lines;
    UPROPERTY() TMap<FGuid, FS_StructureRefundRecord> structures;   // BD37
    UPROPERTY() int64 nextPlacementNumber = 1;

    // Command, host. A placement number is never reused (restore order, Save Point tie-break).
    int64 takePlacementNumber(){
        return nextPlacementNumber++;
    }

    // ---- replicated to everyone (3.11) ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FS_BuildMaterialCost> getRemainingMaterials() const;
    // Command, host.
    void setRemainingMaterials(const TArray<FS_BuildMaterialCost>& totals);
    // Raised on every machine when the totals change (the widget of 3.11 listens).
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Building") FD_BuildTotalsChanged onTotalsChanged;

protected:
    UPROPERTY(ReplicatedUsing = OnRep_remainingMaterials) TArray<FS_BuildMaterialCost> remainingMaterials;

    UFUNCTION()
    void OnRep_remainingMaterials();
};
