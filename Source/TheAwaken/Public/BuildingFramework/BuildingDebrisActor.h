#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingDebrisActor.generated.h"

class UStaticMeshComponent;

// B01 10.3 and B01-05: what is left of a collapsed or destroyed piece. Replicated ONCE (definition), never its movement:
// each machine simulates its own copy, so it is cosmetic (Doc02 19.7). The host destroys it after debrisLifetimeSeconds.
UCLASS()
class THEAWAKEN_API ABuildingDebrisActor : public AActor{
    GENERATED_BODY()

public:
    ABuildingDebrisActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

    // Host, before FinishSpawning.
    void setup(FName pieceDefinitionId, const FVector& impulse);

protected:
    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> mesh;
    UPROPERTY(Replicated) FName definitionId;
    UPROPERTY(Replicated) FVector_NetQuantize10 startImpulse = FVector::ZeroVector;
};
