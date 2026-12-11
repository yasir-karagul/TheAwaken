#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "UBuildingSettings.generated.h"

class UInputAction;
class UInputMappingContext;
class UMaterialInterface;

// Project Settings -> Game -> Awaken Building. Every value is tuning data (Doc00 2.7). All values PROPOSED unless noted.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Building"))
class THEAWAKEN_API UBuildingSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UBuildingSettings();

    static const UBuildingSettings* get(){
        return GetDefault<UBuildingSettings>();
    }

    // ---- player checks (B01 10.1 step 0, Doc02 19.6) ----
    // Distance from the host's eye to the placed piece's centre, inclusive.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float placeRange = 600.0f;
    // D3 (FIX-4): net cull distance of a placed piece and its lines. A base that pops in late is very visible, so it is long. Starting value.
    UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "0", Units = "cm")) float pieceCullDistanceCm = 20000.0f;
    // FIX-22 follow-up: how often the host checks a placed piece for changes. A piece is dormant and its changes force an update at once,
    // so a low rate only lowers the host cost of pieces far away (measured: about half at 1 Hz, same bytes). Starting value.
    UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "0.1", Units = "Hz")) float pieceNetUpdateFrequency = 1.0f;
    // Distance from the host's eye to a piece the player demolishes, repairs, refuels or deposits into.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float useRange = 350.0f;
    // Added to both ranges: the client's view and the host's differ by a few centimetres.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "0")) float rangeSlack = 50.0f;

    // ---- geometry (B01 3.1, 3.2; review B01-02: "the tolerances are data") ----
    // Two support boxes closer than this touch.
    UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "0")) float contactTolerance = 2.0f;
    // A box is shrunk by this much before the overlap test, so pieces that only touch never count as overlapping.
    UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "0")) float overlapTolerance = 1.5f;
    // BD5: a supporter's bottom may be this much higher than the supported piece's bottom.
    UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "0")) float supportVerticalTolerance = 5.0f;
    // Size of one cell of the record index. Larger than the largest piece.
    UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "100")) float indexCellSize = 1000.0f;

    // ---- integrity (B01 3.3) ----
    // How many pieces the detach recompute settles per frame; the rest continues next frame (A95).
    UPROPERTY(Config, EditAnywhere, Category = "Integrity", meta = (ClampMin = "1")) int32 recomputeNodesPerFrame = 256;

    // ---- collapse (B01 3.12, 10.3; Doc02 19.7) ----
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0")) float collapseImpulse = 150.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0.5")) float debrisLifetimeSeconds = 8.0f;
    // BD20. A definition's own debrisDamage wins when above zero. Amount and area are data (A94).
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0")) float debrisDamage = 25.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0")) float debrisDamageDepth = 300.0f;
    // D7 (FIX-12, OPT-BLD-001): pieces taken down per frame in a collapse. Records go at once; actors, debris, damage and messages follow.
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "1")) int32 takedownsPerFrame = 16;
    // D7: a machine spawns no local debris for a piece farther than this from its local player (the piece still goes). 0 = always.
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0", Units = "cm")) float debrisMaxDistanceCm = 10000.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Collapse") FName collapseCollisionProfile = TEXT("PhysicsActor");
    UPROPERTY(Config, EditAnywhere, Category = "Collapse") FName placedCollisionProfile = TEXT("BlockAll");

    // ---- refunds and repair (B01 3.6, BD9, BD16) ----
    // Designer-confirmed: a prebuilt structure returns half, rounded down per material line.
    UPROPERTY(Config, EditAnywhere, Category = "Refund", meta = (ClampMin = "0", ClampMax = "1")) float blueprintRefundFraction = 0.5f;
    UPROPERTY(Config, EditAnywhere, Category = "Refund", meta = (ClampMin = "0", ClampMax = "1")) float repairCostFraction = 0.5f;

    // ---- blueprints (B01 3.8, 3.9, BD11) ----
    UPROPERTY(Config, EditAnywhere, Category = "Blueprint") bool depositAllPerPress = true;
    // BD30: materials that count as obtainable for the B22 data check until B08 / B10 publish their yields.
    UPROPERTY(Config, EditAnywhere, Category = "Blueprint") TArray<FName> naturalMaterialItemIds;

    // ---- two-point lines (B01 3.13, BD22) ----
    UPROPERTY(Config, EditAnywhere, Category = "Lines", meta = (ClampMin = "1")) float lineSweepRadius = 8.0f;
    // The full request's first point must be this close to the point the server holds.
    UPROPERTY(Config, EditAnywhere, Category = "Lines", meta = (ClampMin = "1")) float lineStartTolerance = 50.0f;

    // ---- presentation (client only) ----
    UPROPERTY(Config, EditAnywhere, Category = "Preview", meta = (ClampMin = "100")) float previewTraceDistance = 800.0f;
    // How often the moving preview re-runs canPlaceAt (seconds, real time).
    UPROPERTY(Config, EditAnywhere, Category = "Preview", meta = (ClampMin = "0.02")) float previewCheckInterval = 0.1f;
    // Degrees per rotate press (BD4: yaw only).
    UPROPERTY(Config, EditAnywhere, Category = "Preview", meta = (ClampMin = "1", ClampMax = "90")) float previewYawStep = 15.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Preview") TSoftObjectPtr<UMaterialInterface> previewMaterial;
    // The preview material's vector parameter that takes the tint.
    UPROPERTY(Config, EditAnywhere, Category = "Preview") FName previewTintParameter = TEXT("Tint");
    UPROPERTY(Config, EditAnywhere, Category = "Preview") FLinearColor validTint = FLinearColor(0.1f, 0.8f, 0.2f, 0.4f);
    UPROPERTY(Config, EditAnywhere, Category = "Preview") FLinearColor invalidTint = FLinearColor(0.9f, 0.1f, 0.1f, 0.4f);

    // ---- messages (BD27) ----
    UPROPERTY(Config, EditAnywhere, Category = "Messages", meta = (ClampMin = "0")) float placedMessageFreshSeconds = 2.0f;

    // Doc02 19.6: a trace from the host's eye may hit something this close to the target and still count as a clear line
    // (the surface the piece rests on, the piece being demolished).
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "0")) float lineOfSightAllowance = 40.0f;
    // BD36: besides landscape, only actors or components with this tag are ground (terrain meshes, rocks).
    UPROPERTY(Config, EditAnywhere, Category = "Geometry") FName groundTag = TEXT("BuildingGround");

    // ---- input (Enhanced Input). The final key map belongs to Doc B17 / R04; these are the actions Building listens to. ----
    // Added while build mode is on, above the default context, so the confirm key does not also attack.
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputMappingContext> buildMappingContext;
    UPROPERTY(Config, EditAnywhere, Category = "Input") int32 buildMappingPriority = 10;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> toggleBuildModeAction;   // in the default context
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> confirmAction;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> cancelAction;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> rotateAction;             // Axis1D
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> nextPieceAction;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> demolishAction;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> repairAction;
};
