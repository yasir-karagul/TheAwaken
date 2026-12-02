#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DA_TreeType.generated.h"

class UStaticMesh;

// B08 3.5. One per kind of tree (an oak, a pine). Everything about felling, the wood and the regrowth is data here.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_TreeType : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("TreeType"));
    }
    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
    }
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // Part of the kind 3 tree id (HD16). Never renamed after release (Doc02 19.8 rule 5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName treeTypeId;

    // What each state shows. A stage mesh per growth stage between the stump and the full tree (HD20).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual") TSoftObjectPtr<UStaticMesh> standingMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual") TSoftObjectPtr<UStaticMesh> stumpMesh;
    // Stage 1 .. stageCount-1. The last stage is the standing tree. 3.5: "it passes through several growth stages". PROPOSED 2 meshes.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual") TArray<TSoftObjectPtr<UStaticMesh>> growthStageMeshes;

    // HD17: the sum of the felling hits (their amountBefore) that brings the tree down. PROPOSED.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felling", meta = (ClampMin = "1")) float chopHealth = 100.0f;
    // HD18 (3.5: "about 4 to 5 … depends on its height … PROPOSED: derived from tree height"). PROPOSED: Log x 4 for a tree at
    // scale 1; a placed tree scaled taller or shorter gives round(pieceCount x its Z scale), at least 1 (HV9.4).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felling") FName pieceItemId = TEXT("Log");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felling", meta = (ClampMin = "1")) int32 pieceCount = 4;

    // HD19: seconds of the root-removal hold. PROPOSED.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Root", meta = (ClampMin = "0.1")) float rootRemovalSeconds = 5.0f;

    // HD20 (3.5: "about 10 to 12 in-game days"; rolled once at the cut, A106 S3-F20). Whole in-game days.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regrowth", meta = (ClampMin = "1")) int32 regrowMinDays = 10;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regrowth", meta = (ClampMin = "1")) int32 regrowMaxDays = 12;
    // HD21: half size of the box a growing tree needs, around its base point, rotated with the tree's yaw (cm). The spot check
    // and the rope check both use it. PROPOSED.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regrowth") FVector regrowthBoxHalfExtent = FVector(60.0f, 60.0f, 400.0f);

    // The stump (stage 0), each growth mesh, then the standing tree.
    int32 getStageCount() const{
        return growthStageMeshes.Num() + 1;
    }
};
