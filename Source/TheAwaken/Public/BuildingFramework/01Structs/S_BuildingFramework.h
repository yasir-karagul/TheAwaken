#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "S_BuildingFramework.generated.h"

class APlayerState;

// Delegates are declared here, not in 04Delegates: UHT only reads headers that hold a USTRUCT or UCLASS.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_BuildModeChanged, bool, isInBuildMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_BuildTotalsChanged);

// One line of a cost, a refund or a total. Resolved against Doc R01 item definitions (9.1).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildMaterialCost{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName itemId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1")) int32 quantity = 1;
};

// B01 §8. Transient, single owner: the client's intent. The server checks all of it again (Doc02 19.6).
// B01 9.2: one slot of a blueprint step. The accepted item and its predefined position; BD10: the piece it becomes.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintSlot{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName acceptedItemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1")) int32 quantity = 1;
    // The piece this slot becomes when the blueprint completes (a whole log wall section, a half-log beam, a ladder).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName pieceDefinitionId;
    // Relative to the site (or to the second end, BD23). Yaw only (BD4).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform localTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool atSecondEnd = false;
};

// B01 3.9: the slots of one step. The next step opens when every slot of this one is filled.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintStep{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FS_BlueprintSlot> slots;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildPlacementRequest{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) FName definitionId;
    UPROPERTY(BlueprintReadWrite) FTransform proposedTransform;
    // Two-point mode only (3.13, PROPOSED).
    UPROPERTY(BlueprintReadWrite) bool hasSecondTransform = false;
    UPROPERTY(BlueprintReadWrite) FTransform secondTransform;
};

// B01 §8. A point-in-time answer, never a bare false (Doc02 §6).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildValidationResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool isValid = false;
    UPROPERTY(BlueprintReadOnly) FGameplayTag failReasonTag;
    UPROPERTY(BlueprintReadOnly) FTransform resolvedTransform;
    // The strongest supporter (a hint only, 3.14). Invalid for an Anchor.
    UPROPERTY(BlueprintReadOnly) FGuid resolvedParentPieceId;
    // Guide additions: what the server learned while checking, reused by the command so nothing is computed twice.
    UPROPERTY(BlueprintReadOnly) bool isAnchor = false;
    // BD35: rests on real ground (any attachment method): fully supported, a source of the graph.
    UPROPERTY(BlueprintReadOnly) bool restsOnGround = false;
    UPROPERTY(BlueprintReadOnly) float predictedIntegrity = 0.0f;
    UPROPERTY(BlueprintReadOnly) TArray<FGuid> supporterIds;
    UPROPERTY(BlueprintReadOnly) TArray<FGuid> supportedIds;
    // Two-point mode: the pieces at each end (3.13 "the ids of its two ends").
    UPROPERTY(BlueprintReadOnly) FGuid lineEndPieceIdA;
    UPROPERTY(BlueprintReadOnly) FGuid lineEndPieceIdB;
};

// The answer of every Building command other than placement (demolish, repair, deposit, cancel, refuel). Success = empty tag.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildCommandResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReasonTag;
    // The piece, site or line the command created or changed.
    UPROPERTY(BlueprintReadOnly) FGuid id;
    // How many units it moved (deposited, refunded, consumed).
    UPROPERTY(BlueprintReadOnly) int32 quantity = 0;

    bool succeeded() const{
        return !failReasonTag.IsValid();
    }

    static FS_BuildCommandResult refusal(const FGameplayTag& reason){
        FS_BuildCommandResult result;
        result.failReasonTag = reason;
        return result;
    }
};

// B01 §8 + A103 additions. The full contract Doc R13 consumes, and the runtime record in the carrier (BD1).
// CurrentIntegrityScore is deliberately absent: it is derived, never stored (§13).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PieceSaveRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid pieceId;                 // Doc02 19.3 kind 2
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) FTransform transform;
    // A hint only (3.14): the graph is rebuilt from contact, never from this.
    UPROPERTY(BlueprintReadOnly) FGuid parentPieceId;
    UPROPERTY(BlueprintReadOnly) float currentDurability = 0.0f;
    // Informational only (§16: no ownership model). The placer's character id (Doc R01).
    UPROPERTY(BlueprintReadOnly) FGuid owningPlayerId;
    // Light pieces only (3.7, BD17): fuel in game seconds, valid at savedGameTime.
    UPROPERTY(BlueprintReadOnly) float currentFuelRemaining = 0.0f;
    UPROPERTY(BlueprintReadOnly) bool isLit = false;
    UPROPERTY(BlueprintReadOnly) int64 savedGameTime = 0;
    // Restore order, and the Save Point tie-break (Doc R13 3.11). Never reused.
    UPROPERTY(BlueprintReadOnly) int64 placementNumber = 0;
    UPROPERTY(BlueprintReadOnly) bool builtFromBlueprint = false;
    // One generic state for a door, window, fence or furniture (BD28).
    UPROPERTY(BlueprintReadOnly) int32 objectState = 0;
    // Guide additions (BD8, BD9, BD35, BD37).
    UPROPERTY(BlueprintReadOnly) bool isAnchor = false;
    UPROPERTY(BlueprintReadOnly) bool restsOnGround = false;
    UPROPERTY(BlueprintReadOnly) TArray<FS_BuildMaterialCost> spentMaterials;
    // A blueprint piece: the site it came from, so the half refund is counted over the whole structure (BD37).
    UPROPERTY(BlueprintReadOnly) FGuid structureId;
};

// One filled slot of a blueprint site. The site owns the deposited items between sessions (A103 S4-F04).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintFilledSlot{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) int32 stepIndex = 0;
    UPROPERTY(BlueprintReadOnly) int32 slotIndex = 0;
    UPROPERTY(BlueprintReadOnly) FS_InventoryEntry depositedEntry;
};

// B01 §8 (A103 S4-F04).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintSiteRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid siteId;
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) FTransform transform;
    // A prebuilt line (BD23).
    UPROPERTY(BlueprintReadOnly) bool hasSecondTransform = false;
    UPROPERTY(BlueprintReadOnly) FTransform secondTransform;
    UPROPERTY(BlueprintReadOnly) int32 stepIndex = 0;
    UPROPERTY(BlueprintReadOnly) TArray<FS_BlueprintFilledSlot> filledSlots;
    UPROPERTY(BlueprintReadOnly) int64 placementNumber = 0;
};

// B01 §8 (A103 S4-F04). A line carries no load and takes no part in the support graph (3.13).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LineRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) FGuid endPieceIdA;
    UPROPERTY(BlueprintReadOnly) FGuid endPieceIdB;
    UPROPERTY(BlueprintReadOnly) FVector pointA = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FVector pointB = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) int64 placementNumber = 0;
};

// BD37: the half refund of a prebuilt structure, counted over the whole structure and still rounded down per material line.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_StructureRefundRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid structureId;
    // What the demolished pieces of this structure had cost so far, per item.
    UPROPERTY(BlueprintReadOnly) TArray<FS_BuildMaterialCost> demolishedSpent;
    // What has been refunded for them so far, per item.
    UPROPERTY(BlueprintReadOnly) TArray<FS_BuildMaterialCost> refunded;
};

// What Doc R13 stores under the key "Building" (BU13).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildingWorldSnapshot{
    GENERATED_BODY()

    UPROPERTY() TArray<FS_PieceSaveRecord> pieces;
    UPROPERTY() TArray<FS_BlueprintSiteRecord> sites;
    UPROPERTY() TArray<FS_LineRecord> lines;
    UPROPERTY() TArray<FS_StructureRefundRecord> structures;
    UPROPERTY() int64 nextPlacementNumber = 1;
};

// GetBlueprintNextRequirement (§4.1): one line per item the open step still accepts.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintRequirement{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) int32 stepIndex = 0;
    UPROPERTY(BlueprintReadOnly) int32 stepCount = 0;
    UPROPERTY(BlueprintReadOnly) TArray<FS_BuildMaterialCost> openStepNeeds;
    UPROPERTY(BlueprintReadOnly) bool isComplete = false;
};

// One registered use of a piece (BD12). Never saved, never replicated.
USTRUCT()
struct THEAWAKEN_API FS_PieceUse{
    GENERATED_BODY()

    UPROPERTY() FGameplayTag useTag;
    UPROPERTY() TWeakObjectPtr<AActor> user;
};

// ---- Gameplay Message payloads (§11). Messages are local to the machine that raises them (Doc02 19.2). ----

// Building.Piece.Placed, .Collapsed, .Destroyed.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildPieceMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid pieceId;
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) FGuid owningPlayerId;
    // Collapsed only: the player whose removal of a support caused it, empty when none (A111, A107 S5-F01).
    UPROPERTY(BlueprintReadOnly) FGuid removedByPlayerId;
    // Destroyed only: the DamageType.* tag of the hit that broke it (3.2: "Building.Piece.Destroyed carries the reason").
    UPROPERTY(BlueprintReadOnly) FGameplayTag reasonTag;
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
};

// Building.Piece.DurabilityChanged.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildDurabilityMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid pieceId;
    UPROPERTY(BlueprintReadOnly) float newDurability = 0.0f;
    UPROPERTY(BlueprintReadOnly) float maxDurability = 0.0f;
};

// Building.Placement.Rejected. Raised only on the requesting player's machine (§12).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildRejectedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReasonTag;
};

// Building.Blueprint.StepAdvanced, .Completed.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildBlueprintMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid siteId;
    UPROPERTY(BlueprintReadOnly) int32 stepIndex = 0;
};

// Building.Light.Lit, .Extinguished.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildLightMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid pieceId;
    UPROPERTY(BlueprintReadOnly) bool isInfinite = false;
};
