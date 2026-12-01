// Public/AINPCFramework/EnemyZoneActor.h
// Doc B12 3.19, guide Step 21 item 1. Designer-placed. Only the loaded view of a zone: every rule lives in UEnemyZoneSubsystem.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyZoneActor.generated.h"

class UBoxComponent;

UCLASS(Blueprintable)
class THEAWAKEN_API AEnemyZoneActor : public AActor{
    GENERATED_BODY()

public:
    AEnemyZoneActor();

    virtual void BeginPlay() override;

    // Unique per world: the checkpoint record's zoneId names it (problem 28).
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|AI") FName zoneId;
    // Read only for logs (the dungeon respawn flag is B02's DT_DungeonDefinition row, read by R14).
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|AI") bool isDungeonZone = false;

    UBoxComponent* getBox() const{
        return box;
    }
    bool containsPoint(const FVector& location) const;

private:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UBoxComponent> box;
};
