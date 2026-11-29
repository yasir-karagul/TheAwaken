#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingLineActor.generated.h"

class UStaticMeshComponent;

// B01 3.13: the loaded view of one line record. Building owns placing, checking, building and saving it; Doc B09 owns
// travel, direction and what happens to items on it (B09 subclasses this, or points the definition at its own class).
UCLASS(Blueprintable)
class THEAWAKEN_API ABuildingLineActor : public AActor{
    GENERATED_BODY()

public:
    ABuildingLineActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

    // Host, before FinishSpawning.
    void applyRecord(const FS_LineRecord& record);

    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FGuid getLineId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FName getDefinitionId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FVector getPointA() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FVector getPointB() const;

protected:
    void layoutCable();

    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> cable;
    UPROPERTY(Replicated) FGuid lineId;
    UPROPERTY(Replicated) FName definitionId;
    UPROPERTY(Replicated) FVector_NetQuantize10 pointA = FVector::ZeroVector;
    UPROPERTY(Replicated) FVector_NetQuantize10 pointB = FVector::ZeroVector;
};
