#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BPC_BuildComponent.generated.h"

class ABlueprintSiteActor;
class ABuildingPieceActor;
class ABuildPreviewActor;
class APlayerState;
class UInputComponent;
struct FInputActionValue;

// B01 4.3: the local player's build mode (the only per-Character class of Building). On the owning client: the state
// machine, the preview, input. On the host: the requests, gated by Doc R01's request gate and checked again by
// UBuildingSubsystem. Lives on AAwakenCharacter as `buildTool` (replaces the TEMPORARY UBuildToolComponent).
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UBPC_BuildComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UBPC_BuildComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    static UBPC_BuildComponent* findFor(const APlayerState* player);

    // Local pawn only, from AAwakenCharacter::SetupPlayerInputComponent.
    void bindInput(UInputComponent* playerInputComponent);

    // ---- build mode (owning client) ----
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void enterBuildMode();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void exitBuildMode();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void toggleBuildMode();
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") bool isInBuildMode() const;
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void selectPiece(FName definitionId);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void selectBlueprint(FName blueprintId);
    // Cycles through the unlocked pieces, then the unlocked blueprints.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void selectNext();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void rotatePreview(float steps);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void confirmPlacement();
    // Discards a held first line point, else leaves build mode.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void cancelAction();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void demolishTarget();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void repairTarget();

    // ---- queries (owning client) ----
    // 3.5: only the pieces whose blueprint tag is unlocked. A newly found blueprint appears with no Building change.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FName> getBuildablePieces() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FName> getBuildableBlueprints() const;
    // PROPOSED T-1 (tablet, Doc B17 Step 10.12): the families with at least one unlocked tier, and the unlocked tiers of one family, lowest first.
    // A locked tier is never returned. FS_BuildTierRef lives in BuildingCatalogSubsystem.h, included above.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FName> getBuildableFamilies() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FS_BuildTierRef> getUnlockedTiers(FName familyId) const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FS_BuildValidationResult getPreviewResult() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") ABuildingPieceActor* findTargetedPiece() const;

    UPROPERTY(BlueprintAssignable, Category = "Awaken|Building") FD_BuildModeChanged onBuildModeChanged;

    // ---- requests: intent from the owning client; the host decides (§12, Doc02 19.6) ----
    UFUNCTION(Server, Reliable) void serverPlacePiece(const FS_BuildPlacementRequest& request);
    UFUNCTION(Server, Reliable) void serverFixLineStart(FName definitionId, FVector_NetQuantize10 point);
    UFUNCTION(Server, Reliable) void serverCancelLineStart();
    UFUNCTION(Server, Reliable) void serverDemolishPiece(FGuid pieceId);
    UFUNCTION(Server, Reliable) void serverRepairPiece(FGuid pieceId);
    UFUNCTION(Server, Reliable) void serverPlaceBlueprint(FName blueprintId, const FTransform& transform, bool hasSecondTransform, const FTransform& secondTransform);
    UFUNCTION(Server, Reliable) void serverCancelBlueprint(FGuid siteId);
    UFUNCTION(Server, Reliable) void serverDepositToBlueprint(FGuid siteId, FName itemId);
    UFUNCTION(Server, Reliable) void serverRefuelLight(FGuid pieceId);
    // D8 (FIX-13): the build preview asks the host for the integrity scores of pieces near the preview. Owner only, range-checked, at most 64
    // ids and 20 requests a second; the host answers with clientIntegrityScores. Unreliable: a lost answer is asked for again.
    UFUNCTION(Server, Unreliable) void serverRequestIntegrityScores(const TArray<FGuid>& pieceIds);
    UFUNCTION(Client, Unreliable) void clientIntegrityScores(const TArray<FGuid>& pieceIds, const TArray<float>& scores);

    // ---- answers: only to the requester, never broadcast (§12) ----
    UFUNCTION(Client, Reliable) void clientBuildRefused(FGameplayTag reason);
    UFUNCTION(Client, Reliable) void clientLineStartAccepted(FVector_NetQuantize10 point);

protected:
    double lastScoreRequestTime = -1.0;   // D8: the host's rate limit for serverRequestIntegrityScores
    APlayerState* getPlayerState() const;
    bool isLocalOwner() const;
    // Doc R01's gate: rate limit and Downed / Restrained. False = refused and the requester was told.
    bool passGate();
    bool computeAim(FVector& outPoint) const;
    void updatePreview();
    void ensurePreviewActor();
    void destroyPreviewActor();
    void setMappingContext(bool active);

    void onRotateInput(const FInputActionValue& value);

    UPROPERTY(Transient) TObjectPtr<ABuildPreviewActor> previewActor;
    bool buildMode = false;
    FName selectedPieceId;
    FName selectedBlueprintId;
    float previewYaw = 0.0f;
    double lastCheckSeconds = 0.0;
    FS_BuildValidationResult previewResult;
    FS_BuildPlacementRequest previewRequest;
    bool hasLineStart = false;
    FVector lineStart = FVector::ZeroVector;
    // A prebuilt line (3.13, BD23): the first part's transform, held locally until the second press.
    bool hasBlueprintStart = false;
    FTransform blueprintStart;
};
