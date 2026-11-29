#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FallingTreeActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UDA_TreeType;
class APlayerState;

// HD18. The trunk of a felled tree while it falls: a loose body (Doc02 19.7). The host simulates, clients receive its movement.
// When it rests it becomes the tree type's wood pieces (loose items) and goes away. Never saved.
UCLASS()
class THEAWAKEN_API AFallingTreeActor : public AActor{
    GENERATED_BODY()

public:
    AFallingTreeActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

    // Host, between SpawnActorDeferred and FinishSpawning.
    void initializeFall(const UDA_TreeType* type, UStaticMesh* mesh, const FVector& pushDirection, APlayerState* chopperPlayer);

protected:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<UStaticMeshComponent> trunk;
    UPROPERTY(ReplicatedUsing = OnRep_meshAsset) TObjectPtr<UStaticMesh> meshAsset;

    UFUNCTION() void OnRep_meshAsset();

private:
    void checkRest();
    void breakIntoPieces();

    UPROPERTY(Transient) TObjectPtr<const UDA_TreeType> treeType;
    FVector push = FVector::ZeroVector;
    TWeakObjectPtr<APlayerState> chopper;
    FTimerHandle restTimer;
    double fallStartSeconds = 0.0;
};
