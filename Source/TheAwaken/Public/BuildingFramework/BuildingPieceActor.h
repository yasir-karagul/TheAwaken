#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagAssetInterface.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/BuildingGeometry.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/03Interfaces/BPI_Buildable.h"
#include "BuildingFramework/03Interfaces/BPI_BuildKeepOut.h"
#include "BuildingFramework/03Interfaces/BPI_StructuralNode.h"
#include "BuildingPieceActor.generated.h"

class UDA_BuildingPieceDefinition;
class UStaticMeshComponent;

// B01 4.2: the physical, replicated view of one placed piece. The record in the carrier is the truth (3.14); this actor only
// exists while the area is loaded. Blueprint subclasses add behaviour (a station, a container, a door) but never state that
// must survive an unload: that goes into the record (objectState, BD28).
UCLASS(Blueprintable)
class THEAWAKEN_API ABuildingPieceActor : public AActor, public IBPI_Buildable, public IBPI_StructuralNode, public IBPI_BuildKeepOut, public IGameplayTagAssetInterface{
    GENERATED_BODY()

public:
    ABuildingPieceActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ---- setup: host, between SpawnActorDeferred and FinishSpawning ----
    virtual void initializeFromRecord(const FS_PieceSaveRecord& record, float integrityScore, E_PieceIntegrityState state);
    void setCompanion(AActor* companion);

    // ---- queries (every machine) ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FGuid getPieceId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FName getDefinitionId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") E_PieceIntegrityState getIntegrityState() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") int32 getObjectState() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") bool isCollapsing() const;
    const UDA_BuildingPieceDefinition* findDefinition() const;
    FS_BuildingBox getSupportBox() const;

    // ---- IBPI_Buildable (6.1) ----
    virtual E_BuildPieceCategory getPieceCategory_Implementation() const override;
    virtual const UDA_BuildingPieceDefinition* getDefinition_Implementation() const override;
    virtual float getCurrentDurability_Implementation() const override;
    virtual void applyDamage_Implementation(float amount, FGameplayTag sourceTag) override;

    // ---- IBPI_StructuralNode (6.2). The graph lives on the host: a client answers only score and Anchor. ----
    virtual TArray<FGuid> getSupportedBy_Implementation() const override;
    virtual TArray<FGuid> getSupporting_Implementation() const override;
    virtual bool isAnchor_Implementation() const override;
    virtual float getIntegrityScore_Implementation() const override;

    // ---- IBPI_BuildKeepOut (BD15): from the definition's keepOutExtent ----
    virtual bool isBoxKeptOut_Implementation(FVector boxCenter, FVector boxExtent, float boxYawDegrees) const override;

    // ---- IGameplayTagAssetInterface: category, Building.Flag.PlayerBase, state (§7, §1.2) ----
    virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;

    // ---- host, called by UBuildingSubsystem ----
    void setIntegrity(float score, E_PieceIntegrityState state);
    void setDurability(float value);
    // Doc B11 doors, windows, fences, furniture (BD28). Host. Written into the record so it survives an unload and a save.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void setObjectState(int32 newState);

    // ---- use registry (BD12). Host. Any framework that occupies or fills the piece calls these. ----
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void registerUse(FGameplayTag useTag, AActor* user);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void unregisterUse(FGameplayTag useTag, AActor* user);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void setHolding(FGameplayTag holdTag, bool isHolding);
    // Section 7 adds the built-in checks (locks, stations, containers).
    virtual bool findUse(FGameplayTag& outUseTag) const;
    virtual bool holdsItems() const;

    // Blueprint hooks for presentation (a door swinging, a cracked material).
    UFUNCTION(BlueprintImplementableEvent, Category = "Awaken|Building") void onObjectStateChanged(int32 newState);
    UFUNCTION(BlueprintImplementableEvent, Category = "Awaken|Building") void onIntegrityStateChanged(E_PieceIntegrityState newState);

    // 3.15: the route Doc R07 climbs (bottom, top, facing), from the asset's anchors and the placed transform.
    // Always a straight vertical line (the piece is never tilted). False for a piece that cannot be climbed.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") bool getClimbRoute(FVector& bottom, FVector& top, FVector& facing) const;

protected:
    void applyDefinitionLook();
    void wakeForChange();
    void goDormant();

    UFUNCTION()
    void OnRep_currentDurability();
    UFUNCTION()
    void OnRep_integrityState(E_PieceIntegrityState previousState);
    UFUNCTION()
    void OnRep_objectState();

    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> mesh;

    // ---- replicated once (COND_InitialOnly) ----
    UPROPERTY(Replicated) FGuid pieceId;
    UPROPERTY(Replicated) FName definitionId;
    // Informational only (§16).
    UPROPERTY(Replicated) FGuid owningPlayerId;
    UPROPERTY(Replicated) FGuid attachedParentPieceId;
    UPROPERTY(Replicated) bool isAnchorPiece = false;
    // Server world time when this view was spawned (BD27). At a restore nobody is connected yet, so no client ever raises a stale message.
    UPROPERTY(Replicated) double placedServerSeconds = 0.0;

    // ---- replicated to everyone (COND_None, §12) ----
    UPROPERTY(ReplicatedUsing = OnRep_currentDurability) float currentDurability = 0.0f;
    // D8 (FIX-13, OPT-BLD-003): the score stays on the host. Guests get integrityState only; the build preview asks the host for scores.
    UPROPERTY() float currentIntegrityScore = 0.0f;
    UPROPERTY(ReplicatedUsing = OnRep_integrityState) E_PieceIntegrityState integrityState = E_PieceIntegrityState::Stable;
    UPROPERTY(ReplicatedUsing = OnRep_objectState) int32 objectState = 0;

    // ---- host only ----
    UPROPERTY() TArray<FS_PieceUse> uses;
    TSet<FGameplayTag> holdingTags;
    TWeakObjectPtr<AActor> companionActor;
    FTimerHandle dormancyTimer;
    mutable TWeakObjectPtr<const UDA_BuildingPieceDefinition> cachedDefinition;
};
