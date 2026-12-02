// Public/SpawnFramework/SpawnPoint.h
// Doc R14 §4, §7, guide Step 4. Designers mark where population may appear. A point registers with the subsystem when its area streams in
// and unregisters when it streams out; it has the state machine of §7 and no Tick. Not replicated.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/03Interfaces/BPI_BuildKeepOut.h"
#include "SpawnFramework/00Enums/E_SpawnFramework.h"
#include "SpawnFramework/04Delegates/D_SpawnFramework.h"
#include "SpawnPoint.generated.h"

class UArrowComponent;
class UBillboardComponent;
class USceneComponent;

UCLASS(Blueprintable)
class THEAWAKEN_API ASpawnPoint : public AActor, public IBPI_BuildKeepOut{
    GENERATED_BODY()

public:
    ASpawnPoint();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
#if WITH_EDITOR
    virtual void PostDuplicate(bool bDuplicateForPIE) override;
    virtual void PostEditImport() override;
    virtual void OnConstruction(const FTransform& transform) override;
#endif

    // ---- IBPI_BuildKeepOut (problem 24): a vertical cylinder of keepOutRadiusCm ----
    virtual bool isBoxKeptOut_Implementation(FVector boxCenter, FVector boxExtent, float boxYawDegrees) const override;

    // ---- the state machine (§7) ----
    E_SpawnPointState getState() const{
        return state;
    }
    bool isAvailable() const{
        return state == E_SpawnPointState::Idle;
    }
    // Idle -> Reserved: a request picked it.
    bool reserve();
    // A Reserved point whose creation failed returns to Idle.
    void releaseReservation();
    // Reserved -> Occupied: the actor exists.
    void tieActor(AActor* actor);
    // The tied actor died or was despawned: OnCooldown, or Idle when cooldownSeconds is 0. Ignores an actor that is not the current tie (problem 56).
    void onTiedActorGone(AActor* actor);
    AActor* getTiedActor() const{
        return tiedActor.Get();
    }
    void disable();
    // §4 resetSpawner: clears the cooldown and the tie, then Idle.
    void resetSpawner();
    bool allowsSource(const FGameplayTag& sourceTag) const;

    FD_SpawnPointStateChanged onStateChanged;

    // ---- level data ----
    // Kind 1 id, editor-assigned (the B12 guide's rule).
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|Spawn") FGuid spawnPointId;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|Spawn", meta = (Categories = "Spawn.Group")) FGameplayTag populationGroupTag;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|Spawn", meta = (Categories = "Spawn.Source")) FGameplayTagContainer allowedSourceTags;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|Spawn", meta = (ClampMin = "0")) float cooldownSeconds = 60.0f;   // grey-box
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|Spawn") E_SpawnPointKind kind = E_SpawnPointKind::Ambient;
    // PROPOSED (guide): the zone whose residents or guards it serves; None for ambient.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|Spawn") FName zoneId;
    // PROPOSED (guide): its index among the zone's Guard points, written by the bake so it is stable.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|Spawn") int32 guardPointIndex = INDEX_NONE;
    // Grey-box: 200 for Ambient and Resident, 400 for Guard. 0 = the kind's default.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|Spawn", meta = (ClampMin = "0")) float keepOutRadiusCm = 0.0f;

    float getKeepOutRadius() const;

private:
    void setState(E_SpawnPointState newState);
    void onCooldownElapsed();

    UPROPERTY(VisibleAnywhere, Category = "Awaken|Spawn") TObjectPtr<USceneComponent> root;
#if WITH_EDITORONLY_DATA
    UPROPERTY() TObjectPtr<UBillboardComponent> billboard;
    UPROPERTY() TObjectPtr<UArrowComponent> arrow;
#endif

    E_SpawnPointState state = E_SpawnPointState::Idle;
    TWeakObjectPtr<AActor> tiedActor;
    FTimerHandle cooldownTimer;
    bool isKeepOutRegistered = false;
};
