#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "DA_BlueprintDefinition.generated.h"

class UStaticMesh;
class UTexture2D;

// B01 9.2: a prebuilt structure (a house). Built in a fixed order into fixed positions (3.9). PrimaryAssetId = BuildingBlueprint:<blueprintId>.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_BlueprintDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("BuildingBlueprint"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), blueprintId);
    }

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName blueprintId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FText displayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (Categories = "Progression.Blueprint")) FGameplayTag requiredBlueprintTag;
    // PROPOSED T-1: see UDA_BuildingPieceDefinition. A tier of a blueprint family is another blueprint (Wooden Shelter tier II is its own asset with its own tag).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName familyId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ClampMin = "1")) int32 tierNumber = 1;
    // PROPOSED T-2: required for a blueprint (a blueprint has no piece category). Data check in BU3.5.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") FGameplayTag tabletCategoryTag;
    // PROPOSED T-3: tablet pictures. Both optional.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") TSoftObjectPtr<UTexture2D> thumbnail;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") TSoftObjectPtr<UTexture2D> technicalDrawing;
    // The full-structure preview (3.8).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftObjectPtr<UStaticMesh> previewMesh;
    // Box the whole finished structure occupies, relative to the site. Used for the site's own overlap test.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") FBox siteBounds = FBox(ForceInit);
    // Ordered steps (3.9). A step's slots must rest on the ground or on slots of earlier steps (data check).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steps") TArray<FS_BlueprintStep> steps;

    // ---- prebuilt line (3.13, BD23) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line") bool isLine = false;
    // The TwoPoint piece definition whose record and actor represent the finished line.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (EditCondition = "isLine")) FName lineDefinitionId;
    // (step, slot) of the slot piece that is each end of the line.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (EditCondition = "isLine")) FIntPoint lineEndSlotA = FIntPoint(0, 0);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (EditCondition = "isLine")) FIntPoint lineEndSlotB = FIntPoint(0, 1);

    int32 getSlotCount() const;
    // The family this blueprint belongs to (empty familyId = its own family).
    FName getFamilyId() const{
        return familyId.IsNone() ? blueprintId : familyId;
    }
    const FS_BlueprintSlot* findSlot(int32 stepIndex, int32 slotIndex) const;
    // Everything the finished structure needs, summed per item (the widget of 3.11 subtracts what was deposited).
    TArray<FS_BuildMaterialCost> getTotalMaterials() const;
    // The world transform of a slot for a site at siteTransform (and secondTransform for atSecondEnd slots).
    FTransform getSlotWorldTransform(const FS_BlueprintSlot& slot, const FTransform& siteTransform, const FTransform& secondTransform) const;

    // A filled slot is remembered as one number (step * 1000 + slot); 1000 slots per step is far above any structure.
    static int32 makeSlotKey(int32 stepIndex, int32 slotIndex){
        return stepIndex * 1000 + slotIndex;
    }

    // 3.9: what the open step still needs. Pure, the same on the host (records) and a client (the replicated site).
    FS_BlueprintRequirement getRequirement(int32 stepIndex, const TArray<int32>& filledSlotKeys) const;
    // The first unfilled slot of the open step that takes this item, or INDEX_NONE.
    int32 findOpenSlotFor(int32 stepIndex, const TArray<int32>& filledSlotKeys, FName itemId) const;
    bool isStepComplete(int32 stepIndex, const TArray<int32>& filledSlotKeys) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
