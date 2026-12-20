#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "DA_BuildingPieceDefinition.generated.h"

class UDA_ClimbKind;
class ABuildingLineActor;
class ABuildingPieceActor;
class UStaticMesh;
class UTexture2D;

// B01 9.1: one asset per placeable piece. A new piece, a refined ladder, a torch that burns forever: a new asset, never new
// code (§14). PrimaryAssetId = BuildingPiece:<pieceId> (BD2).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_BuildingPieceDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("BuildingPiece"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), pieceId);
    }

    // ---- identity ----
    // Stable for ever after release (Doc02 19.8 rule 5). Saved in every record.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName pieceId;
    // A text key (Doc R10 3.3), never a sentence typed into code.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FText displayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") E_BuildPieceCategory pieceCategory = E_BuildPieceCategory::Wall;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") E_BuildMaterialTier materialTier = E_BuildMaterialTier::Wood;
    // PROPOSED T-1 (tablet, Doc B17): tiers are separate definitions of one family. A tier is a sturdier, better-looking version that needs
    // more refined or harder-to-find materials. Empty familyId = the piece is its own family, tier 1. Two definitions of one family never share a tierNumber (BU3.5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName familyId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ClampMin = "1")) int32 tierNumber = 1;
    // PROPOSED T-2: the tablet's category column. Empty = getCategoryTag() (the piece category). The final category list is a designer decision (Appendix C, 17).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") FGameplayTag tabletCategoryTag;
    // PROPOSED T-3: pictures for the tablet list and the dimensioned drawing. Both optional; the widget shows a plain frame while one is empty.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") TSoftObjectPtr<UTexture2D> thumbnail;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") TSoftObjectPtr<UTexture2D> technicalDrawing;

    // ---- look and actor (BD13) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftObjectPtr<UStaticMesh> mesh;
    // Empty = ABuildingPieceActor. A Blueprint subclass may carry a station, a container or a door's behaviour.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftClassPtr<ABuildingPieceActor> pieceActorClass;
    // Optional actor spawned with the piece and attached to it (the Save Point of Doc R13).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftClassPtr<AActor> companionActorClass;
    // Two-point lines only: empty = ABuildingLineActor. Doc B09 points this at its own subclass (BD21).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftClassPtr<ABuildingLineActor> lineActorClass;

    // ---- placement (3.1, 3.13) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") E_AttachmentMethod attachmentMethod = E_AttachmentMethod::FreeformSurface;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") E_BuildPlacementMode placementMode = E_BuildPlacementMode::SinglePoint;
    // BD38: off for a piece that exists only as a blueprint slot (a log beam): never in the build list, never placed by hand.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") bool manuallyBuildable = true;
    // BD3: the box used for contact, overlap and support, in mesh space. Filled from the mesh on save while autoSupportBounds is on.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") FBox supportBounds = FBox(ForceInit);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") bool autoSupportBounds = true;
    // BD15: nothing may be built inside this half-size box around the piece (the Save Point's arrival ground). Zero = none.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") FVector keepOutExtent = FVector::ZeroVector;
    // Two-point lines only: Doc B09's MaxDistance for this transport type (starting values rope 30 m, slider 60 m).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0", EditCondition = "placementMode == E_BuildPlacementMode::TwoPoint")) float maxLineDistance = 3000.0f;

    // ---- cost and unlock (3.4, 3.5) ----
    // Manual cost. Never a heavy item (S4-F01): heavy materials go into blueprint sites.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost") TArray<FS_BuildMaterialCost> materialCost;
    // A Progression tag, e.g. Progression.Blueprint.Building.Sawmill. Empty = always available.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (Categories = "Progression.Blueprint")) FGameplayTag requiredBlueprintTag;
    // Manual refund in percent (9.1). Designer-confirmed default: everything (3.6).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0", ClampMax = "100")) float demolishRefundPercent = 100.0f;

    // ---- structure (3.2, 3.12, 3.15) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "1")) float maxDurability = 100.0f;
    // BD6. Placeholder tuning (§16): wood falls off faster than stone, stone faster than metal.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "100")) float integrityFalloffPerHop = 10.0f;
    // At or below this the piece collapses. Heavier pieces use a higher value (3.2).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "99")) float collapseThreshold = 0.0f;
    // Below this (and above collapseThreshold) the piece shows Strained (A103 S4-F40).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "100")) float strainedThreshold = 25.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool isAnchorCapable = true;
    // False for the ladder and the climbing rope (3.15).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool providesSupport = true;
    // BD5: hangs below the piece that holds it (a lantern, the climbing rope's top end).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool canHangBelow = false;
    // BD20. Zero = UBuildingSettings::debrisDamage.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0")) float debrisDamage = 0.0f;
    // D7 (FIX-12): a collapsed piece of this kind breaks (default) or gives its materials back as loose items (Recover).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") E_CollapseOutcome collapseOutcome = E_CollapseOutcome::Break;
    // D7: for Recover, the share of the demolish refund that comes back, in percent. Never more than the demolish refund.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent")) float collapseRecoverPercent = 100.0f;
    // FIX-23 (OPT-BLD-008): whether placing or removing this piece changes the navigation mesh. Walls, floors and stairs: true.
    // Decor, lights and small props: false, so they do not rebuild nav tiles on the host.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool affectsNavigation = true;
    // §1.2: Doc B12 reads Building.Flag.PlayerBase from every piece that has this on.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool countsAsPlayerBase = true;

    // ---- light (3.7, BD17) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light") bool emitsLight = false;
    // False = Infinite: once lit it stays lit with no fuel tracking.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (EditCondition = "emitsLight")) bool requiresFuel = true;
    // Game seconds a full load burns.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", EditCondition = "emitsLight && requiresFuel")) float fuelBurnDuration = 3600.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (EditCondition = "emitsLight && requiresFuel")) FName fuelItemId;
    // Game seconds of burning one fuel item adds (capped at fuelBurnDuration).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", EditCondition = "emitsLight && requiresFuel")) float fuelSecondsPerItem = 1200.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", EditCondition = "emitsLight")) float lightRadius = 800.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", EditCondition = "emitsLight")) float lightIntensity = 5000.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (EditCondition = "emitsLight")) FLinearColor lightColor = FLinearColor(1.0f, 0.6f, 0.3f);
    // FIX-23 (OPT-BLD-007): a dynamic shadow per lit piece costs GPU time with no cap. Off by default; turn it on for the few big lights.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (EditCondition = "emitsLight")) bool lightCastsShadows = false;

    // ---- climbing (3.15, PROPOSED A117) ----
    // Doc R07's DA_ClimbKind (narrowed from UDataAsset by the R07 guide). The piece's pieceActorClass is R07's AClimbablePieceActor.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") TSoftObjectPtr<UDA_ClimbKind> climbKind;
    // Local points on the mesh: the bottom and the top of the climb route.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") FVector bottomAnchor = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") FVector topAnchor = FVector::ZeroVector;
    // Full size of the box in front of the climbing side (+X of the mesh) that must be clear.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") FVector climbSpace = FVector(60.0f, 60.0f, 180.0f);

    // ---- queries ----
    bool isClimbable() const{
        return !climbKind.IsNull();
    }

    bool isTwoPoint() const{
        return placementMode == E_BuildPlacementMode::TwoPoint;
    }

    bool isInfiniteLight() const{
        return emitsLight && !requiresFuel;
    }

    // The family this piece belongs to (empty familyId = its own family).
    FName getFamilyId() const{
        return familyId.IsNone() ? pieceId : familyId;
    }

    float getDebrisDamage() const;
    // The category tag that mirrors pieceCategory (§7).
    FGameplayTag getCategoryTag() const;

#if WITH_EDITOR
    // Editor only, like every data asset of the project (UObject declares IsDataValid inside WITH_EDITOR).
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
    virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override;
#endif
};
