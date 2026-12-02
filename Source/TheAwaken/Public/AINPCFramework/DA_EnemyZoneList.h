// Public/AINPCFramework/DA_EnemyZoneList.h
// PROPOSED (guide, problem 29). One list per map, baked in the editor by Awaken.AI.BuildZoneList. The zone records are seeded from it at world
// start, so they never depend on which World Partition cells are loaded. Primary asset type EnemyZoneList.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_EnemyZoneList.generated.h"

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_EnemyZoneListRow{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName zoneId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform boxTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector boxExtent = FVector::ZeroVector;
    // The npcIds of the placed AI characters that belong to this zone.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FGuid> placedResidentIds;
    // PROPOSED (guide, problem 46): each placed resident's faction, so seeding on Peaceful can skip the hostile ones without loading them.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FGuid, FGameplayTag> residentFactions;
};

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_EnemyZoneList : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

    // The long package name of the map this list was baked from (UWorld::RemovePIEPrefix of the world's package).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zones") FName mapName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zones") TArray<FS_EnemyZoneListRow> zones;

    const FS_EnemyZoneListRow* findZone(FName zoneId) const;
    // Duplicate zone ids, an empty zone, a resident id in two zones (Step 21 item 2). Each line names the zone.
    void collectProblems(TArray<FString>& errors) const;
};
